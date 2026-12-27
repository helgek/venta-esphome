# The page with all languages is put together from web/ before the build.
set(page "${CMAKE_CURRENT_BINARY_DIR}/page.html")
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/../web/build.py ${page} COMMAND_ERROR_IS_FATAL ANY)
endif()
idf_component_register(SRCS main.cpp EMBED_TXTFILES ${page}
  PRIV_REQUIRES app_update bootloader_support efuse esp_app_format esp_event esp_http_server esp_hw_support esp_netif esp_partition esp_rom esp_system esp_timer esp_wifi lwip mbedtls spi_flash)
target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++20)
