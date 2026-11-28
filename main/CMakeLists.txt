idf_component_register(
    SRCS
    "main.c"
    "app.c"
    "dictionary.c"
    "display.c"
    "keypad.c"
    "power.c"

    INCLUDE_DIRS "."

    REQUIRES
    esp_timer
    esp_driver_i2c
    esp_adc
    u8g2_st7305
)

set_property(TARGET ${COMPONENT_LIB} PROPERTY C_STANDARD 23)
set_property(TARGET ${COMPONENT_LIB} PROPERTY C_STANDARD_REQUIRED ON)
set_property(TARGET ${COMPONENT_LIB} PROPERTY C_EXTENSIONS ON)
