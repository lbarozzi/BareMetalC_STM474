cmake_minimum_required(VERSION 3.20)

# Un solo CMakeLists.txt, due piattaforme (guida par. 16.2 e 22.2):
#   preset "firmware" -> toolchain arm-none-eabi -> HAL STM32 -> firmware.elf
#   preset "host"     -> gcc del PC             -> HAL mock  -> test eseguibili
project(nucleo474_blink VERSION 0.6.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

if(CMAKE_CROSSCOMPILING)
    set(PLATFORM stm32)
else()
    set(PLATFORM mock)
endif()
message(STATUS "Piattaforma HAL: ${PLATFORM}")

add_compile_options(-Wall -Wextra)

if(PLATFORM STREQUAL "stm32")
    # Il tempo lo misura il SysTick: l'ottimizzazione non cambia il comportamento [NO-05]
    set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
    set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
    add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections)
    add_link_options(${MCU_FLAGS})
else()
    # Sul PC i sanitizer trovano subito overflow, accessi fuori array e
    # comportamenti indefiniti che sulla MCU passerebbero inosservati.
    add_compile_options(-g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()

# ---------------------------------------------------------------------------
# HAL (guida par. 9, 19, 20)
#   hal_api : solo gli header comuni (hal/*.h), identici per tutte le piattaforme
#   hal_impl: implementazione scelta in base alla piattaforma
#   hal     : il "pacchetto" che vedono i driver (interfaccia + implementazione)
# ---------------------------------------------------------------------------
add_library(hal_api INTERFACE)
target_include_directories(hal_api INTERFACE ${CMAKE_SOURCE_DIR}/hal)

if(PLATFORM STREQUAL "stm32")
    add_library(cmsis INTERFACE)
    target_include_directories(cmsis INTERFACE
        ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
        ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
    target_compile_definitions(cmsis INTERFACE STM32G474xx)

    add_library(hal_impl STATIC
        hal/stm32/hal_system_stm32.c
        hal/stm32/hal_timer_stm32.c
        hal/stm32/hal_gpio_stm32.c
        hal/stm32/hal_adc_stm32.c
        hal/stm32/hal_watchdog_stm32.c
        hal/stm32/hal_fault_stm32.c
        hal/stm32/hal_i2c_stm32.c)
    # CMSIS e' PRIVATE: fuori dalla HAL nessuno puo' includere stm32g4xx.h
    target_link_libraries(hal_impl PUBLIC hal_api PRIVATE cmsis)
    target_include_directories(hal_impl PRIVATE ${CMAKE_SOURCE_DIR}/hal/stm32)
else()
    add_library(hal_impl STATIC
        hal/mock/hal_system_mock.c
        hal/mock/hal_timer_mock.c
        hal/mock/hal_gpio_mock.c
        hal/mock/hal_adc_mock.c
        hal/mock/hal_i2c_mock.c)
    target_link_libraries(hal_impl PUBLIC hal_api)
    target_include_directories(hal_impl PRIVATE ${CMAKE_SOURCE_DIR}/hal/mock)
endif()

add_library(hal INTERFACE)
target_link_libraries(hal INTERFACE hal_impl)

# ---------------------------------------------------------------------------
# Livelli superiori (guida par. 5, 10.3, 16.1): IDENTICI per le due piattaforme.
# Ogni livello vede se stesso e quelli SOTTO. Se un driver prova a includere
# un header di services/ o app/, il compilatore da' errore: e' voluto.
# ---------------------------------------------------------------------------
add_library(drivers STATIC
    drivers/board.c
    drivers/led_driver.c
    drivers/pot_driver.c
    drivers/button_driver.c
    drivers/ssd1306_driver.c)
target_include_directories(drivers PUBLIC ${CMAKE_SOURCE_DIR}/drivers)
# PRIVATE: i driver usano la HAL, ma chi usa i driver NON vede gli header hal_*.h
# (regola "Application -> HAL vietato" verificata dal compilatore)
target_link_libraries(drivers PRIVATE hal)

add_library(services STATIC
    services/blink_rate.c
    services/debounce.c
    services/font5x7.c
    services/gfx.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)
target_link_libraries(services PUBLIC drivers)

add_library(app STATIC
    app/blink_app.c
    app/ui.c)
target_include_directories(app PUBLIC ${CMAKE_SOURCE_DIR}/app)
target_link_libraries(app PUBLIC services)
target_compile_definitions(app PRIVATE FW_VERSION="${PROJECT_VERSION}")

# ---------------------------------------------------------------------------
# Piattaforma STM32: startup, linker script, firmware.elf, flash
# ---------------------------------------------------------------------------
if(PLATFORM STREQUAL "stm32")
    set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
    set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

    add_library(platform OBJECT
        ${PLATFORM_DIR}/startup_stm32g474xx.s
        ${PLATFORM_DIR}/system_stm32g4xx.c)
    target_link_libraries(platform PRIVATE cmsis)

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
endif()

# ---------------------------------------------------------------------------
# Test su PC (guida par. 32-33): stesso codice di app/, services/, drivers/,
# ma linkato con la HAL mock.
# ---------------------------------------------------------------------------
if(PLATFORM STREQUAL "mock")
    enable_testing()

    function(add_unit_test name)
        add_executable(${name} test/${name}.c)
        target_link_libraries(${name} PRIVATE ${ARGN})
        # I test (e solo loro) vedono anche gli header di controllo dei mock
        target_include_directories(${name} PRIVATE
            ${CMAKE_SOURCE_DIR}/test ${CMAKE_SOURCE_DIR}/hal/mock ${CMAKE_SOURCE_DIR}/hal)
        add_test(NAME ${name} COMMAND ${name})
    endfunction()

    add_unit_test(test_blink_rate services)
    add_unit_test(test_debounce   services)
    add_unit_test(test_drivers    drivers hal)
    add_unit_test(test_blink_app  app hal)
    add_unit_test(test_gfx        services)
    add_unit_test(test_ssd1306    drivers hal)
    add_unit_test(test_ui         app hal)
endif()
