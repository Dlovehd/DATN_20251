#include "st7789.h"
#include <string.h>
#include "esp_timer.h"
#include "esp_check.h" // <— thêm
#include "esp_rom_sys.h"

#define PIX_PER_CHUNK 1024
#define MADCTL_MY 0x80
#define MADCTL_MX 0x40
#define MADCTL_MV 0x20
#define MADCTL_BGR 0x08
// ===== low-level SPI helpers =====

static inline uint8_t st_madctl_value(st7789_rot_t rot, bool bgr)
{
  uint8_t m = bgr ? MADCTL_BGR : 0;
  switch (rot)
  {
  case ST7789_ROT_0:
    m |= 0x00;
    break;
  case ST7789_ROT_90:
    m |= (MADCTL_MV | MADCTL_MX);
    break;
  case ST7789_ROT_180:
    m |= (MADCTL_MX | MADCTL_MY);
    break;
  case ST7789_ROT_270:
    m |= (MADCTL_MV | MADCTL_MY);
    break;
  }
  return m;
}
static inline esp_err_t spi_tx_cmd(st7789_t *lcd, uint8_t cmd)
{
  gpio_set_level(lcd->pin_dc, 0); // DC=0 -> command
  spi_transaction_t t = {.length = 8, .flags = SPI_TRANS_USE_TXDATA};
  t.tx_data[0] = cmd;
  return spi_device_polling_transmit(lcd->spi, &t);
}
static inline esp_err_t spi_tx_data8(st7789_t *lcd, uint8_t data)
{
  gpio_set_level(lcd->pin_dc, 1); // DC=1 -> data
  spi_transaction_t t = {.length = 8, .flags = SPI_TRANS_USE_TXDATA};
  t.tx_data[0] = data;
  return spi_device_polling_transmit(lcd->spi, &t);
}
static inline esp_err_t spi_tx_buffer(st7789_t *lcd, const void *buf, size_t len)
{
  if (len == 0)
    return ESP_OK;
  gpio_set_level(lcd->pin_dc, 1);
  spi_transaction_t t = {.length = len * 8, .tx_buffer = buf};
  return spi_device_polling_transmit(lcd->spi, &t);
}

// ===== address window =====
static esp_err_t st7789_set_addr_window(st7789_t *lcd, uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
  x0 += lcd->x_off;
  x1 += lcd->x_off;
  y0 += lcd->y_off;
  y1 += lcd->y_off;

  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x2A), "ST", "2A");
  uint8_t ca[4] = {x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF};
  ESP_RETURN_ON_ERROR(spi_tx_buffer(lcd, ca, 4), "ST", "2A data");

  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x2B), "ST", "2B");
  uint8_t ra[4] = {y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF};
  ESP_RETURN_ON_ERROR(spi_tx_buffer(lcd, ra, 4), "ST", "2B data");

  return spi_tx_cmd(lcd, 0x2C); // RAMWR
}

// ===== init sequence =====
static void hw_reset(st7789_t *lcd)
{
  if (lcd->pin_rst >= 0)
  {
    gpio_set_level(lcd->pin_rst, 0);
    esp_rom_delay_us(50 * 1000);
    gpio_set_level(lcd->pin_rst, 1);
    esp_rom_delay_us(50 * 1000);
  }
  else
  {
    // SWRESET nếu không có RST
    spi_tx_cmd(lcd, 0x01);
    esp_rom_delay_us(150 * 1000);
  }
}

