#pragma once
#include <stdint.h>      //định nghĩa các kiểu dữ liệu số nguyên có độ dài cố định
#include <stdbool.h>     //định nghĩa kiểu dữ liệu boolean.
#include "esp_err.h"     //Định nghĩa các mã lỗi chuẩn khi gọi API của ESP-IDF.
#include "driver/gpio.h" //điều khiển GPIO

// HX711: kênh A, gain 128, RATE=0 (10 SPS)

typedef struct
{
  gpio_num_t sck;
  gpio_num_t dout;
} hx711_t;

esp_err_t hx711_init(const hx711_t *dev);
bool hx711_wait_ready(const hx711_t *dev, uint32_t timeout_ms);
esp_err_t hx711_read_raw_blocking(const hx711_t *dev, int32_t *out);
void hx711_power_down(const hx711_t *dev);
void hx711_power_up(const hx711_t *dev);
esp_err_t hx711_tare(const hx711_t *dev, int samples, int32_t *offset_out, int *valid_out);
esp_err_t hx711_read_average(const hx711_t *dev, int samples, int32_t offset, int32_t *avg_out, int *valid_out);