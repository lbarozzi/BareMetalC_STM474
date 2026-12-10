cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 1.0.0 LANGUAGES C ASM)

# PASSO 15: esercizio del watchdog.  cmake --preset firmware -DLAB_PROVA_BLOCCO=ON
option(LAB_PROVA_BLOCCO "Blocca il programma quando il potenziometro e' a fondo corsa" OFF)
# PASSO 16: esercizio del fault handler. cmake --preset firmware -DLAB_PROVA_FAULT=ON
option(LAB_PROVA_FAULT  "Divide per zero quando il potenziometro e' a fondo corsa" OFF)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# MCU_FLAGS e' definita dal toolchain file; per il PC resta vuota
add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ===========================================================================
# PARTE COMUNE (firmware e PC): il codice che non tocca l'hardware
# ===========================================================================

# PASSO 10: Services, logica pura. Nessun legame con hal o cmsis: se un file di
# services/ include stm32g4xx.h o hal_*.h, la compilazione fallisce.
add_library(services STATIC
    services/blink_rate.c
    services/debounce.c
    services/font5x7.c
    services/gfx.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c
    app/ui.c)
target_include_directories(app
    PUBLIC  ${CMAKE_SOURCE_DIR}/app
            ${CMAKE_SOURCE_DIR}/hal)   # serve solo hal_common.h (HalStatus)
target_link_libraries(app PRIVATE services)
if(LAB_PROVA_BLOCCO)
    target_compile_definitions(app PRIVATE LAB_PROVA_BLOCCO)
endif()
if(LAB_PROVA_FAULT)
    target_compile_definitions(app PRIVATE LAB_PROVA_FAULT)
endif()

if(CMAKE_CROSSCOMPILING)
# ===========================================================================
# SOLO FIRMWARE: HAL, driver, startup, eseguibile per la MCU
# ===========================================================================

# CMSIS: header del core e del device (registri con nome)
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# HAL: CMSIS e' PRIVATE, fuori da hal/ nessuno vede i registri (passo 05)
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c
    hal/hal_watchdog.c
    hal/hal_fault.c
    hal/hal_i2c.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c
    drivers/button_driver.c
    drivers/sh1106_driver.c)
target_include_directories(drivers PUBLIC ${CMAKE_SOURCE_DIR}/drivers)
target_link_libraries(drivers PUBLIC hal)

# PASSO 06: avvio della MCU fuori da main.c (startup e SystemInit di CMSIS)
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# Firmware: main.c compone app, driver e HAL
add_executable(firmware.elf app/main.c)
target_link_libraries(firmware.elf PRIVATE platform app drivers services)

target_link_options(firmware.elf PRIVATE
    --specs=nano.specs   # newlib-nano: fornisce __libc_init_array chiamata dallo startup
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

# cmake --build build/firmware --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --connect-under-reset --reset write firmware.bin 0x08000000
    DEPENDS firmware.elf
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL)

# cmake --build build/firmware --target flash-openocd  (alternativa con OpenOCD)
add_custom_target(flash-openocd
    COMMAND openocd -f interface/stlink.cfg -f target/stm32g4x.cfg
            -c "program firmware.elf verify reset exit"
    DEPENDS firmware.elf
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    USES_TERMINAL)

else()
# ===========================================================================
# SOLO PC: test (PASSO 14). AddressSanitizer e UBSan trovano accessi fuori
# dai limiti e comportamenti indefiniti che sulla MCU passerebbero inosservati.
# ===========================================================================
enable_testing()

set(SANITIZERS -fsanitize=address,undefined -fno-omit-frame-pointer)

foreach(t test_blink_rate test_debounce test_blink_app test_gfx test_ui)
    add_executable(${t} test/${t}.c)
    target_link_libraries(${t} PRIVATE app services)
    target_compile_options(${t} PRIVATE ${SANITIZERS})
    target_link_options(${t} PRIVATE ${SANITIZERS})
    add_test(NAME ${t} COMMAND ${t})
endforeach()

# Anche le librerie vanno compilate con i sanitizer, altrimenti il loro codice non e' controllato
target_compile_options(services PRIVATE ${SANITIZERS})
target_compile_options(app      PRIVATE ${SANITIZERS})
endif()
