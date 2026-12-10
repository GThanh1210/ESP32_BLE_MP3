#include <stdio.h>
#include "SD_Card.h"
#include "I2S.h"
#include "Gatt_Gap.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_log.h"
#include "esp_heap_caps.h"

static const char *TAG = "MAIN_MP3";

#define BUF_SIZE_WAV   (16*1024)  

#define BLE_CONNECTED_BIT BIT0
#define SD_MOUNTED_BIT    BIT1

static EventGroupHandle_t event;
static QueueHandle_t      audio_cmd_queue;

typedef struct __attribute__((packed))
{
    char riff[4];
    uint32_t file_size;
    char wav[4];
    char fmt[4];
    uint32_t fmt_len;
    uint16_t format;
    uint16_t channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits;
    char data[4];
    uint32_t data_bytes;
}wav_header_t;

typedef enum 
{
    STATE_STOP = 0,
    STATE_PLAY,
    STATE_PAUSE
}State_MP3_t;

typedef enum
{
    CMD_PLAY = 0,
    CMD_PAUSE,
    CMD_STOP,
    CMD_NEXT,
    CMD_PREVIOUS
}Cmd_MP3_t;

//Context luu tru toan bo trang thai trinh phat
typedef struct 
{
    State_MP3_t state;
    FILE *fp;
    i2s_chan_handle_t tx;
    int current_idex;
    uint32_t data_remaining;
    uint8_t *wav_buf;
    bool i2s_enabled;
}Audio_ctx_t;

static const char *song[] = {
    "/sdcard/test.wav",
    "/sdcard/test1.wav",
    "/sdcard/test2.wav",
    "/sdcard/test3.wav",
    "/sdcard/test4.wav",
};

#define TOTAL_SONGS (sizeof(song) / sizeof(song[0]))

//ham day lenh len Queue
bool Audio_SendCmd(Cmd_MP3_t cmd)
{
    if(audio_cmd_queue == NULL)
    {
        ESP_LOGE(TAG, "Queue not create yet!!!");
        return false;
    }
    if(xQueueSend(audio_cmd_queue, &cmd, 0) != pdTRUE)
    {
        ESP_LOGE(TAG, "Queue is full, send fail!!");
        return false;
    }
    return true;
}

// ham su li message tu Client 
static void hanlde_cmd_command(uint8_t val)
{
    switch(val)
    {
        case 0: // client gui 0x01
            Audio_SendCmd(CMD_PLAY);
            break;
        case 1:
            Audio_SendCmd(CMD_PAUSE);
            break;
        case 2:
            Audio_SendCmd(CMD_STOP);
            break;
        case 3:
            Audio_SendCmd(CMD_NEXT);
            break;
        case 4:
            Audio_SendCmd(CMD_PREVIOUS);
            break;
        default:
            ESP_LOGW(TAG, "CMD not available");
            break;
    }
}

// dong file va tat I2S an toan
static void audio_close_track(Audio_ctx_t *ctx)
{
    if(ctx->i2s_enabled)
    {
        i2s_channel_disable(ctx->tx);
        ctx->i2s_enabled = false;
    }
    if(ctx->fp != NULL)
    {
        fclose(ctx->fp);
        ctx->fp = NULL;
    }
    ctx->data_remaining = 0;
}

//Mo bai hat moi, doc header WAV va cap nhat clock I2S
static bool audio_open_track(Audio_ctx_t *ctx, int index)
{
    audio_close_track(ctx);
    if (index < 0)
    {
        index = TOTAL_SONGS - 1;
    }
    if(index >= TOTAL_SONGS)
    {
        index = 0;
    }
    ctx->current_idex = index;

    ctx->fp = fopen(song[ctx->current_idex], "rb");
    if(ctx->fp == NULL)
    {
        ESP_LOGE(TAG, "Not open file: %s", song[ctx->current_idex]);
        return false;
    }

    wav_header_t header = {0};
    if (fread(&header, 1, 36, ctx->fp) != 36)
    {
        ESP_LOGE(TAG, "Fail to read WAV header");
        audio_close_track(ctx);
        return false;
    }
    //bo qua phan mo rong cua fmt nen fmt_len>16
    if(header.fmt_len > 16)
    {
        fseek(ctx->fp, header.fmt_len - 16, SEEK_CUR);
    }

    //Quet bo qua cac chuck  phu (LIST, INFO, JUCK) de tim dung chunk data
    char chunk_id[4];
    uint32_t chunk_size = 0;
    bool found_data = false;

    while (fread(chunk_id, 4, 1, ctx->fp) == 1 && fread(&chunk_size, 4, 1, ctx->fp) == 1)
    {
        if (strncmp(chunk_id, "data", 4) == 0)
        {
            ctx->data_remaining = chunk_size;
            found_data = true;
            break;
        }
        // khong phai "data" -> nhay qua chunk nay
        fseek(ctx->fp, chunk_size, SEEK_CUR);
    }

    if (!found_data || ctx->data_remaining == 0)
    {
        ESP_LOGE(TAG, "Khong tim thay chunk 'data' trong file WAV");
        audio_close_track(ctx);
        return false;
    }

    ESP_LOGI(TAG, "Opened: %s | Rate: %lu Hz | Ch: %u | Bits: %u | Data: %lu bytes",
             song[ctx->current_idex], header.sample_rate, header.channels, header.bits, ctx->data_remaining);

    // cap nhat tan so lay mau cua i2s khop voi bai hat moi
    i2s_std_clk_config_t clk_cfg = {
        .sample_rate_hz = header.sample_rate,
        .clk_src = I2S_CLK_SRC_APLL,
        .mclk_multiple = I2S_MCLK_MULTIPLE_256
    };
    i2s_channel_reconfig_std_clock(ctx->tx, &clk_cfg);

    i2s_channel_enable(ctx->tx);

    return true;
}

