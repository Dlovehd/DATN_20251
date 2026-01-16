#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

typedef struct {
    float    weight_kg;
    float    impedance_ohm;
    uint32_t timestamp;
    uint8_t  flags;   // bit0: stable, bit1: unit kg/lb...
    uint8_t  rsv[3];
} ble_scale_meas_t;

typedef void (*ble_scale_cmd_cb_t)(const uint8_t *data, uint16_t len);
typedef void (*ble_scale_wifi_cb_t)(const uint8_t *data, uint16_t len);

esp_err_t ble_scale_start(const char *adv_name,
                          ble_scale_cmd_cb_t cmd_cb,
                          ble_scale_wifi_cb_t wifi_cb);

void     ble_scale_stop(void);
esp_err_t ble_scale_notify_measurement(const ble_scale_meas_t *m);
esp_err_t ble_scale_notify_status(uint8_t status_byte);
esp_err_t ble_scale_update_battery(uint8_t percent);
