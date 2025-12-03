idf_component_register(
  SRCS "app_main.c"
  INCLUDE_DIRS "."
  REQUIRES hx711 st7789 esp_timer ui_basic
)