static void audio_player_task (void *arg)
{
    i2s_chan_handle_t tx_handle = (i2s_chan_handle_t) arg;

    Audio_ctx_t ctx = {
        .state = STATE_STOP,
        .fp = NULL,
        .tx = tx_handle,
        .current_idex = 0,
        .data_remaining = 0,
        .wav_buf = heap_caps_malloc(BUF_SIZE_WAV, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL)
    };
    
    if (ctx.wav_buf == NULL)
    {
        ESP_LOGE(TAG, "Not Enough RAM for wav_buf");
        vTaskDelete(NULL);
        return;
    }

    xEventGroupWaitBits(event, SD_MOUNTED_BIT, pdFALSE, pdTRUE, portMAX_DELAY);

    Cmd_MP3_t cmd;
    size_t bytes_written = 0;

    while(1)
    {
        TickType_t wait_tick = (ctx.state == STATE_PLAY) ? 0 : portMAX_DELAY;

        if(xQueueReceive(audio_cmd_queue, &cmd, wait_tick) == pdTRUE)
        {
            switch(cmd)
            {
                case CMD_PLAY:
                    if(ctx.state == STATE_PAUSE && ctx.fp != NULL)
                    {
                        i2s_channel_enable(ctx.tx);
                        ctx.state = STATE_PLAY;
                        ESP_LOGI(TAG, "Resume");
                    }
                    else if (ctx.state == STATE_STOP)
                    {
                        if(audio_open_track(&ctx, ctx.current_idex))
                        {
                            ctx.state = STATE_PLAY;
                        }
                    }
                    break;
                case CMD_PAUSE:
                    if(ctx.state == STATE_PLAY)
                    {
                        i2s_channel_disable(ctx.tx);
                        ctx.state = STATE_PAUSE;
                        ESP_LOGI(TAG, "Pause");
                    }
                    break;
                case CMD_STOP:
                    audio_close_track(&ctx);
                    ctx.state = STATE_STOP;
                    ESP_LOGI(TAG, "Stop");
                    break;
                case CMD_NEXT:
                    if(audio_open_track(&ctx, ctx.current_idex + 1))
                    {
                        ctx.state = STATE_PLAY;
                    }
                    else
                    {
                        ctx.state = STATE_STOP;
                    }
                    break;
                case CMD_PREVIOUS:
                    if(audio_open_track(&ctx, ctx.current_idex - 1))
                    {
                        ctx.state = STATE_PLAY;
                    }
                    else
                    {
                        ctx.state = STATE_STOP;
                    }
                    break;
            }
             //ESP_LOGI(TAG, "check state: %d", ctx.state);
        }
        // Doc tung khoi 16kb tu SD day ra I2S khi dang PLAY
        if(ctx.state == STATE_PLAY && ctx.fp != NULL)
        {
            if(ctx.data_remaining > 0)
            {
                size_t to_read = (ctx.data_remaining < BUF_SIZE_WAV) ? ctx.data_remaining : BUF_SIZE_WAV;
                size_t n = fread(ctx.wav_buf, 1, to_read, ctx.fp);
                ESP_LOGI(TAG, "check data_remaining: %d", ctx.data_remaining);
            if(n > 0)
            {
                esp_err_t err = i2s_channel_write(ctx.tx, ctx.wav_buf, n, &bytes_written, pdMS_TO_TICKS(1000));
                ctx.data_remaining -= n;
            }
            else
            {
                ctx.data_remaining = 0;
            }
        }
        else 
        {
            Audio_SendCmd(CMD_NEXT);
        }
    }
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Tao EventGroup va Queue truoc khi khoi tao ngoai vi
    event = xEventGroupCreate();
    audio_cmd_queue = xQueueCreate(10, sizeof(Cmd_MP3_t));

    SPI_Init();
    xEventGroupSetBits(event, SD_MOUNTED_BIT);

    i2s_chan_handle_t tx = I2S_Init();
    
    xTaskCreatePinnedToCore(audio_player_task, "audio_task", 6*1024, (void*)tx, 5, NULL, 1);

    //Dang ky callback truoc khi bat BLE, de khong mat goi dau tien
    //khi co su kien write tu client chay ham nay
    GATT_RegisterWriteCallBack(hanlde_cmd_command);
    GATT_Init();
}
