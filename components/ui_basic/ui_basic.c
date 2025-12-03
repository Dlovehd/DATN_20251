#include "ui_basic.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

/* ====== primitives ====== */
static inline void fill_rect(st7789_t *lcd, int x, int y, int w, int h, uint16_t c)
{
  st7789_fill_rect(lcd, x, y, w, h, c);
}

static void draw_border(st7789_t *lcd, int x, int y, int w, int h, int t, uint16_t c)
{
  fill_rect(lcd, x, y, w, t, c);
  fill_rect(lcd, x, y + h - t, w, t, c);
  fill_rect(lcd, x, y, t, h, c);
  fill_rect(lcd, x + w - t, y, t, h, c);
}

/* ====== wifi & battery icons ====== */
static void draw_wifi_icon(st7789_t *lcd, int x, int y, int bars, uint16_t col_fg, uint16_t col_dim, uint16_t col_bg)
{
  // clear vùng 32x18
  fill_rect(lcd, x, y, 32, 18, col_bg);
  if (bars < 0)
    bars = 0;
  if (bars > 4)
    bars = 4;
  for (int i = 0; i < 4; i++)
  {
    int bw = 5 + i * 4;
    int bh = 3 + i * 3;
    int xx = x + 2 + i * 7;
    int yy = y + 16 - bh;
    uint16_t c = (i < bars) ? col_fg : col_dim;
    fill_rect(lcd, xx, yy, bw, bh, c);
  }
}

static void draw_batt_icon(st7789_t *lcd, int x, int y, int w, int h,
                           int percent, bool charging, uint16_t col_fg, uint16_t col_dim, uint16_t col_bg)
{
  if (percent < 0)
    percent = 0;
  if (percent > 100)
    percent = 100;
  // clear
  fill_rect(lcd, x, y, w + 5, h, col_bg);
  // body
  draw_border(lcd, x, y, w, h, 2, col_fg);
  // cap
  fill_rect(lcd, x + w, y + h / 4, 5, h / 2, col_fg);
  // level
  int iw = w - 4, ih = h - 4;
  int lvl = (iw * percent) / 100;
  uint16_t col_lvl = (percent <= 20) ? rgb565(255, 0, 0) : col_fg;
  fill_rect(lcd, x + 2, y + 2, iw, ih, col_dim);  // background level
  fill_rect(lcd, x + 2, y + 2, lvl, ih, col_lvl); // filled
  // bolt
  if (charging)
  {
    int cx = x + w / 2;
    int cy = y + h / 2;
    fill_rect(lcd, cx - 1, y + 2, 2, h - 4, col_bg);
    fill_rect(lcd, cx - 6, cy - 5, 6, 4, col_bg);
    fill_rect(lcd, cx, cy + 1, 6, 4, col_bg);
  }
}

/* ====== 7-segment digits ====== */
typedef struct
{
  unsigned a : 1, b : 1, c : 1, d : 1, e : 1, f : 1, g : 1;
} seg7_t;
static const seg7_t DIGMAP[10] = {
    {1, 1, 1, 1, 1, 1, 0}, // 0
    {0, 1, 1, 0, 0, 0, 0}, // 1
    {1, 1, 0, 1, 1, 0, 1}, // 2
    {1, 1, 1, 1, 0, 0, 1}, // 3
    {0, 1, 1, 0, 0, 1, 1}, // 4
    {1, 0, 1, 1, 0, 1, 1}, // 5
    {1, 0, 1, 1, 1, 1, 1}, // 6
    {1, 1, 1, 0, 0, 0, 0}, // 7
    {1, 1, 1, 1, 1, 1, 1}, // 8
    {1, 1, 1, 1, 0, 1, 1}  // 9
};

static void draw_digit7(st7789_t *lcd, int x, int y, int s, uint16_t col_on, uint16_t col_bg, int d)
{
  int t = s * 6; // thickness
  int w = s * 40, h = s * 80;
  // clear digit area
  fill_rect(lcd, x, y, w, h, col_bg);

  if (d < 0 || d > 9)
    return;
  seg7_t m = DIGMAP[d];

  if (m.a)
    fill_rect(lcd, x + t, y, w - 2 * t, t, col_on);
  if (m.b)
    fill_rect(lcd, x + w - t, y + t, t, h / 2 - t, col_on);
  if (m.c)
    fill_rect(lcd, x + w - t, y + h / 2, t, h / 2 - t, col_on);
  if (m.d)
    fill_rect(lcd, x + t, y + h - t, w - 2 * t, t, col_on);
  if (m.e)
    fill_rect(lcd, x, y + h / 2, t, h / 2 - t, col_on);
  if (m.f)
    fill_rect(lcd, x, y + t, t, h / 2 - t, col_on);
  if (m.g)
    fill_rect(lcd, x + t, y + h / 2 - t / 2, w - 2 * t, t, col_on);
}

