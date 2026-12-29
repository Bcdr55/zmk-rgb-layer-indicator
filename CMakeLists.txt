# RGB layer indicator for ZMK.
if (CONFIG_ZMK_RGB_LAYER_INDICATOR)
  zephyr_library()
  zephyr_library_sources(src/rgb_layer_indicator.c)
  zephyr_include_directories(${APPLICATION_SOURCE_DIR}/include)
endif()
zephyr_library_named(num_led)
zephyr_library_sources(src/num_led.c)
zephyr_library_include_directories(${APPLICATION_SOURCE_DIR}/include)
