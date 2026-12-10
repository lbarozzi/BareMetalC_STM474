cmake_minimum_required(VERSION 3.16)

# --- Cross-compilazione bare metal: va impostato PRIMA di project() ---
set(CMAKE_SYSTEM_NAME      Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER       arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER     arm-none-eabi-gcc)
set(CMAKE_OBJCOPY          arm-none-eabi-objcopy)
set(CMAKE_SIZE             arm-none-eabi-size)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

project(blink_brutto C)

set(MCU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/stm32g474re.ld)

# PASSO 03: il tempo lo misura il SysTick, -O0 non e' piu' obbligatorio [NO-05]
set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Opzioni di compilazione per TUTTI i file (main.c e HAL)
add_compile_options(${MCU_FLAGS} -ffreestanding -fno-common -Wall)

# ---------------------------------------------------------------------------
# PASSO 05: la HAL diventa una libreria. Gli header CMSIS (registri con nome)
# sono PRIVATE: li vede solo la HAL. Se main.c prova a includere stm32g4xx.h
# la compilazione fallisce: i registri restano chiusi dentro hal/.
# ---------------------------------------------------------------------------
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)
target_include_directories(hal
    PUBLIC  ${CMAKE_SOURCE_DIR}/hal                            # hal_*.h: per chi usa la HAL
    PRIVATE ${CMAKE_SOURCE_DIR}/third_party/cmsis/core          # CMSIS: solo per la HAL
            ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(hal PRIVATE STM32G474xx)          # sceglie il modello in stm32g4xx.h

add_executable(firmware.elf main.c)
target_link_libraries(firmware.elf PRIVATE hal)

target_link_options(firmware.elf PRIVATE
    ${MCU_FLAGS}
    -nostdlib -nostartfiles
    -T${LINKER_SCRIPT}
    -Wl,--gc-sections
    -Wl,-Map=${CMAKE_BINARY_DIR}/firmware.map)

set_target_properties(firmware.elf PROPERTIES LINK_DEPENDS ${LINKER_SCRIPT})

add_custom_command(TARGET firmware.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary firmware.elf firmware.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex   firmware.elf firmware.hex
    COMMAND ${CMAKE_SIZE} firmware.elf
    BYPRODUCTS firmware.bin firmware.hex)

# --- Flash sulla scheda ---
# cmake --build build --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
    DEPENDS firmware.elf
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL)

# cmake --build build --target flash-openocd  (alternativa con OpenOCD)
add_custom_target(flash-openocd
    COMMAND openocd -f interface/stlink.cfg -f target/stm32g4x.cfg
            -c "program firmware.elf verify reset exit"
    DEPENDS firmware.elf
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL)
