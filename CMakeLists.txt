# Pico 4-channel Serial Hub

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(serial_hub_pico C CXX ASM)

pico_sdk_init()

set(SERIAL_HUB_SOURCES
        main.c
        serial_hub.c
        ringbuf.c
        uart_hw.c
        pio_uart.c
        usb_cdc_composite.c
        usb_descriptors.c
)

add_executable(serial_hub_pico ${SERIAL_HUB_SOURCES})

# Keep warnings enabled for the application sources (TinyUSB/SDK sources keep
# their own warning settings).
set_source_files_properties(${SERIAL_HUB_SOURCES} PROPERTIES
        COMPILE_OPTIONS "-Wall;-Wextra"
)

pico_set_program_name(serial_hub_pico "serial_hub_pico")
pico_set_program_version(serial_hub_pico "1.0")

# PIO UART transmitter / receiver programs
pico_generate_pio_header(serial_hub_pico ${CMAKE_CURRENT_LIST_DIR}/pio_uart_tx.pio)
pico_generate_pio_header(serial_hub_pico ${CMAKE_CURRENT_LIST_DIR}/pio_uart_rx.pio)

# No stdio driver: the USB interface is used by the four CDC channels and the
# hardware UARTs are used by the serial hub itself.
pico_enable_stdio_uart(serial_hub_pico 0)
pico_enable_stdio_usb(serial_hub_pico 0)

target_include_directories(serial_hub_pico PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

# Improve USB enumeration reliability on RP2040.
target_compile_definitions(serial_hub_pico PRIVATE
        PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=1
)

target_link_libraries(serial_hub_pico
        pico_stdlib
        pico_unique_id
        hardware_gpio
        hardware_uart
        hardware_pio
        hardware_irq
        hardware_clocks
        tinyusb_device
        tinyusb_board
)

pico_add_extra_outputs(serial_hub_pico)
