# Nucleo-G474RE — Lab Modulo 4: firmware a livelli in C

LED che lampeggia alla velocità impostata da un potenziometro, ricostruito passo
passo da un monolite a un'architettura Application / Services / Drivers / HAL,
con test su PC e display OLED I2C.

**Guida del laboratorio: [docs/LAB4_GUIDA.md](docs/LAB4_GUIDA.md)**

## Comandi rapidi

Firmware (arm-none-eabi-gcc):

```bash
cmake --preset firmware && cmake --build --preset firmware
```

```bash
cmake --build build/firmware --target flash
```

Test su PC (gcc + HAL mock):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

## Struttura

```
app/        Application: main.c (init + super-loop), blink_app (macchina a stati), ui
services/   logica pura: blink_rate, debounce, gfx, font5x7
drivers/    board, led, pot, button, ssd1306
hal/        interfacce hal_*.h  ·  stm32/ implementazione  ·  mock/ per i test
platform/   startup CMSIS, SystemInit, linker script
test/       test su PC
third_party/cmsis/   header CMSIS (SOUP, non modificati)
```

I passi del laboratorio sono marcati con i tag `lab4-step0` … `lab4-step6`.
