idf_component_register(
  SRCS "st7789.c"
  INCLUDE_DIRS "include"
  REQUIRES esp_lcd driver esp_timer esp_lcd
)