#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "st7789.h"
#include "ui_basic.h"
#include <stdint.h>
static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
  return ((r & 0xF8) << 8) | // 5 bit Red
         ((g & 0xFC) << 3) | // 6 bit Green
         (b >> 3);           // 5 bit Blue
}
#define PIN_MOSI 11
#define PIN_SCLK 12
#define PIN_CS 10
#define PIN_DC 9
#define PIN_RST 2
#define PIN_BL 7

void app_main(void)
{
  st7789_t lcd;
  ESP_ERROR_CHECK(st7789_init(&lcd, SPI2_HOST,
                              PIN_MOSI, PIN_SCLK, PIN_CS,
                              PIN_DC, PIN_RST, PIN_BL,
                              240, 320, 0, 0,
                              40 * 1000 * 1000, 3, false));
  st7789_set_rotation(&lcd, ST7789_ROT_180, false);
  ui_basic_t ui;
  ui_basic_init(&ui, &lcd,
                0x0000,              // bg: black
                0xFFFF,              // fg: white
                rgb565(70, 70, 70)); // dim gray

  ui_basic_clear(&ui);
  ui_basic_draw_wifi(&ui, 3);
  ui_basic_draw_batt(&ui, 78, false);
  ui_basic_draw_weight(&ui, 65.2f);

  // demo cập nhật
  float w = 65.2f;
  int batt = 78, dir = -1, bars = 3;
  while (1)
  {
    w += 0.1f;
    if (w > 72.9f)
      w = 65.0f;
    batt += dir * 2;
    if (batt < 10 || batt > 95)
      dir = -dir;
    bars = (bars + 1) % 5;

    ui_basic_draw_weight(&ui, w);
    ui_basic_draw_batt(&ui, batt, false);
    ui_basic_draw_wifi(&ui, bars);

    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
