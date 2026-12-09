cmake_minimum_required(VERSION 3.20)

# Il compilatore NON si sceglie qui: lo sceglie il toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.1.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# -O0 ancora obbligatorio: il delay a ciclo vuoto e' "tarato" su questo [NO-05]
set(CMAKE_C_FLAGS_DEBUG "-O0 -g3")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# ---------------------------------------------------------------------------
# CMSIS: header del core Cortex-M4 e del device STM32G474
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_executable(firmware.elf
    app/main.c
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)

target_link_libraries(firmware.elf PRIVATE cmsis)

target_compile_options(firmware.elf PRIVATE
    ${MCU_FLAGS} -ffunction-sections -fdata-sections
    -Wall -Wextra)

target_link_options(firmware.elf PRIVATE
    ${MCU_FLAGS}
    --specs=nano.specs   # newlib-nano: fornisce __libc_init_array usata dallo startup
    -T${LINKER_SCRIPT}
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    -Wl,-Map=${CMAKE_BINARY_DIR}/firmware.map)

set_target_properties(firmware.elf PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})

add_custom_command(TARGET firmware.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary firmware.elf firmware.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex   firmware.elf firmware.hex
    COMMAND ${CMAKE_SIZE} firmware.elf
    BYPRODUCTS firmware.bin firmware.hex)

# --- Flash sulla scheda ---
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
    DEPENDS firmware.elf
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL)

add_custom_target(flash-openocd
    COMMAND openocd -f interface/stlink.cfg -f target/stm32g4x.cfg
            -c "program firmware.elf verify reset exit"
    DEPENDS firmware.elf
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL)