esp_err_t st7789_init(st7789_t *lcd,
                      spi_host_device_t spi_host,
                      int pin_mosi, int pin_sclk, int pin_cs,
                      int pin_dc, int pin_rst, int pin_bl,
                      int width, int height, int x_offset, int y_offset,
                      int spi_hz, int spi_mode, bool invert)
{
  if (!lcd)
    return ESP_ERR_INVALID_ARG;
  memset(lcd, 0, sizeof(*lcd));
  lcd->pin_dc = pin_dc;
  lcd->pin_rst = pin_rst;
  lcd->pin_bl = pin_bl;
  lcd->width = width;
  lcd->height = height;
  lcd->x_off = x_offset;
  lcd->y_off = y_offset;
  lcd->phys_w = width;
  lcd->phys_h = height;
  lcd->rot = ST7789_ROT_0;

  // GPIO
  gpio_config_t io = {.pin_bit_mask = 0, .mode = GPIO_MODE_OUTPUT, .pull_up_en = 0, .pull_down_en = 0};
  io.pin_bit_mask |= (1ULL << pin_dc);
  if (pin_rst >= 0)
    io.pin_bit_mask |= (1ULL << pin_rst);
  if (pin_bl >= 0)
    io.pin_bit_mask |= (1ULL << pin_bl);
  ESP_RETURN_ON_ERROR(gpio_config(&io), "ST", "gpio_cfg");
  gpio_set_level(pin_dc, 1);
  if (pin_rst >= 0)
    gpio_set_level(pin_rst, 1);
  if (pin_bl >= 0)
    gpio_set_level(pin_bl, 1);

  // SPI bus & device
  spi_bus_config_t buscfg = {
      .mosi_io_num = pin_mosi,
      .miso_io_num = -1,
      .sclk_io_num = pin_sclk,
      .quadwp_io_num = -1,
      .quadhd_io_num = -1,
      .max_transfer_sz = width * 40 * 2, // ~40 lines per transfer
  };
  ESP_RETURN_ON_ERROR(spi_bus_initialize(spi_host, &buscfg, SPI_DMA_CH_AUTO), "ST", "bus_init");

  spi_device_interface_config_t devcfg = {
      .clock_speed_hz = spi_hz, // 40 MHz thường ổn
      .mode = spi_mode,         // 3 để khớp code Arduino bạn gửi
      .spics_io_num = pin_cs,
      .queue_size = 4,
      .flags = SPI_DEVICE_NO_DUMMY,
  };
  ESP_RETURN_ON_ERROR(spi_bus_add_device(spi_host, &devcfg, &lcd->spi), "ST", "add_dev");

  // Reset cứng và/hoặc mềm
  hw_reset(lcd);

  // Theo mẫu của bạn:
  // 0x01 SWRESET (đã làm trong hw_reset nếu không có RST)
  // SLPOUT
  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x11), "ST", "SLPOUT");
  esp_rom_delay_us(500 * 1000);

  // COLMOD = 16-bit
  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x3A), "ST", "COLMOD");
  ESP_RETURN_ON_ERROR(spi_tx_data8(lcd, 0x55), "ST", "COLMOD=0x55");

  // MADCTL (định hướng; 0x00 như code bạn — có thể đổi 0x60/0xC0 tùy panel xoay)
  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x36), "ST", "MADCTL");
  ESP_RETURN_ON_ERROR(spi_tx_data8(lcd, 0x00), "ST", "MADCTL=0x00");

  // Invert
  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, invert ? 0x21 : 0x20), "ST", "INV");

  // DISPON
  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x29), "ST", "DISPON");
  esp_rom_delay_us(100 * 1000);

  // clear đen
  return st7789_fill_screen(lcd, 0x0000);
}

// ===== draw helpers =====
esp_err_t st7789_fill_rect(st7789_t *lcd, int x, int y, int w, int h, uint16_t color)
{
  if (w <= 0 || h <= 0)
    return ESP_OK;
  if (x < 0)
  {
    w += x;
    x = 0;
  }
  if (y < 0)
  {
    h += y;
    y = 0;
  }
  if (x + w > lcd->width)
    w = lcd->width - x;
  if (y + h > lcd->height)
    h = lcd->height - y;
  if (w <= 0 || h <= 0)
    return ESP_OK;

  ESP_RETURN_ON_ERROR(st7789_set_addr_window(lcd, x, y, x + w - 1, y + h - 1), "ST", "win");

  // block buffer (DMA-capable không bắt buộc với polling)

  static uint16_t chunk[PIX_PER_CHUNK];
  for (int i = 0; i < PIX_PER_CHUNK; ++i)
    chunk[i] = color;

  int remaining = w * h;
  while (remaining > 0)
  {
    int n = (remaining > PIX_PER_CHUNK) ? PIX_PER_CHUNK : remaining;
    ESP_RETURN_ON_ERROR(spi_tx_buffer(lcd, chunk, n * 2), "ST", "fill");
    remaining -= n;
  }
  return ESP_OK;
}

esp_err_t st7789_fill_screen(st7789_t *lcd, uint16_t color)
{
  return st7789_fill_rect(lcd, 0, 0, lcd->width, lcd->height, color);
}

esp_err_t st7789_draw_bitmap(st7789_t *lcd, int x, int y, int w, int h, const void *rgb565)
{
  if (w <= 0 || h <= 0)
    return ESP_OK;
  if (x < 0 || y < 0 || x + w > lcd->width || y + h > lcd->height)
    return ESP_ERR_INVALID_ARG;

  ESP_RETURN_ON_ERROR(st7789_set_addr_window(lcd, x, y, x + w - 1, y + h - 1), "ST", "win");
  return spi_tx_buffer(lcd, rgb565, (size_t)w * h * 2);
}
esp_err_t st7789_set_rotation(st7789_t *lcd, st7789_rot_t rot, bool bgr)
{
  // ghi lệnh MADCTL
  ESP_RETURN_ON_ERROR(spi_tx_cmd(lcd, 0x36), "ST", "MADCTL");
  ESP_RETURN_ON_ERROR(spi_tx_data8(lcd, st_madctl_value(rot, bgr)), "ST", "MADCTL data");

  // cập nhật kích thước hiển thị
  if (rot == ST7789_ROT_0 || rot == ST7789_ROT_180)
  {
    lcd->width = lcd->phys_w;
    lcd->height = lcd->phys_h;
  }
  else
  {
    lcd->width = lcd->phys_h;
    lcd->height = lcd->phys_w;
  }
  lcd->rot = rot;
  return ESP_OK;
}