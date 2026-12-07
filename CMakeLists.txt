cmake_minimum_required(VERSION 3.21)
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/third_party/ESP32-S3-RLCD-4.2/examples/esp-idf/11_U8G2_Test/components/u8g2"
)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(digital_dict)
