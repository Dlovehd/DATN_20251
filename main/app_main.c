#include <stdio.h>
#include <stdlib.h> // Để dùng hàm abs()
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "st7789.h"
#include "hx711.h"

// --- ĐỊNH NGHĨA MÀU ---
#define BLACK 0x0000
#define RED 0xF800
#define GREEN 0x07E0
#define WHITE 0xFFFF

// --- GPIO CONFIG ---
#define LCD_MOSI GPIO_NUM_11
#define LCD_SCLK GPIO_NUM_12
#define LCD_CS GPIO_NUM_10
#define LCD_DC GPIO_NUM_9
#define LCD_RST GPIO_NUM_2
#define LCD_BL GPIO_NUM_7

#define HX_DOUT GPIO_NUM_4
#define HX_SCK GPIO_NUM_5

// Ngưỡng thay đổi để kích hoạt cân (10.000)
#define THRESHOLD 10000

void app_main(void)
{
  // 1. Init LCD & HX711
  st7789_t lcd;
  lcd.bg_color = BLACK;
  st7789_init(&lcd, SPI2_HOST, LCD_MOSI, LCD_SCLK, LCD_CS, LCD_DC, LCD_RST, LCD_BL, 240, 240, 0, 0, 40000000, 3, false);
  st7789_fill_screen(&lcd, BLACK);

  hx711_t scale = {.dout = HX_DOUT, .sck = HX_SCK};
  hx711_init(&scale);

  char buffer[32];

  // ==========================================
  // BƯỚC 1: LẤY MỐC 0 (TARE) - TRUNG BÌNH 10 MẪU
  // ==========================================
  int32_t tare_value = 0;

  // In số đếm ngược để biết đang khởi động
  for (int i = 10; i > 0; i--)
  {
    sprintf(buffer, "%d", i);
    st7789_fill_rect(&lcd, 100, 100, 50, 50, BLACK);
    lcd.cursor_x = 100;
    lcd.cursor_y = 100;
    lcd_print(&lcd, buffer, 3, RED);

    // Đọc bỏ mẫu để delay và làm nóng cảm biến
    int32_t dummy;
    hx711_read_average(&scale, 1, 0, &dummy, NULL);
  }

  // Bắt đầu lấy mẫu thật để Tare (10 mẫu)
  // Dùng hàm read_average lấy luôn 10 mẫu gộp lại
  hx711_read_average(&scale, 10, 0, &tare_value, NULL);

  // Xóa màn hình lần cuối
  st7789_fill_screen(&lcd, BLACK);

  // ==========================================
  // BƯỚC 2: VÒNG LẶP LOGIC CHÍNH
  // ==========================================

  // Biến trạng thái để tránh vẽ lại số 0 liên tục (gây nháy màn hình)
  bool is_showing_zero = false;

  while (1)
  {
    int32_t current_check = 0;

    // 1. Đọc thăm dò (lấy 2 mẫu cho nhanh để kiểm tra biến động)
    // Mất khoảng 200ms
    hx711_read_average(&scale, 2, 0, &current_check, NULL);

    // Tính độ lệch so với mốc 0 (Trị tuyệt đối)
    int32_t diff = abs(current_check - tare_value);

    if (diff < THRESHOLD)
    {
      // --- TRƯỜNG HỢP: VỀ 0 (KHÔNG CÓ TẢI / NHIỄU NHỎ) ---

      if (!is_showing_zero)
      {
        // Chỉ vẽ nếu trước đó đang hiện số khác
        st7789_fill_rect(&lcd, 0, 100, 240, 40, BLACK);
        lcd.cursor_x = 100; // Căn giữa số 0
        lcd.cursor_y = 100;
        lcd_print(&lcd, "0", 3, GREEN);

        is_showing_zero = true; // Đánh dấu là đang hiện 0 rồi
      }
      // Nếu vẫn đang là 0 thì không làm gì cả (đỡ tốn CPU và không bị nháy)
    }
    else
    {
      // --- TRƯỜNG HỢP: CÓ TẢI (> 10000) ---

      // Theo yêu cầu: Lấy 20 giá trị trung bình
      // Mất khoảng 2 giây (10SPS * 20 mẫu)
      int32_t stable_value = 0;
      hx711_read_average(&scale, 20, 0, &stable_value, NULL);

      // Tính giá trị hiển thị
      int32_t final_display = stable_value - tare_value;

      // Xóa số cũ
      st7789_fill_rect(&lcd, 0, 100, 240, 40, BLACK);

      // Hiển thị số đo chính xác
      sprintf(buffer, "%ld", final_display);
      lcd.cursor_x = 50; // Căn chỉnh lại tùy độ dài số
      lcd.cursor_y = 100;
      lcd_print(&lcd, buffer, 3, GREEN);

      // Đánh dấu là màn hình đang KHÔNG phải số 0
      is_showing_zero = false;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}