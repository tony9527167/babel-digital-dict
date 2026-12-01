idf_component_register(
    SRCS
    "main.c"
    "app.c"
    "dictionary.c"
    "dddf_msgpack.c"
    "display.c"
    "display_detail.c"
    "display_popup.c"
    "display_text.c"
    "font_ipa.c"
    "keypad.c"
    "power.c"

    INCLUDE_DIRS "."

    REQUIRES
    esp_timer
    esp_pm
    esp_driver_gpio
    esp_driver_usb_serial_jtag
    esp_hw_support
    esp_driver_i2c
    esp_adc
    u8g2_st7305
)

# Inject the build timestamp into main/version.h.
string(TIMESTAMP BUILD_TS_UTC "%Y-%m-%d_%H:%M:%S" UTC)
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    BUILD_TS="${BUILD_TS_UTC}"
)

set(DICTIONARY_FILE "${CMAKE_CURRENT_LIST_DIR}/../third_party/babel-digital-dict-ielts/build/ielts.dddc")
if(NOT EXISTS "${DICTIONARY_FILE}")
    message(FATAL_ERROR "Generate ${DICTIONARY_FILE} with dddf_convert.py before building.")
endif()
target_add_binary_data(${COMPONENT_LIB} "${DICTIONARY_FILE}" BINARY)

set_property(TARGET ${COMPONENT_LIB} PROPERTY C_STANDARD 23)
set_property(TARGET ${COMPONENT_LIB} PROPERTY C_STANDARD_REQUIRED ON)
set_property(TARGET ${COMPONENT_LIB} PROPERTY C_EXTENSIONS ON)
