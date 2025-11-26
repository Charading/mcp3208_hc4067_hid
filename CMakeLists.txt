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

# ============================================================================
# Target 1: main_firmware (Keyboard TX)
# ============================================================================
add_executable(main_firmware
    main_firmware.c
    usb_descriptors.c
    hid_reports.c
    lighting.c
    nrf24l01.c
)

# Generate PIO headers for WS2812 LEDs
pico_generate_pio_header(main_firmware ${CMAKE_CURRENT_LIST_DIR}/ws2812.pio)

pico_set_program_name(main_firmware "main_firmware")
pico_set_program_version(main_firmware "0.1")

# UART for debug output (GP0/GP1), no USB stdio
pico_enable_stdio_uart(main_firmware 1)
pico_enable_stdio_usb(main_firmware 0)

target_include_directories(main_firmware PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(main_firmware
    pico_stdlib
    hardware_spi
    hardware_gpio
    hardware_pio
    tinyusb_device
    tinyusb_board
)

pico_add_extra_outputs(main_firmware)

# ============================================================================
# Target 2: receiver (Wireless HID Receiver RX)
# ============================================================================
add_executable(receiver
    receiver/main.c
    receiver/usb_descriptors.c
    nrf24l01.c
)

pico_set_program_name(receiver "receiver")
pico_set_program_version(receiver "0.1")

# UART for debug output on GP0/GP1
pico_enable_stdio_uart(receiver 1)
pico_enable_stdio_usb(receiver 0)

target_include_directories(receiver PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/receiver
)

target_link_libraries(receiver
    pico_stdlib
    hardware_spi
    hardware_gpio
    tinyusb_device
    tinyusb_board
)

pico_add_extra_outputs(receiver)

