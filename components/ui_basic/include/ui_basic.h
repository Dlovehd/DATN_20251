#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "st7789.h"

typedef struct
{
  st7789_t *lcd;
  int sw, sh;       // screen width/height
  uint16_t col_bg;  // background
  uint16_t col_fg;  // foreground (white)
  uint16_t col_dim; // dim gray for empty wifi/pin
  int bar_h;        // status bar height
} ui_basic_t;

void ui_basic_init(ui_basic_t *ui, st7789_t *lcd,
                   uint16_t col_bg, uint16_t col_fg, uint16_t col_dim);

void ui_basic_clear(ui_basic_t *ui);

/** vẽ icon wifi (0..4 vạch) góc trái trên */
void ui_basic_draw_wifi(ui_basic_t *ui, int bars);

/** vẽ icon pin (0..100%), charging: tia sét, góc phải trên */
void ui_basic_draw_batt(ui_basic_t *ui, int percent, bool charging);

/** vẽ số cân lớn giữa màn (hiển thị 1 số lẻ) */
void ui_basic_draw_weight(ui_basic_t *ui, float kg);