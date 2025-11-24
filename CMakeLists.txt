# Generated Cmake Pico project file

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
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(mcp3208_hc4067_hid C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(mcp3208_hc4067_hid
    main_firmware.c
    usb_descriptors.c
    hid_reports.c
    lighting.c
    )

# Generate PIO headers
pico_generate_pio_header(mcp3208_hc4067_hid ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

pico_set_program_name(mcp3208_hc4067_hid "mcp3208_hc4067_hid")
pico_set_program_version(mcp3208_hc4067_hid "0.1")

# Modify the below lines to enable/disable output over UART/USB
# User requested disabling CDC and using UART for stdio. Enable UART stdio
# and disable USB stdio so printf() and diagnostics go to UART pins (GP0/GP1).
pico_enable_stdio_uart(mcp3208_hc4067_hid 1)
pico_enable_stdio_usb(mcp3208_hc4067_hid 0)

# Add the standard library to the build
target_link_libraries(mcp3208_hc4067_hid
        pico_stdlib
    hardware_spi
    hardware_gpio
        hardware_pio
    tinyusb_device
    tinyusb_board)

# Add the standard include files to the build
target_include_directories(mcp3208_hc4067_hid PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

pico_add_extra_outputs(mcp3208_hc4067_hid)

