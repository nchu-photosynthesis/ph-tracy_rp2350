# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026-2027 Kazuhiko Sugimoto, Ichiro Terashima
cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2 CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(ph_logger C CXX ASM)

pico_sdk_init()

add_executable(ph_logger main.c)

pico_set_program_name(ph_logger "ph_logger")
pico_set_program_version(ph_logger "1.00")

target_compile_options(ph_logger PRIVATE -Wall -Wextra)

target_link_libraries(ph_logger
    pico_stdlib
    hardware_i2c
    hardware_flash
    hardware_sync
)

# Standard output goes to USB serial (the UART is not used)
pico_enable_stdio_usb(ph_logger 1)
pico_enable_stdio_uart(ph_logger 0)

pico_add_extra_outputs(ph_logger)

# Hardware check program (tests the wiring and assembly of a new board)
add_executable(ph_test ph_test.c)

pico_set_program_name(ph_test "ph_test")
pico_set_program_version(ph_test "1.00")

target_compile_options(ph_test PRIVATE -Wall -Wextra)

target_link_libraries(ph_test
    pico_stdlib
    hardware_i2c
)

pico_enable_stdio_usb(ph_test 1)
pico_enable_stdio_uart(ph_test 0)

pico_add_extra_outputs(ph_test)
