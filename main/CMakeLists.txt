idf_component_register(
  SRCS "app_main.c"
  INCLUDE_DIRS "."
  REQUIRES ble_scale st7789 ui_basic hx711 bt ad9833 
)
