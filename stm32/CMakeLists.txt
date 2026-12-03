cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME yehuo)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here

    # ===== services =====
    services/debug/uart_debug.c
    services/debug/fast_memcpy.c
    services/spi_flash/spi_flash.c
    services/eeprom/eeprom.c
    services/uart_esp/uart_esp.c
    services/protocol/frame_codec.c
    services/remote/remote_link.c
    services/remote/remote_cmd.c
    services/comm/heartbeat.c
    services/actuator/actuator.c
    services/dht11/dht11.c
    services/ap3216c/ap3216c.c
    services/sdram/sdram.c
    services/display/display.c
    services/display/font_ascii.c
    services/touch/gt911.c
    services/key/key.c
    services/lvgl_port/lv_port_disp.c

    # ===== app =====
    app/app_data.c
    app/settings.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths

    # ===== services =====
    services/debug/include
    services/spi_flash/include
    services/eeprom/include
    services/uart_esp/include
    services/protocol/include
    services/remote/include
    services/comm/include
    services/actuator/include
    services/dht11/include
    services/ap3216c/include
    services/sdram/include
    services/display/include
    services/touch/include
    services/key/include
    services/lvgl_port/include

    # ===== app =====
    app/include
    app/ui_huanjing
    app/ui_huanjing/custom
)

# ===== LVGL v8.2 =====
# LVGL 核心源码，排除不使用的平台后端与外部库（SDL/NXP/FreeType/PNG 等）
file(GLOB_RECURSE LVGL_SOURCES
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/lvgl/src/*.c
)
list(FILTER LVGL_SOURCES EXCLUDE REGEX ".*/(sdl|nxp_pxp|nxp_vglite|freetype|png|gif|rlottie|sjpg|qrcode|bmp|fsdrv)/.*")
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${LVGL_SOURCES})

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/lvgl
    ${CMAKE_SOURCE_DIR}/Middlewares/Third_Party/lvgl/src
)
# 让 lv_conf_internal.h 通过简单 include 找到 app/include/lv_conf.h
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE LV_CONF_INCLUDE_SIMPLE)

# ===== AiDoGUI 生成的界面源码（huanjing） =====
file(GLOB_RECURSE AIDOGUI_SOURCES
    ${CMAKE_SOURCE_DIR}/app/ui_huanjing/*.c
)
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${AIDOGUI_SOURCES})

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