static void draw_dot(st7789_t *lcd, int x, int y, int s, uint16_t col_on, uint16_t col_bg)
{
  int sz = s * 8;
  fill_rect(lcd, x, y, sz, sz, col_bg); // clear
  fill_rect(lcd, x, y, sz, sz, col_on); // dot
}

static void draw_text_kg(st7789_t *lcd, int x, int y, uint16_t col)
{
  // very small "kg" block style
  fill_rect(lcd, x + 0, y, 3, 18, col);    // k stem
  fill_rect(lcd, x + 5, y + 8, 3, 3, col); // k arms
  fill_rect(lcd, x + 8, y + 5, 3, 3, col);
  fill_rect(lcd, x + 5, y + 11, 3, 3, col);
  fill_rect(lcd, x + 16, y + 4, 12, 12, col); // g box
  fill_rect(lcd, x + 28, y + 12, 3, 6, col);  // g leg
}

/* scale theo chuỗi đầu vào (ví dụ "65.2" hoặc "100.0") để vừa chiều ngang */
static int choose_scale_for_str(const char *s, int screen_w)
{
  int digits = 0, has_dot = 0;
  for (const char *p = s; *p; ++p)
  {
    if (*p == '.')
      has_dot = 1;
    else if (*p >= '0' && *p <= '9')
      digits++;
  }
  if (digits == 0)
    digits = 1;
  int base = digits * 44 + (has_dot ? 14 : 0); // đơn vị theo s
  // chừa lề ~ 12 px mỗi bên
  int s_try = (screen_w - 24) / base;
  if (s_try < 1)
    s_try = 1;
  if (s_try > 3)
    s_try = 3; // 3 thường quá rộng với 240px
  return s_try;
}

static void draw_weight_str(st7789_t *lcd, int x, int y, int s,
                            uint16_t col_on, uint16_t col_bg, const char *str)
{
  int cx = x;
  for (const char *c = str; *c; ++c)
  {
    if (*c == '.')
    {
      draw_dot(lcd, cx, y + s * 80 - s * 14, s, col_on, col_bg);
      cx += s * 14;
    }
    else if (*c >= '0' && *c <= '9')
    {
      draw_digit7(lcd, cx, y, s, col_on, col_bg, *c - '0');
      cx += s * 44;
    }
    else
    {
      cx += s * 12; // space
    }
  }
  draw_text_kg(lcd, cx + s * 8, y + s * 60, col_on);
}

/* ====== public ====== */
void ui_basic_init(ui_basic_t *ui, st7789_t *lcd,
                   uint16_t col_bg, uint16_t col_fg, uint16_t col_dim)
{
  ui->lcd = lcd;
  ui->sw = lcd->width;
  ui->sh = lcd->height;
  ui->col_bg = col_bg;
  ui->col_fg = col_fg;
  ui->col_dim = col_dim;
  ui->bar_h = 22;
}

void ui_basic_clear(ui_basic_t *ui)
{
  st7789_fill_screen(ui->lcd, ui->col_bg);
  // status bar background
  fill_rect(ui->lcd, 0, 0, ui->sw, ui->bar_h, ui->col_bg);
}

void ui_basic_draw_wifi(ui_basic_t *ui, int bars)
{
  draw_wifi_icon(ui->lcd, 6, 3, bars, ui->col_fg, ui->col_dim, ui->col_bg);
}

void ui_basic_draw_batt(ui_basic_t *ui, int percent, bool charging)
{
  draw_batt_icon(ui->lcd, ui->sw - 52, 3, 44, 16,
                 percent, charging, ui->col_fg, ui->col_dim, ui->col_bg);
}

void ui_basic_draw_weight(ui_basic_t *ui, float kg)
{
  // render string with 1 decimal
  char text[16];
  int kgi = (int)kg;
  int dec = (int)roundf(fabsf(kg * 10.0f)) % 10;
  snprintf(text, sizeof(text), "%d.%d", kgi, dec);

  int s = choose_scale_for_str(text, ui->sw);
  int h = s * 80;
  // clear band where the number sits
  int y0 = (ui->sh - h) / 2;
  fill_rect(ui->lcd, 0, y0 - 8, ui->sw, h + 16, ui->col_bg);

  // left margin ~12 px
  draw_weight_str(ui->lcd, 12, y0, s, ui->col_fg, ui->col_bg, text);
}
