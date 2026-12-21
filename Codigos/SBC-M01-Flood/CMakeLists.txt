cmake_minimum_required(VERSION 3.5)

set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(app-template)

if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
    find_program(ESP32_LINKER xtensa-esp32-elf-ld REQUIRED)
    target_link_options(${CMAKE_PROJECT_NAME}.elf PRIVATE "--ld-path=${ESP32_LINKER}")
endif()
