# Nucleo-G474RE — Lab Modulo 4

Firmware (dal passo 06):

```bash
cmake --preset firmware && cmake --build --preset firmware
cmake --build build/firmware --target flash
```

Test su PC (dal passo 14):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

Guida del laboratorio: `docs/LAB4_GUIDA.md` (sull'ultimo commit del branch `lab4-passi`).


cmake --preset firmware
cmake --build --preset firmware --target flash

st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000