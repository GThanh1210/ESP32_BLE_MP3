#include "Gatt_Gap.h"

#define TAG "GATT_GAP"
#define SVC_UUID16 0x2026 // ma nhan dien dich vu GATT tu tao
#define CHR_UUID16 0x1210 // ma nhan dien characteristic vam trong dich vu do

static uint8_t chr_value = 0;                          // du lieu characteristic, kieu uint8_t nen chi chua tu 0 den 255
static uint8_t own_addr_type;                          // loai dia chi cua BLE, duoc xac dinh trong on_sync
static uint16_t conn_handle = BLE_HS_CONN_HANDLE_NONE; // handle cua ket noi hien hien tai
static bool notify_enable = false;                     // cho biet client da dang ky nhan notification chua
static uint16_t chr_val_handle;                        // handle do NimBLE gan cho gia tri characteristic. Handle la so noi dung de tham chieu thuoc tinh GATT

static gatt_write_callback_t on_write_cb = NULL;

// dang ky nhan du lieu
void GATT_RegisterWriteCallBack(gatt_write_callback_t cb)
{
    on_write_cb = cb;
}

//cho ham main doc duoc gia cua chr_value neu can
uint8_t GATT_GetChrValue(void)
{
    return chr_value;
}

static void start_adv();

// ham handle khi client ghi hoac doc
static int heart_rate_chr_access(uint16_t conn_handle, uint16_t attr_handle, struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    // do lon data ma client gui hoac doc
    uint16_t len = 0;

    switch (ctxt->op)
    {
        // khi Client doc
        case BLE_GATT_ACCESS_OP_READ_CHR:
            return os_mbuf_append(ctxt->om, &chr_value, sizeof(chr_value)) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
            // them du lieu cua chr_value vao cuoi vung dem ctxt->om

        // khi Client ghi
        case BLE_GATT_ACCESS_OP_WRITE_CHR:
            if (OS_MBUF_PKTLEN(ctxt->om) != sizeof(chr_value)) // lay do dai data client gui
                return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
            // neu khong loi thi chep data vao om va do lon data
            ble_hs_mbuf_to_flat(ctxt->om, &chr_value, sizeof(chr_value), &len);

            // do something
            if (on_write_cb != NULL)
            {
                on_write_cb(chr_value);
            }
            ESP_LOGI(TAG, "client wrote: %u", chr_value);
            return 0;

        default:
            // neu thao tac khac doc va ghi tra loi
            return BLE_ATT_ERR_UNLIKELY;
    }
}

// GAP: conection event, NimBLE goi ham nay khi co su kien ket noi va ngat ket noi
static int gap_event_handler(struct ble_gap_event *event, void *arg)
{
    switch (event->type)
    {
    // client ket noi hoac ket noi that bai
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0)
        {
            // status = 0 ket noi thanh cong, luu handle ket noi
            conn_handle = event->connect.conn_handle;
            ESP_LOGI(TAG, "connected");
        }
        else
        {
            // khac 0 ket noi that bai, quang ba lai
            start_adv();
        }
        break;

    // client ngat ket noi -> xoa trang thai ket noi va notification, quang ba lai de client thay
    case BLE_GAP_EVENT_DISCONNECT:
        ESP_LOGI(TAG, "Disconnected");
        conn_handle = BLE_HS_CONN_HANDLE_NONE;
        notify_enable = false;
        start_adv();
        break;

    // client bat hoac tat nhan notification
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == chr_val_handle)
        {
            notify_enable = event->subscribe.cur_notify;
            ESP_LOGI(TAG, "notify %s", notify_enable ? "on" : "off");
        }
        break;
    //
    case BLE_GAP_EVENT_ADV_COMPLETE:
        start_adv();
    }
    return 0;
}

// ham quang ba thiet bi GAP
static void start_adv()
{
    // thong tin se duoc quang ba
    struct ble_hs_adv_fields fields;

    // cac tham so dieu khien quang ba
    struct ble_gap_adv_params params;

    // lay ten thiet bi da cau hinh
    const char *name = ble_svc_gap_device_name();

    memset(&fields, 0, sizeof(fields));
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    fields.name = (uint8_t *)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;

    ble_gap_adv_set_fields(&fields);

    memset(&params, 0, sizeof(params));
    // mode cho cac thiet bi client  co the yeu cau ket noi
    params.conn_mode = BLE_GAP_CONN_MODE_UND;
    // che do co the duoc phat hien o che do thong thuong
    params.disc_mode = BLE_GAP_DISC_MODE_GEN;

    ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER, &params, gap_event_handler, NULL);

    ESP_LOGI(TAG, "advertising as %s", name);
}

// GATT: service table (khai bao cac GATT service va characteristic ma ESP32 cung cap cho cac thiet bi BLE khac)
static const struct ble_gatt_svc_def gatt_svcs[] =
{
        {
            .type = BLE_GATT_SVC_TYPE_PRIMARY,      // Service co ban
            .uuid = BLE_UUID16_DECLARE(SVC_UUID16), // ma cua sevice
            .characteristics = (struct ble_gatt_chr_def[])
            {
                {
                    .uuid = BLE_UUID16_DECLARE(CHR_UUID16),                                      // ma cua characteristic
                    .access_cb = heart_rate_chr_access,                                          // chay den ham nay de xu ly doc ghi
                    .val_handle = &chr_val_handle,                                               // NimBLE ghi handle duoc cap vao chr_val_handle
                    .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_NOTIFY, // cho phep doc ghi va thong bao
                },
                {0}, // phan tu rong bao het characteristic
            },
        },
        {0},

};
// duoc goi khi NimBLE host da dong bo voi BlueTooth controler
// chuan bi dia chi BLE roi bat dau quang ba de client co the tim thay GATT ESP32
static void on_sync()
{
    // dam bao thiet bi co dia chi BLE phu hop
    ble_hs_util_ensure_addr(0);
    // chon loai dia chi co the tu dong luu vao own_addr_type
    ble_hs_id_infer_auto(0, &own_addr_type);
    // bat dau quang ba
    start_adv(); 
}

static void host_task(void *param)
{
    //chay vong xu ly su kien NimBLE, Binh thuong ham nay se tiep tuc chay cho den khi NimBLE duoc dung
    nimble_port_run();
    //don dep NimBLE khi chuong trinh khong can su dung nua
    nimble_port_freertos_deinit();
}
  

void GATT_Init(void)
{
    ESP_ERROR_CHECK(nimble_port_init());

    ble_hs_cfg.sync_cb = on_sync;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    ble_svc_gap_device_name_set("NThanh");

    int rc = ble_gatts_count_cfg(gatt_svcs);
    assert(rc == 0);

    rc = ble_gatts_add_svcs(gatt_svcs);
    assert(rc == 0);

    nimble_port_freertos_init(host_task);
    // xTaskCreate(notify_task, "notify", 2048, NULL, 5, NULL);

}