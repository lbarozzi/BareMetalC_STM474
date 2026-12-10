# Lab Modulo 4 — Dal firmware monolitico al firmware a livelli

**Corso C/Embedded — Architettura del Firmware Embedded in C**
Scheda: **Nucleo-G474RE** · Toolchain: `arm-none-eabi-gcc` + CMake · Linguaggio: C11

> **Obiettivo del laboratorio.** Si parte da un firmware che *funziona* ma è scritto
> apposta male (`main.c` del passo 0: LED che lampeggia a una velocità impostata da un
> potenziometro). Passo dopo passo lo trasformiamo in un firmware a livelli
> (Application / Services / Drivers / HAL), testabile su PC. Alla fine aggiungiamo
> un display OLED I2C **senza toccare** la logica esistente: è la prova che
> l'architettura regge.

---

## Come usare questa guida

### Riferimenti alla dispensa

Il simbolo **📖 §N.M** rimanda al paragrafo della dispensa del corso
*"Architettura del Firmware Embedded in C — Guida pratica"* (`Guida_Firmware_Embedded_C.docx`).
Prima di ogni passo leggete i paragrafi indicati: la guida di laboratorio spiega il
*come*, la dispensa il *perché*.

### I passi e la soluzione di riferimento

Ogni passo ha una soluzione completa nel repository, marcata con un **tag git**:

| Tag            | Contenuto                                                      | Problemi risolti      |
|----------------|----------------------------------------------------------------|-----------------------|
| `lab4-step0`   | Firmware monolitico di partenza                                 | —                     |
| `lab4-step1`   | Startup CMSIS, linker script, CMake con toolchain file          | NO-01, NO-02          |
| `lab4-step2`   | HAL: system, timer, gpio, adc                                   | NO-05…NO-08, NO-11    |
| `lab4-step3`   | Driver, servizio `blink_rate`, app non bloccante, livelli in CMake | NO-03, NO-09, NO-10 |
| `lab4-step4`   | Watchdog, causa di reset, fault handler, pulsante, macchina a stati | NO-04, NO-12     |
| `lab4-step5`   | HAL mock e test su PC                                           | testabilità           |
| `lab4-step6`   | Display OLED SSD1306 su I2C                                     | estendibilità         |

Comandi utili (da lanciare nella cartella del progetto):

```bash
git tag -l "lab4-*"
```

```bash
git diff lab4-step2 lab4-step3 --stat
```

```bash
git diff lab4-step2 lab4-step3 -- app/main.c
```

```bash
git show lab4-step3:app/blink_app.c
```

Il primo elenca i passi, il secondo mostra *quali file* cambiano da un passo
all'altro, il terzo *come* cambia un file, il quarto stampa un file così com'era a
quel passo. **Prima provate da soli, poi confrontate.**

> 💡 Se volete la soluzione di un passo in una cartella separata, senza toccare la vostra:
> `git worktree add ../soluzione-step3 lab4-step3`

### Legenda

- ✅ **Verifica**: come capire se il passo è riuscito.
- ⚠️ **Errori comuni**: cosa va storto di solito.
- ❓ **Domande**: da discutere in aula prima di passare oltre.
- `[NO-xx]`: i difetti segnati nel `main.c` di partenza (elenco completo in fondo al file del passo 0).

---

## Passo 0 — Preparazione e analisi del monolite

📖 **§1** (perché l'architettura conta), **§4** (l'anti-pattern del monolite)

### 0.1 Hardware

| Componente                 | Collegamento sulla Nucleo (scritte sulla scheda)                          |
|----------------------------|---------------------------------------------------------------------------|
| Potenziometro 10 kΩ        | estremi a **3V3** e **GND**, cursore (pin centrale) ad **A0** (= PA0)     |
| LED                        | già presente: **LD2** verde (= PA5)                                       |
| Pulsante                   | già presente: **B1 USER** blu (= PC13), serve dal passo 4                 |
| Display OLED SSD1306 128×64 I2C (dal passo 6) | **VCC→3V3**, **GND→GND**, **SCL→D15** (= PB8), **SDA→D14** (= PB9) |

> ⚠️ Il potenziometro va alimentato a **3V3**, non a 5V: l'ingresso analogico
> dello STM32G4 accetta al massimo VDDA = 3.3 V.

### 0.2 Software

Servono `arm-none-eabi-gcc`, `cmake` (≥ 3.21), `gcc` per il PC e `st-flash`
(pacchetto `stlink-tools`) oppure `openocd`. Verifica:

```bash
arm-none-eabi-gcc --version && cmake --version && gcc --version && st-flash --version
```

### 0.3 Compilare e caricare il passo 0

```bash
git checkout lab4-step0
```

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug && cmake --build build
```

```bash
cmake --build build --target flash
```

Ruotando il potenziometro il LED lampeggia più o meno velocemente. **Funziona.**
Allora perché rifarlo?

### 0.4 Esercizio: classificare il codice

Aprite `main.c` e, per ogni blocco di righe, scrivete a quale livello apparterrebbe
in un firmware strutturato (📖 §4.3, primo punto: *"identificare le responsabilità"*):

| Righe / blocco                       | È…                                   | Livello di destinazione |
|--------------------------------------|--------------------------------------|-------------------------|
| `#define RCC_AHB2ENR REG(0x4002…)`   | accesso ai registri                  | HAL                     |
| `vettori[]`, `Reset_Handler`         | avvio della MCU                      | piattaforma (startup)   |
| `aspetta()`                          | gestione del tempo                   | ?                       |
| configurazione ADC                   | ?                                    | ?                       |
| `ritardo = valore / 2 + 150`         | ?                                    | ?                       |
| `GPIOA_ODR ^= (1 << 5)`              | ?                                    | ?                       |
| `while (1) { … }`                    | ?                                    | ?                       |

Poi leggete la sezione *"PERCHE' E' SBAGLIATO"* in fondo al file e associate ogni
`[NO-xx]` a una riga della tabella del 📖 §4.2 (conseguenze concrete).

