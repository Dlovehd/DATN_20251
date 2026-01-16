#include "ad9833.h"
#include <string.h>
#include "esp_log.h"

static const char *TAG = "AD9833";

// Các thanh ghi và bit điều khiển nội bộ
#define AD9833_REG_FREQ0 (1 << 14)
#define AD9833_B28 (1 << 13)
#define AD9833_RESET (1 << 8)
#define AD9833_SLEEP1 (1 << 7)
#define AD9833_SLEEP12 (1 << 6)
#define AD9833_OPBITEN (1 << 5)
#define AD9833_DIV2 (1 << 3)
#define AD9833_MODE (1 << 1)

// Hàm gửi 1 word (16 bit) qua SPI
static esp_err_t ad9833_write_reg(ad9833_handle_t *handle, uint16_t data)
{
  spi_transaction_t t;
  memset(&t, 0, sizeof(t));

  // Đảo byte để gửi MSB trước (Do ESP32 là Little Endian)
  uint16_t tx_data = (data << 8) | (data >> 8);

  t.length = 16;
  t.tx_buffer = &tx_data;

  return spi_device_polling_transmit(handle->spi, &t);
}

esp_err_t ad9833_init(ad9833_handle_t *handle, const ad9833_cfg_t *config)
{
  esp_err_t ret;

  ESP_LOGI(TAG, "Initializing AD9833 on Host=%d, MOSI=%d, CLK=%d, CS=%d",
           config->spi_host, config->mosi_io_num, config->sclk_io_num, config->cs_io_num);

  // 1. Cấu hình Bus SPI
  spi_bus_config_t buscfg = {
      .miso_io_num = -1,
      .mosi_io_num = config->mosi_io_num,
      .sclk_io_num = config->sclk_io_num,
      .quadwp_io_num = -1,
      .quadhd_io_num = -1,
      .max_transfer_sz = 32};

  // 2. Cấu hình Device SPI (Mode 2: CPOL=1, CPHA=0)
  spi_device_interface_config_t devcfg = {
      .clock_speed_hz = 10 * 1000 * 1000, // 10 MHz
      .mode = 2,
      .spics_io_num = config->cs_io_num,
      .queue_size = 1,
      .flags = SPI_DEVICE_NO_DUMMY};

  // Khởi tạo Bus (Lưu ý: Nếu Bus đã init ở chỗ khác rồi thì bỏ dòng này đi)
  ret = spi_bus_initialize(config->spi_host, &buscfg, SPI_DMA_CH_AUTO);
  if (ret != ESP_OK)
  {
    ESP_LOGW(TAG, "SPI Bus init failed (maybe already initialized?): %s", esp_err_to_name(ret));
  }

  // Thêm thiết bị vào Bus
  ret = spi_bus_add_device(config->spi_host, &devcfg, &handle->spi);
  if (ret != ESP_OK)
    return ret;

  // 3. Reset chip
  ad9833_reset(handle, true);
  ad9833_reset(handle, false);

  return ESP_OK;
}

esp_err_t ad9833_set_frequency(ad9833_handle_t *handle, uint32_t freq_hz)
{
  if (freq_hz > AD9833_REF_CLOCK / 2)
    return ESP_ERR_INVALID_ARG;

  // Tính toán giá trị thanh ghi
  uint32_t freq_reg_val = (uint32_t)(((uint64_t)freq_hz * (1 << 28)) / AD9833_REF_CLOCK);
  uint16_t lsb = freq_reg_val & 0x3FFF;
  uint16_t msb = (freq_reg_val >> 14) & 0x3FFF;

  // Bật chế độ B28 để ghi liên tiếp 28 bit
  ad9833_write_reg(handle, AD9833_B28);
  ad9833_write_reg(handle, AD9833_REG_FREQ0 | lsb);
  ad9833_write_reg(handle, AD9833_REG_FREQ0 | msb);

  return ESP_OK;
}

esp_err_t ad9833_set_waveform(ad9833_handle_t *handle, ad9833_wave_t wave)
{
  uint16_t mode_reg = AD9833_B28; // Giữ B28

  switch (wave)
  {
  case AD9833_WAVE_SINE:
    break; // Mặc định 0
  case AD9833_WAVE_TRIANGLE:
    mode_reg |= AD9833_MODE;
    break;
  case AD9833_WAVE_SQUARE:
    mode_reg |= (AD9833_OPBITEN | AD9833_DIV2);
    break;
  case AD9833_WAVE_SQUARE_DIV2:
    mode_reg |= AD9833_OPBITEN;
    break;
  }
  return ad9833_write_reg(handle, mode_reg);
}

esp_err_t ad9833_reset(ad9833_handle_t *handle, bool enable)
{
  uint16_t cmd = AD9833_B28;
  if (enable)
    cmd |= AD9833_RESET;
  return ad9833_write_reg(handle, cmd);
}

esp_err_t ad9833_sleep(ad9833_handle_t *handle, bool enable)
{
  uint16_t cmd = AD9833_B28;
  if (enable)
    cmd |= (AD9833_SLEEP1 | AD9833_SLEEP12);
  return ad9833_write_reg(handle, cmd);
}