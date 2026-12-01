# Compile unchanged vendor sources with ESP-IDF 6.1's split drivers.
set(VENDOR_DRIVER "${CMAKE_CURRENT_LIST_DIR}/../../third_party/ESP32-S3-RLCD-4.2/examples/esp-idf/11_U8G2_Test/components/u8g2_st7305")
idf_component_register(

    SRCS "${VENDOR_DRIVER}/u8g2_st7305.c"

    INCLUDE_DIRS "${VENDOR_DRIVER}"

    REQUIRES
    esp_driver_gpio
    esp_driver_spi
    u8g2
)

# The unchanged vendor driver contains an unused static write helper.
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-unused-function)
