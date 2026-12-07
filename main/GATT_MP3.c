
#include "SD_Card.h"
#include "I2S.h"
#include "Gatt_Gap.h"
#include "nvs_flash.h"
void app_main(void)
{
    // int rc;
    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    GATT_Init();
}
