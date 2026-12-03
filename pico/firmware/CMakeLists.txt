cmake_minimum_required(VERSION 3.13)

# duckyPad Pro firmware for RP2350 (Raspberry Pi Pico 2 W / bare RP2350A).
#
#   cmake -B build -G Ninja          # fetches Pico SDK, FreeRTOS and the SD/FatFs library if not given
#   cmake --build build              # -> build/dpp_rp2350.uf2
#
# Point PICO_SDK_PATH, FREERTOS_KERNEL_PATH or FATFS_SD_PATH at local checkouts to skip the downloads.

set(PICO_BOARD pico2_w CACHE STRING "Board type")
set(PICO_PLATFORM rp2350-arm-s CACHE STRING "Platform")
option(DP_ENABLE_BT "Build Bluetooth LE HID support on the Pico 2 W's CYW43439 (version 2)" OFF)
option(DP_OTA_TBYB "Mark the image try-before-you-buy so a bad SD-card update rolls back (needs the A/B partition table)" OFF)

include(FetchContent)

if (NOT PICO_SDK_PATH AND NOT DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_FETCH_FROM_GIT ON)
    set(PICO_SDK_FETCH_FROM_GIT_TAG 2.2.0)
endif()
include(cmake/pico_sdk_import.cmake)

if (NOT FREERTOS_KERNEL_PATH AND DEFINED ENV{FREERTOS_KERNEL_PATH})
    set(FREERTOS_KERNEL_PATH $ENV{FREERTOS_KERNEL_PATH})
endif()
if (NOT FREERTOS_KERNEL_PATH)
    FetchContent_Declare(freertos_kernel
        GIT_REPOSITORY https://github.com/raspberrypi/FreeRTOS-Kernel
        GIT_TAG 4f7299d6ea746b27a9dd19e87af568e34bd65b15)
    FetchContent_Populate(freertos_kernel)
    set(FREERTOS_KERNEL_PATH ${freertos_kernel_SOURCE_DIR})
endif()

if (NOT FATFS_SD_PATH AND DEFINED ENV{FATFS_SD_PATH})
    set(FATFS_SD_PATH $ENV{FATFS_SD_PATH})
endif()
if (NOT FATFS_SD_PATH)
    FetchContent_Declare(fatfs_sd
        GIT_REPOSITORY https://github.com/carlk3/no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
        GIT_TAG d5e453404cdbfaa55ab30d285b6ab0b730e84a05)
    FetchContent_Populate(fatfs_sd)
    set(FATFS_SD_PATH ${fatfs_sd_SOURCE_DIR})
endif()

project(dpp_rp2350 C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

include(${FREERTOS_KERNEL_PATH}/portable/ThirdParty/GCC/RP2350_ARM_NTZ/FreeRTOS_Kernel_import.cmake)
add_subdirectory(${FATFS_SD_PATH}/src fatfs_sd)

add_executable(dpp_rp2350
    # upstream application code (see app/README.md for the few local edits)
    app/ds_vm.c
    app/keyboard.c
    app/profiles.c
    app/ui_task.c
    app/keypress_task.c
    app/dsb_cache.c
    app/ssd1306.c
    app/ssd1306_fonts.c
    app/neopixel_task.c
    app/hid_task.c
    app/shared.c
    app/rotary_encoder.c
    app/mypwm.c
    app/main.c
    # ESP-IDF compatibility layer
    compat/esp_compat.c
    compat/gpio_compat.c
    compat/spi_compat.c
    compat/led_strip_compat.c
    compat/uart_compat.c
    compat/ota_compat.c
    compat/tinyusb_compat.c
    compat/fs_posix.c
    # RP2350-specific code
    port/main.c
    port/input_task.c
    port/sd_task.c
    port/hw_config.c
    port/usb_msc.c
    $<$<NOT:$<BOOL:${DP_ENABLE_BT}>>:port/bluetooth_stub.c>
    $<$<BOOL:${DP_ENABLE_BT}>:bt/bluetooth_task.c>
)

pico_generate_pio_header(dpp_rp2350 ${CMAKE_CURRENT_LIST_DIR}/port/ws2812.pio)

target_include_directories(dpp_rp2350 BEFORE PRIVATE
    config
    include
    compat
    app
    port
)

target_compile_definitions(dpp_rp2350 PRIVATE
    DP_RP2350=1
    PICO_USE_MALLOC_MUTEX=1
    $<$<BOOL:${DP_OTA_TBYB}>:PICO_CRT0_IMAGE_TYPE_TBYB=1>
    PICO_STDIO_USB_CONNECT_WAIT_TIMEOUT_MS=0
    CFG_TUSB_CONFIG_FILE="tusb_config.h"
    $<$<BOOL:${DP_ENABLE_BT}>:DP_ENABLE_BT=1>
)

target_compile_options(dpp_rp2350 PRIVATE -Wall -Wno-unused-function -Wno-unused-variable
    -Wno-maybe-uninitialized -Wno-format -Wno-unused-but-set-variable)

target_link_libraries(dpp_rp2350
    pico_stdlib
    pico_unique_id
    pico_rand
    pico_aon_timer
    pico_bootrom
    hardware_spi
    hardware_pio
    hardware_pwm
    hardware_uart
    hardware_watchdog
    hardware_flash
    hardware_sync
    pico_flash
    tinyusb_device
    tinyusb_board
    FreeRTOS-Kernel-Heap4
    no-OS-FatFS-SD-SDIO-SPI-RPi-Pico
)

if (DP_ENABLE_BT)
    target_link_libraries(dpp_rp2350 pico_cyw43_arch_sys_freertos pico_btstack_ble pico_btstack_cyw43)
    target_compile_definitions(dpp_rp2350 PRIVATE CYW43_LWIP=0 CYW43_ENABLE_BLUETOOTH=1)
    pico_btstack_make_gatt_header(dpp_rp2350 PRIVATE ${CMAKE_CURRENT_LIST_DIR}/bt/duckypad.gatt)
    set_target_properties(dpp_rp2350 PROPERTIES OUTPUT_NAME dpp_rp2350_bt)
endif()

pico_set_program_name(dpp_rp2350 "duckyPad Pro (RP2350)")
pico_enable_stdio_usb(dpp_rp2350 0)
pico_enable_stdio_uart(dpp_rp2350 0)
pico_add_extra_outputs(dpp_rp2350)
