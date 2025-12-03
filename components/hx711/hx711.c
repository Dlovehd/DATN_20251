#include "hx711.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"

// #define HX_SCK 4  // PD_SCK -> chỉnh theo PCB
// #define HX_DOUT 5 // DOUT   -> chỉnh theo PCB
#define HX711_PULSE_US 1 // độ rộng xung SCK (>=0.2us). 1us an toàn
#define HX711_RDY_TIMEOUT_MS 500

static inline void sck_high(gpio_num_t s) { gpio_set_level(s, 1); }
static inline void sck_low(gpio_num_t s) { gpio_set_level(s, 0); }

esp_err_t hx711_init(const hx711_t *dev)
{
  if (!dev)
    return ESP_ERR_INVALID_ARG;
  gpio_config_t dout_io = {
      .pin_bit_mask = (1ULL << dev->dout), // ví dụ DOUT nối GPIO4
      .mode = GPIO_MODE_INPUT,             // DOUT là input
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_DISABLE,
      .intr_type = GPIO_INTR_DISABLE // có thể dùng ngắt khi DOUT xuống thấp
  };
  esp_err_t err = gpio_config(&dout_io);
  if (err != ESP_OK)
    return err;

  gpio_config_t sck_io = {
      .pin_bit_mask = (1ULL << dev->sck),
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLUP_DISABLE,
      .intr_type = GPIO_INTR_DISABLE};
  err = gpio_config(&sck_io);
  if (err != ESP_OK)
    return err;
  sck_low(dev->sck);
  return ESP_OK;
}
bool hx711_wait_ready(const hx711_t *dev, uint32_t timeout_ms)
{
  int64_t dl = esp_timer_get_time() + (int64_t)timeout_ms * 1000;
  while (true)
  {
    if (gpio_get_level(dev->dout) == 0)
      return true;
    if (timeout_ms == 0)
      return false;
    if (esp_timer_get_time() >= dl)
      return false;
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}
esp_err_t hx711_read_raw_blocking(const hx711_t *dev, int32_t *out)
{
  if (!dev || !out)
    return ESP_ERR_INVALID_ARG;
  if (!hx711_wait_ready(dev, HX711_RDY_TIMEOUT_MS))
    return ESP_ERR_TIMEOUT;
  uint32_t data = 0;
  sck_low(dev->sck);
  esp_rom_delay_us(HX711_PULSE_US);
  for (int i = 0; i < 24; i++)
  {
    sck_high(dev->sck);
    esp_rom_delay_us(HX711_PULSE_US);
    data = (data << 1) | (uint32_t)gpio_get_level(dev->dout);
    sck_low(dev->sck);
    esp_rom_delay_us(HX711_PULSE_US);
  }
  sck_high(dev->sck);
  esp_rom_delay_us(HX711_PULSE_US);
  sck_low(dev->sck);
  esp_rom_delay_us(HX711_PULSE_US);
  if (data & 0x800000U)
    data |= 0xFF000000U;
  else
    data &= 0x00FFFFFFU;

  *out = (int32_t)data;
  return ESP_OK;
}
void hx711_power_down(const hx711_t *dev)
{
  if (!dev)
    return;
  sck_high(dev->sck);
  // Giữ >=60us để vào power-down
  esp_rom_delay_us(80);
}

void hx711_power_up(const hx711_t *dev)
{
  if (!dev)
    return;
  sck_low(dev->sck);
  vTaskDelay(pdMS_TO_TICKS(400));
  // Sau power-up, mẫu đầu xuất hiện ~400ms ở 10SPS
}
esp_err_t hx711_tare(const hx711_t *dev, int samples, int32_t *offset_out, int *valid_out)
{
  if (!dev || !offset_out)
    return ESP_ERR_INVALID_ARG;
  if (samples <= 0)
    samples = 10;

  int64_t acc = 0;
  int valid = 0;
  for (int i = 0; i < samples; ++i)
  {
    int32_t v;
    esp_err_t e = hx711_read_raw_blocking(dev, &v);
    if (e == ESP_OK)
    {
      acc += v;
      valid++;
    }
  }
  if (valid_out)
    *valid_out = valid;
  *offset_out = (valid > 0) ? (int32_t)(acc / valid) : 0;
  return (valid > 0) ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t hx711_read_average(const hx711_t *dev, int samples, int32_t offset, int32_t *avg_out, int *valid_out)
{
  if (!dev || !avg_out)
    return ESP_ERR_INVALID_ARG;
  if (samples <= 0)
    samples = 5;

  int64_t acc = 0;
  int valid = 0;
  for (int i = 0; i < samples; ++i)
  {
    int32_t v;
    esp_err_t e = hx711_read_raw_blocking(dev, &v);
    if (e == ESP_OK)
    {
      acc += (v - offset);
      valid++;
    }
  }
  if (valid_out)
    *valid_out = valid;
  *avg_out = (valid > 0) ? (int32_t)(acc / valid) : 0;
  return (valid > 0) ? ESP_OK : ESP_ERR_TIMEOUT;
}