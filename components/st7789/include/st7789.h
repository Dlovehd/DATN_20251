#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"

typedef enum
{
  ST7789_ROT_0 = 0,
  ST7789_ROT_90 = 1,
  ST7789_ROT_180 = 2,
  ST7789_ROT_270 = 3,
} st7789_rot_t;

typedef struct
{
  spi_device_handle_t spi;
  int pin_dc, pin_rst, pin_bl;
  int width, height; // kích thước hiện hành theo rotation
  int x_off, y_off;
  int phys_w, phys_h; // kích thước gốc (không đổi)
  st7789_rot_t rot;   // rotation hiện tại
} st7789_t;

/**
 * Khởi tạo bus SPI, device, GPIO và panel.
 * - spi_host: SPI2_HOST hoặc SPI3_HOST
 * - spi_hz:   ví dụ 40*1000*1000
 * - spi_mode: 3 (CPOL=1, CPHA=1) — nếu không hiển thị, thử 0 hoặc 3↔0
 * - invert:   true nếu cần 0x21 (INVON), false nếu 0x20 (INVOFF)
 */
esp_err_t st7789_init(st7789_t *lcd,
                      spi_host_device_t spi_host,
                      int pin_mosi, int pin_sclk, int pin_cs,
                      int pin_dc, int pin_rst, int pin_bl,
                      int width, int height, int x_offset, int y_offset,
                      int spi_hz, int spi_mode, bool invert);

/** Tô kín màn hình với màu RGB565 */
esp_err_t st7789_fill_screen(st7789_t *lcd, uint16_t color);

/** Vẽ một hình chữ nhật màu đơn (tọa độ inclusive) */
esp_err_t st7789_fill_rect(st7789_t *lcd, int x, int y, int w, int h, uint16_t color);

/** Vẽ bitmap RGB565 (buffer size = w*h*2) vào vùng (x..x+w-1, y..y+h-1) */
esp_err_t st7789_draw_bitmap(st7789_t *lcd, int x, int y, int w, int h, const void *rgb565);

esp_err_t st7789_set_rotation(st7789_t *lcd, st7789_rot_t rot, bool bgr);