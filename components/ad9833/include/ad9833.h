#ifndef AD9833_H
#define AD9833_H

#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_err.h"

// Tần số thạch anh gắn với AD9833 (Mặc định 25MHz)
#define AD9833_REF_CLOCK 25000000

// Enum dạng sóng
typedef enum
{
  AD9833_WAVE_SINE,
  AD9833_WAVE_TRIANGLE,
  AD9833_WAVE_SQUARE,
  AD9833_WAVE_SQUARE_DIV2
} ad9833_wave_t;

// Cấu trúc cấu hình (Config Struct) - Để truyền Pin từ main vào
typedef struct
{
  int mosi_io_num;
  int sclk_io_num;
  int cs_io_num;
  spi_host_device_t spi_host; // Ví dụ: SPI2_HOST
} ad9833_cfg_t;

// Handle quản lý thiết bị
typedef struct
{
  spi_device_handle_t spi;
} ad9833_handle_t;

// --- API Function Prototypes ---
// Khởi tạo thiết bị
esp_err_t ad9833_init(ad9833_handle_t *handle, const ad9833_cfg_t *config);

// Cài đặt tần số (Hz)
esp_err_t ad9833_set_frequency(ad9833_handle_t *handle, uint32_t freq_hz);

// Chọn dạng sóng
esp_err_t ad9833_set_waveform(ad9833_handle_t *handle, ad9833_wave_t wave);

// Reset hoặc Sleep
esp_err_t ad9833_reset(ad9833_handle_t *handle, bool enable);
esp_err_t ad9833_sleep(ad9833_handle_t *handle, bool enable);

#endif // AD9833_H