❓ **Domande**
1. Quanti dei 12 problemi `[NO-xx]` si vedono *usando* il dispositivo? Quanti solo leggendo il codice?
2. Se domani la scheda passa da STM32G4 a un'altra MCU, quali righe sopravvivono?
3. Si può scrivere un test automatico per la formula del ritardo senza la scheda?

---

## Passo 1 — Separare l'avvio della MCU e dare un nome ai registri

📖 **§11** (file .h e .c), **§15** (struttura del progetto), **§16** (compilazione e linking), **§3.5** (accoppiamento con l'hardware)

**Obiettivo:** stesso comportamento, ma (a) startup e vettori di interrupt escono da
`main.c` e (b) i registri si chiamano per nome. Risolve **[NO-01]** in parte e **[NO-02]**.

### Concetti chiave

- **CMSIS** è lo standard ARM per descrivere un microcontrollore in C. ST fornisce,
  per ogni famiglia, un header (`stm32g474xx.h`) con tutte le periferiche come struct
  (`ADC1->CR`) e tutti i bit con un nome (`ADC_CR_ADEN`), più uno *startup* e
  `SystemInit()`. Non è la "HAL di ST": sono solo nomi e un avvio standard.
- Il **linker script** dice al linker dove stanno flash e RAM e in che ordine
  mettere codice, costanti, variabili inizializzate (`.data`) e azzerate (`.bss`).
- Il **toolchain file** CMake contiene *solo* la scelta del compilatore. Così lo
  stesso `CMakeLists.txt` potrà compilare anche per il PC (passo 5).

### Cosa fare

1. **Create la struttura delle cartelle** (📖 §15.1):
   ```
   app/                 ← per ora solo main.c
   cmake/               ← toolchain file
   platform/stm32g474/  ← startup, SystemInit, linker script
   third_party/cmsis/   ← header CMSIS (core e device), copiati e mai modificati
   ```
2. **Copiate i file CMSIS** dal pacchetto ST `cmsis_device_g4` e da ARM CMSIS 5:
   - `core/`: `core_cm4.h`, `cmsis_compiler.h`, `cmsis_gcc.h`, `cmsis_version.h`, `mpu_armv7.h`
   - `device_g4/`: `stm32g4xx.h`, `stm32g474xx.h`, `system_stm32g4xx.h`
   - `platform/stm32g474/`: `startup_stm32g474xx.s` (versione **gcc**) e `system_stm32g4xx.c`

   Annotate versione e origine in `third_party/cmsis/README.md`: per IEC 62304 sono
   **SOUP** (software di terze parti) e vanno tracciati (📖 §18.4).
3. **Scrivete il linker script** `platform/stm32g474/stm32g474re.ld`. Rispetto a
   quello del passo 0 deve aggiungere: `.rodata`, gli array `.init_array`/`.fini_array`
   (lo startup CMSIS chiama `__libc_init_array`), una sezione `.noinit` (servirà al
   passo 4) e un controllo statico dello spazio per lo stack (`_Min_Stack_Size`).
4. **Scrivete `cmake/arm-none-eabi.cmake`** con `CMAKE_SYSTEM_NAME Generic`,
   compilatori `arm-none-eabi-gcc` e la variabile `MCU_FLAGS`
   (`-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard`).
5. **Scrivete `CMakePresets.json`** con un preset `firmware` che usa il toolchain file
   e mette la build in `build/firmware`.
6. **Spostate `main.c` in `app/`**, cancellate vettori e `Reset_Handler`, includete
   `stm32g4xx.h` e traducete ogni registro:

   | Passo 0                          | Passo 1                                   |
   |----------------------------------|-------------------------------------------|
   | `RCC_AHB2ENR \|= 1 \| (1 << 13)` | `RCC->AHB2ENR \|= RCC_AHB2ENR_GPIOAEN \| RCC_AHB2ENR_ADC12EN` |
   | `ADC1_CR \|= (1u << 31)`         | `ADC1->CR \|= ADC_CR_ADCAL`               |
   | `while (!(ADC1_ISR & 1))`        | `while (!(ADC1->ISR & ADC_ISR_ADRDY))`    |
   | `GPIOA_ODR ^= (1 << 5)`          | `GPIOA->ODR ^= GPIO_ODR_OD5`              |

   I nomi dei bit si trovano cercando nel Reference Manual RM0440 il nome del campo
   (es. "ADCAL") e poi con `grep ADC_CR_ADCAL third_party/cmsis/device_g4/stm32g474xx.h`.
7. **Linker:** al posto di `-nostdlib -nostartfiles` usate `--specs=nano.specs`
   (newlib-nano fornisce `__libc_init_array`).
8. **Non versionate la cartella `build/`**: aggiungetela a `.gitignore` e
   toglietela dal repository con `git rm -r --cached build`.

### ✅ Verifica

```bash
cmake --preset firmware && cmake --build --preset firmware
```

```bash
cmake --build build/firmware --target flash
```

- La build stampa l'uso della memoria (`FLASH: ~1.2 KB`) senza warning.
- Il LED si comporta **esattamente** come al passo 0.
- `arm-none-eabi-nm build/firmware/firmware.elf | grep -E "g_pfnVectors|Reset_Handler"`
  mostra la tabella dei vettori a `0x08000000`.

### ⚠️ Errori comuni

- `undefined reference to '_init'` → state ancora linkando con `-nostartfiles`.
- Warning `_write is not implemented` → avete aggiunto `--specs=nosys.specs` senza
  bisogno: non usiamo `printf`, basta `nano.specs`.
- Il LED non lampeggia più → controllate che lo startup sia la versione **gcc**
  (non `arm/` o `iar/`) e che il linker script esporti `_sidata`, `_sdata`, `_edata`,
  `_sbss`, `_ebss`, `_estack`.

❓ **Domande**
1. Perché copiamo i file CMSIS nel progetto invece di scaricarli a ogni build?
2. Quali `[NO-xx]` restano? Qual è il più pericoloso?

---

## Passo 2 — Estrarre la HAL

📖 **§9** (cos'è la HAL), **§19** (cinque principi per una buona HAL), **§20** (HAL GPIO), **§21** (struct di configurazione), **§34.2** (enum tipizzati)

**Obiettivo:** dopo questo passo **nessun file fuori da `hal/stm32/`** contiene un
registro. Risolve **[NO-05] [NO-06] [NO-07] [NO-08] [NO-11]**.

### Concetti chiave

- La HAL ha **un header comune** (`hal/hal_gpio.h`) e **un'implementazione per
  piattaforma** (`hal/stm32/hal_gpio_stm32.c`; al passo 5 arriverà
  `hal/mock/hal_gpio_mock.c`). L'header non contiene nulla di STM32 (📖 §19.1, principi 2 e 3).
- **Ogni funzione HAL che fa I/O restituisce un esito** (📖 §19.1, principio 5).
  Usiamo un enum comune, `HalStatus` (`HAL_OK = 0`, `HAL_ERR_PARAM`, `HAL_ERR_TIMEOUT`, …),
  invece di `int` con valori magici (📖 §34.2).
- Il **tempo** non si misura più contando giri di un ciclo vuoto ma con il **SysTick**,
  un timer del core Cortex-M che genera un interrupt ogni millisecondo.

### Cosa fare

1. **`hal/hal_common.h`**: l'enum `HalStatus`.
2. **`hal/hal_gpio.h`** (📖 §20.1). Un pin si identifica con un numero che codifica
   porta e numero:
   ```c
   typedef uint16_t GpioPin;
   #define GPIO_PIN(port, num)  ((GpioPin)(((uint16_t)(port) << 8) | (uint16_t)(num)))

   HalStatus hal_gpio_init(GpioPin pin, GpioMode mode);
   HalStatus hal_gpio_write(GpioPin pin, GpioState state);
   HalStatus hal_gpio_toggle(GpioPin pin);
   GpioState hal_gpio_read(GpioPin pin);
   ```
3. **`hal/stm32/hal_gpio_stm32.c`** (📖 §20.2). Tre regole:
   - **MODER/PUPDR con read-modify-write mirato** sui 2 bit del pin, mai una
     scrittura dell'intero registro **[NO-07]**: rischiate di riconfigurare PA13/PA14
     (SWD) e perdere il debugger.
   - **Scrittura delle uscite con `BSRR`**: è atomica, non serve leggere ODR **[NO-11]**.
   - Il clock della porta si abilita dentro `hal_gpio_init()`: chi usa la HAL non
     deve sapere che esiste `RCC`.
4. **`hal/hal_timer.h` + `hal/stm32/hal_timer_stm32.c`**:
   ```c
   static volatile uint32_t s_ms_ticks;          /* volatile: scritta in interrupt */
   void SysTick_Handler(void) { s_ms_ticks++; }  /* nome imposto dallo startup CMSIS */

   HalStatus hal_timer_init(void) {
       return (SysTick_Config(SystemCoreClock / 1000u) == 0u) ? HAL_OK : HAL_ERR_PARAM;
   }
   ```
   `hal_timer_delay_ms()` è ammessa **solo in inizializzazione** e usa `__WFI()` per
   dormire invece di girare a vuoto **[NO-05]**.
5. **`hal/hal_system.h` + `hal/stm32/hal_system_stm32.c`**: configura il clock in modo
   **esplicito e documentato** (HSI16 = 16 MHz, 0 wait-state, prescaler a 1) e chiama
   `SystemCoreClockUpdate()` **[NO-06]**.
6. **`hal/hal_adc.h` + `hal/stm32/hal_adc_stm32.c`**: la sequenza di accensione del
   passo 1, ma **ogni attesa ha un timeout** (5 ms misurati con `hal_timer_get_ms()`)
   **[NO-08]**:
   ```c
   static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected) {
       uint32_t start = hal_timer_get_ms();
       while ((*reg & mask) != expected) {
           if ((hal_timer_get_ms() - start) > ADC_TIMEOUT_MS) return HAL_ERR_TIMEOUT;
       }
       return HAL_OK;
   }
   ```
   > Nota: la dispensa (📖 §9.3) mostra `uint16_t hal_adc_read(uint8_t channel)`.
   > Noi usiamo `HalStatus hal_adc_read(uint8_t channel, uint16_t *out)`, applicando il
   > principio 5 del 📖 §19.1. Discutete in aula: cosa restituirebbe la versione
   > semplificata in caso di timeout?
7. **CMake:** create una libreria `hal_api` (solo la cartella `hal/`) e una
   `hal_stm32` con i `.c`. CMSIS deve essere collegato **`PRIVATE`** a `hal_stm32`:
   ```cmake
   target_link_libraries(hal_stm32 PUBLIC hal_api PRIVATE cmsis)
   ```
   Così chi usa la HAL **non può** includere `stm32g4xx.h`: il compilatore lo impedisce.
8. **Riscrivete `main.c`** usando solo `hal_*`. Ora potete passare da `-O0` a `-Og`:
   i tempi non dipendono più dall'ottimizzazione.

### ✅ Verifica

- `grep -rn "RCC\|GPIOA\|ADC1" app/` non trova nulla.
- Il LED lampeggia come prima, **anche compilando in Release** (`-O2`), cosa che al
  passo 0 cambiava completamente i tempi.
- Provate a scrivere `#include "stm32g4xx.h"` in `app/main.c`: la build deve fallire.

### ⚠️ Errori comuni

- Il LED non lampeggia mai: `hal_timer_init()` chiamata **prima** di `hal_system_init()`
  (`SystemCoreClock` non ancora aggiornato) oppure `SysTick_Handler` scritto con un nome
  diverso (resta il gestore di default dello startup e il tick non avanza).
- `s_ms_ticks` senza `volatile`: con `-O2` il compilatore legge la variabile una volta
  sola e `hal_timer_delay_ms()` non esce più.

❓ **Domande**
1. `main.c` ora chiama la HAL direttamente. Quale regola del 📖 §10.1 sta violando?
2. Dove sono finiti i numeri `5`, `0`, `1` di "PA5", "PA0" e "canale 1"? Sono al posto giusto?

---

## Passo 3 — Driver, servizi e applicazione non bloccante

📖 **§5** (i quattro livelli), **§6** (Application), **§7** (Services), **§8** (Drivers),
**§10** (flusso delle dipendenze), **§16.1** (include path controllati), **§27** (super-loop), **§30** (responsabilità dei driver)

**Obiettivo:** ogni responsabilità va al suo livello; il super-loop non si blocca
più. Risolve **[NO-03] [NO-09] [NO-10]** e la formula magica di **[NO-02]**.

### Concetti chiave

- **Driver** = traduce il *dominio* (il LED di stato, il potenziometro) nell'*hardware*
  (PA5, canale ADC 1) tramite una **tabella di mapping** (📖 §8.2). Non decide *quando*
  leggere e non interpreta i dati (📖 §30.2).
- **Servizio** = logica riusabile, qui **pura** (nessun hardware): filtro e
  conversione da posizione a millisecondi (📖 §7).
- **Applicazione** = decide *cosa* fare e *quando* (📖 §6). Non include mai `hal_*.h` (📖 §6.2).
- **Super-loop non bloccante** (📖 §27): ogni giro dura pochi microsecondi; il tempo si
  controlla con differenze `(now - t0) >= periodo`, che funzionano anche quando il
  contatore dei millisecondi va in overflow (dopo circa 49 giorni).

### Cosa fare

1. **Driver** in `drivers/` (📖 §8.2, §12):

   | File              | API pubblica                                               | Usa                     |
   |-------------------|------------------------------------------------------------|-------------------------|
   | `board.h/.c`      | `board_init()`, `board_millis()`, `board_idle()`           | `hal_system`, `hal_timer` |
   | `led_driver.h/.c` | `led_driver_init()`, `led_driver_set(LED_STATUS, on)`, `led_driver_toggle()` | `hal_gpio` |
   | `pot_driver.h/.c` | `pot_driver_init()`, `pot_driver_read_raw(&raw)`           | `hal_gpio`, `hal_adc`   |

   Ogni driver ha il suo enum di errore (`LedStatus`, `PotStatus`) con `…_OK = 0`
   (📖 §12.2). La tabella di mapping del LED:
   ```c
   static const GpioPin s_led_pins[LED_COUNT] = {
       [LED_STATUS] = GPIO_PIN(GPIO_PORT_A, 5),   /* LD2, attivo alto */
   };
   ```
   > `board` esiste perché `main.c` (Application) deve poter inizializzare clock e tick
   > **senza** includere la HAL.
2. **Servizio `services/blink_rate.h/.c`**: configurazione con struct a campi nominati
   (📖 §21.3), stato privato `static` nel `.c` (📖 §11.2):
   ```c
   typedef struct {
       uint16_t raw_max;          /* fondo scala ADC: 4095 */
       uint32_t min_interval_ms;  /* potenziometro a 0 */
       uint32_t max_interval_ms;  /* potenziometro a fondo scala */
       uint32_t deadband_ms;      /* variazioni piu' piccole ignorate */
   } BlinkRateConfig;

   void     blink_rate_init(const BlinkRateConfig *cfg);
   uint32_t blink_rate_update(uint16_t raw);   /* aggiunge un campione, ritorna l'intervallo */
   ```
   Implementate: **media mobile su 8 campioni** **[NO-10]**, **mappatura lineare** con
   arrotondamento, **deadband** di 5 ms per non far tremolare il valore.
   `blink_rate.c` **non deve includere nessun header di driver o HAL**.
3. **Applicazione `app/blink_app.h/.c`**: il tempo entra **come parametro**:
   ```c
   void blink_app_init(uint32_t now_ms);
   void blink_app_tick(uint32_t now_ms);   /* chiamata a ogni giro del super-loop */
   ```
   Dentro `blink_app_tick()`: ogni 10 ms un campione del potenziometro
   (`pot_driver_read_raw()` → `blink_rate_update()`), e quando
   `(now_ms - last_toggle) >= intervallo` si commuta il LED. **Nessuna attesa.**
4. **`main.c`** si riduce a inizializzazione e loop (📖 §27.1, §29.1):
   ```c
   board_init();                  /* fase 1: HAL       */
   led_driver_init();             /* fase 2: driver    */
   pot_driver_init();
   blink_app_init(board_millis());/* fase 5: app       */
   while (1) {
       blink_app_tick(board_millis());
       board_idle();              /* __WFI: dorme fino al prossimo tick */
   }
   ```
5. **CMake: una libreria per livello** (📖 §10.3, §16.1). Ogni livello vede sé stesso
   e quelli sotto:
   ```cmake
   target_link_libraries(drivers  PRIVATE hal)       # i driver usano la HAL...
   target_link_libraries(services PUBLIC  drivers)   # ...ma chi usa i driver NON vede hal_*.h
   target_link_libraries(app      PUBLIC  services)
   ```
   Il `PRIVATE` su `drivers` è **più severo** del Makefile della dispensa (📖 §16.1, dove
   `app/` vede anche `-Ihal/`): qui la regola "Application → HAL vietato" la controlla
   il compilatore, non la code review.

### ✅ Verifica

- Il LED risponde **subito** al potenziometro (al passo 0 la lettura successiva
  arrivava solo dopo fino a 2 s).
- **Test delle regole di dipendenza** (📖 §16.3), da provare e poi annullare:
  - aggiungete `#include "hal_gpio.h"` in `app/blink_app.c` → `fatal error: hal_gpio.h: No such file or directory`;
  - aggiungete `#include "blink_app.h"` in `drivers/led_driver.c` → stesso errore.

  Quell'errore **è il comportamento desiderato**.
- `grep -rn "static" services/blink_rate.c`: tutte le variabili del modulo sono `static`.

### ⚠️ Errori comuni

- `if (now_ms >= last + interval)` al posto di `(now_ms - last) >= interval`: funziona
  per 49 giorni, poi il LED si ferma (overflow). Il passo 5 lo verifica con un test.
- Mettere il filtro nel driver ("tanto è lì che leggo l'ADC"): 📖 §30.2, interpretare i
  dati non è compito del driver, e così non si testa senza hardware.

❓ **Domande**
1. Perché `blink_app_tick()` riceve `now_ms` invece di chiamare `board_millis()` da sola?
   (Pensate al passo 5.)
2. Quanto dura il giro più lungo del super-loop? Quale funzione lo determina (📖 §27.3)?

---

## Passo 4 — Robustezza: watchdog, fault, pulsante e macchina a stati

📖 **§23–25** (macchine a stati, switch/case), **§29** (inizializzazione, self-test, watchdog per ultimo), **§14.4** (allocazione statica), **§3.3** (safety)

**Obiettivo:** il firmware si accorge dei propri guasti e reagisce in modo
prevedibile. Risolve **[NO-04] [NO-12]** e completa **[NO-08]** (gli errori di init non
vengono più ignorati).

### 4.1 Watchdog (IWDG) **[NO-12]**

1. `hal/hal_watchdog.h`: `hal_watchdog_start(timeout_ms)`, `hal_watchdog_feed()`.
2. `hal/stm32/hal_watchdog_stm32.c`: chiavi `0xCCCC` (avvia), `0x5555` (sblocca),
   prescaler /32 (32 kHz → 1 conteggio = 1 ms), `RLR = timeout_ms`, attesa di `SR == 0`
   con limite, poi `0xAAAA` (ricarica). Aggiungete
   `DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_IWDG_STOP;`: senza, **ogni breakpoint del
   debugger provoca un reset**.
3. In `main.c` il watchdog parte **per ultimo** (📖 §29.3) e si serve a ogni giro del loop.

### 4.2 Causa del reset e fault handler **[NO-04]**

1. `hal_system_get_reset_cause()`: legge una volta al boot i flag di `RCC->CSR`
   (`IWDGRSTF`, `SFTRSTF`, `BORRSTF`, `PINRSTF`) e li azzera con `RMVF`.
   **L'ordine dei test conta**: un reset software accende anche `PINRSTF`.
2. `hal/stm32/hal_fault_stm32.c`: `HardFault_Handler`, `MemManage_Handler`,
   `BusFault_Handler` e `UsageFault_Handler` (sostituiscono i `Default_Handler` "weak"
   dello startup) salvano in una variabile in sezione **`.noinit`** (non azzerata al
   reset) i registri `CFSR`, `HFSR`, il **PC** dell'istruzione colpevole e l'`LR`, poi
   fanno `NVIC_SystemReset()`. Al boot successivo la causa del reset è `FAULT`.
3. In `hal_system_init()` abilitate i fault separati
   (`SCB->SHCSR |= MEMFAULTENA | BUSFAULTENA | USGFAULTENA`) e la trappola sulla
   divisione per zero (`SCB->CCR |= DIV_0_TRP`).
4. `board.h` espone tutto questo ai livelli superiori: `board_reset_reason()`,
   `board_reset_reason_str()`, `board_last_fault_pc()`.

### 4.3 Pulsante B1 con debounce

- **Driver** `drivers/button_driver.h/.c`: legge il livello e gestisce la polarità.
  Sulla Nucleo-G474RE B1 porta PC13 a VDD (premuto = **alto**). ⚠️ Verificate sullo
  schema della *vostra* scheda (UM2505): su altre Nucleo è attivo basso.
- **Servizio** `services/debounce.h/.c`: logica pura. A differenza di `blink_rate`,
  qui ogni pulsante ha la **sua istanza** (`Debounce`), allocata staticamente dal
  chiamante, senza `malloc` (📖 §14.4):
  ```c
  void debounce_init(Debounce *d, uint8_t required, bool initial);
  bool debounce_update(Debounce *d, bool raw);   /* true UNA volta, sul fronte di pressione */
  ```

### 4.4 Macchina a stati applicativa (📖 §25)

| Stato     | Evento        | Nuovo stato | Azione / uscita                     |
|-----------|---------------|-------------|-------------------------------------|
| `RUNNING` | `BUTTON`      | `PAUSED`    | LED spento                          |
| `RUNNING` | `SENSOR_FAIL` | `FAULT`     | lampeggio veloce (100 ms)           |
| `PAUSED`  | `BUTTON`      | `RUNNING`   | riprende il lampeggio               |
| `PAUSED`  | `SENSOR_FAIL` | `FAULT`     | lampeggio veloce                    |
| `FAULT`   | `SENSOR_OK`   | `RUNNING`   | riprende il lampeggio               |
| altri     | —             | invariato   | evento ignorato                     |

- `SENSOR_FAIL` scatta dopo **3 errori consecutivi** di lettura, non al primo.
- In `FAULT` il sensore si riprova ogni 500 ms.
- Struttura di `blink_app_tick()` = le fasi del 📖 §27.2:
  ```c
  if (è ora di campionare) {
      handle_event(poll_button(), now_ms);   /* 1. input → 2. logica */
      handle_event(poll_sensor(), now_ms);
  }
  update_outputs(now_ms);                    /* 3. uscite: dipendono SOLO dallo stato */
  ```
- Il `default:` dello `switch` porta in `FAULT`: uno stato impossibile si risolve
  andando nel sicuro.
- `blink_app_init(now, hardware_ok)`: se un'inizializzazione è fallita si parte
  direttamente in `FAULT` (📖 §29.2, il self-test decide se il dispositivo può operare).

### 4.5 Identificativo del firmware

`FW_VERSION` arriva da `project(... VERSION x.y.z)` di CMake; in `main.c` una stringa
in sezione `.fw_id` (mantenuta dal linker script con `KEEP`) la rende leggibile nel
binario: `strings build/firmware/firmware.bin | grep nucleo474`.

### ✅ Verifica (sulla scheda)

1. B1 mette in pausa e riprende il lampeggio; pressioni brevissime o rimbalzi non contano.
2. **Provocate un blocco**: in `blink_app_tick()` aggiungete temporaneamente
   `if (button_driver_is_pressed(BUTTON_USER)) { while (1) { } }`. Premendo B1 la scheda
   si resetta da sola dopo 0,5 s. Senza watchdog sarebbe rimasta bloccata per sempre.
3. **Provocate un fault**: in `blink_app_tick()` aggiungete temporaneamente una
   divisione per zero (con `DIV_0_TRP` attivo diventa un UsageFault):
   `volatile int zero = 0; volatile int x = 100 / zero; (void)x;`
   - **senza debugger** la scheda si riavvia da sola (dal passo 6 il display mostra
     `RST: FAULT@<indirizzo>`);
   - **con il debugger** l'esecuzione si ferma sul `__BKPT` del fault handler e potete
     ispezionare `s_box`.

   Poi trovate la riga colpevole partendo dal PC salvato:
   ```bash
   arm-none-eabi-addr2line -e build/firmware/firmware.elf 0x<pc>
   ```
4. Ricordatevi di **togliere** i due guasti provocati.

### ⚠️ Errori comuni

- Il dispositivo si resetta ogni mezzo secondo: il watchdog parte prima di
  un'inizializzazione lenta (📖 §29.3) oppure un percorso del loop non arriva a
  `board_watchdog_feed()`.
- Debounce scritto con `hal_timer_delay_ms(30)` dentro il loop: torna il problema di
  **[NO-09]**.

❓ **Domande**
1. Perché il display (passo 6) **non** dovrà entrare in `hardware_ok`?
2. Dove mettereste il watchdog se il firmware avesse due super-loop o un RTOS (📖 §28)?

---

## Passo 5 — Test su PC con la HAL mock

📖 **§32** (testabilità), **§33** (test con HAL mock), **§20.3** (mock GPIO), **§22** (stesso codice, piattaforma diversa), **§16.2** (due target di build)

**Obiettivo:** compilare **gli stessi file** di `app/`, `services/` e `drivers/` con il
`gcc` del PC, sostituendo solo `hal/stm32/*.c` con `hal/mock/*.c`, ed eseguire test
automatici in pochi millisecondi, senza scheda.

### Concetti chiave

```
Build firmware                         Build test
app/*.c  services/*.c  drivers/*.c     app/*.c  services/*.c  drivers/*.c   ← identici
hal/stm32/*.c   (registri veri)        hal/mock/*.c   (memoria finta)
arm-none-eabi-gcc → firmware.elf       gcc → test_*  (eseguiti da ctest)
```

Un **mock** implementa lo stesso header della HAL e in più offre funzioni di
controllo per il test: "fai finta che l'ADC legga 1234", "dimmi a che livello è PA5".

### Cosa fare

1. **Mock in `hal/mock/`** (📖 §20.3):

   | Mock                 | Comandi per i test (header `*_mock.h`)                                     |
   |----------------------|----------------------------------------------------------------------------|
   | `hal_gpio_mock.c`    | `hal_gpio_mock_reset()`, `_set_input()`, `_read_output()`, `_get_mode()`, `_edge_count()` |
   | `hal_adc_mock.c`     | `hal_adc_mock_set_value(ch, v)`, `_set_fail()`, `_set_init_fail()`, `_read_count()` |
   | `hal_timer_mock.c`   | `hal_timer_mock_set_ms()`, `_advance_ms()`                                 |
   | `hal_system_mock.c`  | causa di reset, fault simulato, contatore dei `feed` del watchdog          |

2. **Mini framework** `test/unit_test.h` con `CHECK(cond)`, `CHECK_EQ(atteso, ottenuto)`,
   `RUN_TEST(fn)`, `TEST_SUMMARY()`. A differenza di `assert()` (📖 §33.1), un controllo
   fallito **non ferma** il programma: si vedono tutti gli errori. In un progetto reale:
   Unity/Ceedling (📖 §35.3).
3. **Test** in `test/`, uno per modulo, struttura *Arrange / Act / Assert* (📖 §33.1):

   | File                 | Cosa verifica                                                         | Mock usati |
   |----------------------|-----------------------------------------------------------------------|------------|
   | `test_blink_rate.c`  | estremi, linearità, saturazione, filtro su un picco, deadband          | nessuno    |
   | `test_debounce.c`    | rimbalzi scartati, fronte segnalato una sola volta                     | nessuno    |
   | `test_drivers.c`     | PA5 in output e basso, canale ADC 1 su PA0 analogico, errori propagati, polarità B1 | GPIO, ADC |
   | `test_blink_app.c`   | tempi di lampeggio, campionamento ogni 10 ms, **ogni transizione** della macchina a stati, overflow di `millis` | GPIO, ADC |

   Esempio (📖 §33.3: ogni transizione è un test case):
   ```c
   static void test_sensor_failure_goes_to_fault_then_recovers(void)
   {
       setup(0u);                                         /* Arrange */
       hal_adc_mock_set_fail(true);
       run_for(APP_SAMPLE_PERIOD_MS * APP_SENSOR_FAIL_THRESHOLD);   /* Act */
       CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());  /* Assert */

       hal_adc_mock_set_fail(false);
       run_for(APP_FAULT_RETRY_MS);
       CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
   }
   ```
4. **Un solo `CMakeLists.txt`, due piattaforme** (📖 §22.2): senza toolchain file
   `CMAKE_CROSSCOMPILING` è falso, quindi si compila `hal_impl` dai file mock e si
   aggiungono i test con `add_test()`. Sul PC attiviamo anche i **sanitizer**
   (`-fsanitize=address,undefined`), che trovano accessi fuori array e comportamenti
   indefiniti invisibili sulla MCU.
5. **Preset `host`** in `CMakePresets.json` (configure, build e test).

### ✅ Verifica

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

Risultato atteso: `100% tests passed`. Poi **verificate che i test servano a qualcosa**:
introducete un bug apposta (per esempio, in `handle_event()`, `FAULT` torna in `RUNNING`
con `EVT_BUTTON` invece di `EVT_SENSOR_OK`) e controllate che almeno un test fallisca.
Annullate la modifica.

### ⚠️ Errori comuni

- Un test dipende dall'ordine di esecuzione: ogni test deve chiamare il suo `setup()`
  che azzera **tutti** i mock.
- Includere `hal_gpio_mock.h` in un driver "per comodità": i mock li vedono **solo**
  i test (in CMake la cartella `hal/mock` è nella include path dei soli eseguibili di test).

❓ **Domande**
1. Quale livello **non** testiamo su PC e perché (📖 §32.3)?
2. Quanto tempo servirebbe per verificare a mano sulla scheda tutte le transizioni della tabella del passo 4?

---

## Passo 6 — Aggiungere il display OLED I2C

📖 **§21** (HAL per la comunicazione), **§8.1** (driver I2C), **§30** (cosa fa e non fa un driver), **§27.3** (tempi del super-loop), **§18.2** (separare il critico dal non critico)

**Obiettivo:** mostrare su un OLED SSD1306 128×64 stato, intervallo, posizione del
potenziometro (numero e barra) e causa dell'ultimo reset, **senza modificare**
`blink_rate`, `debounce`, i driver esistenti né la macchina a stati.

### Concetti chiave

- **Un livello per ogni responsabilità**, anche per il display:

  | Livello  | Modulo             | Responsabilità                                                     |
  |----------|--------------------|--------------------------------------------------------------------|
  | HAL      | `hal_i2c`          | START, indirizzo, byte, STOP; ACK/NACK; timeout                    |
  | Drivers  | `ssd1306_driver`   | protocollo del controller: sequenza di init, scrivere *una pagina* |
  | Services | `gfx`, `font5x7`   | framebuffer in RAM, testo, rettangoli, barra (logica pura)         |
  | App      | `ui`               | *cosa* mostrare e *quando*; gestione del display assente           |

- **SSD1306**: la RAM video è organizzata in **8 pagine** orizzontali da 8 righe; ogni
  byte è una colonna di 8 pixel. Ogni trasferimento I2C inizia con un *control byte*:
  `0x00` = seguono comandi, `0x40` = seguono dati.
- **Tempo**: una pagina è 129 byte, circa 3 ms a 400 kHz. Tutto lo schermo sono circa
  26 ms: troppi per un giro di super-loop da 1 ms. Si invia **una pagina per giro**, e
  solo quelle **cambiate** (📖 §27.3).
- **Il display non è critico**: se manca o si stacca, il LED continua a lampeggiare e la
  UI riprova ogni 2 s (📖 §18.2: separare i componenti safety-critical da quelli non critici).

### Cosa fare

1. **`hal/hal_i2c.h`** (stile 📖 §21, struct di configurazione):
   ```c
   typedef struct { HalI2cBus bus; uint32_t speed_hz; } I2cConfig;
   HalStatus hal_i2c_init(const I2cConfig *cfg);
   bool      hal_i2c_probe(HalI2cBus bus, uint8_t addr7);
   HalStatus hal_i2c_write(HalI2cBus bus, uint8_t addr7, const uint8_t *data, uint16_t len);
   ```
2. **`hal/stm32/hal_i2c_stm32.c`**:
   - pin **PB8 (SCL)** e **PB9 (SDA)** in *alternate function 4*, **open-drain**, con
     pull-up. Per farlo serve una funzione GPIO in più, `hal_gpio_stm32_init_af()`,
     dichiarata in `hal/stm32/hal_gpio_stm32.h`: è un header **privato** della HAL STM32,
     i driver non lo vedono;
   - clock I2C1 = PCLK1 = 16 MHz; `TIMINGR = 0x10320309` per 400 kHz (valore della
     tabella del Reference Manual per I2CCLK = 16 MHz: **non** si calcola a occhio, se
     cambia il clock va ricalcolato con CubeMX);
   - scrittura: attesa di `BUSY = 0`, poi
     `CR2 = (addr7 << 1) | (len << NBYTES_Pos) | AUTOEND | START`, un byte in `TXDR` a ogni
     `TXIS`, fine su `STOPF`; **NACK e timeout** diventano `HAL_ERR_NACK` / `HAL_ERR_TIMEOUT`;
   - `hal_i2c_probe()`: stessa sequenza con 0 byte (solo indirizzo + STOP).
3. **`drivers/ssd1306_driver.h/.c`**: cerca il display a `0x3C` e poi a `0x3D`, invia la
   sequenza di init (fra cui **`0x8D 0x14`, pompa di carica ON**: senza, i moduli a 3.3 V
   restano neri), offre `ssd1306_driver_write_page(page, data[128])`. Comandi con nome
   (`CMD_DISPLAY_ON`, …), nessuna costante magica (📖 §34.4).
4. **`services/font5x7.c`** (tabella `static const`: sta in flash) e **`services/gfx.c`**:
   framebuffer `[8][128]`, `gfx_text()`, `gfx_fill_rect()`, `gfx_bar()`, **clipping** dei
   pixel fuori schermo e `gfx_next_changed_page()`, che confronta il framebuffer con una
   copia di quanto già inviato e restituisce **una** pagina diversa per chiamata.
5. **`app/ui.c`**:
   - ogni 200 ms ridisegna lo schermo in RAM leggendo `blink_app_get_state()`,
     `blink_app_get_interval_ms()`, `blink_app_get_pot_raw()`, `board_reset_reason_str()`;
   - a ogni giro invia al massimo una pagina cambiata;
   - se una scrittura fallisce segna il display come non disponibile e ritenta
     `ssd1306_driver_init()` ogni 2 s;
   - i numeri si formattano a mano (`put_u32()`): `printf` di newlib costa circa 20 KB
     di flash e non è rientrante.
6. **`main.c`**: `ssd1306_driver_init()` fra i driver, ma il suo esito **non** entra in
   `hw_ok`; nel loop `ui_tick(now)` va **dopo** `blink_app_tick(now)` (prima il critico).
7. **Mock e test**: `hal/mock/hal_i2c_mock.c` registra ogni scrittura (indirizzo e byte).
   Test nuovi:
   - `test_gfx.c`: pixel, clipping, glifo del carattere '1', barra al 50 %, solo pagine cambiate;
   - `test_ssd1306.c`: display assente, indirizzo di riserva, sequenza di init (`0xAE` …
     `0x8D 0x14` … `0xAF`), finestra + 129 byte con `0x40` in testa, errori;
   - `test_ui.c`: una sola pagina per giro, nessun invio a schermo fermo, **LED che
     lampeggia anche senza display**, display staccato e ricollegato.

### ✅ Verifica

```bash
ctest --preset host
```

```bash
cmake --build --preset firmware && cmake --build build/firmware --target flash
```

Sul display:

```
LAB4 BLINK V0.6.0
─────────────────────
STATO:  RUN
INTERV: 525 MS
POT:    2048
[██████████          ]
RST: POWER ON
```

Provate anche a: **staccare il display** con la scheda accesa (il LED continua; al
riattacco la schermata torna entro circa 2 s), **premere B1** (`STATO: PAUSA`),
**provocare il blocco** del passo 4 (`RST: WATCHDOG` al riavvio).

### ⚠️ Errori comuni

| Sintomo                                 | Causa probabile                                                     |
|-----------------------------------------|---------------------------------------------------------------------|
| Schermo nero, `ui_display_available()` falso | SDA/SCL invertiti, display alimentato a 5V con logica a 3.3V, indirizzo diverso |
| Schermo nero ma I2C risponde            | manca `0x8D 0x14` (pompa di carica)                                  |
| Immagine specchiata o capovolta         | `0xA0`/`0xA1` (remap segmenti) o `0xC0`/`0xC8` (scansione COM)       |
| Il LED "inciampa" quando cambia lo schermo | si invia tutto lo schermo in un giro solo, invece di una pagina per giro |
| `HAL_ERR_TIMEOUT` su `BUSY`             | mancano i pull-up, oppure SDA è rimasto basso dopo un reset a metà trasferimento |

❓ **Domande**
1. Quanti file **esistenti** avete modificato per aggiungere il display? Quali e perché?
2. Volendo inviare le pagine con il DMA invece che in polling, quali file cambierebbero?
   Quali resterebbero identici?

---

## Riepilogo finale

### Dove è finito ogni problema del passo 0

| Difetto                                  | Soluzione                                                        | Passo |
|------------------------------------------|------------------------------------------------------------------|-------|
| [NO-01] tutto in un file                 | `platform/`, `hal/`, `drivers/`, `services/`, `app/`             | 1, 3  |
| [NO-02] numeri magici e indirizzi        | nomi CMSIS nella HAL, `BlinkRateConfig` con campi nominati       | 1, 3  |
| [NO-03] globali ovunque                  | variabili locali; stato dei moduli `static` nel `.c`             | 2, 3  |
| [NO-04] fault muti                       | fault handler con scatola nera in `.noinit`, `RST: FAULT@pc`     | 4     |
| [NO-05] delay a ciclo vuoto              | SysTick 1 ms, `__WFI()`                                          | 2     |
| [NO-06] clock implicito                  | `hal_system_init()` esplicita e documentata                      | 2     |
| [NO-07] `MODER` sovrascritto             | read-modify-write sui soli 2 bit del pin                          | 2     |
| [NO-08] `while` senza timeout            | timeout su ogni attesa, esiti propagati fino all'app (stato FAULT) | 2, 4 |
| [NO-09] loop bloccante                   | super-loop non bloccante, tempo passato come parametro           | 3     |
| [NO-10] nessun filtro                    | media mobile + deadband in `blink_rate`                          | 3     |
| [NO-11] `ODR ^=` non atomico             | `BSRR`                                                           | 2     |
| [NO-12] nessun watchdog                  | IWDG avviato per ultimo e servito nel loop                       | 4     |

### Architettura finale

```mermaid
flowchart TD
    subgraph APP["Application  (app/)"]
        main["main.c<br/>init + super-loop"]
        blink["blink_app<br/>macchina a stati"]
        ui["ui<br/>schermata OLED"]
    end
    subgraph SVC["Services  (services/) — logica pura"]
        rate["blink_rate"]
        deb["debounce"]
        gfx["gfx + font5x7"]
    end
    subgraph DRV["Drivers  (drivers/)"]
        board["board"]
        led["led_driver"]
        pot["pot_driver"]
        btn["button_driver"]
        oled["ssd1306_driver"]
    end
    subgraph HAL["HAL  (hal/*.h)"]
        hapi["hal_system · hal_timer · hal_gpio · hal_adc · hal_watchdog · hal_i2c"]
    end
    stm["hal/stm32/*.c<br/>(registri, CMSIS)"]
    mock["hal/mock/*.c<br/>(test su PC)"]

    main --> blink & ui & board & led & pot & btn & oled
    blink --> rate & deb & led & pot & btn
    ui --> gfx & oled & board
    board & led & pot & btn & oled --> hapi
    hapi -. firmware .-> stm
    hapi -. test .-> mock
```

Le frecce vanno solo verso il basso (📖 §5.2). Le eccezioni *Application → Drivers*
sono quelle "ammesse con cautela" del 📖 §10.1.

### Checklist di code review (📖 §34.4) applicata al progetto

- [ ] Nessun accesso ai registri fuori da `hal/stm32/` (imposto da CMake: CMSIS è `PRIVATE`)
- [ ] Nessuna variabile globale non `static`
- [ ] Ogni funzione pubblica è dichiarata nel `.h`, ogni funzione privata è `static`
- [ ] Ogni funzione di I/O restituisce un esito (`HalStatus`, `LedStatus`, …)
- [ ] Include guard in ogni `.h`, `#include` minimi
- [ ] Nessuna costante magica
- [ ] Ogni modulo sopra la HAL compila ed è testato con la HAL mock (`ctest --preset host`)

### Esercizi facoltativi

1. **Macchina a stati a tabella** (📖 §26): riscrivete `handle_event()` con una tabella
   `{stato, evento, nuovo stato, azione}`. I test del passo 5 devono passare **senza modifiche**.
2. **Clock a 170 MHz**: PLL da HSI16, boost mode, 4 wait-state. Quali file cambiano?
   (Suggerimento: `hal_system_stm32.c`, i `TIMINGR` di `hal_i2c_stm32.c` e il prescaler del
   clock ADC in `hal_adc_stm32.c`, che a 170 MHz supererebbe il massimo consentito.
   **Nessun file sopra la HAL**: perché?)
3. **I2C con DMA**: `ui_tick()` non deve più aspettare i 3 ms della pagina.
4. **Analisi statica**: `cppcheck --enable=all app services drivers hal` e discussione dei risultati.
5. **Documentazione IEC 62304** (📖 §18.4): dal diagramma qui sopra ricavate la matrice
   delle dipendenze e indicate quali moduli sono *safety-critical* (suggerimento: il
   display no).
