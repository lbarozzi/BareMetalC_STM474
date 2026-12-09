# CMSIS (copiato nel progetto)

File copiati così come sono, senza modifiche:

| Cartella      | Origine                                              | Licenza     |
|---------------|------------------------------------------------------|-------------|
| `core/`       | ARM CMSIS 5 — Core(M) Include (v5.1)                 | Apache-2.0  |
| `device_g4/`  | STMicroelectronics `cmsis_device_g4` (v1.2.x)        | Apache-2.0  |

Anche lo startup (`platform/stm32g474/startup_stm32g474xx.s`) e
`platform/stm32g474/system_stm32g4xx.c` provengono da `cmsis_device_g4`.

Perché sono copiati nel progetto invece di essere scaricati a ogni build:
la build deve essere **riproducibile** (stesso codice → stesso binario) e
**non dipendere dalla rete**. Per IEC 62304 sono SOUP: annotarne versione e
origine.
