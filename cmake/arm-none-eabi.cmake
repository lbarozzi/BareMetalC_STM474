# Toolchain file per la cross-compilazione bare-metal Cortex-M4 (STM32G474)
#
# Si passa a CMake con -DCMAKE_TOOLCHAIN_FILE=... (lo fa il preset "firmware").
# Senza toolchain file, lo stesso CMakeLists.txt compila per il PC (test).

set(CMAKE_SYSTEM_NAME      Generic)   # nessun sistema operativo
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER   arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_OBJCOPY      arm-none-eabi-objcopy CACHE FILEPATH "objcopy")
set(CMAKE_SIZE         arm-none-eabi-size    CACHE FILEPATH "size")

# Durante i test di configurazione CMake non può eseguire nulla sulla MCU:
# gli diciamo di provare solo a creare una libreria statica.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(MCU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
