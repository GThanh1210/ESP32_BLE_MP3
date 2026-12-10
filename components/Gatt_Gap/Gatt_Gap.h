#ifndef GATT_GAP_H
#define GATT_GAP_H

#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#include "esp_log.h"
#include "nvs_flash.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

// Dinh nghia kieu ham callback bao ve main.c khi chr_value thay doi
typedef void (*gatt_write_callback_t)(uint8_t new_value);
void GATT_Init(void);
void GATT_RegisterWriteCallBack(gatt_write_callback_t cb);
//Ham lay gia tri hien tai cua chr_value tu GATT
uint8_t GATT_GetChrValue(void);
#endif
