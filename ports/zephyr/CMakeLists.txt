# Zephyr module CMake for packzero.
if(CONFIG_PACKZERO)
  zephyr_library()
  zephyr_library_sources(${ZEPHYR_CURRENT_MODULE_DIR}/../../src/packzero.c)
  zephyr_library_include_directories(${ZEPHYR_CURRENT_MODULE_DIR}/../../include)
endif()
