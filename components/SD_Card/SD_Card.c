#include <stdio.h>
#include <string.h>
#include "SD_Card.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"

#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/sdspi_host.h"  // giao tiep SD Card qua SPI
#include "driver/spi_common.h"  // cau hinh bus SPI

#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"



static const char *TAG = "SPI";

void SPI_Init()
{
    esp_err_t ret;

     // Khai bao con tro quan ly thong tin chi tiet cua the SD sai khi nhan dien thanh cong
    sdmmc_card_t *card;

    // Dinh nghia duong dan ao (mount point) tren he thong VFS cua ESP32 (vi du "/SD card")
    const char mount_point[] = MOUNT_POINT;
    ESP_LOGI(TAG, "Initinalizing SD Card");
    
    //SDMMC la giao tiep ngoai vi phan cung tren vi dieu khien ESP32 chuyen dung de doc va ghi du lieu toc do cao
    //voi the nho SD hoac the MMC

    //Khoi tao cau truc host cho SDSPI voi cac thong so mac dinh do ESP-IDF cung cap
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST; // su dung SPI bus thu 3 (VSPI)
    host.max_freq_khz = 8000;  // tan so giao tiep la 8000kHZ

     // Cau hinh cho SPI bus
    spi_bus_config_t buscfg = {
        .miso_io_num = SPI_MISO, // MISO pin
        .mosi_io_num = SPI_MOSI, // MOSI pin
        .sclk_io_num = SPI_CLK, // SCLK pin
        .quadwp_io_num = -1,        // Not used
        .quadhd_io_num = -1,        // Not used
        .max_transfer_sz = 4096     // Maximum transfer size
    };

    ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK)
    {
        ESP_LOGE (TAG, "SPI FAIL INIT BUS");
        return;
    }
    

    //Khoi tao cau hinh thiet bi SD SPI (Device)
    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot_config.gpio_cs = SPI_CS;  // chon chan Select Chip cua SD Card la chan GPIO 5
    slot_config.host_id = host.slot;   // ket noi noi ESP vs SD Card la VSPI (Host 3)

    //Cau hinh cac tham so cho he thong FATFS khi mount (FATFS)
    esp_vfs_fat_mount_config_t mount_config = {
        .format_if_mount_failed = false,   // khong format the nho neu mount that bai
        .max_files = 5,                    // So luong file mo cung luc 
        .allocation_unit_size = 16 * 1024, // chia cac vung nho ra 16KB de de quan ly
    };
    
     ESP_LOGI(TAG, "Mounting file system");

    ret = esp_vfs_fat_sdspi_mount(mount_point, &host, &slot_config, &mount_config, &card);
    if (ret != ESP_OK)
    {
        ESP_LOGE(TAG, "Mount failed: %s", esp_err_to_name(ret));
        return;
    }
    sdmmc_card_print_info(stdout, card);

    ESP_LOGI(TAG, "Mounting file system");
}
