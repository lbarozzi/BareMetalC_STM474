cmake_minimum_required(VERSION 3.20)

# Il compilatore NON si sceglie qui: lo sceglie il toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.4.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Il tempo ora lo misura il SysTick: l'ottimizzazione non cambia piu' il
# comportamento, quindi possiamo usare -Og (debug) e -O2 (release) [NO-05].
set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ---------------------------------------------------------------------------
# CMSIS: header del core Cortex-M4 e del device STM32G474
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# HAL (guida par. 9, 19, 20)
#   hal_api  : solo gli header comuni (hal/*.h)
#   hal_stm32: implementazione con i registri; CMSIS e' PRIVATE, quindi chi
#              usa la HAL NON puo' includere stm32g4xx.h (errore di compilazione)
# ---------------------------------------------------------------------------
add_library(hal_api INTERFACE)
target_include_directories(hal_api INTERFACE ${CMAKE_SOURCE_DIR}/hal)

add_library(hal_stm32 STATIC
    hal/stm32/hal_system_stm32.c
    hal/stm32/hal_timer_stm32.c
    hal/stm32/hal_gpio_stm32.c
    hal/stm32/hal_adc_stm32.c
    hal/stm32/hal_watchdog_stm32.c
    hal/stm32/hal_fault_stm32.c)
target_link_libraries(hal_stm32 PUBLIC hal_api PRIVATE cmsis)
target_include_directories(hal_stm32 PRIVATE ${CMAKE_SOURCE_DIR}/hal/stm32)

# ---------------------------------------------------------------------------
# Piattaforma: startup e SystemInit (CMSIS)
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# Il "pacchetto" HAL che vedono i livelli superiori: interfaccia + implementazione
add_library(hal INTERFACE)
target_link_libraries(hal INTERFACE hal_stm32)

# ---------------------------------------------------------------------------
# Livelli superiori (guida par. 5, 10.3, 16.1)
# Ogni livello vede se stesso e quelli SOTTO. Se un driver prova a includere
# un header di services/ o app/, il compilatore da' errore: e' voluto.
# ---------------------------------------------------------------------------
add_library(drivers STATIC
    drivers/board.c
    drivers/led_driver.c
    drivers/pot_driver.c
    drivers/button_driver.c)
target_include_directories(drivers PUBLIC ${CMAKE_SOURCE_DIR}/drivers)
# PRIVATE: i driver usano la HAL, ma chi usa i driver NON vede gli header hal_*.h
# (regola "Application -> HAL vietato" verificata dal compilatore)
target_link_libraries(drivers PRIVATE hal)

add_library(services STATIC
    services/blink_rate.c
    services/debounce.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)
target_link_libraries(services PUBLIC drivers)

add_library(app STATIC
    app/blink_app.c)
target_include_directories(app PUBLIC ${CMAKE_SOURCE_DIR}/app)
target_link_libraries(app PUBLIC services)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
add_executable(firmware.elf app/main.c)
target_link_libraries(firmware.elf PRIVATE platform app)
target_compile_definitions(firmware.elf PRIVATE FW_VERSION="${PROJECT_VERSION}")

target_link_options(firmware.elf PRIVATE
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
