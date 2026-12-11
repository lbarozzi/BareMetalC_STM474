# Lab Modulo 4: dal firmware monolitico all'architettura a livelli (esercitazione guidata)

**Corso:** C / Embedded per El.En. (NobleProg Italia), Modulo 4, *Architettura del firmware in C*
**Scheda:** STM32 Nucleo-G474RE, potenziometro, display OLED 1.3" SH1106 I2C
**Dispensa di riferimento:** *Architettura del firmware embedded in C* (`Guida_Firmware_Embedded_C.docx`)

## Scenario

Vi è stato consegnato un firmware che funziona ma è **scritto tutto in un file**: fa lampeggiare il LED verde della Nucleo con un periodo deciso da un potenziometro. Il prodotto deve evolvere: un pulsante, un display, test automatici, robustezza contro i blocchi. Prima di aggiungere funzioni, va data al codice una struttura a livelli (Application, Services, Drivers, HAL) che permetta di cambiarlo e testarlo senza paura.

## Obiettivi

Al termine di questo laboratorio sarete in grado di:

- separare l'accesso all'hardware in una HAL, usando puntatori a funzione e poi una vtable;
- organizzare un firmware C in moduli e livelli con dipendenze controllate da CMake;
- scrivere un super-loop che non si blocca, con timeout, watchdog e gestione dei fault;
- testare la logica sul PC con *test double*, senza la scheda;
- aggiungere una periferica nuova (display I2C) senza toccare la logica esistente;
- diagnosticare i problemi più comuni di build, flash, I2C e display.

## Configurazione del laboratorio

**Durata stimata:** circa 10 ore e 15 minuti in totale, divisi in tre parti.


| Componente | Collegamento sulla Nucleo |
|---|---|
| Potenziometro 10 kΩ | estremi a **3V3** e **GND**, cursore ad **A0** (PA0) |
| LED | già sulla scheda: **LD2** verde (PA5) |
| Pulsante | già sulla scheda: **B1** blu (PC13), dal passo 17 |
| OLED 1.3" SH1106 128×64 I2C | **VCC→3V3**, **GND→GND**, **SCL→D15** (PB8), **SDA→D14** (PB9), dal passo 19 |

Attenzione: il potenziometro va a **3V3**, mai a 5 V (l'ingresso ADC non tollera 5 V).

Strumenti sul PC (Linux):

```bash
sudo apt install gcc-arm-none-eabi cmake stlink-tools openocd build-essential
```

### Compilare e caricare

**Passi 00–05** (un solo `CMakeLists.txt`, senza preset):

```bash
cmake -S . -B build && cmake --build build --target flash
```

**Dal passo 06** in poi (preset):

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

**Test sul PC** (dal passo 14):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

Se cambiando tag la build dà errori strani, cancellate la cartella di build: `rm -rf build`.


## Come si lavora in questo laboratorio

Ogni esercizio corrisponde a un passo, e ogni passo ha la sua soluzione in un *tag* git (`lab4-step00` … `lab4-step23`).

1. Create il vostro branch di lavoro dal punto di partenza:

```bash
git switch -c mio-lab lab4-step00
```

2. In ogni esercizio scrivete il codice indicato, compilate, provate.

3. Alla fine di ogni esercizio fate un commit: `git commit -am "passo NN"`.

4. Confrontate con la soluzione: `git diff lab4-stepNN`.

**Convenzioni**

- Ogni file è riportato **per intero**: sostituite tutto il contenuto, non cercate di "incollare a pezzi".
- Nei file modificati le **righe evidenziate** sono nuove o cambiate rispetto al passo precedente.
- 📖 §N.M rimanda a un paragrafo della dispensa.
- **[NO-xx]** rimanda ai 12 difetti elencati in fondo al `main.c` di partenza.

# Parte 0: il punto di partenza

## Esercizio 0: preparare l'ambiente e leggere il monolite

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step00`.

Le attività principali di questo esercizio sono:

1. Installare gli strumenti.
2. Creare il progetto di partenza.
3. Compilare e caricare.
4. Leggere il codice e trovare i difetti.

### Attività 1: installare gli strumenti

1. Su Linux (Ubuntu/Debian) installate compilatore, CMake e strumenti di flash:

```bash
sudo apt install gcc-arm-none-eabi cmake stlink-tools openocd build-essential git
```

2. Collegate la Nucleo via USB e verificate che la sonda veda il micro:

```bash
st-info --probe
```

3. L'output deve contenere `chipid: 0x469` (STM32G47x/48x). Se compare `0x000`, vedete la tabella "Risoluzione dei problemi" di questo esercizio.

### Attività 2: creare il progetto di partenza

1. Se avete il repository del corso, create il branch di lavoro: `git switch -c mio-lab lab4-step00`. Tutti i file seguenti sono già presenti: leggeteli.

2. Se partite da una cartella vuota, create questi file:

**File `.gitignore`** (4 righe)

```text
build/
*.user
.vscode/
.cache/
```

**File `CMakeLists.txt`** (57 righe)

```cmake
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

# -O0 obbligatorio: il delay a ciclo vuoto e' "tarato" su questo (vedi [NO-05])
set(CMAKE_C_FLAGS_DEBUG   "-O0 -g3")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_executable(firmware.elf main.c)

target_compile_options(firmware.elf PRIVATE
    ${MCU_FLAGS} -ffreestanding -fno-common -Wall)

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
```

**File `stm32g474re.ld`** (40 righe)

```ld
/* Linker script minimale per STM32G474RE (512K flash, SRAM1+SRAM2 = 96K contigui) */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 96K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .isr_vector : { KEEP(*(.isr_vector)) } > FLASH

    .text : {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    _sidata = LOADADDR(.data);

    .data : {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss : {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM
}
```

**File `main.c`** (150 righe)

```c
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * ============================================================================
 *  ATTENZIONE: QUESTO E' UN ESEMPIO DI COSA *NON* FARE IN UN FIRMWARE.
 *  Funziona, ma e' scritto apposta male. Ogni scelta discutibile e'
 *  marcata con [NO-xx] e spiegata in fondo al file.
 * ============================================================================
 *
 *  Tutto in un unico file: vettori di interrupt, startup, driver, applicazione.  [NO-01]
 *  Nessun CMSIS, nessun HAL/LL, solo indirizzi scritti a mano.                    [NO-02]
 */

#include <stdint.h>

/* ---- "Registri": numeri magici sparsi, nessuna struct, nessun nome sensato [NO-02] ---- */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR   REG(0x4002104C)
#define GPIOA_MODER   REG(0x48000000)
#define GPIOA_ODR     REG(0x48000014)
#define ADC1_ISR      REG(0x50000000)
#define ADC1_CR       REG(0x50000008)
#define ADC1_SMPR1    REG(0x50000014)
#define ADC1_SQR1     REG(0x50000030)
#define ADC1_DR       REG(0x50000040)
#define ADC12_CCR     REG(0x50000308)

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;
int i, j;

/* ---- Startup scritto a mano dentro main.c [NO-01] ---- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void Reset_Handler(void);
void Default_Handler(void) { while (1); }   /* ogni fault -> loop muto, nessuna diagnosi [NO-04] */

__attribute__((section(".isr_vector"), used))
const void *vettori[16] = {
    &_estack,
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler,
};

int main(void);

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    main();
    while (1);
}

/* ---- Delay a ciclo vuoto, "tarato" a occhio [NO-05] ---- */
void aspetta(int ms)
{
    for (i = 0; i < ms; i++)
        for (j = 0; j < 1600; j++)   /* 1600? boh, a 16 MHz con -O0 piu' o meno va [NO-05] */
            __asm__("nop");
}

int main(void)
{
    /* Clock: si resta su HSI16 di default e si spera che vada bene [NO-06] */
    RCC_AHB2ENR |= 1 | (1 << 13);            /* GPIOA + ADC12, bit magici [NO-02] */

    GPIOA_MODER = 0xABFFF7FF;                /* sovrascrive TUTTA la porta per settare PA5 [NO-07] */

    ADC12_CCR |= (1 << 16);                  /* CKMODE = HCLK/1 */
    ADC1_CR &= ~(1u << 29);                  /* esce da deep power down */
    ADC1_CR |= (1 << 28);                    /* abilita regolatore */
    aspetta(1);                              /* "almeno 20us", diamo 1 ms a caso [NO-05] */
    ADC1_CR |= (1u << 31);                   /* calibrazione */
    while (ADC1_CR & (1u << 31));            /* attesa senza timeout [NO-08] */
    ADC1_SMPR1 = 7 << 3;                     /* sampling CH1 al massimo, senza motivo [NO-02] */
    ADC1_SQR1 = 1 << 6;                      /* SQ1 = canale 1 (PA0) */
    ADC1_CR |= 1;                            /* ADEN */
    while (!(ADC1_ISR & 1));                 /* attesa ADRDY senza timeout [NO-08] */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        ADC1_CR |= 4;                        /* ADSTART */
        while (!(ADC1_ISR & 4));             /* attesa EOC senza timeout [NO-08] */
        valore = ADC1_DR;                    /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;           /* 50..2097 ms, formula magica [NO-02] */
        
        GPIOA_ODR ^= (1 << 5);               /* read-modify-write non atomico su ODR [NO-11] */

        aspetta(ritardo);                    /* CPU al 100% per niente [NO-05][NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file.
 *         Niente riuso, niente test, niente separazione delle responsabilita'.
 *         -> startup_xxx.s + system_xxx.c + driver/ + app/.
 *
 * [NO-02] Numeri magici e indirizzi a mano. Illeggibile, non verificabile,
 *         errori silenziosi (un bit sbagliato = periferica che "non va").
 *         -> header CMSIS del device (stm32g474xx.h): ADC1->CR |= ADC_CR_ADEN.
 *
 * [NO-03] Globali ovunque, anche i contatori dei for. Qualsiasi ISR futura
 *         che usa aspetta() corrompe i contatori del main. Non rientrante.
 *
 * [NO-04] Unico Default_Handler per tutti i fault: in caso di HardFault il
 *         LED si ferma e non sai perche'. -> handler dedicati, dump di
 *         CFSR/HFSR/stack frame, reset controllato.
 *
 * [NO-05] Delay a ciclo vuoto: dipende da clock, livello di ottimizzazione,
 *         wait-state della flash, cache/ART. Con -O2 i tempi cambiano
 *         completamente. Blocca la CPU. -> SysTick o un timer hardware.
 *
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo ne' configurare
 *         i wait-state: appena qualcuno alza la frequenza, si rompe tutto.
 *
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 *         Se il valore e' sbagliato puoi disabilitare SWD (PA13/PA14) e
 *         "bloccare" la scheda. -> read-modify-write mirato sui 2 bit di PA5.
 *
 * [NO-08] while() di polling senza timeout: se la periferica non risponde
 *         (clock non abilitato, errore HW) il firmware si blocca per sempre.
 *
 * [NO-09] Super-loop completamente bloccante: durante aspetta() il sistema
 *         non fa nient'altro e non reagisce. Il nuovo valore del potenziometro
 *         viene letto solo dopo fino a ~2 s. -> timer/interrupt o una
 *         macchina a stati non bloccante, eventualmente ADC+DMA.
 *
 * [NO-10] Una sola lettura ADC, senza media/filtro/isteresi: il rumore si
 *         traduce direttamente in jitter del lampeggio.
 *
 * [NO-11] ODR ^= ... e' un read-modify-write: se un'ISR tocca un altro pin
 *         di GPIOA in mezzo, la sua modifica va persa. -> GPIOA->BSRR.
 *
 * [NO-12] Nessun watchdog (IWDG): un blocco in uno dei while() sopra e'
 *         permanente e invisibile.
 *
 *  Altre cose mancanti: nessun controllo di errore, nessuna gestione dei
 *  low-power mode (__WFI), nessuna versione/identificativo del firmware,
 *  nessun assert, nessuna documentazione dei limiti di timing.
 */
```

### Attività 3: compilare e caricare

1. Compilate e caricate:

```bash
cmake -S . -B build && cmake --build build --target flash
```

2. Il LED verde LD2 lampeggia; girando il potenziometro cambia velocità.

### Attività 4: leggere il codice e trovare i difetti

```bash
git checkout lab4-step00
```

Leggete **tutto** `main.c`, compreso il commento finale "PERCHÉ È SBAGLIATO". Funziona: il LED
lampeggia e girando il potenziometro cambia velocità. Eppure contiene quasi tutti i sintomi del
monolite elencati al 📖 §4.1:

- vettori, startup, accesso ai registri e logica nello stesso file;
- indirizzi e numeri "magici";
- variabili globali usate anche per i contatori dei `for`.

**Domanda di apertura:** come si porta questo codice su un'altra MCU? E come lo si testa senza la
scheda? (📖 §1.1, §4.2)

**Risultato:** il firmware di partenza è compilato, caricato e funzionante, e conoscete i suoi difetti.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `arm-none-eabi-gcc: command not found` | Toolchain non installata o non nel PATH | `sudo apt install gcc-arm-none-eabi`, poi aprite un nuovo terminale |
| `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode` durante il flash | La sonda ST-LINK è bloccata, o il micro dorme e la sonda non lo aggancia | Staccate e riattaccate l'USB (porta del PC, non un hub), poi `st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000` |
| `st-info --probe` riporta `chipid: 0x000` | La sonda risponde ma non vede il micro | Tenete premuto RESET (pulsante nero) mentre lanciate il comando; controllate i ponticelli CN4 della ST-LINK |
| Il LED non lampeggia | Firmware non caricato, o scheda diversa dalla Nucleo-G474RE | Rilanciate il flash e leggete l'ultima riga: deve dire `Flash written and verified!` |
| Il potenziometro non cambia nulla | Cursore non collegato ad A0, o estremi non alimentati | Controllate: estremi a 3V3 e GND, cursore ad A0. Mai a 5 V |

# Parte 1: struttura e livelli (Sessione 1)

## Esercizio 1: la lettura di A0 va nella HAL, tramite un puntatore a funzione

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step01`.

**Scenario e riferimenti alla dispensa**

- 📖 §9.1–9.2: la HAL è lo strato che isola l'hardware, e ogni accesso ai registri deve stare lì.
- 📖 §11.1–11.2: un modulo è un `.h` (cosa fa) più un `.c` (come lo fa).
- 📖 §13 (introduzione): i puntatori a funzione sono il modo in cui il C simula le interfacce. Qui
  ne usiamo uno solo; al passo 13 li raccoglieremo in una struct.

**Cosa farete**

- Nuova cartella `hal/`, con `hal_adc.h` (interfaccia) e `hal_adc.c` (implementazione). Il codice
  dell'ADC è **spostato** da `main.c` così com'è, difetti compresi.
- In `main.c` il loop non chiama più l'ADC direttamente: chiama `read_analog_value()`, un
  **puntatore a funzione** che l'init imposta:

```c
static uint16_t (*read_analog_value)(void);
...
read_analog_value = hal_adc_read_an0;     /* nell'init */
...
valore = read_analog_value();             /* nel loop */
```

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `hal/hal_adc.h` (18 righe) con questo contenuto:

```c
/*
 * hal_adc.h -- lettura dell'ingresso analogico.
 * Livello: HAL (guida par. 9).
 *
 * PASSO 01: interfaccia minima, sa leggere solo A0 (PA0 = ADC1_IN1).
 */
#ifndef HAL_ADC_H
#define HAL_ADC_H

#include <stdint.h>

/** Accende, calibra e abilita l'ADC1 sul canale di A0. */
void hal_adc_init(void);

/** Esegue una conversione di A0 e restituisce il valore a 12 bit (0..4095). */
uint16_t hal_adc_read_an0(void);

#endif /* HAL_ADC_H */
```

2. **Create** il file `hal/hal_adc.c` (50 righe) con questo contenuto:

```c
/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 01: e' lo stesso codice che stava in main.c, solo SPOSTATO qui.
 * Restano i difetti [NO-xx]: li correggeremo nei prossimi passi,
 * ma ora sappiamo DOVE correggerli: in un solo file.
 */
#include "hal_adc.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR   REG(0x4002104C)
#define ADC1_ISR      REG(0x50000000)
#define ADC1_CR       REG(0x50000008)
#define ADC1_SMPR1    REG(0x50000014)
#define ADC1_SQR1     REG(0x50000030)
#define ADC1_DR       REG(0x50000040)
#define ADC12_CCR     REG(0x50000308)

/* Attesa per l'avvio del regolatore (>= 20 us): ciclo vuoto [NO-05] (passo 03) */
static void wait_regulator(void)
{
    for (volatile uint32_t n = 0; n < 1600u; n++) {
    }
}

void hal_adc_init(void)
{
    RCC_AHB2ENR |= (1 << 13);                /* clock ADC12 */

    ADC12_CCR |= (1 << 16);                  /* CKMODE = HCLK/1 */
    ADC1_CR &= ~(1u << 29);                  /* esce da deep power down */
    ADC1_CR |= (1 << 28);                    /* abilita regolatore */
    wait_regulator();
    ADC1_CR |= (1u << 31);                   /* calibrazione */
    while (ADC1_CR & (1u << 31));            /* attesa senza timeout [NO-08] */
    ADC1_SMPR1 = 7 << 3;                     /* sampling CH1 */
    ADC1_SQR1 = 1 << 6;                      /* SQ1 = canale 1 (PA0) */
    ADC1_CR |= 1;                            /* ADEN */
    while (!(ADC1_ISR & 1));                 /* attesa ADRDY senza timeout [NO-08] */
}

uint16_t hal_adc_read_an0(void)
{
    ADC1_CR |= 4;                            /* ADSTART */
    while (!(ADC1_ISR & 4));                 /* attesa EOC senza timeout [NO-08] */
    return (uint16_t)ADC1_DR;
}
```

3. **Sostituite tutto il contenuto** di `main.c` con il seguente. Le 27 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4-8,10,14,27-29,67,71-72,76,78-79,92-96,98-103
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 esce da main.c e va nella HAL (hal/hal_adc.c).
 *   Il loop non chiama hal_adc_read_an0() direttamente: chiama un PUNTATORE
 *   A FUNZIONE, read_analog_value, che viene impostato nell'inizializzazione.
 *   Cambiando una sola riga dell'init si cambia la sorgente del valore,
 *   senza toccare il loop.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_adc.h"

/* ---- "Registri": numeri magici sparsi, nessuna struct, nessun nome sensato [NO-02] ---- */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR   REG(0x4002104C)
#define GPIOA_MODER   REG(0x48000000)
#define GPIOA_ODR     REG(0x48000014)

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;
int i, j;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- Startup scritto a mano dentro main.c [NO-01] ---- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void Reset_Handler(void);
void Default_Handler(void) { while (1); }   /* ogni fault -> loop muto, nessuna diagnosi [NO-04] */

__attribute__((section(".isr_vector"), used))
const void *vettori[16] = {
    &_estack,
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler,
};

int main(void);

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    main();
    while (1);
}

/* ---- Delay a ciclo vuoto, "tarato" a occhio [NO-05] ---- */
void aspetta(int ms)
{
    for (i = 0; i < ms; i++)
        for (j = 0; j < 1600; j++)   /* 1600? boh, a 16 MHz con -O0 piu' o meno va [NO-05] */
            __asm__("nop");
}

int main(void)
{
    /* Clock: si resta su HSI16 di default e si spera che vada bene [NO-06] */
    RCC_AHB2ENR |= 1;                        /* GPIOA (il clock dell'ADC ora lo accende la HAL) */

    GPIOA_MODER = 0xABFFF7FF;                /* sovrascrive TUTTA la porta per settare PA5 [NO-07] */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        valore = read_analog_value();        /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;          /* 150..2197 ms, formula magica [NO-02] */

        GPIOA_ODR ^= (1 << 5);               /* read-modify-write non atomico su ODR [NO-11] */

        aspetta(ritardo);                    /* CPU al 100% per niente [NO-05][NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file.
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for.
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

4. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 6 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=23-28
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

# -O0 obbligatorio: il delay a ciclo vuoto e' "tarato" su questo (vedi [NO-05])
set(CMAKE_C_FLAGS_DEBUG   "-O0 -g3")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_executable(firmware.elf
    main.c
    hal/hal_adc.c)

# La cartella hal/ contiene le interfacce (hal_*.h) usate da main.c
target_include_directories(firmware.elf PRIVATE ${CMAKE_SOURCE_DIR}/hal)

target_compile_options(firmware.elf PRIVATE
    ${MCU_FLAGS} -ffreestanding -fno-common -Wall)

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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake -S . -B build && cmake --build build --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Caricate il firmware: si comporta **esattamente** come il passo 00.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step01 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step01 -- .`, poi `git commit -am "passo 01"`.

**Risultato:** Il comportamento non cambia, ma ora la lettura sta in un posto preciso. I
difetti [NO-05] e [NO-08] sono ancora lì, ma da adesso si correggono in **un solo file**.

### Attività facoltativa

**Esercizio.** In `main.c` scrivete una funzione finta e usatela al posto di quella vera:

```c
static uint16_t pot_finto(void) { return 4095; }
...
read_analog_value = pot_finto;
```

Ricaricate: il LED lampeggia lento qualunque sia la posizione del potenziometro. Avete cambiato la
sorgente del dato **senza toccare il loop**: è l'idea su cui si basano i test dei passi successivi.
Ripristinate poi `hal_adc_read_an0`.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `undefined reference to 'hal_adc_read_an0'` | `hal/hal_adc.c` non è nella build | Aggiungetelo a `add_executable` in `CMakeLists.txt` |
| `fatal error: hal_adc.h: No such file or directory` | Manca il percorso degli include | `target_include_directories(... hal)` in `CMakeLists.txt` |
| Warning `assignment to ... from incompatible pointer type` | La firma della funzione non coincide con quella del puntatore | Il puntatore è `uint16_t (*)(void)`: la funzione deve restituire `uint16_t` e non avere parametri |
| Il LED lampeggia sempre lento | È rimasto il puntatore alla funzione finta dell'esercizio | Rimettete `read_analog_value = hal_adc_read_an0;` |

## Esercizio 2: lo stesso per l'uscita, e la HAL corregge due difetti

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step02`.

**Scenario e riferimenti alla dispensa**

- 📖 §20.1–20.2: è l'esempio di HAL GPIO della dispensa, con la stessa codifica dei pin.
- 📖 §19.1, principio 4: i nomi descrivono l'azione (`hal_gpio_write`), non il registro.
- Dentro la HAL, e senza che `main.c` se ne accorga, si correggono due difetti:
  - **[NO-07]**: `MODER` viene modificato solo nei 2 bit del pin (prima veniva sovrascritto tutto
    il registro della porta);
  - **[NO-11]**: l'uscita si scrive con `BSRR`, in modo atomico, invece di `ODR ^= …`
    (read-modify-write, che un interrupt può corrompere).

**Cosa farete**

- Nuovo modulo `hal/hal_gpio.h` / `.c`:
  - `hal_gpio_init_output(pin)`;
  - `hal_gpio_write(pin, stato)`.
- Un pin si indica con un numero `0xPPNN` (porta, numero): `0x0105` = PA5.
- In `main.c` c'è il puntatore `set_output_pin`, impostato a `hal_gpio_write`.
- `main.c` non contiene più **nessun** registro GPIO.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `hal/hal_gpio.h` (26 righe) con questo contenuto:

```c
/*
 * hal_gpio.h -- uscite digitali.
 * Livello: HAL (guida par. 9.3 e 20.1).
 *
 * PASSO 02: un pin si identifica con un numero 0xPPNN
 *           (PP = porta: 01 = A, 02 = B, 03 = C; NN = numero del pin),
 *           come nell'esempio della guida al par. 20.1.
 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>

typedef enum { GPIO_PIN_LOW = 0, GPIO_PIN_HIGH } GpioState;
typedef uint16_t GpioPin;

/* Pin usati dalla scheda */
#define PIN_STATUS_LED   0x0105u   /* Port A, Pin 5: LD2 verde della Nucleo */

/** Configura il pin come uscita push-pull (abilita anche il clock della porta). */
void hal_gpio_init_output(GpioPin pin);

/** Porta l'uscita a livello alto o basso. */
void hal_gpio_write(GpioPin pin, GpioState state);

#endif /* HAL_GPIO_H */
```

2. **Create** il file `hal/hal_gpio.c` (48 righe) con questo contenuto:

```c
/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: oltre a spostare il codice, qui correggiamo due difetti,
 * e main.c non se ne accorge nemmeno:
 *   [NO-07] MODER: si modificano solo i 2 bit del pin, non tutta la porta
 *   [NO-11] uscita scritta con BSRR (atomico) invece di ODR ^= (read-modify-write)
 */
#include "hal_gpio.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR     REG(0x4002104C)
#define GPIO_MODER(b)   REG((b) + 0x00u)
#define GPIO_OTYPER(b)  REG((b) + 0x04u)
#define GPIO_BSRR(b)    REG((b) + 0x18u)

#define MODER_OUTPUT    1u      /* valore a 2 bit: 01 = uscita */

/* Indirizzo base della porta: indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC */
static const uint32_t port_base[4] = { 0u, 0x48000000u, 0x48000400u, 0x48000800u };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

void hal_gpio_init_output(GpioPin pin)
{
    uint32_t base  = port_base[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    RCC_AHB2ENR |= (1u << (pin_port(pin) - 1u));            /* clock della porta */

    GPIO_OTYPER(base) &= ~(1u << pin_num(pin));             /* push-pull */
    GPIO_MODER(base) = (GPIO_MODER(base) & ~(3u << shift))  /* azzera SOLO i 2 bit del pin... */
                     | (MODER_OUTPUT << shift);             /* ...e li imposta a "uscita" [NO-07] */
}

void hal_gpio_write(GpioPin pin, GpioState state)
{
    uint32_t base = port_base[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);

    /* BSRR: i 16 bit bassi accendono, quelli alti spengono. Una sola scrittura,
       nessuna lettura: gli altri pin della porta non vengono toccati [NO-11] */
    GPIO_BSRR(base) = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
}
```

3. **Sostituite tutto il contenuto** di `main.c` con il seguente. Le 14 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4-7,14,23-25,63-64,68-69,77-78
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 *   main.c non contiene piu' nessun registro GPIO.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_adc.h"
#include "hal_gpio.h"

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;
int i, j;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

/* ---- Startup scritto a mano dentro main.c [NO-01] ---- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void Reset_Handler(void);
void Default_Handler(void) { while (1); }   /* ogni fault -> loop muto, nessuna diagnosi [NO-04] */

__attribute__((section(".isr_vector"), used))
const void *vettori[16] = {
    &_estack,
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler, Default_Handler,
};

int main(void);

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    main();
    while (1);
}

/* ---- Delay a ciclo vuoto, "tarato" a occhio [NO-05] ---- */
void aspetta(int ms)
{
    for (i = 0; i < ms; i++)
        for (j = 0; j < 1600; j++)   /* 1600? boh, a 16 MHz con -O0 piu' o meno va [NO-05] */
            __asm__("nop");
}

int main(void)
{
    /* Clock: si resta su HSI16 di default e si spera che vada bene [NO-06] */
    hal_gpio_init_output(PIN_STATUS_LED);    /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        valore = read_analog_value();        /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;          /* 150..2197 ms, formula magica [NO-02] */

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        aspetta(ritardo);                    /* CPU al 100% per niente [NO-05][NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file.
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for.
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

4. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=25-26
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

# -O0 obbligatorio: il delay a ciclo vuoto e' "tarato" su questo (vedi [NO-05])
set(CMAKE_C_FLAGS_DEBUG   "-O0 -g3")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

add_executable(firmware.elf
    main.c
    hal/hal_adc.c
    hal/hal_gpio.c)

# La cartella hal/ contiene le interfacce (hal_*.h) usate da main.c
target_include_directories(firmware.elf PRIVATE ${CMAKE_SOURCE_DIR}/hal)

target_compile_options(firmware.elf PRIVATE
    ${MCU_FLAGS} -ffreestanding -fno-common -Wall)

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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake -S . -B build && cmake --build build --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Il comportamento non cambia.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step02 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step02 -- .`, poi `git commit -am "passo 02"`.

**Risultato:** Abbiamo corretto due bug senza toccare la logica dell'applicazione. Lo stato
del LED ora lo ricorda `main` (variabile `led`), non il registro `ODR`.

### Attività facoltativa

**Esercizio.** Collegate un LED esterno (con una resistenza da 330 Ω) a **D12 = PA6** e
aggiungete:

```c
hal_gpio_init_output(0x0106);
```

Con il codice del passo 00 avreste dovuto ricalcolare a mano il valore `0xABFFF7FF`. Ora è una
riga.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il LED non si accende più | Codice del pin sbagliato | PA5 = porta 1, pin 5 = `0x0105` |
| Si spengono altri pin della porta A | Maschera di `MODER` sbagliata | Va cancellata solo la coppia di bit del pin: `~(3u << (2u * pin))` |
| `implicit declaration of function 'hal_gpio_write'` | Manca l'include | `#include "hal_gpio.h"` in `main.c` |

## Esercizio 3: il tempo lo misura il SysTick

**Durata stimata:** 25 minuti. **Tag della soluzione:** `lab4-step03`.

**Scenario e riferimenti alla dispensa**

- **[NO-05]**: un ritardo a ciclo vuoto dipende dal clock e dal livello di ottimizzazione.
- 📖 §3.2 e §2.2: il firmware deve essere **deterministico** nel tempo.
- 📖 §9.3: `hal_timer` è una delle API tipiche della HAL.

**Cosa farete**

- Nuovo modulo `hal/hal_timer.h` / `.c`:
  - interrupt **SysTick** ogni 1 ms;
  - `hal_timer_get_ms()`;
  - `hal_timer_delay_ms()`, che durante l'attesa mette in sleep la CPU con l'istruzione `WFI`.
- In `main.c` c'è il puntatore `delay_ms`, e spariscono `aspetta()` e i contatori globali `i`, `j`.
- Nella tabella dei vettori, la posizione 15 ora è `SysTick_Handler`.
- La build di debug passa da `-O0` a `-Og`.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `hal/hal_adc.c` con il seguente. Le 4 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4-5,12,32
/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 *
 * Richiede hal_timer_init() gia' eseguita (usa hal_timer_delay_ms).
 *
 * PASSO 01: e' lo stesso codice che stava in main.c, solo SPOSTATO qui.
 * Restano i difetti [NO-xx]: li correggeremo nei prossimi passi,
 * ma ora sappiamo DOVE correggerli: in un solo file.
 */
#include "hal_adc.h"
#include "hal_timer.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_AHB2ENR   REG(0x4002104C)
#define ADC1_ISR      REG(0x50000000)
#define ADC1_CR       REG(0x50000008)
#define ADC1_SMPR1    REG(0x50000014)
#define ADC1_SQR1     REG(0x50000030)
#define ADC1_DR       REG(0x50000040)
#define ADC12_CCR     REG(0x50000308)

void hal_adc_init(void)
{
    RCC_AHB2ENR |= (1 << 13);                /* clock ADC12 */

    ADC12_CCR |= (1 << 16);                  /* CKMODE = HCLK/1 */
    ADC1_CR &= ~(1u << 29);                  /* esce da deep power down */
    ADC1_CR |= (1 << 28);                    /* abilita regolatore */
    hal_timer_delay_ms(1);                   /* PASSO 03: >= 20 us per il regolatore, ora misurati davvero */
    ADC1_CR |= (1u << 31);                   /* calibrazione */
    while (ADC1_CR & (1u << 31));            /* attesa senza timeout [NO-08] */
    ADC1_SMPR1 = 7 << 3;                     /* sampling CH1 */
    ADC1_SQR1 = 1 << 6;                      /* SQ1 = canale 1 (PA0) */
    ADC1_CR |= 1;                            /* ADEN */
    while (!(ADC1_ISR & 1));                 /* attesa ADRDY senza timeout [NO-08] */
}

uint16_t hal_adc_read_an0(void)
{
    ADC1_CR |= 4;                            /* ADSTART */
    while (!(ADC1_ISR & 4));                 /* attesa EOC senza timeout [NO-08] */
    return (uint16_t)ADC1_DR;
}
```

2. **Create** il file `hal/hal_timer.h` (26 righe) con questo contenuto:

```c
/*
 * hal_timer.h -- base dei tempi: un tick ogni millisecondo.
 * Livello: HAL (guida par. 9.3).
 *
 * PASSO 03: sostituisce il delay a ciclo vuoto [NO-05]. Il tempo lo misura
 * una periferica hardware (SysTick), quindi non dipende piu' dal livello
 * di ottimizzazione del compilatore.
 */
#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>

/** Avvia il tick da 1 ms. */
void hal_timer_init(void);

/** Millisecondi trascorsi dal boot. */
uint32_t hal_timer_get_ms(void);

/** Attesa di `ms` millisecondi; la CPU dorme invece di girare a vuoto. */
void hal_timer_delay_ms(uint32_t ms);

/** Interrupt del SysTick: il suo indirizzo va nella tabella dei vettori. */
void SysTick_Handler(void);

#endif /* HAL_TIMER_H */
```

3. **Create** il file `hal/hal_timer.c` (49 righe) con questo contenuto:

```c
/*
 * hal_timer.c -- implementazione di hal_timer.h con il SysTick del Cortex-M4.
 * Livello: HAL.
 */
#include "hal_timer.h"

/* Registri del SysTick: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define SYST_CSR   REG(0xE000E010)   /* controllo e stato */
#define SYST_RVR   REG(0xE000E014)   /* valore di ricarica */
#define SYST_CVR   REG(0xE000E018)   /* valore corrente */

#define SYST_CSR_ENABLE     (1u << 0)
#define SYST_CSR_TICKINT    (1u << 1)   /* genera l'interrupt a ogni giro */
#define SYST_CSR_CLKSOURCE  (1u << 2)   /* clock = clock del core */

/* Il core gira a 16 MHz (HSI16 di default): 16000 cicli = 1 ms.
   Valore ancora "supposto" [NO-06]: al passo 04 arrivera' da hal_system. */
#define TICKS_PER_MS  16000u

/* volatile: scritta nell'interrupt, letta nel programma principale */
static volatile uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

void hal_timer_init(void)
{
    ms_ticks = 0u;
    SYST_RVR = TICKS_PER_MS - 1u;    /* conta da 15999 a 0: 16000 cicli */
    SYST_CVR = 0u;
    SYST_CSR = SYST_CSR_CLKSOURCE | SYST_CSR_TICKINT | SYST_CSR_ENABLE;
}

uint32_t hal_timer_get_ms(void)
{
    return ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) {
        __asm__ volatile ("wfi");    /* Wait For Interrupt: dorme fino al prossimo tick */
    }
}
```

4. **Sostituite tutto il contenuto** di `main.c` con il seguente. Le 12 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=7-8,16,27-29,42-43,60-62,80
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- Startup scritto a mano dentro main.c [NO-01] ---- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void Reset_Handler(void);
void Default_Handler(void) { while (1); }   /* ogni fault -> loop muto, nessuna diagnosi [NO-04] */

__attribute__((section(".isr_vector"), used))
const void *vettori[16] = {
    &_estack,
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler,
    SysTick_Handler,                         /* PASSO 03: vettore 15 = interrupt del SysTick */
};

int main(void);

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    main();
    while (1);
}

int main(void)
{
    /* Clock: si resta su HSI16 di default e si spera che vada bene [NO-06] */
    hal_timer_init();                        /* PASSO 03: per primo, l'ADC lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    hal_gpio_init_output(PIN_STATUS_LED);    /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        valore = read_analog_value();        /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;          /* 150..2197 ms, formula magica [NO-02] */

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms((uint32_t)ritardo);         /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file.
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for.
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

5. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 4 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=17-18,26-27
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

add_executable(firmware.elf
    main.c
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c)

# La cartella hal/ contiene le interfacce (hal_*.h) usate da main.c
target_include_directories(firmware.elf PRIVATE ${CMAKE_SOURCE_DIR}/hal)

target_compile_options(firmware.elf PRIVATE
    ${MCU_FLAGS} -ffreestanding -fno-common -Wall)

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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake -S . -B build && cmake --build build --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Il LED lampeggia come prima.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step03 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step03 -- .`, poi `git commit -am "passo 03"`.

**Risultato:** Fate questo confronto, che è il vero vantaggio del passo.

1. Compilate il **passo 00** in Release, cioè con ottimizzazione alta:

   ```bash
   git checkout lab4-step00
   cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release
   cmake --build build-rel --target flash
   ```

   Il LED lampeggia **molto più veloce**: il ciclo vuoto è stato ottimizzato.

2. Fate lo stesso con il **passo 03**: la velocità **non cambia**.

### Attività facoltativa

**Esercizio.** Con il debugger, mettete un breakpoint in `SysTick_Handler` e verificate che
`ms_ticks` aumenti di 1 a ogni stop.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il LED resta acceso o spento per sempre | `SysTick_Handler` scritto male: l'interrupt finisce nell'handler di default, che è un ciclo infinito | Il nome deve essere esattamente `SysTick_Handler` (confrontatelo con la tabella vettori) |
| Il periodo è doppio o metà di quello atteso | Il SysTick è caricato con una frequenza sbagliata | Il clock è 16 MHz: `SYST_RVR = TICKS_PER_MS - 1` con `TICKS_PER_MS = 16000` dà 1 ms |
| Il LED lampeggia diverso dal passo 00 anche senza toccare il potenziometro | La build è passata da Release a `-Og` | È atteso: è proprio ciò che il passo dimostra |

## Esercizio 4: il clock si dichiara, non si spera

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step04`.

**Scenario e riferimenti alla dispensa**

- **[NO-06]**: prima il clock era quello di default, senza che il codice lo dicesse.
- 📖 §29.1, fase 1: la sequenza di inizializzazione comincia dalla HAL, e il clock è la prima cosa.
- **Una sola fonte di verità:** chi ha bisogno della frequenza la chiede a `hal_system`.

**Cosa farete**

- Nuovo modulo `hal/hal_system.h` / `.c`. `hal_system_init()` configura esplicitamente:
  - HSI16 come sorgente del clock;
  - prescaler a 1;
  - 0 wait-state di flash.
- `hal_system_clock_hz()` restituisce la frequenza scelta.
- `hal_timer` calcola il millisecondo da `hal_system_clock_hz()`, non più da un "16000" scritto a
  mano.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `hal/hal_system.h` (22 righe) con questo contenuto:

```c
/*
 * hal_system.h -- configurazione del clock di sistema.
 * Livello: HAL (guida par. 9.3, hal_system.h).
 *
 * PASSO 04: il clock non e' piu' "quello di default, speriamo" [NO-06]:
 * e' scelto e scritto qui, e chi ne ha bisogno lo chiede a questo modulo.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>

/** Frequenza scelta per il core: HSI16, nessun PLL. */
#define HAL_SYSTEM_CLOCK_HZ  16000000u

/** Configura il clock: HSI16 come sorgente, prescaler a 1, 0 wait-state di flash. */
void hal_system_init(void);

/** Frequenza del core in Hz (usata dal timer per calcolare il millisecondo). */
uint32_t hal_system_clock_hz(void);

#endif /* HAL_SYSTEM_H */
```

2. **Create** il file `hal/hal_system.c` (50 righe) con questo contenuto:

```c
/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 */
#include "hal_system.h"

/* Registri: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define RCC_CR      REG(0x40021000)
#define RCC_CFGR    REG(0x40021008)
#define FLASH_ACR   REG(0x40022000)

#define RCC_CR_HSION        (1u << 8)
#define RCC_CR_HSIRDY       (1u << 10)
#define RCC_CFGR_SW_MASK    (3u << 0)     /* sorgente del clock di sistema */
#define RCC_CFGR_SW_HSI     (1u << 0)
#define RCC_CFGR_SWS_MASK   (3u << 2)     /* sorgente effettivamente in uso */
#define RCC_CFGR_SWS_HSI    (1u << 2)
#define RCC_CFGR_PRESCALERS ((0xFu << 4) | (7u << 8) | (7u << 11))   /* HPRE, PPRE1, PPRE2 */
#define FLASH_ACR_LATENCY   (0xFu << 0)
#define FLASH_ACR_CACHES    ((1u << 8) | (1u << 9) | (1u << 10))     /* prefetch, I-cache, D-cache */

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

void hal_system_init(void)
{
    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC_CR |= RCC_CR_HSION;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && !(RCC_CR & RCC_CR_HSIRDY); n++) {
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (Reference Manual RM0440).
          Da impostare PRIMA di alzare la frequenza, se un giorno la alzeremo. */
    FLASH_ACR = (FLASH_ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_CACHES;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC_CFGR &= ~RCC_CFGR_PRESCALERS;

    /* 4. Clock di sistema = HSI16, e verifica che il cambio sia avvenuto */
    RCC_CFGR = (RCC_CFGR & ~RCC_CFGR_SW_MASK) | RCC_CFGR_SW_HSI;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && (RCC_CFGR & RCC_CFGR_SWS_MASK) != RCC_CFGR_SWS_HSI; n++) {
    }
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}
```

3. **Sostituite tutto il contenuto** di `hal/hal_timer.c` con il seguente. Le 4 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4,7,31-32
/*
 * hal_timer.c -- implementazione di hal_timer.h con il SysTick del Cortex-M4.
 * Livello: HAL.
 * Richiede hal_system_init() gia' eseguita.
 */
#include "hal_timer.h"
#include "hal_system.h"

/* Registri del SysTick: ancora indirizzi scritti a mano [NO-02] (passo 05) */
#define REG(addr) (*(volatile uint32_t *)(addr))

#define SYST_CSR   REG(0xE000E010)   /* controllo e stato */
#define SYST_RVR   REG(0xE000E014)   /* valore di ricarica */
#define SYST_CVR   REG(0xE000E018)   /* valore corrente */

#define SYST_CSR_ENABLE     (1u << 0)
#define SYST_CSR_TICKINT    (1u << 1)   /* genera l'interrupt a ogni giro */
#define SYST_CSR_CLKSOURCE  (1u << 2)   /* clock = clock del core */

/* volatile: scritta nell'interrupt, letta nel programma principale */
static volatile uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

void hal_timer_init(void)
{
    ms_ticks = 0u;
    /* PASSO 04: la frequenza la dice hal_system, non un numero scritto qui */
    SYST_RVR = (hal_system_clock_hz() / 1000u) - 1u;   /* a 16 MHz: da 15999 a 0 = 1 ms */
    SYST_CVR = 0u;
    SYST_CSR = SYST_CSR_CLKSOURCE | SYST_CSR_TICKINT | SYST_CSR_ENABLE;
}

uint32_t hal_timer_get_ms(void)
{
    return ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) {
        __asm__ volatile ("wfi");    /* Wait For Interrupt: dorme fino al prossimo tick */
    }
}
```

4. **Sostituite tutto il contenuto** di `main.c` con il seguente. Le 5 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=9,15,61-63
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- Startup scritto a mano dentro main.c [NO-01] ---- */
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
void Reset_Handler(void);
void Default_Handler(void) { while (1); }   /* ogni fault -> loop muto, nessuna diagnosi [NO-04] */

__attribute__((section(".isr_vector"), used))
const void *vettori[16] = {
    &_estack,
    Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0,
    Default_Handler, Default_Handler, 0, Default_Handler,
    SysTick_Handler,                         /* PASSO 03: vettore 15 = interrupt del SysTick */
};

int main(void);

void Reset_Handler(void)
{
    uint32_t *s = &_sidata, *d = &_sdata;
    while (d < &_edata) *d++ = *s++;
    for (d = &_sbss; d < &_ebss; ) *d++ = 0;
    main();
    while (1);
}

int main(void)
{
    hal_system_init();                       /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    hal_timer_init();                        /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    hal_gpio_init_output(PIN_STATUS_LED);    /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        valore = read_analog_value();        /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;          /* 150..2197 ms, formula magica [NO-02] */

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms((uint32_t)ritardo);         /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file.
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for.
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

5. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=27-28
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

add_executable(firmware.elf
    main.c
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)

# La cartella hal/ contiene le interfacce (hal_*.h) usate da main.c
target_include_directories(firmware.elf PRIVATE ${CMAKE_SOURCE_DIR}/hal)

target_compile_options(firmware.elf PRIVATE
    ${MCU_FLAGS} -ffreestanding -fno-common -Wall)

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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake -S . -B build && cmake --build build --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Nessuna differenza visibile: è un passo di "chiarezza".

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step04 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step04 -- .`, poi `git commit -am "passo 04"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Attività facoltativa

**Esercizio.** In `hal_system.h` cambiate `HAL_SYSTEM_CLOCK_HZ` in `8000000u` (un valore
**sbagliato**: il clock reale resta 16 MHz) e ricaricate. Il LED lampeggia il doppio più veloce,
perché il "millisecondo" del SysTick è diventato mezzo millisecondo. Un solo numero sbagliato, in un
solo posto: e si trova subito. Ripristinate il valore.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il LED lampeggia due volte più veloce o più lento | `HAL_SYSTEM_CLOCK_HZ` non corrisponde al clock reale | Deve valere 16000000 (HSI16, prescaler 1) |
| La scheda si blocca all'avvio | Il ciclo che aspetta `HSIRDY` non termina | Controllate il bit testato; dal passo 08 ogni attesa avrà un timeout |

## Esercizio 5: i registri prendono un nome (CMSIS), ma solo dentro la HAL

**Durata stimata:** 25 minuti. **Tag della soluzione:** `lab4-step05`.

**Scenario e riferimenti alla dispensa**

- **[NO-02]**: niente più indirizzi scritti a mano.
- 📖 §19.1, principi 1 e 3: la HAL è uno strato sottile, con un'API stabile; cambia
  l'implementazione, non l'interfaccia.
- 📖 §10.3 e §16.1: le regole di dipendenza si fanno rispettare con gli include path. Qui lo fa
  CMake con `PRIVATE`.
- 📖 §18.4: il codice di terze parti (SOUP) va documentato: vedete `third_party/cmsis/README.md`.

**Cosa farete**

- `third_party/cmsis/`: header standard ARM (core Cortex-M4) e ST (STM32G474), copiati nel
  progetto.
- Tutti i file `hal/*.c` usano i nomi CMSIS: `RCC->AHB2ENR`, `ADC1->CR`, `ADC_CR_ADCAL`,
  `GPIOA->BSRR`, `SysTick_Config()`, `__WFI()`.
- In `CMakeLists.txt` la HAL diventa una **libreria**, e gli header CMSIS sono `PRIVATE`: li vede
  solo lei.
- **`main.c` non cambia di una riga.**

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **File di terze parti.** Copiate la cartella `third_party/cmsis` dal repository del corso: `git checkout lab4-step05 -- third_party`. Sono file di ARM e di ST che **non si modificano** (header CMSIS 5 Core e `cmsis_device_g4` v1.2.x di STMicroelectronics, licenza Apache-2.0): il loro contenuto non è riportato qui. Il file `third_party/cmsis/README.md` ne annota origine e versione, come richiesto per il software SOUP (📖 §18.4).

2. **Sostituite tutto il contenuto** di `hal/hal_adc.c` con il seguente. Le 19 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=6-7,11,13-14,18,20-29,34-36
/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 * Richiede hal_timer_init() gia' eseguita (usa hal_timer_delay_ms).
 *
 * PASSO 05: registri e bit con i nomi CMSIS (stm32g4xx.h) invece degli
 * indirizzi scritti a mano [NO-02]. main.c non cambia di una riga.
 */
#include "hal_adc.h"
#include "hal_timer.h"
#include "stm32g4xx.h"

#define ADC_CH_AN0             1u   /* PA0 = ADC1_IN1 (datasheet, tabella dei pin) */
#define ADC_SAMPLE_640_CYCLES  7u   /* campionamento lungo: il potenziometro ha impedenza alta */

void hal_adc_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;

    ADC12_COMMON->CCR |= ADC_CCR_CKMODE_0;   /* CKMODE = 01: clock sincrono HCLK/1 */
    ADC1->CR &= ~ADC_CR_DEEPPWD;             /* esce da deep power down */
    ADC1->CR |= ADC_CR_ADVREGEN;             /* abilita il regolatore interno */
    hal_timer_delay_ms(1);                   /* >= 20 us per il regolatore */
    ADC1->CR |= ADC_CR_ADCAL;                /* calibrazione */
    while (ADC1->CR & ADC_CR_ADCAL);         /* attesa senza timeout [NO-08] (passo 08) */
    ADC1->SMPR1 = ADC_SAMPLE_640_CYCLES << ADC_SMPR1_SMP1_Pos;
    ADC1->SQR1  = ADC_CH_AN0 << ADC_SQR1_SQ1_Pos;   /* 1 conversione, canale 1 */
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY));    /* [NO-08] */
}

uint16_t hal_adc_read_an0(void)
{
    ADC1->CR |= ADC_CR_ADSTART;
    while (!(ADC1->ISR & ADC_ISR_EOC));      /* [NO-08] */
    return (uint16_t)ADC1->DR;
}
```

3. **Sostituite tutto il contenuto** di `hal/hal_gpio.c` con il seguente. Le 13 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=5-6,9,11,13-14,21,24-25,27-28,33,35
/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: MODER modificato solo sui 2 bit del pin [NO-07], BSRR [NO-11].
 * PASSO 05: porte e registri con i nomi CMSIS [NO-02].
 */
#include "hal_gpio.h"
#include "stm32g4xx.h"

#define MODER_OUTPUT  1u      /* valore a 2 bit: 01 = uscita */

/* Indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC (codifica 0xPPNN di hal_gpio.h) */
static GPIO_TypeDef *const ports[4] = { 0, GPIOA, GPIOB, GPIOC };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

void hal_gpio_init_output(GpioPin pin)
{
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    /* GPIOAEN e' il bit 0, GPIOBEN il bit 1, ... */
    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->OTYPER &= ~(1u << pin_num(pin));                       /* push-pull */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_OUTPUT << shift);
}

void hal_gpio_write(GpioPin pin, GpioState state)
{
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);
    port->BSRR = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
}
```

4. **Sostituite tutto il contenuto** di `hal/hal_system.c` con il seguente. Le 12 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4-5,8,16-17,20-22,25,27-29
/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 05: registri e bit con i nomi CMSIS [NO-02].
 */
#include "hal_system.h"
#include "stm32g4xx.h"

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

void hal_system_init(void)
{
    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && !(RCC->CR & RCC_CR_HSIRDY); n++) {
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (RM0440). Prefetch e cache accese. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. Clock di sistema = HSI16 (SW = 01), e verifica che il cambio sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS && (RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_0; n++) {
    }
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}
```

5. **Sostituite tutto il contenuto** di `hal/hal_timer.c` con il seguente. Le 6 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=5-7,11,24,36
/*
 * hal_timer.c -- implementazione di hal_timer.h con il SysTick del Cortex-M4.
 * Livello: HAL.
 * Richiede hal_system_init() gia' eseguita.
 *
 * PASSO 05: SysTick_Config() e __WFI() sono funzioni CMSIS standard,
 * identiche su ogni Cortex-M di qualsiasi produttore.
 */
#include "hal_timer.h"
#include "hal_system.h"
#include "stm32g4xx.h"

/* volatile: scritta nell'interrupt, letta nel programma principale */
static volatile uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

void hal_timer_init(void)
{
    ms_ticks = 0u;
    SysTick_Config(hal_system_clock_hz() / 1000u);   /* interrupt ogni 1 ms */
}

uint32_t hal_timer_get_ms(void)
{
    return ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) {
        __WFI();                     /* dorme fino al prossimo tick */
    }
}
```

6. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 16 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=23-31,36-40,42-43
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake -S . -B build && cmake --build build --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Comportamento identico.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step05 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step05 -- .`, poi `git commit -am "passo 05"`.

**Risultato:** 1. Verificate che `main.c` non sia stato toccato:

   ```bash
   git diff lab4-step04 lab4-step05 -- main.c
   ```

   Non esce nulla: abbiamo riscritto tutta la HAL e chi la usa non se n'è accorto.

2. Aggiungete in cima a `main.c` la riga `#include "stm32g4xx.h"` e compilate. **Errore**: i
   registri non sono raggiungibili da fuori la HAL. È il comportamento voluto.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `stm32g4xx.h: No such file or directory` | Cartella `third_party/cmsis` mancante o percorso errato | `git checkout lab4-step05 -- third_party` e controllate `target_include_directories` di `cmsis` |
| `#error "Please select first the target STM32G4xx device"` | Manca la definizione del modello | `target_compile_definitions(cmsis INTERFACE STM32G474xx)` |
| `main.c` non compila se include `stm32g4xx.h` | È voluto: CMSIS è PRIVATE alla libreria `hal` | Togliete l'include: fuori dalla HAL i registri non devono comparire |

## Esercizio 6: lo startup esce da `main.c`

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step06`.

**Scenario e riferimenti alla dispensa**

- **[NO-01]**: l'ultimo pezzo di "tutto in un file".
- 📖 §15.1: la struttura di cartelle di riferimento.
- 📖 §11: ogni file ha una responsabilità.

**Cosa farete**

- `platform/stm32g474/`:
  - startup CMSIS (`startup_stm32g474xx.s`, con la tabella vettori completa e tutti gli handler
    "weak");
  - `system_stm32g4xx.c`;
  - un linker script completo.
- `cmake/arm-none-eabi.cmake` (toolchain file) e `CMakePresets.json` (preset `firmware`).
- `main.c` si sposta in **`app/main.c`** e perde la tabella dei vettori e `Reset_Handler`.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **File di avvio di ST.** Copiate i due file di avvio di ST dal repository del corso: `git checkout lab4-step06 -- platform/stm32g474/startup_stm32g474xx.s platform/stm32g474/system_stm32g4xx.c`. Sono i file standard del pacchetto `cmsis_device_g4` (cartella `Source/Templates`), non modificati: il loro contenuto non è riportato qui.

2. **Sostituite tutto il contenuto** di `hal/hal_timer.h` con il seguente. Cambiano solo righe eliminate.

```c
/*
 * hal_timer.h -- base dei tempi: un tick ogni millisecondo.
 * Livello: HAL (guida par. 9.3).
 *
 * PASSO 03: sostituisce il delay a ciclo vuoto [NO-05]. Il tempo lo misura
 * una periferica hardware (SysTick), quindi non dipende piu' dal livello
 * di ottimizzazione del compilatore.
 */
#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>

/** Avvia il tick da 1 ms. */
void hal_timer_init(void);

/** Millisecondi trascorsi dal boot. */
uint32_t hal_timer_get_ms(void);

/** Attesa di `ms` millisecondi; la CPU dorme invece di girare a vuoto. */
void hal_timer_delay_ms(uint32_t ms);

#endif /* HAL_TIMER_H */
```

3. **Spostate** `main.c` in `app/main.c` (`git mv main.c app/main.c`), poi sostituite tutto il contenuto con il seguente. Le 3 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=10-11,68
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- Variabili globali per tutto, anche dove basterebbe una locale [NO-03] ---- */
int valore;
int ritardo;

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

int main(void)
{
    hal_system_init();                       /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    hal_timer_init();                        /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    hal_gpio_init_output(PIN_STATUS_LED);    /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        valore = read_analog_value();        /* nessun filtro, nessun controllo [NO-10] */

        ritardo = valore / 2 + 150;          /* 150..2197 ms, formula magica [NO-02] */

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms((uint32_t)ritardo);         /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for.
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

4. **Create** il file `platform/stm32g474/stm32g474re.ld` (96 righe) con questo contenuto:

```ld
/*
 * stm32g474re.ld -- linker script per STM32G474RE (Nucleo-G474RE)
 *
 * Flash 512 KB, SRAM1+SRAM2 = 96 KB contigui.
 * Compatibile con lo startup CMSIS (startup_stm32g474xx.s) e con newlib-nano.
 */
ENTRY(Reset_Handler)

_Min_Heap_Size  = 0x000;   /* niente malloc: heap a zero (guida par. 2.2) */
_Min_Stack_Size = 0x800;   /* 2 KB di stack: il linker da' errore se non c'e' spazio */

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 96K
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    /* Tabella dei vettori: deve stare all'inizio della flash */
    .isr_vector : { . = ALIGN(4); KEEP(*(.isr_vector)) . = ALIGN(4); } > FLASH

    .text : {
        . = ALIGN(4);
        *(.text) *(.text*)
        *(.glue_7) *(.glue_7t) *(.eh_frame)
        KEEP(*(.init)) KEEP(*(.fini))
        . = ALIGN(4);
        _etext = .;
    } > FLASH

    .rodata : {
        . = ALIGN(4);
        KEEP(*(.fw_id))          /* identificativo del firmware (passo 16) */
        *(.rodata) *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) } > FLASH
    .ARM : { __exidx_start = .; *(.ARM.exidx*) __exidx_end = .; } > FLASH

    /* Tabelle di costruttori: lo startup CMSIS chiama __libc_init_array */
    .preinit_array : {
        PROVIDE_HIDDEN(__preinit_array_start = .);
        KEEP(*(.preinit_array*))
        PROVIDE_HIDDEN(__preinit_array_end = .);
    } > FLASH
    .init_array : {
        PROVIDE_HIDDEN(__init_array_start = .);
        KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array*))
        PROVIDE_HIDDEN(__init_array_end = .);
    } > FLASH
    .fini_array : {
        PROVIDE_HIDDEN(__fini_array_start = .);
        KEEP(*(SORT(.fini_array.*))) KEEP(*(.fini_array*))
        PROVIDE_HIDDEN(__fini_array_end = .);
    } > FLASH

    /* Variabili inizializzate: valori iniziali in flash, copiati in RAM dallo startup */
    _sidata = LOADADDR(.data);
    .data : {
        . = ALIGN(4);
        _sdata = .;
        *(.data) *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    /* Variabili azzerate dallo startup */
    .bss : {
        . = ALIGN(4);
        _sbss = .;
        __bss_start__ = _sbss;
        *(.bss) *(.bss*) *(COMMON)
        . = ALIGN(4);
        _ebss = .;
        __bss_end__ = _ebss;
    } > RAM

    /* NON azzerata al reset: sopravvive a reset software/watchdog (passo 16) */
    .noinit (NOLOAD) : { . = ALIGN(4); *(.noinit) *(.noinit*) . = ALIGN(4); } > RAM

    /* Controllo statico: c'e' spazio per heap + stack? */
    ._user_heap_stack : {
        . = ALIGN(8);
        PROVIDE(end = .);
        PROVIDE(_end = .);
        . = . + _Min_Heap_Size;
        . = . + _Min_Stack_Size;
        . = ALIGN(8);
    } > RAM

    .ARM.attributes 0 : { *(.ARM.attributes) }
}
```

5. **Create** il file `cmake/arm-none-eabi.cmake` (16 righe) con questo contenuto:

```cmake
# Toolchain file per la cross-compilazione bare-metal Cortex-M4 (STM32G474).
# Lo usa il preset "firmware". Senza toolchain file, lo stesso CMakeLists.txt
# potra' compilare per il PC (passo 14).

set(CMAKE_SYSTEM_NAME      Generic)   # nessun sistema operativo
set(CMAKE_SYSTEM_PROCESSOR arm)

set(CMAKE_C_COMPILER   arm-none-eabi-gcc)
set(CMAKE_ASM_COMPILER arm-none-eabi-gcc)
set(CMAKE_OBJCOPY      arm-none-eabi-objcopy CACHE FILEPATH "objcopy")
set(CMAKE_SIZE         arm-none-eabi-size    CACHE FILEPATH "size")

# CMake non puo' eseguire programmi di prova sulla MCU: prova solo a creare una libreria
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(MCU_FLAGS -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard)
```

6. **Eliminate** il file `stm32g474re.ld`: `git rm stm32g474re.ld`.

7. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 44 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=1,3-5,7-10,13,18-20,23-32,39-40,42-57,60,63,75,82
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie piu' qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.6.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Opzioni di compilazione per TUTTI i file
add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ---------------------------------------------------------------------------
# CMSIS: header del core e del device (registri con nome)
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# HAL: CMSIS e' PRIVATE, fuori da hal/ nessuno vede i registri (passo 05)
# ---------------------------------------------------------------------------
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# ---------------------------------------------------------------------------
# PASSO 06: avvio della MCU fuori da main.c (startup e SystemInit di CMSIS)
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
add_executable(firmware.elf app/main.c)
target_link_libraries(firmware.elf PRIVATE platform hal)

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

# --- Flash sulla scheda ---
# cmake --build build/firmware --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

8. **Create** il file `CMakePresets.json` (16 righe) con questo contenuto:

```json
{
  "version": 3,
  "cmakeMinimumRequired": { "major": 3, "minor": 21, "patch": 0 },
  "configurePresets": [
    {
      "name": "firmware",
      "displayName": "Firmware STM32G474 (arm-none-eabi-gcc)",
      "binaryDir": "${sourceDir}/build/firmware",
      "toolchainFile": "${sourceDir}/cmake/arm-none-eabi.cmake",
      "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" }
    }
  ],
  "buildPresets": [
    { "name": "firmware", "configurePreset": "firmware" }
  ]
}
```

9. **Sostituite tutto il contenuto** di `readme.md` con il seguente. Le 10 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```markdown hl=1,3,5-7,9,11-13,15
# Nucleo-G474RE — Lab Modulo 4

Compilare (dal passo 06 in poi):

```bash
cmake --preset firmware && cmake --build --preset firmware
```

Caricare sulla scheda:

```bash
cmake --build build/firmware --target flash
```

Guida del laboratorio: `docs/LAB4_GUIDA.md` (sull'ultimo commit del branch `lab4-passi`).
```

### Attività 2: compilare e caricare il firmware

1. La struttura della build cambia: cancellate prima la vecchia cartella.

```bash
rm -rf build
```

2. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

3. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

D'ora in poi si compila con i preset:

```bash
rm -rf build
cmake --preset firmware && cmake --build --preset firmware --target flash
```

Il comportamento è identico.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step06 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step06 -- .`, poi `git commit -am "passo 06"`.

**Risultato:** - Alla fine della build vengono stampati l'uso di FLASH e RAM.
- `build/firmware/firmware.map` mostra dove il linker ha messo ogni funzione.
- Per vedere chi gestisce gli interrupt:

  ```bash
  arm-none-eabi-nm build/firmware/firmware.elf | grep Handler
  ```

  Gli handler marcati `W` (weak) sono quelli di default dello startup. `SysTick_Handler` è `T`: è
  il nostro.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `CMake Error: Could not read presets` | CMake troppo vecchio per i preset | Serve CMake 3.21 o successivo: `cmake --version` |
| `No CMAKE_C_COMPILER could be found` | Il preset non trova il toolchain file | Controllate `cmake/arm-none-eabi.cmake` e `toolchainFile` in `CMakePresets.json` |
| Compila, si carica, ma il LED è morto | Tabella vettori non all'inizio della flash | `arm-none-eabi-objdump -h build/firmware/firmware.elf`: `.isr_vector` deve stare a `0x08000000` |
| Errori strani dopo il cambio di tag | Cache di CMake della struttura precedente | `rm -rf build` e ricompilate |

## Esercizio 7: niente variabili globali

**Durata stimata:** 10 minuti. **Tag della soluzione:** `lab4-step07`.

**Scenario e riferimenti alla dispensa**

- **[NO-03]** e 📖 §17.3: le variabili globali sono "accoppiamento silenzioso": non si sa chi le
  scrive e chi le legge.
- 📖 §34.1, regola 3: tutto ciò che è privato si dichiara `static`.

**Cosa farete**

- `valore` e `ritardo` diventano variabili locali del loop, con tipi a dimensione esplicita
  (`uint16_t`, `uint32_t`).

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 6 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=12-13,50-51,56,67
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 * PASSO 07 -- Niente piu' variabili globali: valore e ritardo sono locali al loop,
 *   con un tipo che dice quanto sono grandi (uint16_t, uint32_t).
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static uint16_t (*read_analog_value)(void);

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static void (*set_output_pin)(GpioPin pin, GpioState state);

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

int main(void)
{
    hal_system_init();                       /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    hal_timer_init();                        /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    hal_gpio_init_output(PIN_STATUS_LED);    /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    hal_adc_init();                          /* PASSO 01: tutta la configurazione ADC e' nella HAL */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        uint16_t valore  = read_analog_value();      /* PASSO 07: locale (non piu' [NO-03]); nessun filtro [NO-10] */
        uint32_t ritardo = valore / 2u + 150u;       /* 150..2197 ms, formula magica [NO-02] */

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms(ritardo);                   /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout.
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Comportamento identico.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step07 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step07 -- .`, poi `git commit -am "passo 07"`.

**Risultato:** ```bash
arm-none-eabi-nm build/firmware/firmware.elf | grep -E " [bBdD] "
```

Le nostre variabili compaiono tutte con la lettera **minuscola** (`b`). Significa che sono
`static`, cioè visibili solo nel loro file. Nessuna è globale (`B` maiuscola).

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `'valore' undeclared` | La variabile è diventata locale ma è usata fuori dal suo blocco | Dichiaratela nella funzione che la usa |
| `nm` mostra ancora simboli con la lettera B o D maiuscola | È rimasta una globale non `static` | Rendetela `static` o locale |

## Esercizio 8: ogni funzione HAL dice se è andata bene, e nessuna attesa è infinita

**Durata stimata:** 25 minuti. **Tag della soluzione:** `lab4-step08`.

**Scenario e riferimenti alla dispensa**

- **[NO-08]**: un `while` senza timeout trasforma un guasto in un blocco totale.
- 📖 §19.1, principio 5, e §34.3, regola 6: mai `void` per le funzioni di I/O, perché l'errore va
  propagato.
- 📖 §34.2: enum tipizzati invece di `#define`.
- Domanda: la dispensa (📖 §9.3) mostra `uint16_t hal_adc_read(...)`. In caso di timeout, che
  valore restituirebbe?

**Cosa farete**

- `hal/hal_common.h` definisce `HalStatus`, un enum: `HAL_OK`, `HAL_ERR_PARAM`, `HAL_ERR_TIMEOUT`,
  `HAL_ERR_NOT_READY`.
- Tutte le funzioni HAL restituiscono un esito. La lettura diventa:

  ```c
  HalStatus hal_adc_read_an0(uint16_t *out_value);
  ```

- Ogni `while` di attesa ha un **timeout**.
- In `main.c`, se la lettura fallisce, il LED lampeggia **velocissimo** (50 ms): è il segnale di
  guasto.
- Gli esiti delle init vengono ignorati con `(void)`, in modo esplicito.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `hal/hal_adc.h` con il seguente. Le 8 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=6-8,14,16-17,19-20
/*
 * hal_adc.h -- lettura dell'ingresso analogico.
 * Livello: HAL (guida par. 9).
 *
 * PASSO 01: interfaccia minima, sa leggere solo A0 (PA0 = ADC1_IN1).
 * PASSO 08: le funzioni restituiscono un esito; il valore esce dal parametro.
 *   (La guida, par. 9.3, mostra la forma semplificata "uint16_t hal_adc_read()":
 *   in caso di timeout, che valore restituirebbe?)
 */
#ifndef HAL_ADC_H
#define HAL_ADC_H

#include <stdint.h>
#include "hal_common.h"

/** Accende, calibra e abilita l'ADC1. HAL_ERR_TIMEOUT se non risponde. */
HalStatus hal_adc_init(void);

/** Converte A0 e scrive il valore a 12 bit (0..4095) in *out_value. */
HalStatus hal_adc_read_an0(uint16_t *out_value);

#endif /* HAL_ADC_H */
```

2. **Sostituite tutto il contenuto** di `hal/hal_adc.c` con il seguente. Le 36 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4,6-7,15,17-29,37,39-41,44-45,47,50,52-57,59-63
/*
 * hal_adc.c -- implementazione di hal_adc.h per STM32G474.
 * Livello: HAL.
 * Richiede hal_timer_init() gia' eseguita (usa il tick per ritardi e timeout).
 *
 * PASSO 05: nomi CMSIS.
 * PASSO 08: ogni attesa ha un timeout [NO-08]; gli errori tornano al chiamante.
 */
#include "hal_adc.h"
#include "hal_timer.h"
#include "stm32g4xx.h"

#define ADC_CH_AN0             1u   /* PA0 = ADC1_IN1 (datasheet, tabella dei pin) */
#define ADC_SAMPLE_640_CYCLES  7u   /* campionamento lungo: il potenziometro ha impedenza alta */
#define ADC_TIMEOUT_MS         5u   /* una conversione dura ~40 us: 5 ms e' un margine largo */

/* Attende che (reg & mask) == expected, ma al massimo ADC_TIMEOUT_MS [NO-08] */
static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    uint32_t start = hal_timer_get_ms();
    while ((*reg & mask) != expected) {
        if ((hal_timer_get_ms() - start) > ADC_TIMEOUT_MS) {
            return HAL_ERR_TIMEOUT;
        }
    }
    return HAL_OK;
}

HalStatus hal_adc_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_ADC12EN;

    ADC12_COMMON->CCR |= ADC_CCR_CKMODE_0;   /* CKMODE = 01: clock sincrono HCLK/1 */
    ADC1->CR &= ~ADC_CR_DEEPPWD;             /* esce da deep power down */
    ADC1->CR |= ADC_CR_ADVREGEN;             /* abilita il regolatore interno */
    hal_timer_delay_ms(1);                   /* >= 20 us per il regolatore */

    ADC1->CR |= ADC_CR_ADCAL;                /* calibrazione */
    if (wait_bits(&ADC1->CR, ADC_CR_ADCAL, 0u) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }
    ADC1->SMPR1 = ADC_SAMPLE_640_CYCLES << ADC_SMPR1_SMP1_Pos;
    ADC1->SQR1  = ADC_CH_AN0 << ADC_SQR1_SQ1_Pos;   /* 1 conversione, canale 1 */

    ADC1->ISR = ADC_ISR_ADRDY;               /* i flag di ISR si cancellano scrivendo 1 */
    ADC1->CR |= ADC_CR_ADEN;
    return wait_bits(&ADC1->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY);
}

HalStatus hal_adc_read_an0(uint16_t *out_value)
{
    if (out_value == 0) {
        return HAL_ERR_PARAM;
    }
    if ((ADC1->CR & ADC_CR_ADEN) == 0u) {
        return HAL_ERR_NOT_READY;            /* hal_adc_init() non chiamata o fallita */
    }
    ADC1->CR |= ADC_CR_ADSTART;
    if (wait_bits(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }
    *out_value = (uint16_t)(ADC1->DR & 0x0FFFu);   /* leggere DR azzera EOC */
    return HAL_OK;
}
```

3. **Create** il file `hal/hal_common.h` (18 righe) con questo contenuto:

```c
/*
 * hal_common.h -- tipi comuni a tutta la HAL.
 * Livello: HAL.
 *
 * PASSO 08: ogni funzione HAL che fa I/O restituisce un esito
 * (guida par. 19.1, principio 5) con un enum tipizzato (guida par. 34.2).
 */
#ifndef HAL_COMMON_H
#define HAL_COMMON_H

typedef enum {
    HAL_OK = 0,          /**< operazione riuscita */
    HAL_ERR_PARAM,       /**< parametro non valido (pin, canale, puntatore nullo) */
    HAL_ERR_TIMEOUT,     /**< la periferica non ha risposto in tempo */
    HAL_ERR_NOT_READY,   /**< periferica non inizializzata */
} HalStatus;

#endif /* HAL_COMMON_H */
```

4. **Sostituite tutto il contenuto** di `hal/hal_gpio.h` con il seguente. Le 4 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=8,14,23,26
/*
 * hal_gpio.h -- uscite digitali.
 * Livello: HAL (guida par. 9.3 e 20.1).
 *
 * PASSO 02: un pin si identifica con un numero 0xPPNN
 *           (PP = porta: 01 = A, 02 = B, 03 = C; NN = numero del pin),
 *           come nell'esempio della guida al par. 20.1.
 * PASSO 08: le funzioni restituiscono un esito (pin inesistente -> HAL_ERR_PARAM).
 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>
#include "hal_common.h"

typedef enum { GPIO_PIN_LOW = 0, GPIO_PIN_HIGH } GpioState;
typedef uint16_t GpioPin;

/* Pin usati dalla scheda */
#define PIN_STATUS_LED   0x0105u   /* Port A, Pin 5: LD2 verde della Nucleo */

/** Configura il pin come uscita push-pull (abilita anche il clock della porta). */
HalStatus hal_gpio_init_output(GpioPin pin);

/** Porta l'uscita a livello alto o basso. */
HalStatus hal_gpio_write(GpioPin pin, GpioState state);

#endif /* HAL_GPIO_H */
```

5. **Sostituite tutto il contenuto** di `hal/hal_gpio.c` con il seguente. Le 16 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=7,20,22-29,38,41,43-45,49
/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: MODER modificato solo sui 2 bit del pin [NO-07], BSRR [NO-11].
 * PASSO 05: porte e registri con i nomi CMSIS [NO-02].
 * PASSO 08: pin non validi rifiutati con HAL_ERR_PARAM invece di scrivere chissa' dove.
 */
#include "hal_gpio.h"
#include "stm32g4xx.h"

#define MODER_OUTPUT  1u      /* valore a 2 bit: 01 = uscita */

/* Indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC (codifica 0xPPNN di hal_gpio.h) */
static GPIO_TypeDef *const ports[4] = { 0, GPIOA, GPIOB, GPIOC };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

static int pin_is_valid(GpioPin pin)
{
    return pin_port(pin) >= 1u && pin_port(pin) <= 3u && pin_num(pin) <= 15u;
}

HalStatus hal_gpio_init_output(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    /* GPIOAEN e' il bit 0, GPIOBEN il bit 1, ... */
    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->OTYPER &= ~(1u << pin_num(pin));                       /* push-pull */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_OUTPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_write(GpioPin pin, GpioState state)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);
    port->BSRR = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
    return HAL_OK;
}
```

6. **Sostituite tutto il contenuto** di `hal/hal_system.h` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=12,18
/*
 * hal_system.h -- configurazione del clock di sistema.
 * Livello: HAL (guida par. 9.3, hal_system.h).
 *
 * PASSO 04: il clock non e' piu' "quello di default, speriamo" [NO-06]:
 * e' scelto e scritto qui, e chi ne ha bisogno lo chiede a questo modulo.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>
#include "hal_common.h"

/** Frequenza scelta per il core: HSI16, nessun PLL. */
#define HAL_SYSTEM_CLOCK_HZ  16000000u

/** Configura il clock: HSI16 come sorgente, prescaler a 1, 0 wait-state di flash. */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (usata dal timer per calcolare il millisecondo). */
uint32_t hal_system_clock_hz(void);

#endif /* HAL_SYSTEM_H */
```

7. **Sostituite tutto il contenuto** di `hal/hal_system.c` con il seguente. Le 17 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=6,14-26,30-31,43
/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 05: registri e bit con i nomi CMSIS [NO-02].
 * PASSO 08: se il clock non parte, l'errore viene restituito.
 */
#include "hal_system.h"
#include "stm32g4xx.h"

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

/* Attende che (reg & mask) == expected, al massimo MAX_WAIT_LOOPS giri.
   Qui il tick non c'e' ancora: si contano i giri invece dei millisecondi. */
static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS; n++) {
        if ((*reg & mask) == expected) {
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

HalStatus hal_system_init(void)
{
    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    if (wait_bits(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (RM0440). Prefetch e cache accese. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. Clock di sistema = HSI16 (SW = 01), e verifica che il cambio sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    return wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_0);
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}
```

8. **Sostituite tutto il contenuto** di `hal/hal_timer.h` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=13,16
/*
 * hal_timer.h -- base dei tempi: un tick ogni millisecondo.
 * Livello: HAL (guida par. 9.3).
 *
 * PASSO 03: sostituisce il delay a ciclo vuoto [NO-05]. Il tempo lo misura
 * una periferica hardware (SysTick), quindi non dipende piu' dal livello
 * di ottimizzazione del compilatore.
 */
#ifndef HAL_TIMER_H
#define HAL_TIMER_H

#include <stdint.h>
#include "hal_common.h"

/** Avvia il tick da 1 ms. */
HalStatus hal_timer_init(void);

/** Millisecondi trascorsi dal boot. */
uint32_t hal_timer_get_ms(void);

/** Attesa di `ms` millisecondi; la CPU dorme invece di girare a vuoto. */
void hal_timer_delay_ms(uint32_t ms);

#endif /* HAL_TIMER_H */
```

9. **Sostituite tutto il contenuto** di `hal/hal_timer.c` con il seguente. Le 3 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=21,24-25
/*
 * hal_timer.c -- implementazione di hal_timer.h con il SysTick del Cortex-M4.
 * Livello: HAL.
 * Richiede hal_system_init() gia' eseguita.
 *
 * PASSO 05: SysTick_Config() e __WFI() sono funzioni CMSIS standard,
 * identiche su ogni Cortex-M di qualsiasi produttore.
 */
#include "hal_timer.h"
#include "hal_system.h"
#include "stm32g4xx.h"

/* volatile: scritta nell'interrupt, letta nel programma principale */
static volatile uint32_t ms_ticks;

void SysTick_Handler(void)
{
    ms_ticks++;
}

HalStatus hal_timer_init(void)
{
    ms_ticks = 0u;
    /* PASSO 08: SysTick_Config() restituisce 1 se il valore non sta nei 24 bit del contatore */
    return (SysTick_Config(hal_system_clock_hz() / 1000u) == 0u) ? HAL_OK : HAL_ERR_PARAM;
}

uint32_t hal_timer_get_ms(void)
{
    return ms_ticks;
}

void hal_timer_delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) {
        __WFI();                     /* dorme fino al prossimo tick */
    }
}
```

10. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 22 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=14-16,28,31,36-37,40-42,44,47,50,57-63,66,84
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 * PASSO 07 -- Niente piu' variabili globali: valore e ritardo sono locali al loop,
 *   con un tipo che dice quanto sono grandi (uint16_t, uint32_t).
 * PASSO 08 -- Le funzioni HAL restituiscono un esito e hanno timeout.
 *   Se la lettura fallisce il LED lampeggia veloce (segnale di guasto)
 *   invece di bloccarsi per sempre.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static HalStatus (*set_output_pin)(GpioPin pin, GpioState state);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

#define RITARDO_GUASTO_MS  50u    /* PASSO 08: lampeggio veloce = "il sensore non risponde" */

int main(void)
{
    /* PASSO 08: gli esiti delle init si possono controllare. Per ora li ignoriamo
       con (void), ma in modo ESPLICITO: chi legge sa che e' una scelta. */
    (void)hal_system_init();                 /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    (void)hal_timer_init();                  /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */

    (void)hal_gpio_init_output(PIN_STATUS_LED); /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    (void)hal_adc_init();                    /* se fallisce, le letture restituiranno errore */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */

    /* Super-loop bloccante: tutto in sequenza, niente interrupt, niente timer [NO-09] */
    while (1) {
        uint16_t valore;
        uint32_t ritardo;
        if (read_analog_value(&valore) == HAL_OK) {  /* PASSO 08: niente piu' attese infinite [NO-08] */
            ritardo = valore / 2u + 150u;            /* 150..2197 ms, formula magica [NO-02]; nessun filtro [NO-10] */
        } else {
            ritardo = RITARDO_GUASTO_MS;             /* guasto visibile, non un LED fermo */
        }

        led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
        (void)set_output_pin(PIN_STATUS_LED, led); /* scrittura atomica via BSRR (non piu' [NO-11]) */

        delay_ms(ritardo);                   /* tempo vero, CPU in sleep (non piu' [NO-05]), ma ancora bloccante [NO-09] */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout. (risolto)
 * [NO-09] Super-loop completamente bloccante.
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Normale lampeggio.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step08 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step08 -- .`, poi `git commit -am "passo 08"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Attività facoltativa

**Esercizio, che è la vera prova del passo.** In `app/main.c` commentate la riga
`(void)hal_adc_init();` e ricaricate:

- **ora**: il LED lampeggia velocissimo, perché il firmware **sa** di essere guasto e lo dice;
- **nel passo 00**: lo stesso errore avrebbe bloccato il programma in un `while` infinito, con il
  LED fermo.

Ripristinate la riga.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il LED lampeggia velocissimo (50 ms) | La lettura dell'ADC restituisce errore | Controllate che `hal_adc_init()` sia chiamata e restituisca `HAL_OK` |
| Warning `unused variable 'st'` | L'esito è letto ma non usato | Usatelo, o scartatelo esplicitamente con `(void)` |
| La scheda si blocca ancora in un'attesa | È rimasto un `while` senza timeout | Cercate `while (` nella HAL: ogni attesa deve confrontare `hal_timer_get_ms()` con un limite |

## Esercizio 9: il super-loop non si blocca più

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step09`.

**Scenario e riferimenti alla dispensa**

- **[NO-09]** e 📖 §27.1, §27.3: il tempo di ciclo del super-loop è quello della funzione più
  lenta. Con un'attesa di 2 secondi dentro il loop, tutto il resto aspetta 2 secondi.
- 📖 §28.2: con pochi task e latenze moderate, il super-loop basta, senza RTOS.
- `now - t0` con interi senza segno funziona anche quando il contatore ricomincia da zero (dopo
  circa 49 giorni). Lo verificheremo con un test al passo 14.

**Cosa farete**

- Nuovo puntatore `get_ms = hal_timer_get_ms`.
- Il loop ha due **attività**, ognuna con il proprio periodo:
  - lettura del potenziometro ogni 20 ms;
  - cambio di stato del LED ogni `ritardo` ms.
- Ogni attività si controlla con:

  ```c
  if ((now - t_ultima) >= periodo) { t_ultima = now; ... }
  ```

- A fine giro `delay_ms(1)` mette la CPU in sleep fino al tick successivo.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 35 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=17-20,40-42,44,54,63-65,67-70,72-82,85-90,92,109
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 * PASSO 07 -- Niente piu' variabili globali: valore e ritardo sono locali al loop,
 *   con un tipo che dice quanto sono grandi (uint16_t, uint32_t).
 * PASSO 08 -- Le funzioni HAL restituiscono un esito e hanno timeout.
 *   Se la lettura fallisce il LED lampeggia veloce (segnale di guasto)
 *   invece di bloccarsi per sempre.
 * PASSO 09 -- Loop NON bloccante: ogni attivita' ha il suo periodo, misurato
 *   con il contatore dei millisecondi (puntatore get_ms). Il potenziometro e'
 *   letto ogni 20 ms: girandolo, il lampeggio cambia SUBITO, senza aspettare
 *   la fine di un ritardo di 2 secondi.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static HalStatus (*set_output_pin)(GpioPin pin, GpioState state);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- PASSO 09: che ore sono (in ms dal boot)? Lo decide l'init ---- */
static uint32_t (*get_ms)(void);

#define RITARDO_GUASTO_MS  50u    /* PASSO 08: lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* PASSO 09: il potenziometro si legge 50 volte al secondo */

int main(void)
{
    /* PASSO 08: gli esiti delle init si possono controllare. Per ora li ignoriamo
       con (void), ma in modo ESPLICITO: chi legge sa che e' una scelta. */
    (void)hal_system_init();                 /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    (void)hal_timer_init();                  /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */
    get_ms   = hal_timer_get_ms;             /* PASSO 09: il loop misura il tempo da qui */

    (void)hal_gpio_init_output(PIN_STATUS_LED); /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    (void)hal_adc_init();                    /* se fallisce, le letture restituiranno errore */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */
    uint32_t ritardo = RITARDO_GUASTO_MS;    /* PASSO 09: vive fuori dal loop, lo aggiorna la lettura */
    uint32_t t_lettura = get_ms();           /* istante dell'ultima lettura */
    uint32_t t_led     = get_ms();           /* istante dell'ultimo cambio del LED */

    /* PASSO 09: super-loop NON bloccante (non piu' [NO-09]). A ogni giro si
       controlla se e' "ora" di fare ciascuna attivita'; se non lo e', si passa oltre.
       (now - t0) >= periodo funziona anche quando il contatore a 32 bit
       ricomincia da zero (dopo ~49 giorni): la sottrazione senza segno "si avvolge". */
    while (1) {
        uint32_t now = get_ms();

        /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
        if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
            t_lettura = now;
            uint16_t valore;
            if (read_analog_value(&valore) == HAL_OK) {
                ritardo = valore / 2u + 150u;        /* 150..2197 ms, formula magica [NO-02]; nessun filtro [NO-10] */
            } else {
                ritardo = RITARDO_GUASTO_MS;         /* guasto visibile, non un LED fermo */
            }
        }

        /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
        if ((now - t_led) >= ritardo) {
            t_led = now;
            led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
            (void)set_output_pin(PIN_STATUS_LED, led);   /* scrittura atomica via BSRR (non piu' [NO-11]) */
        }

        delay_ms(1);                         /* niente da fare: la CPU dorme fino al prossimo tick */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano.
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout. (risolto)
 * [NO-09] Super-loop completamente bloccante. (risolto)
 * [NO-10] Una sola lettura ADC, senza filtro.
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Portate il potenziometro tutto a destra (lampeggio lento, circa 2 s),
aspettate che il LED si accenda, poi giratelo tutto a sinistra.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step09 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step09 -- .`, poi `git commit -am "passo 09"`.

**Risultato:** - **Passo 08:** il LED finisce il suo ritardo di 2 s prima di accorgersene.
- **Passo 09:** cambia ritmo **subito**.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il LED non cambia velocità subito | La lettura avviene una volta per periodo | La lettura deve avere il suo periodo (20 ms), separato da quello del LED |
| Dopo circa 49 giorni il LED si fermerebbe | Confronto `now >= t0 + periodo` | Usate sempre `(now - t0) >= periodo` (vedi test del passo 14) |

## Esercizio 10: la formula ha un nome, e le letture sono filtrate

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step10`.

**Scenario e riferimenti alla dispensa**

- **[NO-02]** e **[NO-10]**, insieme a 📖 §34.2: `valore / 2 + 150` non dice nulla, mentre
  `BLINK_PERIOD_MIN_MS + …` sì.
- 📖 §7 e §7.2: lo strato Services contiene la logica riusabile (calibrazioni, filtri), separata
  dall'hardware.
- Lo stato del filtro è una `struct` posseduta da chi la usa: nessuna variabile globale nascosta.

**Cosa farete**

- Nuova cartella `services/`, con `blink_rate.h` / `.c`:
  - `blink_period_from_adc()` con costanti dal nome chiaro (`BLINK_PERIOD_MIN_MS`,
    `BLINK_PERIOD_MAX_MS`);
  - un filtro a media mobile su 8 campioni (`AdcFilter`).
- Il servizio è **logica pura**: nessun registro, nessun `#include` della HAL. In CMake la libreria
  `services` non è collegata a `hal`.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `services/blink_rate.h` (37 righe) con questo contenuto:

```c
/*
 * blink_rate.h -- dal valore del potenziometro al periodo di lampeggio.
 * Livello: Services (guida par. 7 e 5.1): logica pura, NESSUN registro,
 * nessuna dipendenza dalla HAL. Per questo si potra' provare sul PC (passo 14).
 *
 * PASSO 10: la "formula magica" [NO-02] diventa una funzione con nome e
 * costanti con nome; le letture passano da un filtro a media mobile [NO-10].
 */
#ifndef BLINK_RATE_H
#define BLINK_RATE_H

#include <stdint.h>

#define BLINK_PERIOD_MIN_MS   150u    /* potenziometro tutto a sinistra */
#define BLINK_PERIOD_MAX_MS  2200u    /* potenziometro tutto a destra */
#define ADC_FULL_SCALE       4095u    /* ADC a 12 bit */

#define ADC_FILTER_LEN          8u    /* campioni mediati: 8 x 20 ms = 160 ms di "memoria" */

/* Stato del filtro: lo possiede chi lo usa (nessuna variabile globale nascosta) */
typedef struct {
    uint16_t samples[ADC_FILTER_LEN];
    uint32_t sum;
    uint8_t  index;
    uint8_t  count;
} AdcFilter;

/** Azzera il filtro. */
void adc_filter_init(AdcFilter *f);

/** Aggiunge un campione e restituisce la media degli ultimi ADC_FILTER_LEN. */
uint16_t adc_filter_add(AdcFilter *f, uint16_t sample);

/** Converte un valore ADC (0..4095) in periodo (BLINK_PERIOD_MIN_MS..MAX_MS). */
uint32_t blink_period_from_adc(uint16_t adc_value);

#endif /* BLINK_RATE_H */
```

2. **Create** il file `services/blink_rate.c` (39 righe) con questo contenuto:

```c
/*
 * blink_rate.c -- implementazione di blink_rate.h.
 * Livello: Services. Solo aritmetica: nessun #include della HAL.
 */
#include "blink_rate.h"

void adc_filter_init(AdcFilter *f)
{
    for (uint32_t i = 0; i < ADC_FILTER_LEN; i++) {
        f->samples[i] = 0u;
    }
    f->sum   = 0u;
    f->index = 0u;
    f->count = 0u;
}

uint16_t adc_filter_add(AdcFilter *f, uint16_t sample)
{
    /* Media mobile con somma corrente: si toglie il campione piu' vecchio e
       si aggiunge il nuovo, senza risommare tutto il buffer a ogni chiamata. */
    f->sum -= f->samples[f->index];
    f->samples[f->index] = sample;
    f->sum += sample;
    f->index = (uint8_t)((f->index + 1u) % ADC_FILTER_LEN);
    if (f->count < ADC_FILTER_LEN) {
        f->count++;                    /* all'avvio si media su quelli che ci sono */
    }
    return (uint16_t)(f->sum / f->count);
}

uint32_t blink_period_from_adc(uint16_t adc_value)
{
    if (adc_value > ADC_FULL_SCALE) {
        adc_value = ADC_FULL_SCALE;    /* difesa: un valore fuori scala non allunga il periodo */
    }
    /* Proporzione lineare: MIN + valore * (MAX - MIN) / fondo_scala */
    return BLINK_PERIOD_MIN_MS
         + ((uint32_t)adc_value * (BLINK_PERIOD_MAX_MS - BLINK_PERIOD_MIN_MS)) / ADC_FULL_SCALE;
}
```

3. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 9 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=21-22,32,67-68,84-85,108,116
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 * PASSO 07 -- Niente piu' variabili globali: valore e ritardo sono locali al loop,
 *   con un tipo che dice quanto sono grandi (uint16_t, uint32_t).
 * PASSO 08 -- Le funzioni HAL restituiscono un esito e hanno timeout.
 *   Se la lettura fallisce il LED lampeggia veloce (segnale di guasto)
 *   invece di bloccarsi per sempre.
 * PASSO 09 -- Loop NON bloccante: ogni attivita' ha il suo periodo, misurato
 *   con il contatore dei millisecondi (puntatore get_ms). Il potenziometro e'
 *   letto ogni 20 ms: girandolo, il lampeggio cambia SUBITO, senza aspettare
 *   la fine di un ritardo di 2 secondi.
 * PASSO 10 -- La formula ha un nome (services/blink_rate.c) e le letture
 *   sono filtrate con una media mobile: il lampeggio non "trema" piu'.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdint.h>
#include "hal_system.h"
#include "hal_adc.h"
#include "hal_gpio.h"
#include "hal_timer.h"
#include "blink_rate.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 02: su quale uscita scriviamo? Lo decide l'init ---- */
static HalStatus (*set_output_pin)(GpioPin pin, GpioState state);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- PASSO 09: che ore sono (in ms dal boot)? Lo decide l'init ---- */
static uint32_t (*get_ms)(void);

#define RITARDO_GUASTO_MS  50u    /* PASSO 08: lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* PASSO 09: il potenziometro si legge 50 volte al secondo */

int main(void)
{
    /* PASSO 08: gli esiti delle init si possono controllare. Per ora li ignoriamo
       con (void), ma in modo ESPLICITO: chi legge sa che e' una scelta. */
    (void)hal_system_init();                 /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    (void)hal_timer_init();                  /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */
    get_ms   = hal_timer_get_ms;             /* PASSO 09: il loop misura il tempo da qui */

    (void)hal_gpio_init_output(PIN_STATUS_LED); /* PASSO 02: tocca solo PA5 (non piu' [NO-07]) */
    set_output_pin = hal_gpio_write;         /* PASSO 02: il loop scrivera' da qui */

    (void)hal_adc_init();                    /* se fallisce, le letture restituiranno errore */
    read_analog_value = hal_adc_read_an0;    /* PASSO 01: il loop leggera' da qui */

    GpioState led = GPIO_PIN_LOW;            /* stato del LED: lo ricorda main, non il registro ODR */
    uint32_t ritardo = RITARDO_GUASTO_MS;    /* PASSO 09: vive fuori dal loop, lo aggiorna la lettura */
    AdcFilter filtro;                        /* PASSO 10: stato del filtro, locale a main */
    adc_filter_init(&filtro);
    uint32_t t_lettura = get_ms();           /* istante dell'ultima lettura */
    uint32_t t_led     = get_ms();           /* istante dell'ultimo cambio del LED */

    /* PASSO 09: super-loop NON bloccante (non piu' [NO-09]). A ogni giro si
       controlla se e' "ora" di fare ciascuna attivita'; se non lo e', si passa oltre.
       (now - t0) >= periodo funziona anche quando il contatore a 32 bit
       ricomincia da zero (dopo ~49 giorni): la sottrazione senza segno "si avvolge". */
    while (1) {
        uint32_t now = get_ms();

        /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
        if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
            t_lettura = now;
            uint16_t valore;
            if (read_analog_value(&valore) == HAL_OK) {
                uint16_t media = adc_filter_add(&filtro, valore);   /* PASSO 10: filtro (non piu' [NO-10]) */
                ritardo = blink_period_from_adc(media);             /* PASSO 10: formula con nome (non piu' [NO-02]) */
            } else {
                ritardo = RITARDO_GUASTO_MS;         /* guasto visibile, non un LED fermo */
            }
        }

        /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
        if ((now - t_led) >= ritardo) {
            t_led = now;
            led = (led == GPIO_PIN_HIGH) ? GPIO_PIN_LOW : GPIO_PIN_HIGH;
            (void)set_output_pin(PIN_STATUS_LED, led);   /* scrittura atomica via BSRR (non piu' [NO-11]) */
        }

        delay_ms(1);                         /* niente da fare: la CPU dorme fino al prossimo tick */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano. (risolto)
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout. (risolto)
 * [NO-09] Super-loop completamente bloccante. (risolto)
 * [NO-10] Una sola lettura ADC, senza filtro. (risolto)
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

4. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 9 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=43-50,65
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie piu' qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.6.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Opzioni di compilazione per TUTTI i file
add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ---------------------------------------------------------------------------
# CMSIS: header del core e del device (registri con nome)
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# HAL: CMSIS e' PRIVATE, fuori da hal/ nessuno vede i registri (passo 05)
# ---------------------------------------------------------------------------
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# ---------------------------------------------------------------------------
# PASSO 10: Services, logica pura. Nessun legame con hal o cmsis: se un file di
# services/ include stm32g4xx.h o hal_*.h, la compilazione fallisce.
# ---------------------------------------------------------------------------
add_library(services STATIC
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# ---------------------------------------------------------------------------
# PASSO 06: avvio della MCU fuori da main.c (startup e SystemInit di CMSIS)
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
add_executable(firmware.elf app/main.c)
target_link_libraries(firmware.elf PRIVATE platform hal services)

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

# --- Flash sulla scheda ---
# cmake --build build/firmware --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Il lampeggio va da 150 ms a 2,2 s.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step10 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step10 -- .`, poi `git commit -am "passo 10"`.

**Risultato:** Con un potenziometro di buona qualità la differenza è piccola. Si vede bene con
un collegamento "sporco":

1. In `blink_rate.h` impostate `ADC_FILTER_LEN` a **1** (cioè nessun filtro).
2. Toccate con un dito il cursore del potenziometro, o il filo di A0: il lampeggio diventa
   irregolare.
3. Rimettete 8 e rifate la prova.

### Attività facoltativa

**Esercizio.** Cambiate `BLINK_PERIOD_MIN_MS` in `50u`. Una riga, e il significato è evidente.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il periodo resta fisso | Il filtro non viene alimentato o è inizializzato male | Controllate che ogni campione passi per il filtro prima di `blink_period_from_adc()` |
| `undefined reference to 'blink_period_from_adc'` | La libreria `services` non è collegata | `target_link_libraries(firmware.elf ... services)` |

## Esercizio 11: i driver parlano la lingua del dispositivo

**Durata stimata:** 25 minuti. **Tag della soluzione:** `lab4-step11`.

**Scenario e riferimenti alla dispensa**

- 📖 §8 e §8.2: lo strato Drivers parla di "LED acceso", non di "pin alto".
- 📖 §30.1–30.3: le responsabilità di un driver.
- La HAL sa pilotare *un* pin. *Quale* pin sia il LED dipende dalla scheda, non dalla MCU.

**Cosa farete**

- Nuova cartella `drivers/`:
  - `board.h`: **dove** è collegato cosa (`BOARD_PIN_LED = PA5`). La mappa dei pin esce dalla HAL.
  - `led_driver`: `led_init()`, `led_set(bool acceso)`.
  - `pot_driver`: `pot_init()`, `pot_read_raw(&valore)`.
- `main.c` usa `set_led = led_set` e `read_analog_value = pot_read_raw`, e non conosce più nessun
  pin.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `hal/hal_gpio.h` con il seguente. Cambiano solo righe eliminate.

```c
/*
 * hal_gpio.h -- uscite digitali.
 * Livello: HAL (guida par. 9.3 e 20.1).
 *
 * PASSO 02: un pin si identifica con un numero 0xPPNN
 *           (PP = porta: 01 = A, 02 = B, 03 = C; NN = numero del pin),
 *           come nell'esempio della guida al par. 20.1.
 * PASSO 08: le funzioni restituiscono un esito (pin inesistente -> HAL_ERR_PARAM).
 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>
#include "hal_common.h"

typedef enum { GPIO_PIN_LOW = 0, GPIO_PIN_HIGH } GpioState;
typedef uint16_t GpioPin;

/** Configura il pin come uscita push-pull (abilita anche il clock della porta). */
HalStatus hal_gpio_init_output(GpioPin pin);

/** Porta l'uscita a livello alto o basso. */
HalStatus hal_gpio_write(GpioPin pin, GpioState state);

#endif /* HAL_GPIO_H */
```

2. **Create** il file `drivers/board.h` (17 righe) con questo contenuto:

```c
/*
 * board.h -- dove e' collegato cosa, sulla Nucleo-G474RE.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 11: la mappa dei pin esce dalla HAL. La HAL sa pilotare "un pin";
 * QUALE pin sia il LED dipende dalla scheda, non dal microcontrollore.
 * Cambiando scheda si cambia solo questo file.
 */
#ifndef BOARD_H
#define BOARD_H

#include "hal_gpio.h"

#define BOARD_PIN_LED   0x0105u   /* PA5: LD2 verde della Nucleo */
/* Il potenziometro e' su A0 = PA0 = ADC1_IN1: lo sa hal_adc_read_an0() */

#endif /* BOARD_H */
```

3. **Create** il file `drivers/led_driver.h` (18 righe) con questo contenuto:

```c
/*
 * led_driver.h -- il LED di stato.
 * Livello: Drivers (guida par. 8 e 30): parla di "LED acceso/spento",
 * non di pin, porte o registri.
 */
#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <stdbool.h>
#include "hal_common.h"

/** Configura il pin del LED come uscita e lo spegne. */
HalStatus led_init(void);

/** Accende (true) o spegne (false) il LED. */
HalStatus led_set(bool on);

#endif /* LED_DRIVER_H */
```

4. **Create** il file `drivers/led_driver.c` (23 righe) con questo contenuto:

```c
/*
 * led_driver.c -- implementazione di led_driver.h con la HAL GPIO.
 * Livello: Drivers.
 */
#include "led_driver.h"
#include "board.h"
#include "hal_gpio.h"

HalStatus led_init(void)
{
    HalStatus st = hal_gpio_init_output(BOARD_PIN_LED);
    if (st != HAL_OK) {
        return st;
    }
    return led_set(false);
}

HalStatus led_set(bool on)
{
    /* LD2 e' collegato tra PA5 e massa: livello alto = acceso.
       Se una scheda lo avesse al contrario, si cambierebbe solo questa riga. */
    return hal_gpio_write(BOARD_PIN_LED, on ? GPIO_PIN_HIGH : GPIO_PIN_LOW);
}
```

5. **Create** il file `drivers/pot_driver.h` (17 righe) con questo contenuto:

```c
/*
 * pot_driver.h -- il potenziometro su A0.
 * Livello: Drivers (guida par. 8 e 30).
 */
#ifndef POT_DRIVER_H
#define POT_DRIVER_H

#include <stdint.h>
#include "hal_common.h"

/** Prepara la lettura del potenziometro (ADC). */
HalStatus pot_init(void);

/** Posizione grezza del potenziometro: 0 (tutto a sinistra) .. 4095 (tutto a destra). */
HalStatus pot_read_raw(uint16_t *out_value);

#endif /* POT_DRIVER_H */
```

6. **Create** il file `drivers/pot_driver.c` (16 righe) con questo contenuto:

```c
/*
 * pot_driver.c -- implementazione di pot_driver.h con la HAL ADC.
 * Livello: Drivers.
 */
#include "pot_driver.h"
#include "hal_adc.h"

HalStatus pot_init(void)
{
    return hal_adc_init();
}

HalStatus pot_read_raw(uint16_t *out_value)
{
    return hal_adc_read_an0(out_value);
}
```

7. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 14 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=23-24,29,33-34,40-41,62-63,65-66,68,97-98
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 01 -- La lettura di A0 e' nella HAL (hal/hal_adc.c), chiamata
 *   tramite il puntatore read_analog_value impostato nell'init.
 * PASSO 02 -- Stessa cosa per l'uscita: hal/hal_gpio.c, puntatore set_output_pin.
 * PASSO 03 -- Il ritardo usa il SysTick (hal/hal_timer.c), puntatore delay_ms.
 *   Sparisce aspetta(): ora il tempo non dipende piu' dall'ottimizzazione.
 * PASSO 04 -- Il clock e' configurato in modo esplicito (hal/hal_system.c).
 * PASSO 06 -- Startup e tabella dei vettori sono usciti da main.c: arrivano da
 *   CMSIS (platform/stm32g474/). main.c ora si trova in app/.
 * PASSO 07 -- Niente piu' variabili globali: valore e ritardo sono locali al loop,
 *   con un tipo che dice quanto sono grandi (uint16_t, uint32_t).
 * PASSO 08 -- Le funzioni HAL restituiscono un esito e hanno timeout.
 *   Se la lettura fallisce il LED lampeggia veloce (segnale di guasto)
 *   invece di bloccarsi per sempre.
 * PASSO 09 -- Loop NON bloccante: ogni attivita' ha il suo periodo, misurato
 *   con il contatore dei millisecondi (puntatore get_ms). Il potenziometro e'
 *   letto ogni 20 ms: girandolo, il lampeggio cambia SUBITO, senza aspettare
 *   la fine di un ritardo di 2 secondi.
 * PASSO 10 -- La formula ha un nome (services/blink_rate.c) e le letture
 *   sono filtrate con una media mobile: il lampeggio non "trema" piu'.
 * PASSO 11 -- Driver con nomi del dominio: led_set(true) invece di
 *   hal_gpio_write(0x0105, HIGH). main non sa piu' su quale pin sia il LED.
 *
 * I marcatori [NO-xx] sono spiegati in fondo al file.
 */

#include <stdbool.h>
#include <stdint.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "blink_rate.h"

/* ---- PASSO 01: da dove arriva il valore analogico? Lo decide l'init ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);   /* PASSO 08: restituisce un esito */

/* ---- PASSO 02: dove mandiamo l'uscita? Lo decide l'init ---- */
static HalStatus (*set_led)(bool on);    /* PASSO 11: parla di LED, non di pin */

/* ---- PASSO 03: come aspettiamo? Lo decide l'init ---- */
static void (*delay_ms)(uint32_t ms);

/* ---- PASSO 09: che ore sono (in ms dal boot)? Lo decide l'init ---- */
static uint32_t (*get_ms)(void);

#define RITARDO_GUASTO_MS  50u    /* PASSO 08: lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* PASSO 09: il potenziometro si legge 50 volte al secondo */

int main(void)
{
    /* PASSO 08: gli esiti delle init si possono controllare. Per ora li ignoriamo
       con (void), ma in modo ESPLICITO: chi legge sa che e' una scelta. */
    (void)hal_system_init();                 /* PASSO 04: clock dichiarato (non piu' [NO-06]) */

    (void)hal_timer_init();                  /* PASSO 03: prima dell'ADC, che lo usa per le sue attese */
    delay_ms = hal_timer_delay_ms;           /* PASSO 03: il loop aspettera' da qui */
    get_ms   = hal_timer_get_ms;             /* PASSO 09: il loop misura il tempo da qui */

    (void)led_init();                        /* PASSO 11: il driver sa qual e' il pin */
    set_led = led_set;                       /* il loop accendera'/spegnera' da qui */

    (void)pot_init();                        /* se fallisce, le letture restituiranno errore */
    read_analog_value = pot_read_raw;        /* il loop leggera' da qui */

    bool led_acceso = false;                 /* stato del LED: lo ricorda main, non il registro ODR */
    uint32_t ritardo = RITARDO_GUASTO_MS;    /* PASSO 09: vive fuori dal loop, lo aggiorna la lettura */
    AdcFilter filtro;                        /* PASSO 10: stato del filtro, locale a main */
    adc_filter_init(&filtro);
    uint32_t t_lettura = get_ms();           /* istante dell'ultima lettura */
    uint32_t t_led     = get_ms();           /* istante dell'ultimo cambio del LED */

    /* PASSO 09: super-loop NON bloccante (non piu' [NO-09]). A ogni giro si
       controlla se e' "ora" di fare ciascuna attivita'; se non lo e', si passa oltre.
       (now - t0) >= periodo funziona anche quando il contatore a 32 bit
       ricomincia da zero (dopo ~49 giorni): la sottrazione senza segno "si avvolge". */
    while (1) {
        uint32_t now = get_ms();

        /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
        if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
            t_lettura = now;
            uint16_t valore;
            if (read_analog_value(&valore) == HAL_OK) {
                uint16_t media = adc_filter_add(&filtro, valore);   /* PASSO 10: filtro (non piu' [NO-10]) */
                ritardo = blink_period_from_adc(media);             /* PASSO 10: formula con nome (non piu' [NO-02]) */
            } else {
                ritardo = RITARDO_GUASTO_MS;         /* guasto visibile, non un LED fermo */
            }
        }

        /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
        if ((now - t_led) >= ritardo) {
            t_led = now;
            led_acceso = !led_acceso;
            (void)set_led(led_acceso);       /* sotto: BSRR atomico (non piu' [NO-11]) */
        }

        delay_ms(1);                         /* niente da fare: la CPU dorme fino al prossimo tick */
        /* nessun watchdog: se qualcosa si pianta, si pianta per sempre [NO-12] */
    }
}

/*
 * ============================================================================
 *  PERCHE' E' SBAGLIATO
 * ============================================================================
 * [NO-01] Monolitico: vettori, startup, driver e logica nello stesso file. (risolto)
 * [NO-02] Numeri magici e indirizzi a mano. (risolto)
 * [NO-03] Globali ovunque, anche i contatori dei for. (risolto)
 * [NO-04] Unico Default_Handler per tutti i fault.
 * [NO-05] Delay a ciclo vuoto: dipende da clock e ottimizzazione.
 * [NO-06] Clock lasciato a default (HSI16) senza dichiararlo.
 * [NO-07] Scrittura secca di GPIOA_MODER: riconfigura TUTTI i pin della porta.
 * [NO-08] while() di polling senza timeout. (risolto)
 * [NO-09] Super-loop completamente bloccante. (risolto)
 * [NO-10] Una sola lettura ADC, senza filtro. (risolto)
 * [NO-11] ODR ^= ... e' un read-modify-write non atomico.
 * [NO-12] Nessun watchdog.
 * (spiegazione completa: git show lab4-step0:main.c)
 */
```

8. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 10 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=43-51,74
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie piu' qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.6.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Opzioni di compilazione per TUTTI i file
add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ---------------------------------------------------------------------------
# CMSIS: header del core e del device (registri con nome)
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# HAL: CMSIS e' PRIVATE, fuori da hal/ nessuno vede i registri (passo 05)
# ---------------------------------------------------------------------------
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# ---------------------------------------------------------------------------
# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
# ---------------------------------------------------------------------------
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c)
target_include_directories(drivers PUBLIC ${CMAKE_SOURCE_DIR}/drivers)
target_link_libraries(drivers PUBLIC hal)

# ---------------------------------------------------------------------------
# PASSO 10: Services, logica pura. Nessun legame con hal o cmsis: se un file di
# services/ include stm32g4xx.h o hal_*.h, la compilazione fallisce.
# ---------------------------------------------------------------------------
add_library(services STATIC
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# ---------------------------------------------------------------------------
# PASSO 06: avvio della MCU fuori da main.c (startup e SystemInit di CMSIS)
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
add_executable(firmware.elf app/main.c)
target_link_libraries(firmware.elf PRIVATE platform drivers services)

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

# --- Flash sulla scheda ---
# cmake --build build/firmware --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Comportamento identico.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step11 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step11 -- .`, poi `git commit -am "passo 11"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Attività facoltativa

**Esercizio.** Collegate il LED esterno di prima a PA6 e cambiate **solo** `board.h`
(`BOARD_PIN_LED 0x0106u`). Lampeggia il LED esterno. Cambiare scheda vuol dire cambiare un file.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `board.h: No such file or directory` | Manca l'include dei driver | `target_include_directories(drivers PUBLIC .../drivers)` |
| `multiple definition of ...` | Una funzione è definita in un `.h` senza `static inline` | Le definizioni vanno nel `.c`, nel `.h` solo i prototipi |

## Esercizio 12: `main.c` diventa il "quadro elettrico"

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step12`.

**Scenario e riferimenti alla dispensa**

- 📖 §6 e §6.2: l'Application contiene la logica e non tocca mai i registri.
- 📖 §29.1: `main` è il posto dove si legge la **sequenza di inizializzazione**, e nient'altro.
- In cima a `main.c` c'è ora la tabella dei difetti risolti. Ne restano due: [NO-04] e [NO-12].

**Cosa farete**

- Nuovo modulo `app/blink_app.h` / `.c` (livello **Application**), con `blink_app_init()` e
  `blink_app_step()`. Contiene, invariati, i puntatori e le due attività.
- `main.c` è lungo una trentina di righe:

  ```c
  hal_system_init();
  hal_timer_init();
  blink_app_init();
  while (1) {
      blink_app_step();
      hal_timer_delay_ms(1);
  }
  ```

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `app/blink_app.h` (18 righe) con questo contenuto:

```c
/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c. main.c resta il "quadro elettrico":
 * accende le cose nell'ordine giusto e fa girare il loop.
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

/** Inizializza driver e stato dell'applicazione. */
void blink_app_init(void);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

#endif /* BLINK_APP_H */
```

2. **Create** il file `app/blink_app.c` (68 righe) con questo contenuto:

```c
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * Contiene, invariato, il codice che dal passo 01 al passo 11 stava in main.c:
 * i puntatori a funzione impostati nell'init e le due attivita' periodiche.
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"
#include "hal_timer.h"
#include "led_driver.h"
#include "pot_driver.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */

/* ---- Puntatori a funzione: da dove leggo, dove scrivo, che ore sono ---- */
static HalStatus (*read_analog_value)(uint16_t *out_value);
static HalStatus (*set_led)(bool on);
static uint32_t  (*get_ms)(void);

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;

void blink_app_init(void)
{
    (void)led_init();
    (void)pot_init();                        /* se fallisce, le letture restituiranno errore */

    read_analog_value = pot_read_raw;
    set_led           = led_set;
    get_ms            = hal_timer_get_ms;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
}

void blink_app_step(void)
{
    uint32_t now = get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (read_analog_value(&valore) == HAL_OK) {
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
    if ((now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)set_led(led_acceso);
    }
}
```

3. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 25 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4-6,8-20,25,29-34,37-38
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... ANCORA DA FARE (passo 16)
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... ANCORA DA FARE (passo 15)
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "blink_app.h"

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> applicazione (che inizializza i suoi driver).
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    blink_app_init();

    while (1) {
        blink_app_step();
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

4. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 3 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=73-75
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie piu' qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.6.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Opzioni di compilazione per TUTTI i file
add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ---------------------------------------------------------------------------
# CMSIS: header del core e del device (registri con nome)
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# HAL: CMSIS e' PRIVATE, fuori da hal/ nessuno vede i registri (passo 05)
# ---------------------------------------------------------------------------
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# ---------------------------------------------------------------------------
# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
# ---------------------------------------------------------------------------
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c)
target_include_directories(drivers PUBLIC ${CMAKE_SOURCE_DIR}/drivers)
target_link_libraries(drivers PUBLIC hal)

# ---------------------------------------------------------------------------
# PASSO 10: Services, logica pura. Nessun legame con hal o cmsis: se un file di
# services/ include stm32g4xx.h o hal_*.h, la compilazione fallisce.
# ---------------------------------------------------------------------------
add_library(services STATIC
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# ---------------------------------------------------------------------------
# PASSO 06: avvio della MCU fuori da main.c (startup e SystemInit di CMSIS)
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
add_executable(firmware.elf
    app/main.c
    app/blink_app.c)
target_link_libraries(firmware.elf PRIVATE platform drivers services)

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

# --- Flash sulla scheda ---
# cmake --build build/firmware --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Comportamento identico.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step12 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step12 -- .`, poi `git commit -am "passo 12"`.

**Risultato:** Aprite i 4 livelli e controllate gli `#include` di ognuno. Ogni livello include
solo quelli sotto (📖 §5.2, §10.1).

*Fine della Sessione 1: avete lo schema dei livelli e delle interfacce del progetto.*

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `undefined reference to 'blink_app_step'` | `app/blink_app.c` non è nella build | Aggiungetelo alla libreria `app` in `CMakeLists.txt` |
| Il LED non lampeggia | `blink_app_init()` non viene chiamata prima del loop | Chiamatela in `main()` |

# Parte 2: astrazione hardware e logica applicativa (Sessione 2)

## Esercizio 13: i puntatori diventano una struct (vtable)

**Durata stimata:** 20 minuti. **Tag della soluzione:** `lab4-step13`.

**Scenario e riferimenti alla dispensa**

- 📖 §13.1–13.3: è il pattern vtable della dispensa (`SensorInterface`). Il codice che usa
  l'interfaccia non sa quale implementazione c'è dietro.
- `const`: la tabella sta in flash e non si può modificare per errore.
- In CMake la libreria `app` è collegata solo a `services`. Se `blink_app.c` includesse un driver,
  la compilazione fallirebbe.

**Cosa farete**

- In `blink_app.h` c'è la struct che descrive ciò di cui l'applicazione ha bisogno dal mondo
  esterno:

  ```c
  typedef struct {
      HalStatus (*read_pot)(uint16_t *out_value);
      HalStatus (*set_led)(bool on);
      uint32_t  (*get_ms)(void);
  } BlinkAppIo;

  HalStatus blink_app_init(const BlinkAppIo *io);
  ```

- `blink_app.c` **non include più nessun driver**.
- È `main.c` a "cablare" l'applicazione:

  ```c
  static const BlinkAppIo app_io = {
      .read_pot = pot_read_raw,
      .set_led  = led_set,
      .get_ms   = hal_timer_get_ms,
  };
  ```

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `app/blink_app.h` con il seguente. Le 19 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=6-10,15-28
/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c.
 * PASSO 13: i puntatori a funzione sono raccolti in una struct (vtable,
 *   guida par. 13.1) passata dall'esterno. blink_app.c non include piu'
 *   nessun driver: usa solo quello che riceve. Chi la chiama decide se
 *   dietro ci sono i driver veri (main.c) o dei finti (test, passo 14).
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Cio' di cui l'applicazione ha bisogno dal mondo esterno. */
typedef struct {
    HalStatus (*read_pot)(uint16_t *out_value);   /**< posizione del potenziometro 0..4095 */
    HalStatus (*set_led)(bool on);                /**< accende/spegne il LED */
    uint32_t  (*get_ms)(void);                    /**< millisecondi dal boot */
} BlinkAppIo;

/** Inizializza lo stato. `io` deve restare valida per tutta la vita del programma.
    HAL_ERR_PARAM se manca un puntatore. */
HalStatus blink_app_init(const BlinkAppIo *io);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

#endif /* BLINK_APP_H */
```

2. **Sostituite tutto il contenuto** di `app/blink_app.c` con il seguente. Le 15 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=5-7,17-18,27,29-32,36,39,44,50,61
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: i tre puntatori separati diventano un unico puntatore a BlinkAppIo.
 *   Nessun #include di driver o HAL (tranne hal_common.h per HalStatus).
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */

/* ---- PASSO 13: un solo puntatore alla "tabella" delle funzioni ---- */
static const BlinkAppIo *io;

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = io->get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (io->read_pot(&valore) == HAL_OK) {
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
    if ((now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}
```

3. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 16 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=7-8,27-28,30-37,41,46-48
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... ANCORA DA FARE (passo 16)
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... ANCORA DA FARE (passo 15)
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms   = hal_timer_get_ms,
};

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)blink_app_init(&app_io);

    while (1) {
        blink_app_step();
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

4. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 12 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=73-77,79-85
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie piu' qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
project(nucleo474_blink VERSION 0.6.0 LANGUAGES C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS_DEBUG   "-Og -g3")
set(CMAKE_C_FLAGS_RELEASE "-O2 -g")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Opzioni di compilazione per TUTTI i file
add_compile_options(${MCU_FLAGS} -ffunction-sections -fdata-sections -Wall -Wextra)
add_link_options(${MCU_FLAGS})

# ---------------------------------------------------------------------------
# CMSIS: header del core e del device (registri con nome)
# ---------------------------------------------------------------------------
add_library(cmsis INTERFACE)
target_include_directories(cmsis INTERFACE
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/core
    ${CMAKE_SOURCE_DIR}/third_party/cmsis/device_g4)
target_compile_definitions(cmsis INTERFACE STM32G474xx)

# ---------------------------------------------------------------------------
# HAL: CMSIS e' PRIVATE, fuori da hal/ nessuno vede i registri (passo 05)
# ---------------------------------------------------------------------------
add_library(hal STATIC
    hal/hal_adc.c
    hal/hal_gpio.c
    hal/hal_timer.c
    hal/hal_system.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# ---------------------------------------------------------------------------
# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
# ---------------------------------------------------------------------------
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c)
target_include_directories(drivers PUBLIC ${CMAKE_SOURCE_DIR}/drivers)
target_link_libraries(drivers PUBLIC hal)

# ---------------------------------------------------------------------------
# PASSO 10: Services, logica pura. Nessun legame con hal o cmsis: se un file di
# services/ include stm32g4xx.h o hal_*.h, la compilazione fallisce.
# ---------------------------------------------------------------------------
add_library(services STATIC
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# ---------------------------------------------------------------------------
# PASSO 06: avvio della MCU fuori da main.c (startup e SystemInit di CMSIS)
# ---------------------------------------------------------------------------
set(PLATFORM_DIR  ${CMAKE_SOURCE_DIR}/platform/stm32g474)
set(LINKER_SCRIPT ${PLATFORM_DIR}/stm32g474re.ld)

add_library(platform OBJECT
    ${PLATFORM_DIR}/startup_stm32g474xx.s
    ${PLATFORM_DIR}/system_stm32g4xx.c)
target_link_libraries(platform PRIVATE cmsis)

# ---------------------------------------------------------------------------
# Firmware
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
# ---------------------------------------------------------------------------
add_library(app STATIC
    app/blink_app.c)
target_include_directories(app
    PUBLIC  ${CMAKE_SOURCE_DIR}/app
            ${CMAKE_SOURCE_DIR}/hal)   # serve solo hal_common.h (HalStatus)
target_link_libraries(app PRIVATE services)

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

# --- Flash sulla scheda ---
# cmake --build build/firmware --target flash          (st-flash, stlink-tools)
add_custom_target(flash
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Comportamento identico.

### Attività 4: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step13 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step13 -- .`, poi `git commit -am "passo 13"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Attività facoltativa

**Esercizio, il vantaggio sul campo.** In `main.c` aggiungete un potenziometro "virtuale" che gira
da solo e mettetelo nella vtable:

```c
static HalStatus pot_virtuale(uint16_t *v)
{
    *v = (uint16_t)((hal_timer_get_ms() / 5u) % 4096u);   /* rampa che riparte ogni ~20 s */
    return HAL_OK;
}
...
.read_pot = pot_virtuale,
```

Il LED rallenta da solo, ciclicamente. **Una riga** in `main.c`, zero righe nell'applicazione.
Ripristinate `pot_read_raw`.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `initialization of ... from incompatible pointer type` | La firma di una funzione non coincide con il campo della vtable | `read_pot` vuole `HalStatus (*)(uint16_t *)`: confrontate le firme in `blink_app.h` |
| Il LED resta fermo (acceso o spento) subito dopo l'avvio | Un campo della vtable è `NULL`: `blink_app_init()` restituisce `HAL_ERR_PARAM` (ignorato in `main`) e il primo `blink_app_step()` va in fault | Compilate tutti e tre i campi di `app_io` |

## Esercizio 14: il primo test sul PC

**Durata stimata:** 35 minuti. **Tag della soluzione:** `lab4-step14`.

**Scenario e riferimenti alla dispensa**

- 📖 §13.4: la vtable permette di iniettare un mock.
- 📖 §32.1–32.3 e §33: strategia di test per livello.
- 📖 §16.2: due target di build, firmware e test.
- 📖 §34.3, regola 7: testabilità dal primo giorno.

**Cosa farete**

- Lo **stesso** `CMakeLists.txt`, senza toolchain file (preset `host`), compila per il PC solo
  `services` e `app`, insieme ai test. HAL e driver non servono.
- `test/unit_test.h` è un mini framework di test.
- `test/test_blink_rate.c` testa il servizio puro, senza mock.
- `test/test_blink_app.c` testa l'applicazione con una **`BlinkAppIo` finta**:
  - potenziometro finto;
  - LED finto, che conta i cambi;
  - **tempo finto**: 10 secondi di funzionamento si simulano in microsecondi.
- I test girano con AddressSanitizer e UBSan.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `test/test_blink_app.c` (119 righe) con questo contenuto:

```c
/*
 * test_blink_app.c -- test su PC dell'applicazione con una BlinkAppIo FINTA.
 * Guida par. 13.4 e 33: il mock si inietta attraverso la vtable.
 *
 * Il tempo e' finto anche lui: fake_now avanza solo quando lo decide il test,
 * quindi 10 secondi di funzionamento si simulano in pochi microsecondi.
 */
#include "unit_test.h"
#include "blink_app.h"
#include "blink_rate.h"

/* ---- Il mondo finto ---- */
static uint32_t  fake_now;
static uint16_t  fake_pot_value;
static HalStatus fake_pot_status;
static bool      fake_led_on;
static int       fake_led_toggles;

static HalStatus fake_read_pot(uint16_t *out_value)
{
    *out_value = fake_pot_value;
    return fake_pot_status;
}

static HalStatus fake_set_led(bool on)
{
    if (on != fake_led_on) {
        fake_led_toggles++;
    }
    fake_led_on = on;
    return HAL_OK;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static const BlinkAppIo fake_io = {
    .read_pot = fake_read_pot,
    .set_led  = fake_set_led,
    .get_ms   = fake_get_ms,
};

static void setup(uint32_t start_ms, uint16_t pot, HalStatus pot_status)
{
    fake_now         = start_ms;
    fake_pot_value   = pot;
    fake_pot_status  = pot_status;
    fake_led_on      = false;
    fake_led_toggles = 0;
    CHECK_EQ(HAL_OK, blink_app_init(&fake_io));
}

/* Fa girare il super-loop per `ms` millisecondi simulati, un giro per ms */
static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        blink_app_step();
    }
}

/* Conta i cambi di stato del LED in una finestra di `ms`, dopo un assestamento di 1 s */
static int toggles_in(uint32_t ms)
{
    run_for(1000);
    fake_led_toggles = 0;
    run_for(ms);
    return fake_led_toggles;
}

/* ---- I test ---- */

static void test_init_rejects_missing_functions(void)
{
    BlinkAppIo incomplete = fake_io;
    incomplete.set_led = 0;
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(&incomplete));
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(0));
}

static void test_pot_at_minimum_blinks_fast(void)
{
    setup(0, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* 150 ms -> 20 cambi in 3 s */
}

static void test_pot_at_maximum_blinks_slow(void)
{
    setup(0, ADC_FULL_SCALE, HAL_OK);
    CHECK_EQ(11000 / BLINK_PERIOD_MAX_MS, toggles_in(11000)); /* 2200 ms -> 5 cambi in 11 s */
}

static void test_read_error_gives_fault_blink(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    CHECK_EQ(1000 / 50, toggles_in(1000));                    /* 50 ms -> 20 cambi in 1 s */
}

static void test_works_across_counter_wraparound(void)
{
    /* Il contatore a 32 bit ricomincia da zero dopo ~49,7 giorni. Si parte 1234 ms
       prima: dopo il secondo di assestamento la finestra di 3 s contiene lo zero.
       (1234 e non 1500: con un multiplo di 150 un cambio cadrebbe proprio su
       0xFFFFFFFF e anche il codice sbagliato "now >= t + periodo" passerebbe.) */
    setup(0xFFFFFFFFu - 1234u, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_pot_at_minimum_blinks_fast);
    RUN_TEST(test_pot_at_maximum_blinks_slow);
    RUN_TEST(test_read_error_gives_fault_blink);
    RUN_TEST(test_works_across_counter_wraparound);
    return TEST_SUMMARY();
}
```

2. **Create** il file `test/test_blink_rate.c` (68 righe) con questo contenuto:

```c
/*
 * test_blink_rate.c -- test su PC del servizio blink_rate (logica pura).
 * Guida par. 32.3: i Services si testano direttamente, senza mock.
 */
#include "unit_test.h"
#include "blink_rate.h"

static void test_period_at_the_ends(void)
{
    CHECK_EQ(BLINK_PERIOD_MIN_MS, blink_period_from_adc(0));
    CHECK_EQ(BLINK_PERIOD_MAX_MS, blink_period_from_adc(ADC_FULL_SCALE));
}

static void test_period_is_clamped_above_full_scale(void)
{
    CHECK_EQ(BLINK_PERIOD_MAX_MS, blink_period_from_adc(60000));
}

static void test_period_grows_with_adc(void)
{
    uint32_t prev = blink_period_from_adc(0);
    for (uint16_t v = 1; v <= ADC_FULL_SCALE; v++) {
        uint32_t p = blink_period_from_adc(v);
        CHECK(p >= prev);
        prev = p;
    }
}

static void test_filter_first_sample_passes_through(void)
{
    AdcFilter f;
    adc_filter_init(&f);
    CHECK_EQ(1000, adc_filter_add(&f, 1000));
}

static void test_filter_removes_a_single_spike(void)
{
    AdcFilter f;
    adc_filter_init(&f);
    for (unsigned i = 0; i < ADC_FILTER_LEN; i++) {
        adc_filter_add(&f, 2000);
    }
    /* un picco isolato a 4095 sposta la media di (4095-2000)/8 = 261 */
    CHECK_EQ(2000 + (4095 - 2000) / ADC_FILTER_LEN, adc_filter_add(&f, 4095));
}

static void test_filter_settles_on_new_value(void)
{
    AdcFilter f;
    adc_filter_init(&f);
    adc_filter_add(&f, 0);
    uint16_t out = 0;
    for (unsigned i = 0; i < ADC_FILTER_LEN; i++) {
        out = adc_filter_add(&f, 3000);
    }
    CHECK_EQ(3000, out);   /* dopo LEN campioni il vecchio valore e' sparito */
}

int main(void)
{
    RUN_TEST(test_period_at_the_ends);
    RUN_TEST(test_period_is_clamped_above_full_scale);
    RUN_TEST(test_period_grows_with_adc);
    RUN_TEST(test_filter_first_sample_passes_through);
    RUN_TEST(test_filter_removes_a_single_spike);
    RUN_TEST(test_filter_settles_on_new_value);
    return TEST_SUMMARY();
}
```

3. **Create** il file `test/unit_test.h` (47 righe) con questo contenuto:

```c
/*
 * unit_test.h -- mini framework di test (header-only), sufficiente per il lab.
 *
 * A differenza di assert(), un controllo fallito NON ferma il programma:
 * viene stampato file:riga e si prosegue, cosi' si vedono tutti gli errori.
 * In un progetto reale: Unity / Ceedling (guida par. 35.3).
 */
#ifndef UNIT_TEST_H
#define UNIT_TEST_H

#include <stdio.h>

static int ut_failures;
static int ut_checks;

#define CHECK(cond)                                                        \
    do {                                                                   \
        ut_checks++;                                                       \
        if (!(cond)) {                                                     \
            ut_failures++;                                                 \
            printf("  FALLITO %s:%d  %s\n", __FILE__, __LINE__, #cond);    \
        }                                                                  \
    } while (0)

#define CHECK_EQ(expected, actual)                                         \
    do {                                                                   \
        long long ut_e = (long long)(expected), ut_a = (long long)(actual);\
        ut_checks++;                                                       \
        if (ut_e != ut_a) {                                                \
            ut_failures++;                                                 \
            printf("  FALLITO %s:%d  %s == %s  (atteso %lld, ottenuto %lld)\n", \
                   __FILE__, __LINE__, #expected, #actual, ut_e, ut_a);    \
        }                                                                  \
    } while (0)

#define RUN_TEST(fn)                                                       \
    do {                                                                   \
        int ut_before = ut_failures;                                       \
        fn();                                                              \
        printf("%s %s\n", (ut_failures == ut_before) ? "PASS" : "FAIL", #fn); \
    } while (0)

/* Da usare come ultima riga del main() dei test: exit code != 0 se qualcosa e' fallito */
#define TEST_SUMMARY()                                                     \
    (printf("\n%d controlli, %d falliti\n", ut_checks, ut_failures), ut_failures != 0)

#endif /* UNIT_TEST_H */
```

4. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 52 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=3,5-7,20,24-47,80,113-134
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.14.0 LANGUAGES C ASM)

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
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
target_include_directories(app
    PUBLIC  ${CMAKE_SOURCE_DIR}/app
            ${CMAKE_SOURCE_DIR}/hal)   # serve solo hal_common.h (HalStatus)
target_link_libraries(app PRIVATE services)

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
    hal/hal_system.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_blink_app)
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
```

5. **Sostituite tutto il contenuto** di `CMakePresets.json` con il seguente. Le 33 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```json hl=3-7,14-24,28-44
{
  "version": 3,
  "cmakeMinimumRequired": {
    "major": 3,
    "minor": 21,
    "patch": 0
  },
  "configurePresets": [
    {
      "name": "firmware",
      "displayName": "Firmware STM32G474 (arm-none-eabi-gcc)",
      "binaryDir": "${sourceDir}/build/firmware",
      "toolchainFile": "${sourceDir}/cmake/arm-none-eabi.cmake",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug"
      }
    },
    {
      "name": "host",
      "displayName": "Test su PC (gcc nativo)",
      "binaryDir": "${sourceDir}/build/host",
      "cacheVariables": {
        "CMAKE_BUILD_TYPE": "Debug"
      }
    }
  ],
  "buildPresets": [
    {
      "name": "firmware",
      "configurePreset": "firmware"
    },
    {
      "name": "host",
      "configurePreset": "host"
    }
  ],
  "testPresets": [
    {
      "name": "host",
      "configurePreset": "host",
      "output": {
        "outputOnFailure": true
      }
    }
  ]
}
```

6. **Sostituite tutto il contenuto** di `readme.md` con il seguente. Le 7 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```markdown hl=3,10-15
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

**Prova sul PC**

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
./build/host/test_blink_app
```

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 2`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step14 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step14 -- .`, poi `git commit -am "passo 14"`.

**Risultato:** - `test_works_across_counter_wraparound` simula il passaggio del contatore dei millisecondi per lo
  zero, cioè 49,7 giorni di funzionamento. Provatelo sulla scheda, se ci riuscite…
- **Esperimento:** in `blink_app.c` sostituite `(now - t_led) >= ritardo` con
  `now >= t_led + ritardo`, che sembra equivalente, e rilanciate `ctest`. Il test del wraparound
  **fallisce**: avete trovato un bug che sulla scheda si sarebbe visto dopo 49 giorni.

> Nota sul test: parte 1234 ms prima dello zero, non 1500. Con un multiplo del periodo (150 ms) il
> codice sbagliato passerebbe "per fortuna". Scrivere un test che fallisca davvero è parte del
> lavoro.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| `cmake --preset host` fallisce: nessun compilatore C | Manca il compilatore del PC | `sudo apt install build-essential` |
| `stm32g4xx.h: No such file` nella build host | Un servizio include un header della HAL | I servizi e l'applicazione non devono includere la HAL: è la regola che rende possibile il test |
| `test_works_across_counter_wraparound` fallisce | Confronto dei tempi sbagliato | `(now - t0) >= periodo`, mai `now >= t0 + periodo` |
| `No tests were found!!!` | Test non registrati | Controllate `enable_testing()` e `add_test()` nel ramo host di `CMakeLists.txt` |
| `AddressSanitizer` segnala un errore | Lettura o scrittura fuori da un array | Leggete file e riga nel messaggio: è un bug vero |

## Esercizio 15: il watchdog

**Durata stimata:** 25 minuti. **Tag della soluzione:** `lab4-step15`.

**Scenario e riferimenti alla dispensa**

- **[NO-12]**.
- 📖 §29.3: il watchdog si attiva per ultimo, altrimenti un'inizializzazione lenta causa reset in
  loop.
- 📖 §27.2: il "feed" del watchdog è la fase *Timing* del ciclo.
- 📖 §3.2–3.3: un dispositivo medicale non può restare bloccato.

**Cosa farete**

- Nuovo modulo `hal/hal_watchdog.h` / `.c`: IWDG, con 1 conteggio = 1 ms. Il watchdog resta fermo
  quando il debugger è in pausa.
- `hal_system_get_reset_cause()` legge da `RCC->CSR` **perché** la MCU è ripartita.
- In `main.c`:
  - il watchdog si avvia **per ultimo**, con 500 ms di timeout;
  - viene servito a ogni giro del loop;
  - se il reset è stato causato dal watchdog, al boot il LED fa **5 lampi rapidi**.
- Nuova opzione CMake, `LAB_PROVA_BLOCCO`: con il potenziometro a fondo corsa il programma entra
  apposta in un `for(;;)`.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `hal/hal_system.h` con il seguente. Le 13 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=7,18-26,33-35
/*
 * hal_system.h -- configurazione del clock di sistema.
 * Livello: HAL (guida par. 9.3, hal_system.h).
 *
 * PASSO 04: il clock non e' piu' "quello di default, speriamo" [NO-06]:
 * e' scelto e scritto qui, e chi ne ha bisogno lo chiede a questo modulo.
 * PASSO 15: al boot si legge anche PERCHE' la MCU e' ripartita.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdint.h>
#include "hal_common.h"

/** Frequenza scelta per il core: HSI16, nessun PLL. */
#define HAL_SYSTEM_CLOCK_HZ  16000000u

/** Perche' la MCU e' ripartita (guida par. 29.1, fase 1). */
typedef enum {
    HAL_RESET_POWER_ON = 0,   /**< accensione / brown-out */
    HAL_RESET_PIN,            /**< pulsante RESET (nero) o debugger */
    HAL_RESET_SOFTWARE,       /**< reset chiesto dal firmware */
    HAL_RESET_WATCHDOG,       /**< il watchdog non e' stato servito in tempo */
    HAL_RESET_OTHER,
} HalResetCause;

/** Configura il clock: HSI16 come sorgente, prescaler a 1, 0 wait-state di flash. */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (usata dal timer per calcolare il millisecondo). */
uint32_t hal_system_clock_hz(void);

/** Causa dell'ultimo reset (letta da hal_system_init() e memorizzata). */
HalResetCause hal_system_get_reset_cause(void);

#endif /* HAL_SYSTEM_H */
```

2. **Sostituite tutto il contenuto** di `hal/hal_system.c` con il seguente. Le 25 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=7,14-30,46-47,70-74
/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 05: registri e bit con i nomi CMSIS [NO-02].
 * PASSO 08: se il clock non parte, l'errore viene restituito.
 * PASSO 15: lettura della causa di reset da RCC->CSR.
 */
#include "hal_system.h"
#include "stm32g4xx.h"

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

static HalResetCause reset_cause = HAL_RESET_OTHER;

/* Legge (e azzera) i flag di reset di RCC->CSR. L'ordine dei test conta:
   un reset da watchdog o software attiva ANCHE PINRSTF, il power-on attiva anche BORRSTF. */
static void capture_reset_cause(void)
{
    uint32_t csr = RCC->CSR;

    if (csr & RCC_CSR_IWDGRSTF)      reset_cause = HAL_RESET_WATCHDOG;
    else if (csr & RCC_CSR_SFTRSTF)  reset_cause = HAL_RESET_SOFTWARE;
    else if (csr & RCC_CSR_BORRSTF)  reset_cause = HAL_RESET_POWER_ON;
    else if (csr & RCC_CSR_PINRSTF)  reset_cause = HAL_RESET_PIN;
    else                             reset_cause = HAL_RESET_OTHER;

    RCC->CSR |= RCC_CSR_RMVF;        /* azzera i flag: il prossimo reset partira' pulito */
}

/* Attende che (reg & mask) == expected, al massimo MAX_WAIT_LOOPS giri.
   Qui il tick non c'e' ancora: si contano i giri invece dei millisecondi. */
static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS; n++) {
        if ((*reg & mask) == expected) {
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

HalStatus hal_system_init(void)
{
    capture_reset_cause();

    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    if (wait_bits(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (RM0440). Prefetch e cache accese. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. Clock di sistema = HSI16 (SW = 01), e verifica che il cambio sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    return wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_0);
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}

HalResetCause hal_system_get_reset_cause(void)
{
    return reset_cause;
}
```

3. **Create** il file `hal/hal_watchdog.h` (21 righe) con questo contenuto:

```c
/*
 * hal_watchdog.h -- watchdog indipendente (IWDG) [NO-12].
 * Livello: HAL (guida par. 29.3 e 34.3).
 *
 * PASSO 15: una volta avviato NON si puo' fermare. Se il super-loop smette
 * di chiamare hal_watchdog_feed() entro il timeout, la MCU si resetta:
 * un blocco diventa un riavvio invece di un dispositivo morto.
 */
#ifndef HAL_WATCHDOG_H
#define HAL_WATCHDOG_H

#include <stdint.h>
#include "hal_common.h"

/** Avvia il watchdog. timeout_ms: 1..4095. Da chiamare PER ULTIMO (guida par. 29.3). */
HalStatus hal_watchdog_start(uint32_t timeout_ms);

/** "Dar da mangiare" al watchdog: riparte il conto alla rovescia. */
void hal_watchdog_feed(void);

#endif /* HAL_WATCHDOG_H */
```

4. **Create** il file `hal/hal_watchdog.c` (45 righe) con questo contenuto:

```c
/*
 * hal_watchdog.c -- IWDG (Independent Watchdog) dello STM32G4.
 * Livello: HAL.
 *
 * L'IWDG e' alimentato dall'oscillatore interno LSI (~32 kHz), indipendente
 * dal clock principale: funziona anche se il clock di sistema si guasta.
 */
#include "hal_watchdog.h"
#include "stm32g4xx.h"

#define IWDG_KEY_ENABLE   0xCCCCu   /* avvia il watchdog */
#define IWDG_KEY_UNLOCK   0x5555u   /* sblocca PR e RLR */
#define IWDG_KEY_RELOAD   0xAAAAu   /* ricarica il contatore */
#define IWDG_PR_DIV32     3u        /* 32 kHz / 32 = 1 kHz -> 1 conteggio = 1 ms */
#define IWDG_RLR_MAX      4095u
#define IWDG_SYNC_LOOPS   100000u

HalStatus hal_watchdog_start(uint32_t timeout_ms)
{
    if (timeout_ms == 0u || timeout_ms > IWDG_RLR_MAX) {
        return HAL_ERR_PARAM;
    }
    /* Quando il debugger ferma la CPU (breakpoint) il watchdog si ferma con lei:
       altrimenti ogni breakpoint causerebbe un reset dopo timeout_ms. */
    DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_IWDG_STOP;

    IWDG->KR  = IWDG_KEY_ENABLE;
    IWDG->KR  = IWDG_KEY_UNLOCK;
    IWDG->PR  = IWDG_PR_DIV32;
    IWDG->RLR = timeout_ms;

    /* Attende che i registri siano sincronizzati nel dominio LSI */
    for (uint32_t n = 0; n < IWDG_SYNC_LOOPS; n++) {
        if (IWDG->SR == 0u) {
            IWDG->KR = IWDG_KEY_RELOAD;
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

void hal_watchdog_feed(void)
{
    IWDG->KR = IWDG_KEY_RELOAD;
}
```

5. **Sostituite tutto il contenuto** di `app/blink_app.c` con il seguente. Le 8 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=8-9,53-58
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: i tre puntatori separati diventano un unico puntatore a BlinkAppIo.
 *   Nessun #include di driver o HAL (tranne hal_common.h per HalStatus).
 * PASSO 15: con l'opzione CMake LAB_PROVA_BLOCCO=ON, girando il potenziometro
 *   a fondo corsa il programma si blocca apposta (per vedere il watchdog).
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */

/* ---- PASSO 13: un solo puntatore alla "tabella" delle funzioni ---- */
static const BlinkAppIo *io;

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = io->get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (io->read_pot(&valore) == HAL_OK) {
#ifdef LAB_PROVA_BLOCCO
            if (valore > 4000u) {
                for (;;) {
                }                            /* blocco provocato: solo il watchdog ci tira fuori */
            }
#endif
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
    if ((now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}
```

6. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 27 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=9-10,24,29,42-56,66-70,72-73,77
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... ANCORA DA FARE (passo 16)
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms   = hal_timer_get_ms,
};

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();

    if (hal_system_get_reset_cause() == HAL_RESET_WATCHDOG) {
        segnala_reset_da_watchdog();
    }

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

7. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 9 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7-10,45-47,66-67
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.15.0 LANGUAGES C ASM)

# PASSO 15: esercizio del watchdog.  cmake --preset firmware -DLAB_PROVA_BLOCCO=ON
option(LAB_PROVA_BLOCCO "Blocca il programma quando il potenziometro e' a fondo corsa" OFF)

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
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
target_include_directories(app
    PUBLIC  ${CMAKE_SOURCE_DIR}/app
            ${CMAKE_SOURCE_DIR}/hal)   # serve solo hal_common.h (HalStatus)
target_link_libraries(app PRIVATE services)
if(LAB_PROVA_BLOCCO)
    target_compile_definitions(app PRIVATE LAB_PROVA_BLOCCO)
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
    hal/hal_watchdog.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_blink_app)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

1. Compilate con il blocco provocato:

   ```bash
   cmake --preset firmware -DLAB_PROVA_BLOCCO=ON
   cmake --build --preset firmware --target flash
   ```

2. Girate il potenziometro tutto a destra. Il LED si ferma; mezzo secondo dopo fa **5 lampi
   rapidi** e riparte.
3. Se il potenziometro è ancora a fondo corsa, si blocca di nuovo: riportatelo indietro.
4. **Ricordatevi** di ricompilare senza l'opzione:

   ```bash
   cmake --preset firmware -DLAB_PROVA_BLOCCO=OFF
   ```

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 2`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step15 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step15 -- .`, poi `git commit -am "passo 15"`.

**Risultato:** Senza watchdog (passo 14) lo stesso blocco avrebbe lasciato il dispositivo
morto fino allo spegnimento.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| 5 lampi rapidi a ogni avvio, in continuazione | Il watchdog scade: il loop non lo serve in tempo | Controllate che `hal_watchdog_feed()` sia nel loop; ricompilate con `-DLAB_PROVA_BLOCCO=OFF` |
| Si riavvia anche senza l'esercizio | L'opzione `LAB_PROVA_BLOCCO` è rimasta ON nella cache | `cmake --preset firmware -DLAB_PROVA_BLOCCO=OFF` oppure `rm -rf build/firmware` |
| Con il debugger fermo la scheda si riavvia | Il watchdog non è congelato in debug | `hal_watchdog_start()` imposta il bit di freeze in `DBGMCU` |

## Esercizio 16: fault handler con "scatola nera"

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step16`.

**Scenario e riferimenti alla dispensa**

- **[NO-04]**: prima ogni fault finiva in un unico `while(1)` muto: niente diagnosi e niente
  ripartenza.
- 📖 §3.3 e §34.3: robustezza e tracciabilità.
- Sapere **dove** è avvenuto il fault è il primo passo per un'analisi post-market.

**Cosa farete**

- Nuovo modulo `hal/hal_fault.c`, con `HardFault`, `MemManage`, `BusFault` e `UsageFault` dedicati.
  Ognuno passa per un piccolo trampolino in assembly (`naked`), che capisce quale stack era in uso.
  Poi:
  - salva in RAM **non azzerata** (sezione `.noinit` del linker script) `CFSR`, `HFSR`, `PC` e
    `LR`;
  - fa un reset controllato.
- `hal_system_init()` abilita i fault separati e la trappola per la divisione per zero
  (`DIV_0_TRP`: di default il Cortex-M4 restituisce 0 senza dire niente!).
- In `main.c`:
  - dopo un fault, il LED resta **acceso fisso per 2 s**;
  - la stringa `fw_id` identifica la versione dentro il `.bin`.
- Nuova opzione CMake, `LAB_PROVA_FAULT`: con il potenziometro a fondo corsa si divide per zero.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `hal/hal_fault.c` (69 righe) con questo contenuto:

```c
/*
 * hal_fault.c -- fault handler dedicati con "scatola nera" [NO-04].
 * Livello: HAL (guida par. 34.3).
 *
 * PASSO 16: invece di un unico Default_Handler che si blocca in silenzio:
 *   1. si salvano in RAM NON azzerata (.noinit, vedi linker script) i registri
 *      che spiegano il fault e l'indirizzo dell'istruzione colpevole;
 *   2. si fa un reset controllato.
 * Al boot successivo hal_system_get_reset_cause() restituisce HAL_RESET_FAULT
 * e hal_system_get_last_fault() fornisce i dettagli.
 */
#include <stdint.h>
#include "hal_fault_internal.h"
#include "stm32g4xx.h"

#define FAULT_MAGIC  0xFA017EC0u   /* "record valido": al power-on la RAM contiene valori casuali */

typedef struct {
    uint32_t       magic;
    HalFaultRecord rec;
} FaultBox;

/* .noinit: lo startup non la azzera, quindi sopravvive a NVIC_SystemReset() */
__attribute__((section(".noinit"))) static volatile FaultBox fault_box;

/* Chiamata dal trampolino assembly con il puntatore allo stack frame salvato dalla CPU:
   frame[0..3] = r0..r3, frame[4] = r12, frame[5] = lr, frame[6] = pc, frame[7] = xpsr */
__attribute__((used, noinline)) static void fault_record_and_reset(const uint32_t *frame)
{
    fault_box.rec.cfsr = SCB->CFSR;
    fault_box.rec.hfsr = SCB->HFSR;
    fault_box.rec.lr   = frame[5];
    fault_box.rec.pc   = frame[6];
    fault_box.magic    = FAULT_MAGIC;

    NVIC_SystemReset();          /* non ritorna */
}

/* Trampolino: capisce quale stack era in uso (MSP o PSP, bit 2 di LR) e passa il frame in r0.
   naked = il compilatore non aggiunge nulla, nemmeno il salvataggio dei registri. */
#define FAULT_TRAMPOLINE(name)                         \
    __attribute__((naked)) void name(void)             \
    {                                                  \
        __asm volatile(                                \
            "tst   lr, #4                 \n"          \
            "ite   eq                     \n"          \
            "mrseq r0, msp                \n"          \
            "mrsne r0, psp                \n"          \
            "b     fault_record_and_reset \n");        \
    }

/* Questi nomi sostituiscono i Default_Handler "weak" dello startup CMSIS */
FAULT_TRAMPOLINE(HardFault_Handler)
FAULT_TRAMPOLINE(MemManage_Handler)
FAULT_TRAMPOLINE(BusFault_Handler)
FAULT_TRAMPOLINE(UsageFault_Handler)

bool hal_fault_take_record(HalFaultRecord *out)
{
    if (fault_box.magic != FAULT_MAGIC) {
        return false;
    }
    out->cfsr = fault_box.rec.cfsr;
    out->hfsr = fault_box.rec.hfsr;
    out->pc   = fault_box.rec.pc;
    out->lr   = fault_box.rec.lr;
    fault_box.magic = 0u;        /* consumato: il prossimo reset non lo rivede */
    return true;
}
```

2. **Create** il file `hal/hal_fault_internal.h` (14 righe) con questo contenuto:

```c
/*
 * hal_fault_internal.h -- USO INTERNO della HAL (hal_system.c <-> hal_fault.c).
 * I livelli superiori usano hal_system_get_last_fault().
 */
#ifndef HAL_FAULT_INTERNAL_H
#define HAL_FAULT_INTERNAL_H

#include <stdbool.h>
#include "hal_system.h"

/** Se il fault handler ha lasciato un record valido lo copia in *out, lo cancella e ritorna true. */
bool hal_fault_take_record(HalFaultRecord *out);

#endif /* HAL_FAULT_INTERNAL_H */
```

3. **Sostituite tutto il contenuto** di `hal/hal_system.h` con il seguente. Le 16 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=8,13,26,30-39,48-50
/*
 * hal_system.h -- configurazione del clock di sistema.
 * Livello: HAL (guida par. 9.3, hal_system.h).
 *
 * PASSO 04: il clock non e' piu' "quello di default, speriamo" [NO-06]:
 * e' scelto e scritto qui, e chi ne ha bisogno lo chiede a questo modulo.
 * PASSO 15: al boot si legge anche PERCHE' la MCU e' ripartita.
 * PASSO 16: fault handler dedicati; dopo un fault si sa dove e perche'.
 */
#ifndef HAL_SYSTEM_H
#define HAL_SYSTEM_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Frequenza scelta per il core: HSI16, nessun PLL. */
#define HAL_SYSTEM_CLOCK_HZ  16000000u

/** Perche' la MCU e' ripartita (guida par. 29.1, fase 1). */
typedef enum {
    HAL_RESET_POWER_ON = 0,   /**< accensione / brown-out */
    HAL_RESET_PIN,            /**< pulsante RESET (nero) o debugger */
    HAL_RESET_SOFTWARE,       /**< reset chiesto dal firmware */
    HAL_RESET_WATCHDOG,       /**< il watchdog non e' stato servito in tempo */
    HAL_RESET_FAULT,          /**< HardFault/UsageFault/...: vedi hal_system_get_last_fault() */
    HAL_RESET_OTHER,
} HalResetCause;

/** "Scatola nera" lasciata dal fault handler prima del reset [NO-04]. */
typedef struct {
    uint32_t cfsr;   /**< Configurable Fault Status Register: QUALE errore */
    uint32_t hfsr;   /**< HardFault Status Register */
    uint32_t pc;     /**< istruzione che ha causato il fault (arm-none-eabi-addr2line -e firmware.elf <pc>) */
    uint32_t lr;     /**< da dove era stata chiamata la funzione */
} HalFaultRecord;

/** Configura il clock: HSI16 come sorgente, prescaler a 1, 0 wait-state di flash.
    Abilita anche i fault handler dedicati (MemManage, BusFault, UsageFault). */
HalStatus hal_system_init(void);

/** Frequenza del core in Hz (usata dal timer per calcolare il millisecondo). */
uint32_t hal_system_clock_hz(void);

/** Causa dell'ultimo reset (letta da hal_system_init() e memorizzata). */
HalResetCause hal_system_get_reset_cause(void);

/** true se l'ultimo reset e' stato causato da un fault; copia i dettagli in *out. */
bool hal_system_get_last_fault(HalFaultRecord *out);

#endif /* HAL_SYSTEM_H */
```

4. **Sostituite tutto il contenuto** di `hal/hal_system.c` con il seguente. Le 21 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=8,11,17-19,26,28-29,53-56,85-93
/*
 * hal_system.c -- implementazione di hal_system.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 05: registri e bit con i nomi CMSIS [NO-02].
 * PASSO 08: se il clock non parte, l'errore viene restituito.
 * PASSO 15: lettura della causa di reset da RCC->CSR.
 * PASSO 16: abilitazione dei fault dedicati e lettura della scatola nera.
 */
#include "hal_system.h"
#include "hal_fault_internal.h"
#include "stm32g4xx.h"

/* Limite alle attese: un clock che non parte non deve bloccare per sempre [NO-08] */
#define MAX_WAIT_LOOPS  100000u

static HalResetCause  reset_cause = HAL_RESET_OTHER;
static bool           has_fault;
static HalFaultRecord last_fault;

/* Legge (e azzera) i flag di reset di RCC->CSR. L'ordine dei test conta:
   un reset da watchdog o software attiva ANCHE PINRSTF, il power-on attiva anche BORRSTF. */
static void capture_reset_cause(void)
{
    uint32_t csr = RCC->CSR;
    has_fault = hal_fault_take_record(&last_fault);

    if (has_fault)                   reset_cause = HAL_RESET_FAULT;    /* e' anche un reset software */
    else if (csr & RCC_CSR_IWDGRSTF) reset_cause = HAL_RESET_WATCHDOG;
    else if (csr & RCC_CSR_SFTRSTF)  reset_cause = HAL_RESET_SOFTWARE;
    else if (csr & RCC_CSR_BORRSTF)  reset_cause = HAL_RESET_POWER_ON;
    else if (csr & RCC_CSR_PINRSTF)  reset_cause = HAL_RESET_PIN;
    else                             reset_cause = HAL_RESET_OTHER;

    RCC->CSR |= RCC_CSR_RMVF;        /* azzera i flag: il prossimo reset partira' pulito */
}

/* Attende che (reg & mask) == expected, al massimo MAX_WAIT_LOOPS giri.
   Qui il tick non c'e' ancora: si contano i giri invece dei millisecondi. */
static HalStatus wait_bits(volatile uint32_t *reg, uint32_t mask, uint32_t expected)
{
    for (uint32_t n = 0; n < MAX_WAIT_LOOPS; n++) {
        if ((*reg & mask) == expected) {
            return HAL_OK;
        }
    }
    return HAL_ERR_TIMEOUT;
}

HalStatus hal_system_init(void)
{
    capture_reset_cause();

    /* PASSO 16: ogni tipo di fault ha il suo handler invece di finire tutto in HardFault */
    SCB->SHCSR |= SCB_SHCSR_MEMFAULTENA_Msk | SCB_SHCSR_BUSFAULTENA_Msk | SCB_SHCSR_USGFAULTENA_Msk;
    SCB->CCR   |= SCB_CCR_DIV_0_TRP_Msk;     /* divisione intera per zero -> UsageFault (di default da' 0!) */

    /* 1. Oscillatore interno HSI16 acceso e stabile */
    RCC->CR |= RCC_CR_HSION;
    if (wait_bits(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) != HAL_OK) {
        return HAL_ERR_TIMEOUT;
    }

    /* 2. Flash: fino a 20 MHz bastano 0 wait-state (RM0440). Prefetch e cache accese. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY)
               | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    /* 3. Nessuna divisione: AHB = APB1 = APB2 = 16 MHz */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);

    /* 4. Clock di sistema = HSI16 (SW = 01), e verifica che il cambio sia avvenuto */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_0;
    return wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_0);
}

uint32_t hal_system_clock_hz(void)
{
    return HAL_SYSTEM_CLOCK_HZ;
}

HalResetCause hal_system_get_reset_cause(void)
{
    return reset_cause;
}

bool hal_system_get_last_fault(HalFaultRecord *out)
{
    if (!has_fault || out == 0) {
        return false;
    }
    *out = last_fault;
    return true;
}
```

5. **Sostituite tutto il contenuto** di `app/blink_app.c` con il seguente. Le 7 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=10,60-65
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: i tre puntatori separati diventano un unico puntatore a BlinkAppIo.
 *   Nessun #include di driver o HAL (tranne hal_common.h per HalStatus).
 * PASSO 15: con l'opzione CMake LAB_PROVA_BLOCCO=ON, girando il potenziometro
 *   a fondo corsa il programma si blocca apposta (per vedere il watchdog).
 * PASSO 16: con LAB_PROVA_FAULT=ON, a fondo corsa si divide per zero (fault).
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */

/* ---- PASSO 13: un solo puntatore alla "tabella" delle funzioni ---- */
static const BlinkAppIo *io;

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = io->get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (io->read_pot(&valore) == HAL_OK) {
#ifdef LAB_PROVA_BLOCCO
            if (valore > 4000u) {
                for (;;) {
                }                            /* blocco provocato: solo il watchdog ci tira fuori */
            }
#endif
#ifdef LAB_PROVA_FAULT
            if (valore > 4000u) {
                volatile uint32_t zero = 0u;     /* volatile: il compilatore non puo' "vedere" lo zero */
                ritardo = 1000u / zero;          /* UsageFault -> fault handler -> reset */
            }
#endif
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms */
    if ((now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}
```

6. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 30 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=11-13,19,45-53,69-81,92-95
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms   = hal_timer_get_ms,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step16 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

7. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 8 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7,11-12,50-52,72-73
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.16.0 LANGUAGES C ASM)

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
    services/blink_rate.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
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
    hal/hal_fault.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_blink_app)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

1. Compilate con la divisione per zero:

   ```bash
   cmake --preset firmware -DLAB_PROVA_FAULT=ON
   cmake --build --preset firmware --target flash
   ```

2. Girate tutto a destra: il LED resta acceso 2 s, poi il firmware riparte.

**Con il debugger**

(facoltativo):
1. Mettete un breakpoint in `segnala_reset_da_fault` e leggete `last_fault`.
2. In `cfsr`, il bit 25 (`0x02000000`) è `DIVBYZERO`.
3. Poi trovate la riga colpevole:

   ```bash
   arm-none-eabi-addr2line -e build/firmware/firmware.elf 0x<valore di pc>
   ```

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 2`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step16 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step16 -- .`, poi `git commit -am "passo 16"`.

**Risultato:** ```bash
strings build/firmware/firmware.bin | grep nucleo
```

Anche dal solo file binario si sa quale versione è installata.

Ricompilate con `-DLAB_PROVA_FAULT=OFF`.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| LED acceso 2 s a ogni avvio | C'è stato un fault: l'opzione `LAB_PROVA_FAULT` è ON | Ricompilate con `-DLAB_PROVA_FAULT=OFF` |
| `last_fault` vale sempre zero | La sezione `.noinit` viene azzerata dallo startup | Controllate che il linker script tenga `.noinit` fuori da `.bss` |
| La CPU resta ferma dopo un fault | Un `BKPT` senza debugger collegato | Il fault handler del lab non usa `BKPT`: controllate di non averlo aggiunto |

## Esercizio 17: il pulsante, con debounce

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step17`.

**Scenario e riferimenti alla dispensa**

- 📖 §30.2 (cosa NON fa un driver): decidere quando un segnale è "stabile" è logica. Quindi sta nei
  Services ed è testabile sul PC.
- 📖 §7.1: servizi tipici.

**Cosa farete**

- `hal_gpio`: `hal_gpio_init_input()` e `hal_gpio_read()`.
- `drivers/button_driver`: dice solo se B1 è premuto **adesso**. La polarità è in `board.h`.
- `services/debounce`: un cambio di stato è accettato solo dopo 3 campioni uguali, presi ogni
  10 ms. È logica pura, con il suo `test/test_debounce.c`.
- `BlinkAppIo` ha un nuovo campo, `read_button`. Ogni pressione alterna **pausa** (LED spento) e
  **ripresa**.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `hal/hal_gpio.h` con il seguente. Le 7 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=9,26-31
/*
 * hal_gpio.h -- uscite digitali.
 * Livello: HAL (guida par. 9.3 e 20.1).
 *
 * PASSO 02: un pin si identifica con un numero 0xPPNN
 *           (PP = porta: 01 = A, 02 = B, 03 = C; NN = numero del pin),
 *           come nell'esempio della guida al par. 20.1.
 * PASSO 08: le funzioni restituiscono un esito (pin inesistente -> HAL_ERR_PARAM).
 * PASSO 17: anche ingressi (senza pull interno: il circuito esterno decide il livello).
 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>
#include "hal_common.h"

typedef enum { GPIO_PIN_LOW = 0, GPIO_PIN_HIGH } GpioState;
typedef uint16_t GpioPin;

/** Configura il pin come uscita push-pull (abilita anche il clock della porta). */
HalStatus hal_gpio_init_output(GpioPin pin);

/** Porta l'uscita a livello alto o basso. */
HalStatus hal_gpio_write(GpioPin pin, GpioState state);

/** Configura il pin come ingresso digitale, senza resistenze di pull interne. */
HalStatus hal_gpio_init_input(GpioPin pin);

/** Legge il livello di un ingresso. */
HalStatus hal_gpio_read(GpioPin pin, GpioState *out_state);

#endif /* HAL_GPIO_H */
```

2. **Sostituite tutto il contenuto** di `hal/hal_gpio.c` con il seguente. Le 27 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=8,13,53-77
/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: MODER modificato solo sui 2 bit del pin [NO-07], BSRR [NO-11].
 * PASSO 05: porte e registri con i nomi CMSIS [NO-02].
 * PASSO 08: pin non validi rifiutati con HAL_ERR_PARAM invece di scrivere chissa' dove.
 * PASSO 17: ingressi.
 */
#include "hal_gpio.h"
#include "stm32g4xx.h"

#define MODER_INPUT   0u      /* valore a 2 bit: 00 = ingresso */
#define MODER_OUTPUT  1u      /* valore a 2 bit: 01 = uscita */

/* Indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC (codifica 0xPPNN di hal_gpio.h) */
static GPIO_TypeDef *const ports[4] = { 0, GPIOA, GPIOB, GPIOC };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

static int pin_is_valid(GpioPin pin)
{
    return pin_port(pin) >= 1u && pin_port(pin) <= 3u && pin_num(pin) <= 15u;
}

HalStatus hal_gpio_init_output(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    /* GPIOAEN e' il bit 0, GPIOBEN il bit 1, ... */
    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->OTYPER &= ~(1u << pin_num(pin));                       /* push-pull */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_OUTPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_write(GpioPin pin, GpioState state)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);
    port->BSRR = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
    return HAL_OK;
}

HalStatus hal_gpio_init_input(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->PUPDR &= ~(3u << shift);                               /* niente pull-up/pull-down */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_INPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_read(GpioPin pin, GpioState *out_state)
{
    if (!pin_is_valid(pin) || out_state == 0) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    *out_state = (port->IDR & (1u << pin_num(pin))) ? GPIO_PIN_HIGH : GPIO_PIN_LOW;
    return HAL_OK;
}
```

3. **Sostituite tutto il contenuto** di `drivers/board.h` con il seguente. Le 6 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=15-20
/*
 * board.h -- dove e' collegato cosa, sulla Nucleo-G474RE.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 11: la mappa dei pin esce dalla HAL. La HAL sa pilotare "un pin";
 * QUALE pin sia il LED dipende dalla scheda, non dal microcontrollore.
 * Cambiando scheda si cambia solo questo file.
 */
#ifndef BOARD_H
#define BOARD_H

#include "hal_gpio.h"

#define BOARD_PIN_LED   0x0105u   /* PA5: LD2 verde della Nucleo */

/* PASSO 17: B1 (pulsante blu) su PC13. Sulla Nucleo-G474RE (MB1367) il pulsante
   porta PC13 a VDD e c'e' un pull-down esterno: premuto = livello ALTO.
   VERIFICARE sullo schema della propria scheda: su altre Nucleo e' attivo basso. */
#define BOARD_PIN_BUTTON             0x030Du   /* PC13 */
#define BOARD_BUTTON_PRESSED_LEVEL   GPIO_PIN_HIGH
/* Il potenziometro e' su A0 = PA0 = ADC1_IN1: lo sa hal_adc_read_an0() */

#endif /* BOARD_H */
```

4. **Create** il file `drivers/button_driver.h` (21 righe) con questo contenuto:

```c
/*
 * button_driver.h -- il pulsante utente B1.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 17: dice solo se il pulsante e' premuto IN QUESTO ISTANTE (polarita'
 * gia' gestita). Il debounce e' logica, quindi sta in services/debounce
 * e si testa sul PC (guida par. 30.2: cosa NON fa un driver).
 */
#ifndef BUTTON_DRIVER_H
#define BUTTON_DRIVER_H

#include <stdbool.h>
#include "hal_common.h"

/** Configura il pin del pulsante come ingresso. */
HalStatus button_init(void);

/** *out_pressed = true se B1 e' premuto adesso (segnale grezzo, con rimbalzi). */
HalStatus button_read(bool *out_pressed);

#endif /* BUTTON_DRIVER_H */
```

5. **Create** il file `drivers/button_driver.c` (25 righe) con questo contenuto:

```c
/*
 * button_driver.c -- implementazione di button_driver.h con la HAL GPIO.
 * Livello: Drivers.
 */
#include "button_driver.h"
#include "board.h"
#include "hal_gpio.h"

HalStatus button_init(void)
{
    return hal_gpio_init_input(BOARD_PIN_BUTTON);
}

HalStatus button_read(bool *out_pressed)
{
    if (out_pressed == 0) {
        return HAL_ERR_PARAM;
    }
    GpioState level;
    HalStatus st = hal_gpio_read(BOARD_PIN_BUTTON, &level);
    if (st == HAL_OK) {
        *out_pressed = (level == BOARD_BUTTON_PRESSED_LEVEL);
    }
    return st;
}
```

6. **Create** il file `services/debounce.h` (37 righe) con questo contenuto:

```c
/*
 * debounce.h -- filtro anti-rimbalzo per ingressi digitali.
 * Livello: Services (guida par. 7): logica pura, testabile sul PC.
 *
 * PASSO 17: un pulsante meccanico "rimbalza" per qualche ms quando lo si preme:
 * senza filtro, una pressione verrebbe contata come 3-4 pressioni.
 *
 * Come AdcFilter, lo stato e' una struct posseduta da chi la usa: ogni
 * pulsante ha la SUA istanza, allocata staticamente senza malloc
 * (guida par. 14.4). I campi vanno usati solo tramite le funzioni.
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t required;   /**< campioni uguali consecutivi per accettare un cambio */
    uint8_t count;
    bool    stable;     /**< stato stabile attuale */
    bool    candidate;
} Debounce;

/** required: es. 3 campioni a 10 ms = 30 ms di stabilita'. */
void debounce_init(Debounce *d, uint8_t required, bool initial);

/**
 * Aggiunge un campione grezzo. Ritorna true UNA sola volta, nel momento
 * in cui lo stato stabile passa da "rilasciato" a "premuto".
 */
bool debounce_update(Debounce *d, bool raw);

/** Stato stabile corrente. */
bool debounce_is_pressed(const Debounce *d);

#endif /* DEBOUNCE_H */
```

7. **Create** il file `services/debounce.c` (37 righe) con questo contenuto:

```c
/*
 * debounce.c -- vedi debounce.h.
 * Livello: Services (logica pura, nessun include di HAL o driver).
 */
#include "debounce.h"

void debounce_init(Debounce *d, uint8_t required, bool initial)
{
    d->required  = (required == 0u) ? 1u : required;
    d->count     = 0u;
    d->stable    = initial;
    d->candidate = initial;
}

bool debounce_update(Debounce *d, bool raw)
{
    if (raw == d->stable) {
        d->count = 0u;                 /* nessun cambiamento in corso */
        return false;
    }
    if (raw != d->candidate) {
        d->candidate = raw;            /* inizia a contare un nuovo possibile cambio */
        d->count = 0u;
    }
    d->count++;
    if (d->count >= d->required) {
        d->stable = raw;
        d->count = 0u;
        return d->stable;              /* fronte di pressione: true solo se ora e' premuto */
    }
    return false;
}

bool debounce_is_pressed(const Debounce *d)
{
    return d->stable;
}
```

8. **Sostituite tutto il contenuto** di `app/blink_app.h` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=11,25
/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c.
 * PASSO 13: i puntatori a funzione sono raccolti in una struct (vtable,
 *   guida par. 13.1) passata dall'esterno. blink_app.c non include piu'
 *   nessun driver: usa solo quello che riceve. Chi la chiama decide se
 *   dietro ci sono i driver veri (main.c) o dei finti (test, passo 14).
 * PASSO 17: il pulsante B1 mette in pausa / fa ripartire il lampeggio.
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Cio' di cui l'applicazione ha bisogno dal mondo esterno. */
typedef struct {
    HalStatus (*read_pot)(uint16_t *out_value);   /**< posizione del potenziometro 0..4095 */
    HalStatus (*set_led)(bool on);                /**< accende/spegne il LED */
    uint32_t  (*get_ms)(void);                    /**< millisecondi dal boot */
    HalStatus (*read_button)(bool *out_pressed);  /**< PASSO 17: B1 premuto adesso? (grezzo) */
} BlinkAppIo;

/** Inizializza lo stato. `io` deve restare valida per tutta la vita del programma.
    HAL_ERR_PARAM se manca un puntatore. */
HalStatus blink_app_init(const BlinkAppIo *io);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

#endif /* BLINK_APP_H */
```

9. **Sostituite tutto il contenuto** di `app/blink_app.c` con il seguente. Le 29 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=11-13,19,23-24,35-37,41-42,52-54,85-99
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: i tre puntatori separati diventano un unico puntatore a BlinkAppIo.
 *   Nessun #include di driver o HAL (tranne hal_common.h per HalStatus).
 * PASSO 15: con l'opzione CMake LAB_PROVA_BLOCCO=ON, girando il potenziometro
 *   a fondo corsa il programma si blocca apposta (per vedere il watchdog).
 * PASSO 16: con LAB_PROVA_FAULT=ON, a fondo corsa si divide per zero (fault).
 * PASSO 17: pulsante con debounce; ogni pressione alterna pausa e lampeggio.
 *   Lo stato ora e' descritto da DUE booleani (in_pausa, e il guasto implicito
 *   in ritardo == RITARDO_GUASTO_MS): che succede se servono entrambi? (passo 18)
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"
#include "debounce.h"

#define RITARDO_GUASTO_MS  50u    /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS 20u    /* il potenziometro si legge 50 volte al secondo */
#define PERIODO_PULSANTE_MS 10u   /* PASSO 17: il pulsante si campiona ogni 10 ms... */
#define CAMPIONI_STABILI     3u   /* ...e deve restare uguale per 3 campioni = 30 ms */

/* ---- PASSO 13: un solo puntatore alla "tabella" delle funzioni ---- */
static const BlinkAppIo *io;

/* ---- Stato dell'applicazione: static = visibile solo in questo file ---- */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_led;
static AdcFilter filtro;
static Debounce  pulsante;               /* PASSO 17 */
static uint32_t  t_pulsante;
static bool      in_pausa;

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0
        || app_io->read_button == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    led_acceso = false;
    ritardo    = RITARDO_GUASTO_MS;
    t_lettura  = io->get_ms();
    t_led      = t_lettura;
    adc_filter_init(&filtro);
    debounce_init(&pulsante, CAMPIONI_STABILI, false);
    t_pulsante = t_lettura;
    in_pausa   = false;
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    /* Attivita' 1: lettura del potenziometro, ogni PERIODO_LETTURA_MS */
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        uint16_t valore;
        if (io->read_pot(&valore) == HAL_OK) {
#ifdef LAB_PROVA_BLOCCO
            if (valore > 4000u) {
                for (;;) {
                }                            /* blocco provocato: solo il watchdog ci tira fuori */
            }
#endif
#ifdef LAB_PROVA_FAULT
            if (valore > 4000u) {
                volatile uint32_t zero = 0u;     /* volatile: il compilatore non puo' "vedere" lo zero */
                ritardo = 1000u / zero;          /* UsageFault -> fault handler -> reset */
            }
#endif
            ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
        } else {
            ritardo = RITARDO_GUASTO_MS;     /* guasto visibile, non un LED fermo */
        }
    }

    /* Attivita' 3 (PASSO 17): pulsante, ogni PERIODO_PULSANTE_MS */
    if ((now - t_pulsante) >= PERIODO_PULSANTE_MS) {
        t_pulsante = now;
        bool premuto;
        if (io->read_button(&premuto) == HAL_OK && debounce_update(&pulsante, premuto)) {
            in_pausa = !in_pausa;            /* una pressione = un solo cambio, anche se rimbalza */
            if (in_pausa) {
                led_acceso = false;
                (void)io->set_led(false);    /* in pausa il LED resta spento */
            }
        }
    }

    /* Attivita' 2: cambio di stato del LED, ogni `ritardo` ms (non in pausa) */
    if (!in_pausa && (now - t_led) >= ritardo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}
```

10. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 6 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=14,36,44-45,51,94
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step17 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

11. **Sostituite tutto il contenuto** di `test/test_blink_app.c` con il seguente. Le 46 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=18,40-45,49-50,60,120-153,161-162
/*
 * test_blink_app.c -- test su PC dell'applicazione con una BlinkAppIo FINTA.
 * Guida par. 13.4 e 33: il mock si inietta attraverso la vtable.
 *
 * Il tempo e' finto anche lui: fake_now avanza solo quando lo decide il test,
 * quindi 10 secondi di funzionamento si simulano in pochi microsecondi.
 */
#include "unit_test.h"
#include "blink_app.h"
#include "blink_rate.h"

/* ---- Il mondo finto ---- */
static uint32_t  fake_now;
static uint16_t  fake_pot_value;
static HalStatus fake_pot_status;
static bool      fake_led_on;
static int       fake_led_toggles;
static bool      fake_button;

static HalStatus fake_read_pot(uint16_t *out_value)
{
    *out_value = fake_pot_value;
    return fake_pot_status;
}

static HalStatus fake_set_led(bool on)
{
    if (on != fake_led_on) {
        fake_led_toggles++;
    }
    fake_led_on = on;
    return HAL_OK;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static HalStatus fake_read_button(bool *out_pressed)
{
    *out_pressed = fake_button;
    return HAL_OK;
}

static const BlinkAppIo fake_io = {
    .read_pot = fake_read_pot,
    .set_led  = fake_set_led,
    .get_ms      = fake_get_ms,
    .read_button = fake_read_button,
};

static void setup(uint32_t start_ms, uint16_t pot, HalStatus pot_status)
{
    fake_now         = start_ms;
    fake_pot_value   = pot;
    fake_pot_status  = pot_status;
    fake_led_on      = false;
    fake_led_toggles = 0;
    fake_button      = false;
    CHECK_EQ(HAL_OK, blink_app_init(&fake_io));
}

/* Fa girare il super-loop per `ms` millisecondi simulati, un giro per ms */
static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        blink_app_step();
    }
}

/* Conta i cambi di stato del LED in una finestra di `ms`, dopo un assestamento di 1 s */
static int toggles_in(uint32_t ms)
{
    run_for(1000);
    fake_led_toggles = 0;
    run_for(ms);
    return fake_led_toggles;
}

/* ---- I test ---- */

static void test_init_rejects_missing_functions(void)
{
    BlinkAppIo incomplete = fake_io;
    incomplete.set_led = 0;
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(&incomplete));
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(0));
}

static void test_pot_at_minimum_blinks_fast(void)
{
    setup(0, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* 150 ms -> 20 cambi in 3 s */
}

static void test_pot_at_maximum_blinks_slow(void)
{
    setup(0, ADC_FULL_SCALE, HAL_OK);
    CHECK_EQ(11000 / BLINK_PERIOD_MAX_MS, toggles_in(11000)); /* 2200 ms -> 5 cambi in 11 s */
}

static void test_read_error_gives_fault_blink(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    CHECK_EQ(1000 / 50, toggles_in(1000));                    /* 50 ms -> 20 cambi in 1 s */
}

static void test_works_across_counter_wraparound(void)
{
    /* Il contatore a 32 bit ricomincia da zero dopo ~49,7 giorni. Si parte 1234 ms
       prima: dopo il secondo di assestamento la finestra di 3 s contiene lo zero.
       (1234 e non 1500: con un multiplo di 150 un cambio cadrebbe proprio su
       0xFFFFFFFF e anche il codice sbagliato "now >= t + periodo" passerebbe.) */
    setup(0xFFFFFFFFu - 1234u, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));
}

/* Simula una pressione "pulita" di 100 ms */
static void press_button(void)
{
    fake_button = true;
    run_for(100);
    fake_button = false;
    run_for(100);
}

static void test_button_pauses_and_resumes(void)
{
    setup(0, 0, HAL_OK);
    run_for(1000);
    press_button();
    CHECK(!fake_led_on);                                      /* in pausa: LED spento... */
    CHECK_EQ(0, toggles_in(3000));                            /* ...e fermo */
    press_button();
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* riparte */
}

static void test_bouncing_press_counts_once(void)
{
    setup(0, 0, HAL_OK);
    run_for(1000);
    /* rimbalzi: 4 ms premuto / 4 ms rilasciato per 40 ms, poi premuto stabile */
    for (int i = 0; i < 5; i++) {
        fake_button = true;  run_for(4);
        fake_button = false; run_for(4);
    }
    fake_button = true;  run_for(100);
    fake_button = false; run_for(100);
    CHECK_EQ(0, toggles_in(3000));                            /* UNA pausa, non pausa+ripresa+... */
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_pot_at_minimum_blinks_fast);
    RUN_TEST(test_pot_at_maximum_blinks_slow);
    RUN_TEST(test_read_error_gives_fault_blink);
    RUN_TEST(test_works_across_counter_wraparound);
    RUN_TEST(test_button_pauses_and_resumes);
    RUN_TEST(test_bouncing_press_counts_once);
    return TEST_SUMMARY();
}
```

12. **Create** il file `test/test_debounce.c` (55 righe) con questo contenuto:

```c
/*
 * test_debounce.c -- test su PC del servizio debounce (logica pura, guida par. 32.3).
 */
#include "debounce.h"
#include "unit_test.h"

static void test_press_needs_stable_samples(void)
{
    Debounce d;
    debounce_init(&d, 3u, false);
    CHECK(!debounce_update(&d, true));
    CHECK(!debounce_update(&d, true));
    CHECK(debounce_update(&d, true));      /* terzo campione uguale: pressione accettata */
    CHECK(debounce_is_pressed(&d));
}

static void test_bounce_is_rejected(void)
{
    Debounce d;
    debounce_init(&d, 3u, false);
    bool raw[] = { true, false, true, false, true, true, false };
    for (unsigned i = 0; i < sizeof raw / sizeof raw[0]; i++) {
        CHECK(!debounce_update(&d, raw[i]));
    }
    CHECK(!debounce_is_pressed(&d));
}

static void test_edge_is_reported_once(void)
{
    Debounce d;
    debounce_init(&d, 2u, false);
    int edges = 0;
    for (int i = 0; i < 10; i++) {
        edges += debounce_update(&d, true) ? 1 : 0;   /* pulsante tenuto premuto */
    }
    CHECK_EQ(1, edges);
}

static void test_release_does_not_report_edge(void)
{
    Debounce d;
    debounce_init(&d, 2u, true);           /* parte premuto */
    CHECK(!debounce_update(&d, false));
    CHECK(!debounce_update(&d, false));    /* rilascio accettato, ma non e' un "press" */
    CHECK(!debounce_is_pressed(&d));
}

int main(void)
{
    RUN_TEST(test_press_needs_stable_samples);
    RUN_TEST(test_bounce_is_rejected);
    RUN_TEST(test_edge_is_reported_once);
    RUN_TEST(test_release_does_not_report_edge);
    return TEST_SUMMARY();
}
```

13. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 6 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7,36-37,81-82,138
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.17.0 LANGUAGES C ASM)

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
    services/debounce.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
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
    hal/hal_fault.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c
    drivers/button_driver.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_debounce test_blink_app)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Premete B1: il LED si spegne e resta spento. Premete di nuovo: riparte.

> ⚠️ **Se il pulsante non risponde, o funziona "al contrario"**, controllate
> `BOARD_BUTTON_PRESSED_LEVEL` in `board.h`. Sulla Nucleo-G474RE (MB1367) B1 dovrebbe essere attivo
> **alto**, ma su altre Nucleo è attivo basso. Ancora una volta, si cambia una riga in un solo file.

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 3`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step17 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step17 -- .`, poi `git commit -am "passo 17"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Attività facoltativa

**Esercizio.** 1. In `blink_app.c` mettete `CAMPIONI_STABILI` a 1 e premete B1 più volte: ogni tanto una pressione
   viene contata due volte, perché il contatto rimbalza.
2. Lanciate `ctest`: `test_bouncing_press_counts_once` **fallisce**.
3. Rimettete 3.

**Domanda per il passo 18.** Ora lo stato dell'applicazione è dato da `in_pausa` più un "guasto"
implicito (`ritardo == 50`). Che cosa deve succedere se il sensore si guasta **mentre** si è in
pausa?

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| La pausa è attiva quando NON premete | Polarità del pulsante opposta | Cambiate `BOARD_BUTTON_PRESSED_LEVEL` in `board.h`: è l'unica riga da toccare |
| Una pressione cambia stato due volte | Debounce assente o troppo corto | 3 campioni stabili ogni 10 ms; `test_debounce` deve passare |
| `hal_gpio_read` restituisce sempre lo stesso valore | Pin non configurato come ingresso o clock della porta C spento | `hal_gpio_init_input()` abilita il clock della porta |

## Esercizio 18: la macchina a stati

**Durata stimata:** 35 minuti. **Tag della soluzione:** `lab4-step18`.

**Scenario e riferimenti alla dispensa**

- 📖 §23.1–23.2: perché le macchine a stati, e la terminologia (stato, evento, transizione, guard).
- 📖 §24.2–24.3: transizioni e guard condition.
- 📖 §25.1–25.2: l'implementazione `switch/case`, con il `default` che porta nello stato sicuro.
- 📖 §27.2: le fasi Input → Process → Output.
- 📖 §33.3: i test della macchina a stati.

**Cosa farete**

- `blink_app.c` è riscritto come macchina a stati `switch/case`, con tre stati:
  - `RUNNING`: lampeggio dal potenziometro;
  - `PAUSED`: LED spento;
  - `FAULT`: lampeggio a 50 ms.
- Transizioni:

  ```
             BUTTON                        SENSOR_FAIL
    RUNNING <------> PAUSED      RUNNING -------------> FAULT
                                 PAUSED  -------------> FAULT
                                 FAULT --BUTTON [sensore ok]--> RUNNING
  ```

- Il ciclo è diviso in tre fasi:
  1. **ingressi**, che producono eventi;
  2. **logica**, cioè lo `switch` sullo stato;
  3. **uscite**, che dipendono solo dallo stato.
- Il guasto resta segnalato finché l'operatore non lo **riconosce** con il pulsante, e solo se il
  sensore funziona di nuovo: è una *guard condition*.
- `blink_app_get_state()`, più 5 nuovi test.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `app/blink_app.h` con il seguente. Le 18 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=12-19,27-33,50-52
/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c.
 * PASSO 13: i puntatori a funzione sono raccolti in una struct (vtable,
 *   guida par. 13.1) passata dall'esterno. blink_app.c non include piu'
 *   nessun driver: usa solo quello che riceve. Chi la chiama decide se
 *   dietro ci sono i driver veri (main.c) o dei finti (test, passo 14).
 * PASSO 17: il pulsante B1 mette in pausa / fa ripartire il lampeggio.
 * PASSO 18: comportamento descritto da una macchina a stati (guida par. 23-25):
 *
 *            BUTTON                      SENSOR_FAIL
 *   RUNNING <------> PAUSED    RUNNING ------------> FAULT
 *                              PAUSED  ------------> FAULT
 *                              FAULT --BUTTON [sensore ok]--> RUNNING
 *
 *   LED: RUNNING = periodo dal potenziometro, PAUSED = spento, FAULT = 50 ms.
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Stati dell'applicazione (enum tipizzato: visibile per nome nel debugger, guida par. 34.2) */
typedef enum {
    APP_STATE_RUNNING = 0,
    APP_STATE_PAUSED,
    APP_STATE_FAULT,
} AppState;

/** Cio' di cui l'applicazione ha bisogno dal mondo esterno. */
typedef struct {
    HalStatus (*read_pot)(uint16_t *out_value);   /**< posizione del potenziometro 0..4095 */
    HalStatus (*set_led)(bool on);                /**< accende/spegne il LED */
    uint32_t  (*get_ms)(void);                    /**< millisecondi dal boot */
    HalStatus (*read_button)(bool *out_pressed);  /**< PASSO 17: B1 premuto adesso? (grezzo) */
} BlinkAppIo;

/** Inizializza lo stato. `io` deve restare valida per tutta la vita del programma.
    HAL_ERR_PARAM se manca un puntatore. */
HalStatus blink_app_init(const BlinkAppIo *io);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

/** Stato corrente (per i test, e per il display dal passo 22). */
AppState blink_app_get_state(void);

#endif /* BLINK_APP_H */
```

2. **Sostituite tutto il contenuto** di `app/blink_app.c` con il seguente. Le 130 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=6-13,21-23,26-33,36-37,41,44-136,146,148-150,153,161-164,167,169-170,172-174
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: le funzioni del mondo esterno arrivano dalla vtable BlinkAppIo.
 * PASSO 15/16: opzioni LAB_PROVA_BLOCCO / LAB_PROVA_FAULT (potenziometro a fondo corsa).
 * PASSO 17: pulsante con debounce.
 * PASSO 18: i booleani diventano una macchina a stati switch/case (guida par. 25).
 *   Il ciclo e' diviso in tre fasi (guida par. 27.2):
 *     1. ingressi  -> producono EVENTI
 *     2. logica    -> la macchina a stati decide lo STATO
 *     3. uscite    -> dipendono solo dallo stato
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"
#include "debounce.h"

#define RITARDO_GUASTO_MS   50u   /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS  20u   /* il potenziometro si legge 50 volte al secondo */
#define PERIODO_PULSANTE_MS 10u   /* il pulsante si campiona ogni 10 ms... */
#define CAMPIONI_STABILI     3u   /* ...e deve restare uguale per 3 campioni = 30 ms */

/* Eventi: cosa e' successo (guida par. 23.2) */
typedef enum {
    EVT_NONE = 0,
    EVT_BUTTON,        /* pulsante premuto (gia' filtrato) */
    EVT_SENSOR_OK,     /* lettura del potenziometro riuscita */
    EVT_SENSOR_FAIL,   /* lettura fallita */
} AppEvent;

static const BlinkAppIo *io;

static AppState  state;
static bool      sensore_ok;             /* esito dell'ultima lettura: serve alla guard condition */
static bool      led_acceso;
static uint32_t  ritardo;
static uint32_t  t_lettura;
static uint32_t  t_pulsante;
static uint32_t  t_led;
static AdcFilter filtro;
static Debounce  pulsante;

/* ---- 1. Ingressi: producono eventi ------------------------------------ */

static AppEvent poll_button(void)
{
    bool premuto;
    if (io->read_button(&premuto) != HAL_OK) {
        return EVT_NONE;
    }
    return debounce_update(&pulsante, premuto) ? EVT_BUTTON : EVT_NONE;
}

static AppEvent poll_sensor(void)
{
    uint16_t valore;
    if (io->read_pot(&valore) != HAL_OK) {
        sensore_ok = false;
        return EVT_SENSOR_FAIL;
    }
#ifdef LAB_PROVA_BLOCCO
    if (valore > 4000u) {
        for (;;) {
        }                                /* blocco provocato: solo il watchdog ci tira fuori */
    }
#endif
#ifdef LAB_PROVA_FAULT
    if (valore > 4000u) {
        volatile uint32_t zero = 0u;     /* volatile: il compilatore non puo' "vedere" lo zero */
        valore = (uint16_t)(1000u / zero);   /* UsageFault -> fault handler -> reset */
    }
#endif
    sensore_ok = true;
    ritardo = blink_period_from_adc(adc_filter_add(&filtro, valore));
    return EVT_SENSOR_OK;
}

/* ---- 2. Logica: la macchina a stati (guida par. 25.1) ----------------- */

static void enter_state(AppState next, uint32_t now)
{
    state = next;
    t_led = now;
    led_acceso = false;                  /* azione d'ingresso comune: si parte da LED spento */
    (void)io->set_led(false);
}

static void handle_event(AppEvent evt, uint32_t now)
{
    if (evt == EVT_NONE) {
        return;
    }
    switch (state) {
    case APP_STATE_RUNNING:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_PAUSED, now); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now); }
        break;

    case APP_STATE_PAUSED:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_RUNNING, now); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now); }   /* il guasto si vede anche in pausa */
        break;

    case APP_STATE_FAULT:
        /* Il guasto resta finche' l'operatore non lo riconosce con il pulsante,
           e solo se il sensore e' tornato a funzionare (guard condition, guida par. 24.3) */
        if (evt == EVT_BUTTON && sensore_ok) { enter_state(APP_STATE_RUNNING, now); }
        break;

    default:
        enter_state(APP_STATE_FAULT, now);   /* stato impossibile: si va nel sicuro */
        break;
    }
}

/* ---- 3. Uscite: dipendono SOLO dallo stato ----------------------------- */

static void update_outputs(uint32_t now)
{
    uint32_t periodo;
    switch (state) {
    case APP_STATE_RUNNING: periodo = ritardo;            break;
    case APP_STATE_FAULT:   periodo = RITARDO_GUASTO_MS;  break;
    default:                return;      /* PAUSED: LED spento e fermo */
    }
    if ((now - t_led) >= periodo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}

/* ---- API pubblica ------------------------------------------------------ */

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0
        || app_io->read_button == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    uint32_t now = io->get_ms();
    ritardo    = RITARDO_GUASTO_MS;
    sensore_ok = false;
    t_lettura  = now;
    t_pulsante = now;
    adc_filter_init(&filtro);
    debounce_init(&pulsante, CAMPIONI_STABILI, false);
    enter_state(APP_STATE_RUNNING, now);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    if ((now - t_pulsante) >= PERIODO_PULSANTE_MS) {
        t_pulsante = now;
        handle_event(poll_button(), now);
    }
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        handle_event(poll_sensor(), now);
    }
    update_outputs(now);
}

AppState blink_app_get_state(void)
{
    return state;
}
```

3. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=15,52
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step18 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

4. **Sostituite tutto il contenuto** di `test/test_blink_app.c` con il seguente. Le 62 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=154-210,220-224
/*
 * test_blink_app.c -- test su PC dell'applicazione con una BlinkAppIo FINTA.
 * Guida par. 13.4 e 33: il mock si inietta attraverso la vtable.
 *
 * Il tempo e' finto anche lui: fake_now avanza solo quando lo decide il test,
 * quindi 10 secondi di funzionamento si simulano in pochi microsecondi.
 */
#include "unit_test.h"
#include "blink_app.h"
#include "blink_rate.h"

/* ---- Il mondo finto ---- */
static uint32_t  fake_now;
static uint16_t  fake_pot_value;
static HalStatus fake_pot_status;
static bool      fake_led_on;
static int       fake_led_toggles;
static bool      fake_button;

static HalStatus fake_read_pot(uint16_t *out_value)
{
    *out_value = fake_pot_value;
    return fake_pot_status;
}

static HalStatus fake_set_led(bool on)
{
    if (on != fake_led_on) {
        fake_led_toggles++;
    }
    fake_led_on = on;
    return HAL_OK;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static HalStatus fake_read_button(bool *out_pressed)
{
    *out_pressed = fake_button;
    return HAL_OK;
}

static const BlinkAppIo fake_io = {
    .read_pot = fake_read_pot,
    .set_led  = fake_set_led,
    .get_ms      = fake_get_ms,
    .read_button = fake_read_button,
};

static void setup(uint32_t start_ms, uint16_t pot, HalStatus pot_status)
{
    fake_now         = start_ms;
    fake_pot_value   = pot;
    fake_pot_status  = pot_status;
    fake_led_on      = false;
    fake_led_toggles = 0;
    fake_button      = false;
    CHECK_EQ(HAL_OK, blink_app_init(&fake_io));
}

/* Fa girare il super-loop per `ms` millisecondi simulati, un giro per ms */
static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        blink_app_step();
    }
}

/* Conta i cambi di stato del LED in una finestra di `ms`, dopo un assestamento di 1 s */
static int toggles_in(uint32_t ms)
{
    run_for(1000);
    fake_led_toggles = 0;
    run_for(ms);
    return fake_led_toggles;
}

/* ---- I test ---- */

static void test_init_rejects_missing_functions(void)
{
    BlinkAppIo incomplete = fake_io;
    incomplete.set_led = 0;
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(&incomplete));
    CHECK_EQ(HAL_ERR_PARAM, blink_app_init(0));
}

static void test_pot_at_minimum_blinks_fast(void)
{
    setup(0, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* 150 ms -> 20 cambi in 3 s */
}

static void test_pot_at_maximum_blinks_slow(void)
{
    setup(0, ADC_FULL_SCALE, HAL_OK);
    CHECK_EQ(11000 / BLINK_PERIOD_MAX_MS, toggles_in(11000)); /* 2200 ms -> 5 cambi in 11 s */
}

static void test_read_error_gives_fault_blink(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    CHECK_EQ(1000 / 50, toggles_in(1000));                    /* 50 ms -> 20 cambi in 1 s */
}

static void test_works_across_counter_wraparound(void)
{
    /* Il contatore a 32 bit ricomincia da zero dopo ~49,7 giorni. Si parte 1234 ms
       prima: dopo il secondo di assestamento la finestra di 3 s contiene lo zero.
       (1234 e non 1500: con un multiplo di 150 un cambio cadrebbe proprio su
       0xFFFFFFFF e anche il codice sbagliato "now >= t + periodo" passerebbe.) */
    setup(0xFFFFFFFFu - 1234u, 0, HAL_OK);
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));
}

/* Simula una pressione "pulita" di 100 ms */
static void press_button(void)
{
    fake_button = true;
    run_for(100);
    fake_button = false;
    run_for(100);
}

static void test_button_pauses_and_resumes(void)
{
    setup(0, 0, HAL_OK);
    run_for(1000);
    press_button();
    CHECK(!fake_led_on);                                      /* in pausa: LED spento... */
    CHECK_EQ(0, toggles_in(3000));                            /* ...e fermo */
    press_button();
    CHECK_EQ(3000 / BLINK_PERIOD_MIN_MS, toggles_in(3000));   /* riparte */
}

static void test_bouncing_press_counts_once(void)
{
    setup(0, 0, HAL_OK);
    run_for(1000);
    /* rimbalzi: 4 ms premuto / 4 ms rilasciato per 40 ms, poi premuto stabile */
    for (int i = 0; i < 5; i++) {
        fake_button = true;  run_for(4);
        fake_button = false; run_for(4);
    }
    fake_button = true;  run_for(100);
    fake_button = false; run_for(100);
    CHECK_EQ(0, toggles_in(3000));                            /* UNA pausa, non pausa+ripresa+... */
}

/* ---- PASSO 18: macchina a stati ---- */

static void test_starts_running(void)
{
    setup(0, 2000, HAL_OK);
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_button_toggles_running_and_paused(void)
{
    setup(0, 2000, HAL_OK);
    run_for(100);
    press_button();
    CHECK_EQ(APP_STATE_PAUSED, blink_app_get_state());
    press_button();
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_sensor_failure_goes_to_fault_even_when_paused(void)
{
    setup(0, 2000, HAL_OK);
    run_for(100);
    press_button();
    fake_pot_status = HAL_ERR_TIMEOUT;
    run_for(100);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());
}

static void test_fault_is_latched_until_button(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    run_for(100);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());
    fake_pot_status = HAL_OK;                 /* il sensore torna a funzionare... */
    run_for(1000);
    CHECK_EQ(APP_STATE_FAULT, blink_app_get_state());   /* ...ma il guasto resta segnalato */
    press_button();
    CHECK_EQ(APP_STATE_RUNNING, blink_app_get_state());
}

static void test_button_ignored_while_sensor_still_failing(void)
{
    setup(0, 2000, HAL_ERR_TIMEOUT);
    run_for(100);
    /* Si controlla a OGNI millisecondo: un'uscita sbagliata verso RUNNING durerebbe
       meno di 20 ms (la lettura successiva riporterebbe in FAULT) e sfuggirebbe
       a un solo controllo finale. */
    bool sempre_fault = true;
    fake_button = true;                       /* guard condition falsa */
    for (int i = 0; i < 200; i++) {
        run_for(1);
        sempre_fault = sempre_fault && (blink_app_get_state() == APP_STATE_FAULT);
    }
    fake_button = false;
    CHECK(sempre_fault);
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_pot_at_minimum_blinks_fast);
    RUN_TEST(test_pot_at_maximum_blinks_slow);
    RUN_TEST(test_read_error_gives_fault_blink);
    RUN_TEST(test_works_across_counter_wraparound);
    RUN_TEST(test_button_pauses_and_resumes);
    RUN_TEST(test_bouncing_press_counts_once);
    RUN_TEST(test_starts_running);
    RUN_TEST(test_button_toggles_running_and_paused);
    RUN_TEST(test_sensor_failure_goes_to_fault_even_when_paused);
    RUN_TEST(test_fault_is_latched_until_button);
    RUN_TEST(test_button_ignored_while_sensor_still_failing);
    return TEST_SUMMARY();
}
```

5. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 1 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.18.0 LANGUAGES C ASM)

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
    services/debounce.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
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
    hal/hal_fault.c)
target_include_directories(hal PUBLIC ${CMAKE_SOURCE_DIR}/hal)
target_link_libraries(hal PRIVATE cmsis)

# PASSO 11: Drivers, usano la HAL (PUBLIC: i loro header includono hal_common.h)
add_library(drivers STATIC
    drivers/led_driver.c
    drivers/pot_driver.c
    drivers/button_driver.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_debounce test_blink_app)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

RUNNING ↔ PAUSED con B1, come prima.

Per vedere lo stato FAULT, usate la vtable come al passo 13. Simulate un sensore che si guasta per
5 s ogni 10 s:

```c
static HalStatus pot_intermittente(uint16_t *v)
{
    if ((hal_timer_get_ms() / 5000u) % 2u) {
        return HAL_ERR_TIMEOUT;              /* 5 s guasto... */
    }
    return pot_read_raw(v);                  /* ...5 s ok */
}
...
.read_pot = pot_intermittente,
```

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 3`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step18 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step18 -- .`, poi `git commit -am "passo 18"`.

**Risultato:** - Quando arriva il guasto, il LED va in lampeggio rapido, **anche se eravate in pausa**.
- Quando il sensore torna a funzionare, il LED **resta** in guasto (*latch*).
- Se premete B1 mentre il sensore è ancora guasto, la pressione viene ignorata: la guard è falsa.
- Se premete B1 nei 5 s "buoni", si torna in RUNNING.

### Attività facoltativa

**Esercizio.** Disegnate la tabella stati × eventi, e confrontatela con l'approccio a tabella di
transizione del 📖 §26. Quando conviene una e quando l'altra?

*Fine della parte centrale della Sessione 2: avete la HAL di riferimento e la macchina a stati
applicativa.*

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Il sistema resta in FAULT | È voluto: dal guasto si esce solo con B1 **e** sensore di nuovo buono | Ripristinate il sensore, poi premete B1 |
| Un test della macchina a stati fallisce | Manca la guardia o un evento non è gestito in uno stato | Ogni `case` deve gestire tutti e tre gli eventi; leggete il nome del test che fallisce |

# Parte 3: una periferica nuova sull'architettura pulita (display I2C)

## Esercizio 19: HAL I2C, e il display risponde?

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step19`.

**Scenario e riferimenti alla dispensa**

- 📖 §21: HAL per i bus di comunicazione (stessa idea di `hal_spi` e `hal_uart`).
- 📖 §21.3: configurazione con una struct a campi nominati (`I2cConfig`).
- 📖 §19.2: una HAL senza gestione degli errori produce bug silenti.

**Cosa farete**

- Nuovo modulo `hal/hal_i2c.h` / `.c`:
  - I2C1 su **PB8 (SCL) / PB9 (SDA)**, in *alternate function* 4, open-drain;
  - 400 kHz (valore `TIMINGR` di ST per I2CCLK = 16 MHz);
  - timeout su ogni attesa, e NACK riportato come `HAL_ERR_NACK`;
  - `hal_i2c_probe()` manda solo l'indirizzo e guarda se qualcuno risponde.
- `hal_gpio_internal.h` contiene `hal_gpio_init_alternate()`: è riservato alla HAL, i livelli
  superiori non lo vedono.
- `board.h`: collegamenti e indirizzo dell'OLED (0x3C).
- In `main.c`, al boot:
  - **2 lampi lenti** = display trovato;
  - **10 lampi rapidi** = display assente.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `hal/hal_common.h` con il seguente. Le 2 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=16-17
/*
 * hal_common.h -- tipi comuni a tutta la HAL.
 * Livello: HAL.
 *
 * PASSO 08: ogni funzione HAL che fa I/O restituisce un esito
 * (guida par. 19.1, principio 5) con un enum tipizzato (guida par. 34.2).
 */
#ifndef HAL_COMMON_H
#define HAL_COMMON_H

typedef enum {
    HAL_OK = 0,          /**< operazione riuscita */
    HAL_ERR_PARAM,       /**< parametro non valido (pin, canale, puntatore nullo) */
    HAL_ERR_TIMEOUT,     /**< la periferica non ha risposto in tempo */
    HAL_ERR_NOT_READY,   /**< periferica non inizializzata */
    HAL_ERR_NACK,        /**< PASSO 19: il dispositivo I2C non ha risposto (assente o indirizzo sbagliato) */
    HAL_ERR_BUS,         /**< PASSO 19: bus non utilizzabile */
} HalStatus;

#endif /* HAL_COMMON_H */
```

2. **Sostituite tutto il contenuto** di `hal/hal_gpio.c` con il seguente. Le 26 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=9,12,17-18,82-103
/*
 * hal_gpio.c -- implementazione di hal_gpio.h per STM32G474.
 * Livello: HAL.
 *
 * PASSO 02: MODER modificato solo sui 2 bit del pin [NO-07], BSRR [NO-11].
 * PASSO 05: porte e registri con i nomi CMSIS [NO-02].
 * PASSO 08: pin non validi rifiutati con HAL_ERR_PARAM invece di scrivere chissa' dove.
 * PASSO 17: ingressi.
 * PASSO 19: alternate function (hal_gpio_internal.h) per le periferiche.
 */
#include "hal_gpio.h"
#include "hal_gpio_internal.h"
#include "stm32g4xx.h"

#define MODER_INPUT   0u      /* valore a 2 bit: 00 = ingresso */
#define MODER_OUTPUT  1u      /* valore a 2 bit: 01 = uscita */
#define MODER_AF      2u      /* valore a 2 bit: 10 = alternate function */
#define PUPDR_PULLUP  1u

/* Indice 1 = GPIOA, 2 = GPIOB, 3 = GPIOC (codifica 0xPPNN di hal_gpio.h) */
static GPIO_TypeDef *const ports[4] = { 0, GPIOA, GPIOB, GPIOC };

static uint32_t pin_port(GpioPin pin) { return (uint32_t)(pin >> 8); }
static uint32_t pin_num(GpioPin pin)  { return (uint32_t)(pin & 0xFFu); }

static int pin_is_valid(GpioPin pin)
{
    return pin_port(pin) >= 1u && pin_port(pin) <= 3u && pin_num(pin) <= 15u;
}

HalStatus hal_gpio_init_output(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    /* GPIOAEN e' il bit 0, GPIOBEN il bit 1, ... */
    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->OTYPER &= ~(1u << pin_num(pin));                       /* push-pull */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_OUTPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_write(GpioPin pin, GpioState state)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t mask = 1u << pin_num(pin);
    port->BSRR = (state == GPIO_PIN_HIGH) ? mask : (mask << 16);
    return HAL_OK;
}

HalStatus hal_gpio_init_input(GpioPin pin)
{
    if (!pin_is_valid(pin)) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t shift = 2u * pin_num(pin);

    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    port->PUPDR &= ~(3u << shift);                               /* niente pull-up/pull-down */
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_INPUT << shift);
    return HAL_OK;
}

HalStatus hal_gpio_read(GpioPin pin, GpioState *out_state)
{
    if (!pin_is_valid(pin) || out_state == 0) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    *out_state = (port->IDR & (1u << pin_num(pin))) ? GPIO_PIN_HIGH : GPIO_PIN_LOW;
    return HAL_OK;
}

HalStatus hal_gpio_init_alternate(GpioPin pin, uint8_t af, bool open_drain, bool pull_up)
{
    if (!pin_is_valid(pin) || af > 15u) {
        return HAL_ERR_PARAM;
    }
    GPIO_TypeDef *port = ports[pin_port(pin)];
    uint32_t n     = pin_num(pin);
    uint32_t shift = 2u * n;

    RCC->AHB2ENR |= (1u << (RCC_AHB2ENR_GPIOAEN_Pos + pin_port(pin) - 1u));

    /* AFR[0] per i pin 0..7, AFR[1] per 8..15: 4 bit per pin */
    port->AFR[n / 8u] = (port->AFR[n / 8u] & ~(0xFu << (4u * (n % 8u)))) | ((uint32_t)af << (4u * (n % 8u)));

    if (open_drain) port->OTYPER |=  (1u << n);
    else            port->OTYPER &= ~(1u << n);

    port->PUPDR = (port->PUPDR & ~(3u << shift)) | ((pull_up ? PUPDR_PULLUP : 0u) << shift);
    port->MODER = (port->MODER & ~(3u << shift)) | (MODER_AF << shift);
    return HAL_OK;
}
```

3. **Create** il file `hal/hal_gpio_internal.h` (18 righe) con questo contenuto:

```c
/*
 * hal_gpio_internal.h -- USO INTERNO della HAL (hal_gpio.c <-> hal_i2c.c, ...).
 *
 * PASSO 19: "alternate function" e' un concetto STM32: un pin viene ceduto a
 * una periferica (qui I2C1). Le periferiche della HAL ne hanno bisogno,
 * i driver e l'applicazione no: per questo non sta in hal_gpio.h.
 */
#ifndef HAL_GPIO_INTERNAL_H
#define HAL_GPIO_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_gpio.h"

/** Cede il pin alla periferica `af` (0..15, tabella AF del datasheet). */
HalStatus hal_gpio_init_alternate(GpioPin pin, uint8_t af, bool open_drain, bool pull_up);

#endif /* HAL_GPIO_INTERNAL_H */
```

4. **Create** il file `hal/hal_i2c.h` (36 righe) con questo contenuto:

```c
/*
 * hal_i2c.h -- bus I2C master, trasferimenti in scrittura bloccanti con timeout.
 * Livello: HAL (guida par. 21: stessa idea di hal_spi.h / hal_uart.h).
 *
 * PASSO 19: solo scrittura (al display non serve altro) e probe.
 */
#ifndef HAL_I2C_H
#define HAL_I2C_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

typedef enum {
    HAL_I2C_BUS_1 = 0,   /**< Nucleo-G474RE: I2C1 su PB8 (SCL, Arduino D15) e PB9 (SDA, Arduino D14) */
    HAL_I2C_BUS_COUNT
} HalI2cBus;

/** Configurazione con campi nominati (guida par. 21.3). */
typedef struct {
    HalI2cBus bus;
    uint32_t  speed_hz;      /**< 100000 (standard) oppure 400000 (fast) */
} I2cConfig;

HalStatus hal_i2c_init(const I2cConfig *cfg);

/** true se un dispositivo risponde (ACK) all'indirizzo a 7 bit `addr7`. */
bool hal_i2c_probe(HalI2cBus bus, uint8_t addr7);

/**
 * Scrive `len` byte (1..255) al dispositivo `addr7`: START, indirizzo, dati, STOP.
 * HAL_ERR_NACK se il dispositivo non risponde, HAL_ERR_TIMEOUT se il bus e' bloccato.
 */
HalStatus hal_i2c_write(HalI2cBus bus, uint8_t addr7, const uint8_t *data, uint16_t len);

#endif /* HAL_I2C_H */
```

5. **Create** il file `hal/hal_i2c.c` (139 righe) con questo contenuto:

```c
/*
 * hal_i2c.c -- I2C1 dello STM32G474 in modalita' master, polling con timeout.
 * Livello: HAL.
 * Richiede hal_timer_init() gia' eseguita (i timeout usano il tick).
 *
 * PASSO 19: ogni attesa ha un timeout e ogni NACK viene riportato: un display
 * staccato non deve mai bloccare il lampeggio del LED.
 */
#include "hal_i2c.h"
#include "hal_timer.h"
#include "hal_gpio_internal.h"
#include "stm32g4xx.h"

#define I2C_TIMEOUT_MS   10u
#define I2C1_AF          4u                       /* PB8/PB9 -> AF4 = I2C1 (datasheet, tabella AF) */
#define PIN_I2C1_SCL     0x0208u                  /* PB8 = Arduino D15 */
#define PIN_I2C1_SDA     0x0209u                  /* PB9 = Arduino D14 */

/* TIMINGR per I2CCLK = 16 MHz (RM0440, "Examples of timing settings"):
   valori calcolati da ST, non a occhio. Se cambia il clock vanno ricalcolati (CubeMX). */
#define TIMINGR_16MHZ_100KHZ  0x30420F13u
#define TIMINGR_16MHZ_400KHZ  0x10320309u

static I2C_TypeDef *bus_regs(HalI2cBus bus)
{
    return (bus == HAL_I2C_BUS_1) ? I2C1 : 0;
}

/* Attende un bit di ISR; se arriva un NACK si interrompe subito */
static HalStatus wait_isr(I2C_TypeDef *i2c, uint32_t flag)
{
    uint32_t start = hal_timer_get_ms();
    while ((i2c->ISR & flag) == 0u) {
        if ((i2c->ISR & I2C_ISR_NACKF) != 0u) {
            return HAL_ERR_NACK;
        }
        if ((hal_timer_get_ms() - start) > I2C_TIMEOUT_MS) {
            return HAL_ERR_TIMEOUT;
        }
    }
    return HAL_OK;
}

/* Chiude la transazione: aspetta lo STOP automatico e pulisce i flag */
static HalStatus finish(I2C_TypeDef *i2c, HalStatus status)
{
    uint32_t start = hal_timer_get_ms();
    while ((i2c->ISR & I2C_ISR_STOPF) == 0u) {
        if ((hal_timer_get_ms() - start) > I2C_TIMEOUT_MS) {
            status = HAL_ERR_TIMEOUT;
            break;
        }
    }
    if ((i2c->ISR & I2C_ISR_NACKF) != 0u && status == HAL_OK) {
        status = HAL_ERR_NACK;
    }
    i2c->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    i2c->CR2 = 0u;
    return status;
}

static HalStatus start_write(I2C_TypeDef *i2c, uint8_t addr7, uint16_t len)
{
    uint32_t start = hal_timer_get_ms();
    while ((i2c->ISR & I2C_ISR_BUSY) != 0u) {
        if ((hal_timer_get_ms() - start) > I2C_TIMEOUT_MS) {
            return HAL_ERR_TIMEOUT;               /* bus bloccato (es. SDA tenuto basso) */
        }
    }
    i2c->ICR = I2C_ICR_STOPCF | I2C_ICR_NACKCF;
    /* SADD = indirizzo << 1 (modo 7 bit), RD_WRN = 0 (scrittura), STOP automatico a fine conteggio */
    i2c->CR2 = ((uint32_t)addr7 << 1)
             | ((uint32_t)len << I2C_CR2_NBYTES_Pos)
             | I2C_CR2_AUTOEND
             | I2C_CR2_START;
    return HAL_OK;
}

HalStatus hal_i2c_init(const I2cConfig *cfg)
{
    if (cfg == 0 || bus_regs(cfg->bus) == 0) {
        return HAL_ERR_PARAM;
    }
    uint32_t timing;
    if (cfg->speed_hz == 100000u)      timing = TIMINGR_16MHZ_100KHZ;
    else if (cfg->speed_hz == 400000u) timing = TIMINGR_16MHZ_400KHZ;
    else                               return HAL_ERR_PARAM;

    /* Pin in alternate function, open-drain (obbligatorio per I2C), pull-up interni
       come rinforzo: i moduli OLED hanno di solito gia' i loro pull-up da 4.7-10 kOhm */
    if (hal_gpio_init_alternate(PIN_I2C1_SCL, I2C1_AF, true, true) != HAL_OK ||
        hal_gpio_init_alternate(PIN_I2C1_SDA, I2C1_AF, true, true) != HAL_OK) {
        return HAL_ERR_PARAM;
    }

    RCC->CCIPR &= ~RCC_CCIPR_I2C1SEL;            /* I2C1SEL = 00: clock = PCLK1 = 16 MHz */
    RCC->APB1ENR1 |= RCC_APB1ENR1_I2C1EN;
    (void)RCC->APB1ENR1;

    I2C1->CR1 &= ~I2C_CR1_PE;                    /* TIMINGR si scrive solo a periferica spenta */
    I2C1->TIMINGR = timing;
    I2C1->CR1 |= I2C_CR1_PE;
    return HAL_OK;
}

bool hal_i2c_probe(HalI2cBus bus, uint8_t addr7)
{
    I2C_TypeDef *i2c = bus_regs(bus);
    if (i2c == 0 || (i2c->CR1 & I2C_CR1_PE) == 0u) {
        return false;
    }
    if (start_write(i2c, addr7, 0u) != HAL_OK) {   /* 0 byte: solo indirizzo + STOP */
        return false;
    }
    return finish(i2c, HAL_OK) == HAL_OK;
}

HalStatus hal_i2c_write(HalI2cBus bus, uint8_t addr7, const uint8_t *data, uint16_t len)
{
    I2C_TypeDef *i2c = bus_regs(bus);
    if (i2c == 0 || data == 0 || len == 0u || len > 255u) {
        return HAL_ERR_PARAM;
    }
    if ((i2c->CR1 & I2C_CR1_PE) == 0u) {
        return HAL_ERR_BUS;
    }
    HalStatus st = start_write(i2c, addr7, len);
    if (st != HAL_OK) {
        return st;
    }
    for (uint16_t i = 0; i < len; i++) {
        st = wait_isr(i2c, I2C_ISR_TXIS);          /* TXIS: pronto per il prossimo byte */
        if (st != HAL_OK) {
            break;
        }
        i2c->TXDR = data[i];
    }
    return finish(i2c, st);
}
```

6. **Sostituite tutto il contenuto** di `drivers/board.h` con il seguente. Le 8 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=13,22-28
/*
 * board.h -- dove e' collegato cosa, sulla Nucleo-G474RE.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 11: la mappa dei pin esce dalla HAL. La HAL sa pilotare "un pin";
 * QUALE pin sia il LED dipende dalla scheda, non dal microcontrollore.
 * Cambiando scheda si cambia solo questo file.
 */
#ifndef BOARD_H
#define BOARD_H

#include "hal_gpio.h"
#include "hal_i2c.h"

#define BOARD_PIN_LED   0x0105u   /* PA5: LD2 verde della Nucleo */

/* PASSO 17: B1 (pulsante blu) su PC13. Sulla Nucleo-G474RE (MB1367) il pulsante
   porta PC13 a VDD e c'e' un pull-down esterno: premuto = livello ALTO.
   VERIFICARE sullo schema della propria scheda: su altre Nucleo e' attivo basso. */
#define BOARD_PIN_BUTTON             0x030Du   /* PC13 */
#define BOARD_BUTTON_PRESSED_LEVEL   GPIO_PIN_HIGH

/* PASSO 19: display OLED SSD1306 128x64 su I2C1.
   Collegamenti: VCC -> 3V3, GND -> GND, SCL -> D15 (PB8), SDA -> D14 (PB9).
   Indirizzo 0x3C (alcuni moduli 0x3D: ponticello "ADDR" sul retro). */
#define BOARD_OLED_I2C_BUS    HAL_I2C_BUS_1
#define BOARD_OLED_I2C_ADDR   0x3Cu
#define BOARD_OLED_I2C_HZ     400000u
/* Il potenziometro e' su A0 = PA0 = ADC1_IN1: lo sa hal_adc_read_an0() */

#endif /* BOARD_H */
```

7. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 29 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=16-17,34,38-39,57,91-110,128-130
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 * PASSO 19 -- Bus I2C e ricerca del display: al boot 2 lampi lenti = display
 *   trovato, 10 lampi rapidi = display assente (il firmware funziona lo stesso).
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include <stdbool.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "hal_i2c.h"
#include "board.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step19 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

/* PASSO 19: configurazione con campi nominati (guida par. 21.3) */
static const I2cConfig oled_i2c = {
    .bus      = BOARD_OLED_I2C_BUS,
    .speed_hz = BOARD_OLED_I2C_HZ,
};

/* PASSO 19: il display risponde? Bloccante, ma siamo nell'init (watchdog spento) */
static void segnala_display(bool trovato)
{
    uint32_t lampi = trovato ? 2u : 10u;
    uint32_t ms    = trovato ? 300u : 60u;
    for (uint32_t i = 0; i < lampi; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(ms);
        (void)led_set(false);
        hal_timer_delay_ms(ms);
    }
    hal_timer_delay_ms(500);
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)hal_i2c_init(&oled_i2c);
    segnala_display(hal_i2c_probe(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR));

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

8. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 3 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7,74-75
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.19.0 LANGUAGES C ASM)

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
    services/debounce.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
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
    drivers/button_driver.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_debounce test_blink_app)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

1. Accendete **senza** display: 10 lampi rapidi, poi il lampeggio normale. Il firmware funziona lo
   stesso.
2. Collegate l'OLED (vedi [collegamenti](#materiale-e-collegamenti)) e premete RESET: 2 lampi lenti.

> Se non viene trovato, provate l'indirizzo `0x3D` in `board.h`. Alcuni moduli hanno il ponticello
> "ADDR" sul retro.

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 3`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step19 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step19 -- .`, poi `git commit -am "passo 19"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| 10 lampi rapidi all'avvio con il display collegato | Il display non risponde all'indirizzo 0x3C | SCL→D15 (PB8), SDA→D14 (PB9), VCC→3V3, GND; provate `0x3D` in `board.h` |
| Con il display collegato la scheda non parte, senza sì | PB8 è anche BOOT0: il pull-up del modulo fa partire il bootloader | Verificate con STM32CubeProgrammer l'option byte `nSWBOOT0`; con `nSWBOOT0 = 0` BOOT0 non dipende più da PB8 |
| `HAL_ERR_TIMEOUT` sul bus | SDA tenuto basso da un trasferimento interrotto | Togliete e ridate alimentazione al display |

## Esercizio 20: driver SH1106, schermo tutto bianco

**Durata stimata:** 25 minuti. **Tag della soluzione:** `lab4-step20`.

**Scenario e riferimenti alla dispensa**

- 📖 §8.2 e §30.1: il driver conosce **solo** il protocollo del controller. Non sa cos'è una
  lettera: quello è compito di un servizio (passo 21).
- I moduli da 1.3" montano l'SH1106, quelli da 0.96" l'SSD1306. Si somigliano molto, ma l'SH1106
  conosce **solo** l'indirizzamento a pagine: i comandi "finestra" `0x21`/`0x22` dell'SSD1306 li
  ignora e l'immagine esce a caso. Il driver usa solo comandi validi su entrambi.
- 📖 §8: tutto questo resta chiuso nel driver e in `board.h`. HAL, servizi e applicazione non
  sanno quale controller c'è dietro.

**Cosa farete**

- `drivers/sh1106_driver`:
  - `sh1106_init()`: probe, poi la sequenza di accensione del controller (pompa di carica interna,
    orientamento, contrasto…), **un comando per ogni scrittura I2C**;
  - `sh1106_write_page()`: scrive una delle 8 "pagine" orizzontali, alte 8 pixel. Prima sceglie la
    pagina (`0xB0` + n) e la colonna di partenza (`0x00` + bassa, `0x10` + alta), poi invia i 128 byte.
- `board.h`:
  - `BOARD_OLED_I2C_HZ` passa a **100 kHz**, la velocità del codice di riferimento collaudato;
  - `BOARD_OLED_COL_OFFSET = 2`: la RAM dell'SH1106 è larga 132 colonne e il vetro parte dalla
    colonna 2.
- In `main.c`, se il display risponde, tutte le pagine vengono scritte a `0xFF`.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `drivers/board.h` con il seguente. Le 7 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=23,28-33
/*
 * board.h -- dove e' collegato cosa, sulla Nucleo-G474RE.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 11: la mappa dei pin esce dalla HAL. La HAL sa pilotare "un pin";
 * QUALE pin sia il LED dipende dalla scheda, non dal microcontrollore.
 * Cambiando scheda si cambia solo questo file.
 */
#ifndef BOARD_H
#define BOARD_H

#include "hal_gpio.h"
#include "hal_i2c.h"

#define BOARD_PIN_LED   0x0105u   /* PA5: LD2 verde della Nucleo */

/* PASSO 17: B1 (pulsante blu) su PC13. Sulla Nucleo-G474RE (MB1367) il pulsante
   porta PC13 a VDD e c'e' un pull-down esterno: premuto = livello ALTO.
   VERIFICARE sullo schema della propria scheda: su altre Nucleo e' attivo basso. */
#define BOARD_PIN_BUTTON             0x030Du   /* PC13 */
#define BOARD_BUTTON_PRESSED_LEVEL   GPIO_PIN_HIGH

/* PASSO 19: display OLED 128x64 su I2C1.
   Collegamenti: VCC -> 3V3, GND -> GND, SCL -> D15 (PB8), SDA -> D14 (PB9).
   Indirizzo 0x3C (alcuni moduli 0x3D: ponticello "ADDR" sul retro). */
#define BOARD_OLED_I2C_BUS    HAL_I2C_BUS_1
#define BOARD_OLED_I2C_ADDR   0x3Cu
/* PASSO 20: modulo da 1.3" con controller SH1106. 100 kHz come il codice di
   riferimento collaudato; 400 kHz (gia' previsto in hal_i2c.c) dopo averlo provato. */
#define BOARD_OLED_I2C_HZ     100000u
/* Colonna del primo pixel visibile: la RAM dell'SH1106 e' larga 132 colonne e il
   vetro parte dalla 2. Se l'immagine e' spostata di 2 pixel, cambiare solo qui. */
#define BOARD_OLED_COL_OFFSET 2u
/* Il potenziometro e' su A0 = PA0 = ADC1_IN1: lo sa hal_adc_read_an0() */

#endif /* BOARD_H */
```

2. **Create** il file `drivers/sh1106_driver.h` (35 righe) con questo contenuto:

```c
/*
 * sh1106_driver.h -- display OLED 128x64 con controller SH1106 su I2C.
 * Livello: Drivers (guida par. 8 e 30).
 *
 * PASSO 20: il driver conosce SOLO il protocollo del controller (sequenza di
 * accensione, indirizzamento delle pagine). Non sa disegnare lettere: quello
 * sara' un servizio (passo 21).
 *
 * Memoria del display: 8 "pagine" orizzontali alte 8 righe; ogni byte e' una
 * colonna di 8 pixel (bit 0 = riga in alto della pagina).
 * L'SH1106 (moduli da 1.3") ha una RAM larga 132 colonne: le 128 visibili
 * partono dalla colonna BOARD_OLED_COL_OFFSET (di solito 2).
 */
#ifndef SH1106_DRIVER_H
#define SH1106_DRIVER_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

#define SH1106_WIDTH   128u
#define SH1106_HEIGHT   64u
#define SH1106_PAGES   (SH1106_HEIGHT / 8u)

/** Cerca il display (bus I2C gia' inizializzato) e invia la sequenza di accensione.
    HAL_ERR_NACK se il display non risponde. */
HalStatus sh1106_init(void);

/** true se sh1106_init() e' riuscita. */
bool sh1106_is_ready(void);

/** Scrive una pagina intera (128 byte) nella memoria del display. page: 0..7. */
HalStatus sh1106_write_page(uint8_t page, const uint8_t data[SH1106_WIDTH]);

#endif /* SH1106_DRIVER_H */
```

3. **Create** il file `drivers/sh1106_driver.c` (123 righe) con questo contenuto:

```c
/*
 * sh1106_driver.c -- implementazione di sh1106_driver.h con la HAL I2C.
 * Livello: Drivers.
 * Riferimento: datasheet SH1106 (Sino Wealth), par. "I2C-bus interface" e "Commands".
 *
 * L'SH1106 conosce solo l'indirizzamento a PAGINE: pagina con 0xB0+n,
 * colonna con 0x00+bassa / 0x10+alta. Non ha i comandi "finestra" 0x21/0x22
 * dell'SH1106: un driver per SH1106 su questo display mostra pixel a caso.
 */
#include "sh1106_driver.h"
#include "board.h"
#include "hal_i2c.h"

/* Primo byte di ogni trasferimento I2C ("control byte"): dice al controller
   se i byte che seguono sono comandi o dati per la RAM video */
#define CTRL_COMMANDS      0x00u
#define CTRL_DATA          0x40u

/* Comandi usati */
#define CMD_DISPLAY_OFF        0xAEu
#define CMD_DISPLAY_ON         0xAFu
#define CMD_SET_CLOCK_DIV      0xD5u
#define CMD_SET_MULTIPLEX      0xA8u
#define CMD_SET_OFFSET         0xD3u
#define CMD_SET_START_LINE     0x40u
#define CMD_CHARGE_PUMP        0x8Du
#define CMD_MEMORY_MODE        0x20u
#define CMD_SEG_REMAP          0xA1u   /* colonna 127 a sinistra: immagine non specchiata */
#define CMD_COM_SCAN_DEC       0xC8u   /* righe dal basso: immagine non capovolta */
#define CMD_SET_COM_PINS       0xDAu
#define CMD_SET_CONTRAST       0x81u
#define CMD_SET_PRECHARGE      0xD9u
#define CMD_SET_VCOM_DESELECT  0xDBu
#define CMD_RESUME_RAM         0xA4u
#define CMD_NORMAL_DISPLAY     0xA6u
#define CMD_SET_PAGE           0xB0u   /* + numero di pagina 0..7 */
#define CMD_SET_COL_LOW        0x00u   /* + 4 bit bassi della colonna */
#define CMD_SET_COL_HIGH       0x10u   /* + 4 bit alti della colonna */

static bool ready;

/* Sequenza di accensione, un comando (con eventuale argomento) per riga.
   E' la stessa di un modulo SH1106: i comandi in piu' (pompa di carica,
   modo memoria) l'SH1106 li accetta senza effetti collaterali. */
static const uint8_t init_cmds[][2] = {
    { CMD_DISPLAY_OFF,       0u    },
    { CMD_SET_CLOCK_DIV,     0x80u },  /* valore di reset consigliato */
    { CMD_SET_MULTIPLEX,     0x3Fu },  /* 64 righe */
    { CMD_SET_OFFSET,        0x00u },
    { CMD_SET_START_LINE,    0u    },
    { CMD_CHARGE_PUMP,       0x14u },  /* pompa di carica interna ON: i moduli a 3.3 V ne hanno bisogno */
    { CMD_MEMORY_MODE,       0x02u },  /* indirizzamento a pagine */
    { CMD_SEG_REMAP,         0u    },
    { CMD_COM_SCAN_DEC,      0u    },
    { CMD_SET_COM_PINS,      0x12u },  /* 128x64 */
    { CMD_SET_CONTRAST,      0x8Fu },
    { CMD_SET_PRECHARGE,     0xF1u },
    { CMD_SET_VCOM_DESELECT, 0x40u },
    { CMD_RESUME_RAM,        0u    },
    { CMD_NORMAL_DISPLAY,    0u    },
    { CMD_DISPLAY_ON,        0u    },
};

/* Comandi che vogliono un byte di argomento */
static bool has_arg(uint8_t cmd)
{
    return cmd == CMD_SET_CLOCK_DIV || cmd == CMD_SET_MULTIPLEX || cmd == CMD_SET_OFFSET ||
           cmd == CMD_CHARGE_PUMP   || cmd == CMD_MEMORY_MODE   || cmd == CMD_SET_COM_PINS ||
           cmd == CMD_SET_CONTRAST  || cmd == CMD_SET_PRECHARGE || cmd == CMD_SET_VCOM_DESELECT;
}

/* Un comando per trasferimento I2C: control byte 0x00 + comando (+ argomento) */
static HalStatus send_cmd(uint8_t cmd, uint8_t arg, bool with_arg)
{
    const uint8_t pkt[3] = { CTRL_COMMANDS, cmd, arg };
    return hal_i2c_write(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR, pkt, with_arg ? 3u : 2u);
}

HalStatus sh1106_init(void)
{
    ready = false;
    if (!hal_i2c_probe(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR)) {
        return HAL_ERR_NACK;                 /* cablaggio, alimentazione o indirizzo (0x3D?) */
    }
    HalStatus st = HAL_OK;
    for (uint32_t i = 0; i < sizeof init_cmds / sizeof init_cmds[0] && st == HAL_OK; i++) {
        st = send_cmd(init_cmds[i][0], init_cmds[i][1], has_arg(init_cmds[i][0]));
    }
    ready = (st == HAL_OK);
    return st;
}

bool sh1106_is_ready(void)
{
    return ready;
}

HalStatus sh1106_write_page(uint8_t page, const uint8_t data[SH1106_WIDTH])
{
    if (page >= SH1106_PAGES || data == 0) {
        return HAL_ERR_PARAM;
    }
    if (!ready) {
        return HAL_ERR_NOT_READY;
    }

    /* 1. Posizione di scrittura: pagina e prima colonna visibile */
    const uint8_t col = BOARD_OLED_COL_OFFSET;
    HalStatus st = send_cmd((uint8_t)(CMD_SET_PAGE | page), 0u, false);
    if (st == HAL_OK) st = send_cmd((uint8_t)(CMD_SET_COL_LOW  | (col & 0x0Fu)), 0u, false);
    if (st == HAL_OK) st = send_cmd((uint8_t)(CMD_SET_COL_HIGH | (col >> 4)),   0u, false);
    if (st != HAL_OK) {
        return st;
    }

    /* 2. Dati: control byte + 128 colonne in un unico trasferimento (~12 ms a 100 kHz) */
    uint8_t buf[1u + SH1106_WIDTH];
    buf[0] = CTRL_DATA;
    for (uint32_t i = 0; i < SH1106_WIDTH; i++) {
        buf[1u + i] = data[i];
    }
    return hal_i2c_write(BOARD_OLED_I2C_BUS, BOARD_OLED_I2C_ADDR, buf, (uint16_t)sizeof buf);
}
```

4. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 20 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=18,44,59,113-124,143-147
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 * PASSO 19 -- Bus I2C e ricerca del display: al boot 2 lampi lenti = display
 *   trovato, 10 lampi rapidi = display assente (il firmware funziona lo stesso).
 * PASSO 20 -- Driver SH1106: il display si accende con tutti i pixel bianchi.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include <stdbool.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "hal_i2c.h"
#include "board.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "sh1106_driver.h"
#include "blink_app.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step20 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

/* PASSO 19: configurazione con campi nominati (guida par. 21.3) */
static const I2cConfig oled_i2c = {
    .bus      = BOARD_OLED_I2C_BUS,
    .speed_hz = BOARD_OLED_I2C_HZ,
};

/* PASSO 19: il display risponde? Bloccante, ma siamo nell'init (watchdog spento) */
static void segnala_display(bool trovato)
{
    uint32_t lampi = trovato ? 2u : 10u;
    uint32_t ms    = trovato ? 300u : 60u;
    for (uint32_t i = 0; i < lampi; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(ms);
        (void)led_set(false);
        hal_timer_delay_ms(ms);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 20: prova del driver, tutte le 8 pagine a 0xFF = tutti i pixel accesi */
static void display_tutto_acceso(void)
{
    uint8_t pagina[SH1106_WIDTH];
    for (uint32_t i = 0; i < SH1106_WIDTH; i++) {
        pagina[i] = 0xFFu;
    }
    for (uint8_t p = 0; p < SH1106_PAGES; p++) {
        (void)sh1106_write_page(p, pagina);
    }
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)hal_i2c_init(&oled_i2c);
    bool display_ok = (sh1106_init() == HAL_OK);   /* PASSO 20: probe + sequenza di accensione */
    segnala_display(display_ok);
    if (display_ok) {
        display_tutto_acceso();
    }

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

5. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 3 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7,83-84
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.20.0 LANGUAGES C ASM)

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
    services/debounce.c)
target_include_directories(services PUBLIC ${CMAKE_SOURCE_DIR}/services)

# PASSO 13: Application. Vede solo services e i tipi comuni (hal_common.h):
# le funzioni dei driver le riceve da main.c attraverso BlinkAppIo.
add_library(app STATIC
    app/blink_app.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_debounce test_blink_app)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Il display si accende tutto bianco, bordi compresi.

> Se l'immagine è specchiata o capovolta (passo 21), cambiate `0xA1`/`0xA0` (specchio orizzontale)
> o `0xC8`/`0xC0` (verticale) nella sequenza di init. Se la scritta è spostata di 2 pixel (modulo
> con un vero SSD1306), mettete `BOARD_OLED_COL_OFFSET` a 0.

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 3`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step20 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step20 -- .`, poi `git commit -am "passo 20"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Display trovato ma schermo nero | Pompa di carica spenta o sequenza di accensione incompleta | Controllate che tutti i 16 comandi di `init_cmds` vengano inviati con esito `HAL_OK` |
| Pixel casuali, immagine a pezzi | Driver per SSD1306 su un modulo SH1106 (comandi `0x21`/`0x22`) | Usate l'indirizzamento a pagine: `0xB0`+pagina, `0x00`/`0x10`+colonna |
| Una striscia di 2 pixel spenta o sporca su un bordo | Offset di colonna sbagliato | `BOARD_OLED_COL_OFFSET`: 2 per SH1106, 0 per un SSD1306 vero |

## Esercizio 21: framebuffer e font, "HELLO"

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step21`.

**Scenario e riferimenti alla dispensa**

- 📖 §7: disegnare è logica, non hardware, quindi sta nei Services e si testa sul PC.
- 📖 §2.2 e §14.4: allocazione statica, niente `malloc`.
- 📖 §3.1: risorse limitate. Il framebuffer occupa più di 1 KB su 96: guardate la riga RAM della
  build.

**Cosa farete**

- `services/gfx`:
  - un **framebuffer** da 1 KB in RAM, organizzato come la memoria del display;
  - `gfx_set_pixel()` con *clipping* (fuori dallo schermo non scrive niente);
  - `gfx_text()` con un font 5×7 (`services/font5x7`).
- `test/test_gfx.c`.
- In `main.c` si disegna nel framebuffer, poi si inviano le 8 pagine.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Create** il file `services/font5x7.h` (19 righe) con questo contenuto:

```c
/*
 * font5x7.h -- font bitmap 5x7 per caratteri ASCII da ' ' a 'Z'.
 * Livello: Services (dati costanti in flash, guida par. 3.1).
 * Le minuscole vengono disegnate come maiuscole.
 */
#ifndef FONT5X7_H
#define FONT5X7_H

#include <stdint.h>

#define FONT5X7_WIDTH    5u
#define FONT5X7_HEIGHT   7u
#define FONT5X7_FIRST   ' '
#define FONT5X7_LAST    'Z'

/** 5 colonne del carattere (bit 0 = riga in alto). Carattere sconosciuto -> '?'. */
const uint8_t *font5x7_glyph(char c);

#endif /* FONT5X7_H */
```

2. **Create** il file `services/font5x7.c` (50 righe) con questo contenuto:

```c
/*
 * font5x7.c -- vedi font5x7.h.
 * Font 5x7 classico, una riga per carattere: 5 byte = 5 colonne.
 * "static const": la tabella resta in flash e non occupa RAM.
 */
#include "font5x7.h"

static const uint8_t font_table[(FONT5X7_LAST - FONT5X7_FIRST) + 1][FONT5X7_WIDTH] = {
    {0x00,0x00,0x00,0x00,0x00}, /* ' ' */  {0x00,0x00,0x5F,0x00,0x00}, /* '!' */
    {0x00,0x07,0x00,0x07,0x00}, /* '"' */  {0x14,0x7F,0x14,0x7F,0x14}, /* '#' */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* '$' */  {0x23,0x13,0x08,0x64,0x62}, /* '%' */
    {0x36,0x49,0x55,0x22,0x50}, /* '&' */  {0x00,0x05,0x03,0x00,0x00}, /* ''' */
    {0x00,0x1C,0x22,0x41,0x00}, /* '(' */  {0x00,0x41,0x22,0x1C,0x00}, /* ')' */
    {0x14,0x08,0x3E,0x08,0x14}, /* '*' */  {0x08,0x08,0x3E,0x08,0x08}, /* '+' */
    {0x00,0x50,0x30,0x00,0x00}, /* ',' */  {0x08,0x08,0x08,0x08,0x08}, /* '-' */
    {0x00,0x60,0x60,0x00,0x00}, /* '.' */  {0x20,0x10,0x08,0x04,0x02}, /* '/' */
    {0x3E,0x51,0x49,0x45,0x3E}, /* '0' */  {0x00,0x42,0x7F,0x40,0x00}, /* '1' */
    {0x42,0x61,0x51,0x49,0x46}, /* '2' */  {0x21,0x41,0x45,0x4B,0x31}, /* '3' */
    {0x18,0x14,0x12,0x7F,0x10}, /* '4' */  {0x27,0x45,0x45,0x45,0x39}, /* '5' */
    {0x3C,0x4A,0x49,0x49,0x30}, /* '6' */  {0x01,0x71,0x09,0x05,0x03}, /* '7' */
    {0x36,0x49,0x49,0x49,0x36}, /* '8' */  {0x06,0x49,0x49,0x29,0x1E}, /* '9' */
    {0x00,0x36,0x36,0x00,0x00}, /* ':' */  {0x00,0x56,0x36,0x00,0x00}, /* ';' */
    {0x08,0x14,0x22,0x41,0x00}, /* '<' */  {0x14,0x14,0x14,0x14,0x14}, /* '=' */
    {0x00,0x41,0x22,0x14,0x08}, /* '>' */  {0x02,0x01,0x51,0x09,0x06}, /* '?' */
    {0x32,0x49,0x79,0x41,0x3E}, /* '@' */  {0x7E,0x11,0x11,0x11,0x7E}, /* 'A' */
    {0x7F,0x49,0x49,0x49,0x36}, /* 'B' */  {0x3E,0x41,0x41,0x41,0x22}, /* 'C' */
    {0x7F,0x41,0x41,0x22,0x1C}, /* 'D' */  {0x7F,0x49,0x49,0x49,0x41}, /* 'E' */
    {0x7F,0x09,0x09,0x09,0x01}, /* 'F' */  {0x3E,0x41,0x49,0x49,0x7A}, /* 'G' */
    {0x7F,0x08,0x08,0x08,0x7F}, /* 'H' */  {0x00,0x41,0x7F,0x41,0x00}, /* 'I' */
    {0x20,0x40,0x41,0x3F,0x01}, /* 'J' */  {0x7F,0x08,0x14,0x22,0x41}, /* 'K' */
    {0x7F,0x40,0x40,0x40,0x40}, /* 'L' */  {0x7F,0x02,0x0C,0x02,0x7F}, /* 'M' */
    {0x7F,0x04,0x08,0x10,0x7F}, /* 'N' */  {0x3E,0x41,0x41,0x41,0x3E}, /* 'O' */
    {0x7F,0x09,0x09,0x09,0x06}, /* 'P' */  {0x3E,0x41,0x51,0x21,0x5E}, /* 'Q' */
    {0x7F,0x09,0x19,0x29,0x46}, /* 'R' */  {0x46,0x49,0x49,0x49,0x31}, /* 'S' */
    {0x01,0x01,0x7F,0x01,0x01}, /* 'T' */  {0x3F,0x40,0x40,0x40,0x3F}, /* 'U' */
    {0x1F,0x20,0x40,0x20,0x1F}, /* 'V' */  {0x3F,0x40,0x38,0x40,0x3F}, /* 'W' */
    {0x63,0x14,0x08,0x14,0x63}, /* 'X' */  {0x07,0x08,0x70,0x08,0x07}, /* 'Y' */
    {0x61,0x51,0x49,0x45,0x43}, /* 'Z' */
};

const uint8_t *font5x7_glyph(char c)
{
    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c < FONT5X7_FIRST || c > FONT5X7_LAST) {
        c = '?';
    }
    return font_table[c - FONT5X7_FIRST];
}
```

3. **Create** il file `services/gfx.h` (35 righe) con questo contenuto:

```c
/*
 * gfx.h -- grafica minima su framebuffer monocromatico 128x64.
 * Livello: Services (guida par. 7): logica pura, nessun hardware, testabile sul PC.
 *
 * PASSO 21: si disegna in RAM (framebuffer); poi chi possiede il display
 * prende le pagine con gfx_get_page() e le manda al driver SH1106.
 * Il framebuffer ha la stessa organizzazione della RAM del display:
 * [pagina][colonna], ogni byte = 8 pixel in verticale (bit 0 = in alto).
 */
#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#define GFX_WIDTH    128u
#define GFX_HEIGHT    64u
#define GFX_PAGES    (GFX_HEIGHT / 8u)
#define GFX_CHAR_W     6u   /**< 5 pixel + 1 di spazio */
#define GFX_LINE_H     8u

/** Cancella il framebuffer (non il display). */
void gfx_clear(void);

/** Accende/spegne un pixel. Fuori dallo schermo: ignorato (clipping). */
void gfx_set_pixel(int x, int y, bool on);
bool gfx_get_pixel(int x, int y);

/** Scrive testo con font 5x7; (x, y) = angolo in alto a sinistra. Ritorna la x finale. */
int gfx_text(int x, int y, const char *text);

/** I 128 byte della pagina `page` (0..7), pronti per sh1106_write_page(). */
const uint8_t *gfx_get_page(uint8_t page);

#endif /* GFX_H */
```

4. **Create** il file `services/gfx.c` (52 righe) con questo contenuto:

```c
/*
 * gfx.c -- implementazione di gfx.h.
 * Livello: Services (logica pura).
 */
#include <string.h>
#include "gfx.h"
#include "font5x7.h"

/* 8 x 128 = 1 KB di RAM: allocazione statica, niente malloc (guida par. 2.2) */
static uint8_t framebuffer[GFX_PAGES][GFX_WIDTH];

void gfx_clear(void)
{
    memset(framebuffer, 0, sizeof framebuffer);
}

void gfx_set_pixel(int x, int y, bool on)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return;                          /* clipping: niente scritture fuori dall'array */
    }
    uint8_t mask = (uint8_t)(1u << (y % 8));
    if (on) framebuffer[y / 8][x] |= mask;
    else    framebuffer[y / 8][x] &= (uint8_t)~mask;
}

bool gfx_get_pixel(int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return false;
    }
    return (framebuffer[y / 8][x] & (1u << (y % 8))) != 0u;
}

int gfx_text(int x, int y, const char *text)
{
    for (; text != 0 && *text != '\0'; text++) {
        const uint8_t *glyph = font5x7_glyph(*text);
        for (int col = 0; col < (int)FONT5X7_WIDTH; col++) {
            for (int row = 0; row < (int)FONT5X7_HEIGHT; row++) {
                gfx_set_pixel(x + col, y + row, (glyph[col] >> row) & 1u);
            }
        }
        x += (int)GFX_CHAR_W;
    }
    return x;
}

const uint8_t *gfx_get_page(uint8_t page)
{
    return (page < GFX_PAGES) ? framebuffer[page] : 0;
}
```

5. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 12 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=19,47,61,115-117,119-123,148
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 * PASSO 19 -- Bus I2C e ricerca del display: al boot 2 lampi lenti = display
 *   trovato, 10 lampi rapidi = display assente (il firmware funziona lo stesso).
 * PASSO 20 -- Driver SH1106: il display si accende con tutti i pixel bianchi.
 * PASSO 21 -- Framebuffer e font (services/gfx): sul display compare "HELLO".
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include <stdbool.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "hal_i2c.h"
#include "board.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "sh1106_driver.h"
#include "blink_app.h"
#include "gfx.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step21 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

/* PASSO 19: configurazione con campi nominati (guida par. 21.3) */
static const I2cConfig oled_i2c = {
    .bus      = BOARD_OLED_I2C_BUS,
    .speed_hz = BOARD_OLED_I2C_HZ,
};

/* PASSO 19: il display risponde? Bloccante, ma siamo nell'init (watchdog spento) */
static void segnala_display(bool trovato)
{
    uint32_t lampi = trovato ? 2u : 10u;
    uint32_t ms    = trovato ? 300u : 60u;
    for (uint32_t i = 0; i < lampi; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(ms);
        (void)led_set(false);
        hal_timer_delay_ms(ms);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 21: si disegna nel framebuffer, poi si inviano le 8 pagine al display.
   (Al passo 20 qui c'era display_tutto_acceso(): stessa scrittura, dati diversi.) */
static void display_hello(void)
{
    gfx_clear();
    gfx_text(34, 16, "HELLO");
    gfx_text(10, 40, "NUCLEO-G474RE");
    for (uint8_t p = 0; p < GFX_PAGES; p++) {
        (void)sh1106_write_page(p, gfx_get_page(p));
    }
}

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)hal_i2c_init(&oled_i2c);
    bool display_ok = (sh1106_init() == HAL_OK);   /* PASSO 20: probe + sequenza di accensione */
    segnala_display(display_ok);
    if (display_ok) {
        display_hello();
    }

    (void)blink_app_init(&app_io);

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

6. **Create** il file `test/test_gfx.c` (63 righe) con questo contenuto:

```c
/*
 * test_gfx.c -- test su PC del servizio grafico (logica pura, guida par. 32.3).
 */
#include "gfx.h"
#include "font5x7.h"
#include "unit_test.h"

static void test_pixel_set_and_clear(void)
{
    gfx_clear();
    gfx_set_pixel(10, 20, true);
    CHECK(gfx_get_pixel(10, 20));
    gfx_set_pixel(10, 20, false);
    CHECK(!gfx_get_pixel(10, 20));
}

static void test_pixel_lands_in_the_right_byte(void)
{
    gfx_clear();
    gfx_set_pixel(3, 20, true);           /* riga 20 -> pagina 2, bit 20 % 8 = 4 */
    CHECK_EQ(1u << 4, gfx_get_page(2)[3]);
    CHECK_EQ(0, gfx_get_page(1)[3]);
}

static void test_out_of_screen_is_clipped(void)
{
    gfx_clear();
    gfx_set_pixel(-1, 0, true);           /* con i sanitizer, un accesso fuori array farebbe fallire il test */
    gfx_set_pixel(128, 0, true);
    gfx_set_pixel(0, 64, true);
    gfx_text(124, 60, "WWW");             /* testo che esce dallo schermo */
    CHECK(!gfx_get_pixel(-1, 0));
    CHECK(gfx_get_page(8) == 0);
}

static void test_text_draws_glyph_columns(void)
{
    gfx_clear();
    int end = gfx_text(0, 0, "1");
    CHECK_EQ(6, end);
    /* '1' = {0x00,0x42,0x7F,0x40,0x00}: colonna 2 tutta accesa (righe 0..6) */
    for (int row = 0; row < 7; row++) {
        CHECK(gfx_get_pixel(2, row));
    }
    CHECK(!gfx_get_pixel(0, 3));          /* colonna 0 vuota */
    CHECK(!gfx_get_pixel(5, 3));          /* colonna di spaziatura */
}

static void test_lowercase_renders_as_uppercase(void)
{
    CHECK(font5x7_glyph('m') == font5x7_glyph('M'));
    CHECK(font5x7_glyph('~') == font5x7_glyph('?'));
}

int main(void)
{
    RUN_TEST(test_pixel_set_and_clear);
    RUN_TEST(test_pixel_lands_in_the_right_byte);
    RUN_TEST(test_out_of_screen_is_clipped);
    RUN_TEST(test_text_draws_glyph_columns);
    RUN_TEST(test_lowercase_renders_as_uppercase);
    return TEST_SUMMARY();
}
```

7. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 5 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7,37-39,142
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.21.0 LANGUAGES C ASM)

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
    app/blink_app.c)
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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

foreach(t test_blink_rate test_debounce test_blink_app test_gfx)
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Compaiono "HELLO" e "NUCLEO-G474RE".

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 4`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step21 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step21 -- .`, poi `git commit -am "passo 21"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Attività facoltativa

**Esercizio.** Nel test `test_out_of_screen_is_clipped`, togliete il controllo dei limiti in
`gfx_set_pixel()` e lanciate `ctest`. AddressSanitizer segnala la scrittura fuori dall'array. Sulla
MCU avreste corrotto in silenzio la variabile successiva.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Scritta specchiata | Rimappatura delle colonne | Nella sequenza di init cambiate `0xA1` con `0xA0` |
| Scritta capovolta | Direzione di scansione delle righe | Cambiate `0xC8` con `0xC0` |
| Lettere illeggibili | Ordine dei bit del font | Ogni byte è una colonna: bit 0 = riga in alto |
| `test_gfx` fallisce sul clipping | Pixel fuori schermo scritti in memoria | `gfx_set_pixel()` deve ignorare x ≥ 128 o y ≥ 64 |

## Esercizio 22: la UI mostra i valori, ma blocca il loop

**Durata stimata:** 35 minuti. **Tag della soluzione:** `lab4-step22`.

**Scenario e riferimenti alla dispensa**

- 📖 §6: la UI è logica applicativa, e dei dati legge solo i getter (📖 §17.3: niente globali).
- 📖 §18.2: separare i componenti non critici (il display) da quelli critici (il LED, il guasto).
  Se il display manca, il LED continua.
- 📖 §27.3: ora il tempo di ciclo lo decide la funzione più lenta…

**Cosa farete**

- `app/ui.h` / `.c`: un modulo Application con la sua vtable `UiIo` (`write_page`, `get_ms`).
  Ogni 200 ms ridisegna nel framebuffer:
  - stato;
  - periodo;
  - valore del potenziometro, con una barra;
  - "UI MAX", il tempo massimo passato dentro `ui_step()`.

  Poi invia **tutte** le 8 pagine.
- `gfx`: rettangoli e barra. `blink_app`: funzioni di lettura (*getter*) per la UI.
- `test/test_ui.c`, con un display finto.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `services/gfx.h` con il seguente. Le 8 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=9,33-39
/*
 * gfx.h -- grafica minima su framebuffer monocromatico 128x64.
 * Livello: Services (guida par. 7): logica pura, nessun hardware, testabile sul PC.
 *
 * PASSO 21: si disegna in RAM (framebuffer); poi chi possiede il display
 * prende le pagine con gfx_get_page() e le manda al driver SH1106.
 * Il framebuffer ha la stessa organizzazione della RAM del display:
 * [pagina][colonna], ogni byte = 8 pixel in verticale (bit 0 = in alto).
 * PASSO 22: rettangoli e barra proporzionale.
 */
#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#define GFX_WIDTH    128u
#define GFX_HEIGHT    64u
#define GFX_PAGES    (GFX_HEIGHT / 8u)
#define GFX_CHAR_W     6u   /**< 5 pixel + 1 di spazio */
#define GFX_LINE_H     8u

/** Cancella il framebuffer (non il display). */
void gfx_clear(void);

/** Accende/spegne un pixel. Fuori dallo schermo: ignorato (clipping). */
void gfx_set_pixel(int x, int y, bool on);
bool gfx_get_pixel(int x, int y);

/** Scrive testo con font 5x7; (x, y) = angolo in alto a sinistra. Ritorna la x finale. */
int gfx_text(int x, int y, const char *text);

/** Rettangolo pieno (on = acceso/spento) o solo bordo. Le parti fuori schermo vengono tagliate. */
void gfx_fill_rect(int x, int y, int w, int h, bool on);
void gfx_rect(int x, int y, int w, int h);

/** Barra orizzontale: bordo + riempimento proporzionale a value/max. */
void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max);

/** I 128 byte della pagina `page` (0..7), pronti per sh1106_write_page(). */
const uint8_t *gfx_get_page(uint8_t page);

#endif /* GFX_H */
```

2. **Sostituite tutto il contenuto** di `services/gfx.c` con il seguente. Le 34 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=49-82
/*
 * gfx.c -- implementazione di gfx.h.
 * Livello: Services (logica pura).
 */
#include <string.h>
#include "gfx.h"
#include "font5x7.h"

/* 8 x 128 = 1 KB di RAM: allocazione statica, niente malloc (guida par. 2.2) */
static uint8_t framebuffer[GFX_PAGES][GFX_WIDTH];

void gfx_clear(void)
{
    memset(framebuffer, 0, sizeof framebuffer);
}

void gfx_set_pixel(int x, int y, bool on)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return;                          /* clipping: niente scritture fuori dall'array */
    }
    uint8_t mask = (uint8_t)(1u << (y % 8));
    if (on) framebuffer[y / 8][x] |= mask;
    else    framebuffer[y / 8][x] &= (uint8_t)~mask;
}

bool gfx_get_pixel(int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return false;
    }
    return (framebuffer[y / 8][x] & (1u << (y % 8))) != 0u;
}

int gfx_text(int x, int y, const char *text)
{
    for (; text != 0 && *text != '\0'; text++) {
        const uint8_t *glyph = font5x7_glyph(*text);
        for (int col = 0; col < (int)FONT5X7_WIDTH; col++) {
            for (int row = 0; row < (int)FONT5X7_HEIGHT; row++) {
                gfx_set_pixel(x + col, y + row, (glyph[col] >> row) & 1u);
            }
        }
        x += (int)GFX_CHAR_W;
    }
    return x;
}

void gfx_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            gfx_set_pixel(xx, yy, on);
        }
    }
}

void gfx_rect(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    gfx_fill_rect(x, y, w, 1, true);
    gfx_fill_rect(x, y + h - 1, w, 1, true);
    gfx_fill_rect(x, y, 1, h, true);
    gfx_fill_rect(x + w - 1, y, 1, h, true);
}

void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max)
{
    gfx_rect(x, y, w, h);
    if (max == 0u || w <= 4 || h <= 4) {
        return;
    }
    if (value > max) {
        value = max;
    }
    int inner  = w - 4;                  /* 1 px di bordo + 1 px di spazio per lato */
    int filled = (int)(((uint32_t)inner * value + max / 2u) / max);   /* arrotondato */
    gfx_fill_rect(x + 2, y + 2, filled, h - 4, true);
}

const uint8_t *gfx_get_page(uint8_t page)
{
    return (page < GFX_PAGES) ? framebuffer[page] : 0;
}
```

3. **Sostituite tutto il contenuto** di `app/blink_app.h` con il seguente. Le 11 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=20,51,54-62
/*
 * blink_app.h -- l'applicazione: il LED lampeggia con il periodo scelto
 * dal potenziometro.
 * Livello: Application (guida par. 6).
 *
 * PASSO 12: la logica esce da main.c.
 * PASSO 13: i puntatori a funzione sono raccolti in una struct (vtable,
 *   guida par. 13.1) passata dall'esterno. blink_app.c non include piu'
 *   nessun driver: usa solo quello che riceve. Chi la chiama decide se
 *   dietro ci sono i driver veri (main.c) o dei finti (test, passo 14).
 * PASSO 17: il pulsante B1 mette in pausa / fa ripartire il lampeggio.
 * PASSO 18: comportamento descritto da una macchina a stati (guida par. 23-25):
 *
 *            BUTTON                      SENSOR_FAIL
 *   RUNNING <------> PAUSED    RUNNING ------------> FAULT
 *                              PAUSED  ------------> FAULT
 *                              FAULT --BUTTON [sensore ok]--> RUNNING
 *
 *   LED: RUNNING = periodo dal potenziometro, PAUSED = spento, FAULT = 50 ms.
 * PASSO 22: funzioni di lettura per la UI (sola lettura: la UI non comanda nulla).
 */
#ifndef BLINK_APP_H
#define BLINK_APP_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

/** Stati dell'applicazione (enum tipizzato: visibile per nome nel debugger, guida par. 34.2) */
typedef enum {
    APP_STATE_RUNNING = 0,
    APP_STATE_PAUSED,
    APP_STATE_FAULT,
} AppState;

/** Cio' di cui l'applicazione ha bisogno dal mondo esterno. */
typedef struct {
    HalStatus (*read_pot)(uint16_t *out_value);   /**< posizione del potenziometro 0..4095 */
    HalStatus (*set_led)(bool on);                /**< accende/spegne il LED */
    uint32_t  (*get_ms)(void);                    /**< millisecondi dal boot */
    HalStatus (*read_button)(bool *out_pressed);  /**< PASSO 17: B1 premuto adesso? (grezzo) */
} BlinkAppIo;

/** Inizializza lo stato. `io` deve restare valida per tutta la vita del programma.
    HAL_ERR_PARAM se manca un puntatore. */
HalStatus blink_app_init(const BlinkAppIo *io);

/** Un giro del super-loop: va chiamata spesso (almeno ogni pochi ms). Non blocca mai. */
void blink_app_step(void);

/** Stato corrente (per i test e per il display). */
AppState blink_app_get_state(void);

/** Nome dello stato da mostrare: "RUN", "PAUSA", "GUASTO". */
const char *blink_app_state_name(AppState s);

/** Ultimo valore filtrato del potenziometro (0..4095). */
uint16_t blink_app_get_pot_value(void);

/** Periodo di lampeggio attuale in ms. */
uint32_t blink_app_get_period_ms(void);

#endif /* BLINK_APP_H */
```

4. **Sostituite tutto il contenuto** di `app/blink_app.c` con il seguente. Le 25 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=14,41,79-80,151,180-199
/*
 * blink_app.c -- implementazione di blink_app.h.
 * Livello: Application.
 *
 * PASSO 12: contiene il codice che dal passo 01 al passo 11 stava in main.c.
 * PASSO 13: le funzioni del mondo esterno arrivano dalla vtable BlinkAppIo.
 * PASSO 15/16: opzioni LAB_PROVA_BLOCCO / LAB_PROVA_FAULT (potenziometro a fondo corsa).
 * PASSO 17: pulsante con debounce.
 * PASSO 18: i booleani diventano una macchina a stati switch/case (guida par. 25).
 *   Il ciclo e' diviso in tre fasi (guida par. 27.2):
 *     1. ingressi  -> producono EVENTI
 *     2. logica    -> la macchina a stati decide lo STATO
 *     3. uscite    -> dipendono solo dallo stato
 * PASSO 22: funzioni di lettura (getter) per la UI.
 */
#include <stdbool.h>
#include <stdint.h>
#include "blink_app.h"
#include "blink_rate.h"
#include "debounce.h"

#define RITARDO_GUASTO_MS   50u   /* lampeggio veloce = "il sensore non risponde" */
#define PERIODO_LETTURA_MS  20u   /* il potenziometro si legge 50 volte al secondo */
#define PERIODO_PULSANTE_MS 10u   /* il pulsante si campiona ogni 10 ms... */
#define CAMPIONI_STABILI     3u   /* ...e deve restare uguale per 3 campioni = 30 ms */

/* Eventi: cosa e' successo (guida par. 23.2) */
typedef enum {
    EVT_NONE = 0,
    EVT_BUTTON,        /* pulsante premuto (gia' filtrato) */
    EVT_SENSOR_OK,     /* lettura del potenziometro riuscita */
    EVT_SENSOR_FAIL,   /* lettura fallita */
} AppEvent;

static const BlinkAppIo *io;

static AppState  state;
static bool      sensore_ok;             /* esito dell'ultima lettura: serve alla guard condition */
static bool      led_acceso;
static uint32_t  ritardo;
static uint16_t  valore_filtrato;        /* PASSO 22: per la UI */
static uint32_t  t_lettura;
static uint32_t  t_pulsante;
static uint32_t  t_led;
static AdcFilter filtro;
static Debounce  pulsante;

/* ---- 1. Ingressi: producono eventi ------------------------------------ */

static AppEvent poll_button(void)
{
    bool premuto;
    if (io->read_button(&premuto) != HAL_OK) {
        return EVT_NONE;
    }
    return debounce_update(&pulsante, premuto) ? EVT_BUTTON : EVT_NONE;
}

static AppEvent poll_sensor(void)
{
    uint16_t valore;
    if (io->read_pot(&valore) != HAL_OK) {
        sensore_ok = false;
        return EVT_SENSOR_FAIL;
    }
#ifdef LAB_PROVA_BLOCCO
    if (valore > 4000u) {
        for (;;) {
        }                                /* blocco provocato: solo il watchdog ci tira fuori */
    }
#endif
#ifdef LAB_PROVA_FAULT
    if (valore > 4000u) {
        volatile uint32_t zero = 0u;     /* volatile: il compilatore non puo' "vedere" lo zero */
        valore = (uint16_t)(1000u / zero);   /* UsageFault -> fault handler -> reset */
    }
#endif
    sensore_ok = true;
    valore_filtrato = adc_filter_add(&filtro, valore);
    ritardo = blink_period_from_adc(valore_filtrato);
    return EVT_SENSOR_OK;
}

/* ---- 2. Logica: la macchina a stati (guida par. 25.1) ----------------- */

static void enter_state(AppState next, uint32_t now)
{
    state = next;
    t_led = now;
    led_acceso = false;                  /* azione d'ingresso comune: si parte da LED spento */
    (void)io->set_led(false);
}

static void handle_event(AppEvent evt, uint32_t now)
{
    if (evt == EVT_NONE) {
        return;
    }
    switch (state) {
    case APP_STATE_RUNNING:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_PAUSED, now); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now); }
        break;

    case APP_STATE_PAUSED:
        if (evt == EVT_BUTTON)           { enter_state(APP_STATE_RUNNING, now); }
        else if (evt == EVT_SENSOR_FAIL) { enter_state(APP_STATE_FAULT, now); }   /* il guasto si vede anche in pausa */
        break;

    case APP_STATE_FAULT:
        /* Il guasto resta finche' l'operatore non lo riconosce con il pulsante,
           e solo se il sensore e' tornato a funzionare (guard condition, guida par. 24.3) */
        if (evt == EVT_BUTTON && sensore_ok) { enter_state(APP_STATE_RUNNING, now); }
        break;

    default:
        enter_state(APP_STATE_FAULT, now);   /* stato impossibile: si va nel sicuro */
        break;
    }
}

/* ---- 3. Uscite: dipendono SOLO dallo stato ----------------------------- */

static void update_outputs(uint32_t now)
{
    uint32_t periodo;
    switch (state) {
    case APP_STATE_RUNNING: periodo = ritardo;            break;
    case APP_STATE_FAULT:   periodo = RITARDO_GUASTO_MS;  break;
    default:                return;      /* PAUSED: LED spento e fermo */
    }
    if ((now - t_led) >= periodo) {
        t_led = now;
        led_acceso = !led_acceso;
        (void)io->set_led(led_acceso);
    }
}

/* ---- API pubblica ------------------------------------------------------ */

HalStatus blink_app_init(const BlinkAppIo *app_io)
{
    if (app_io == 0 || app_io->read_pot == 0 || app_io->set_led == 0 || app_io->get_ms == 0
        || app_io->read_button == 0) {
        return HAL_ERR_PARAM;
    }
    io = app_io;

    uint32_t now = io->get_ms();
    ritardo    = RITARDO_GUASTO_MS;
    valore_filtrato = 0u;
    sensore_ok = false;
    t_lettura  = now;
    t_pulsante = now;
    adc_filter_init(&filtro);
    debounce_init(&pulsante, CAMPIONI_STABILI, false);
    enter_state(APP_STATE_RUNNING, now);
    return HAL_OK;
}

void blink_app_step(void)
{
    uint32_t now = io->get_ms();

    if ((now - t_pulsante) >= PERIODO_PULSANTE_MS) {
        t_pulsante = now;
        handle_event(poll_button(), now);
    }
    if ((now - t_lettura) >= PERIODO_LETTURA_MS) {
        t_lettura = now;
        handle_event(poll_sensor(), now);
    }
    update_outputs(now);
}

AppState blink_app_get_state(void)
{
    return state;
}

const char *blink_app_state_name(AppState s)
{
    switch (s) {
    case APP_STATE_RUNNING: return "RUN";
    case APP_STATE_PAUSED:  return "PAUSA";
    case APP_STATE_FAULT:   return "GUASTO";
    default:                return "?";
    }
}

uint16_t blink_app_get_pot_value(void)
{
    return valore_filtrato;
}

uint32_t blink_app_get_period_ms(void)
{
    return (state == APP_STATE_FAULT) ? RITARDO_GUASTO_MS : ritardo;
}
```

5. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 10 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=20,48,62,116-120,144,150
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 * PASSO 19 -- Bus I2C e ricerca del display: al boot 2 lampi lenti = display
 *   trovato, 10 lampi rapidi = display assente (il firmware funziona lo stesso).
 * PASSO 20 -- Driver SH1106: il display si accende con tutti i pixel bianchi.
 * PASSO 21 -- Framebuffer e font (services/gfx): sul display compare "HELLO".
 * PASSO 22 -- La UI (app/ui.c) mostra stato, periodo e potenziometro.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include <stdbool.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "hal_i2c.h"
#include "board.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "sh1106_driver.h"
#include "blink_app.h"
#include "ui.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step22 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

/* PASSO 19: configurazione con campi nominati (guida par. 21.3) */
static const I2cConfig oled_i2c = {
    .bus      = BOARD_OLED_I2C_BUS,
    .speed_hz = BOARD_OLED_I2C_HZ,
};

/* PASSO 19: il display risponde? Bloccante, ma siamo nell'init (watchdog spento) */
static void segnala_display(bool trovato)
{
    uint32_t lampi = trovato ? 2u : 10u;
    uint32_t ms    = trovato ? 300u : 60u;
    for (uint32_t i = 0; i < lampi; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(ms);
        (void)led_set(false);
        hal_timer_delay_ms(ms);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 22: la vtable della UI, con il driver vero del display */
static const UiIo ui_io = {
    .write_page = sh1106_write_page,
    .get_ms     = hal_timer_get_ms,
};

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)hal_i2c_init(&oled_i2c);
    bool display_ok = (sh1106_init() == HAL_OK);   /* PASSO 20: probe + sequenza di accensione */
    segnala_display(display_ok);

    (void)blink_app_init(&app_io);
    (void)ui_init(&ui_io, display_ok);       /* PASSO 22 */

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        ui_step();                           /* PASSO 22 */
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

6. **Create** il file `app/ui.h` (34 righe) con questo contenuto:

```c
/*
 * ui.h -- interfaccia operatore sul display OLED.
 * Livello: Application (guida par. 6).
 *
 * PASSO 22: ogni UI_REFRESH_MS ridisegna la schermata nel framebuffer e la
 * invia TUTTA al display (8 pagine). Sullo schermo compare anche "UI MAX":
 * il tempo massimo trascorso dentro ui_step(), cioe' quanto il super-loop
 * resta bloccato dalla UI. Guardatelo: al passo 23 lo faremo crollare.
 *
 * Il display NON e' indispensabile: se manca, il LED continua a lampeggiare
 * (separare il non critico dal critico: guida par. 18.2).
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

#define UI_REFRESH_MS  200u    /**< ridisegno della schermata (5 volte al secondo) */

/** Cio' di cui la UI ha bisogno dal mondo esterno (stessa idea di BlinkAppIo). */
typedef struct {
    HalStatus (*write_page)(uint8_t page, const uint8_t *data);   /**< invia 128 byte al display */
    uint32_t  (*get_ms)(void);                                     /**< millisecondi dal boot */
} UiIo;

/** display_ok: esito di sh1106_init() eseguita in main. HAL_ERR_PARAM se manca un puntatore. */
HalStatus ui_init(const UiIo *io, bool display_ok);

/** Da chiamare a ogni giro del super-loop. */
void ui_step(void);

#endif /* UI_H */
```

7. **Create** il file `app/ui.c` (118 righe) con questo contenuto:

```c
/*
 * ui.c -- implementazione di ui.h.
 * Livello: Application. Usa blink_app (getter) e il servizio gfx;
 * il display lo raggiunge solo attraverso UiIo.
 */
#include "ui.h"
#include "blink_app.h"
#include "blink_rate.h"
#include "gfx.h"

/* Righe della schermata (y in pixel; il font e' alto 7) */
#define ROW_TITLE    0
#define ROW_STATE   13
#define ROW_PERIOD  23
#define ROW_POT     33
#define ROW_BAR     43
#define BAR_HEIGHT  10
#define ROW_TIMING  56
#define COL_VALUE   54           /* colonna dei valori: 9 caratteri dopo l'etichetta */

static const UiIo *io;
static bool        available;
static uint32_t    t_draw;
static uint32_t    max_step_ms;  /* tempo massimo speso in ui_step() */

/* ---- Numeri in testo senza printf (printf di newlib: +20 KB di flash) ---- */

static char *put_str(char *dst, const char *src)
{
    while (*src != '\0') {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

static char *put_u32(char *dst, uint32_t v)
{
    char tmp[10];
    int n = 0;
    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    while (n > 0) {
        *dst++ = tmp[--n];
    }
    *dst = '\0';
    return dst;
}

/* ---- Disegno: solo RAM, velocissimo ---- */

static void draw_screen(void)
{
    char buf[16];
    gfx_clear();

    gfx_text(0, ROW_TITLE, "LAB4 BLINK");
    gfx_fill_rect(0, 9, (int)GFX_WIDTH, 1, true);

    gfx_text(0, ROW_STATE, "STATO:");
    gfx_text(COL_VALUE, ROW_STATE, blink_app_state_name(blink_app_get_state()));

    gfx_text(0, ROW_PERIOD, "PERIODO:");
    (void)put_str(put_u32(buf, blink_app_get_period_ms()), " MS");
    gfx_text(COL_VALUE, ROW_PERIOD, buf);

    gfx_text(0, ROW_POT, "POT:");
    (void)put_u32(buf, blink_app_get_pot_value());
    gfx_text(COL_VALUE, ROW_POT, buf);

    gfx_bar(0, ROW_BAR, (int)GFX_WIDTH, BAR_HEIGHT, blink_app_get_pot_value(), ADC_FULL_SCALE);

    gfx_text(0, ROW_TIMING, "UI MAX:");
    (void)put_str(put_u32(buf, max_step_ms), " MS");
    gfx_text(COL_VALUE, ROW_TIMING, buf);
}

/* ---- API ---- */

HalStatus ui_init(const UiIo *ui_io, bool display_ok)
{
    if (ui_io == 0 || ui_io->write_page == 0 || ui_io->get_ms == 0) {
        return HAL_ERR_PARAM;
    }
    io          = ui_io;
    available   = display_ok;
    t_draw      = io->get_ms() - UI_REFRESH_MS;   /* primo disegno subito */
    max_step_ms = 0u;
    return HAL_OK;
}

void ui_step(void)
{
    if (!available) {
        return;
    }
    uint32_t start = io->get_ms();

    if ((start - t_draw) >= UI_REFRESH_MS) {
        t_draw = start;
        draw_screen();
        /* PASSO 22: invio di TUTTE le pagine, anche quelle che non sono cambiate.
           8 x ~3,3 ms a 400 kHz: il super-loop resta fermo qui per quasi 30 ms. */
        for (uint8_t p = 0; p < GFX_PAGES; p++) {
            if (io->write_page(p, gfx_get_page(p)) != HAL_OK) {
                available = false;           /* display staccato: per ora si smette (passo 23) */
                return;
            }
        }
    }

    uint32_t elapsed = io->get_ms() - start;
    if (elapsed > max_step_ms) {
        max_step_ms = elapsed;
    }
}
```

8. **Sostituite tutto il contenuto** di `test/test_gfx.c` con il seguente. Le 18 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=55-70,78-79
/*
 * test_gfx.c -- test su PC del servizio grafico (logica pura, guida par. 32.3).
 */
#include "gfx.h"
#include "font5x7.h"
#include "unit_test.h"

static void test_pixel_set_and_clear(void)
{
    gfx_clear();
    gfx_set_pixel(10, 20, true);
    CHECK(gfx_get_pixel(10, 20));
    gfx_set_pixel(10, 20, false);
    CHECK(!gfx_get_pixel(10, 20));
}

static void test_pixel_lands_in_the_right_byte(void)
{
    gfx_clear();
    gfx_set_pixel(3, 20, true);           /* riga 20 -> pagina 2, bit 20 % 8 = 4 */
    CHECK_EQ(1u << 4, gfx_get_page(2)[3]);
    CHECK_EQ(0, gfx_get_page(1)[3]);
}

static void test_out_of_screen_is_clipped(void)
{
    gfx_clear();
    gfx_set_pixel(-1, 0, true);           /* con i sanitizer, un accesso fuori array farebbe fallire il test */
    gfx_set_pixel(128, 0, true);
    gfx_set_pixel(0, 64, true);
    gfx_text(124, 60, "WWW");             /* testo che esce dallo schermo */
    CHECK(!gfx_get_pixel(-1, 0));
    CHECK(gfx_get_page(8) == 0);
}

static void test_text_draws_glyph_columns(void)
{
    gfx_clear();
    int end = gfx_text(0, 0, "1");
    CHECK_EQ(6, end);
    /* '1' = {0x00,0x42,0x7F,0x40,0x00}: colonna 2 tutta accesa (righe 0..6) */
    for (int row = 0; row < 7; row++) {
        CHECK(gfx_get_pixel(2, row));
    }
    CHECK(!gfx_get_pixel(0, 3));          /* colonna 0 vuota */
    CHECK(!gfx_get_pixel(5, 3));          /* colonna di spaziatura */
}

static void test_lowercase_renders_as_uppercase(void)
{
    CHECK(font5x7_glyph('m') == font5x7_glyph('M'));
    CHECK(font5x7_glyph('~') == font5x7_glyph('?'));
}

static void test_bar_fill_is_proportional(void)
{
    gfx_clear();
    gfx_bar(0, 0, 104, 10, 50u, 100u);    /* interno 100 px: meta' = 50 px */
    CHECK(gfx_get_pixel(2 + 49, 5));      /* ultimo pixel pieno */
    CHECK(!gfx_get_pixel(2 + 50, 5));     /* primo vuoto */
    CHECK(gfx_get_pixel(103, 5));         /* bordo destro */
}

static void test_rect_partly_off_screen_is_clipped(void)
{
    gfx_clear();
    gfx_fill_rect(120, 60, 50, 50, true);
    CHECK(gfx_get_pixel(127, 63));
}

int main(void)
{
    RUN_TEST(test_pixel_set_and_clear);
    RUN_TEST(test_pixel_lands_in_the_right_byte);
    RUN_TEST(test_out_of_screen_is_clipped);
    RUN_TEST(test_text_draws_glyph_columns);
    RUN_TEST(test_lowercase_renders_as_uppercase);
    RUN_TEST(test_bar_fill_is_proportional);
    RUN_TEST(test_rect_partly_off_screen_is_clipped);
    return TEST_SUMMARY();
}
```

9. **Create** il file `test/test_ui.c` (89 righe) con questo contenuto:

```c
/*
 * test_ui.c -- test su PC della UI con un display FINTO (UiIo).
 * Il display finto conta le pagine ricevute e ne conserva una copia.
 */
#include <string.h>
#include "unit_test.h"
#include "ui.h"
#include "gfx.h"

static uint32_t  fake_now;
static int       fake_pages_written;
static HalStatus fake_write_status;
static uint8_t   fake_screen[GFX_PAGES][GFX_WIDTH];

static HalStatus fake_write_page(uint8_t page, const uint8_t *data)
{
    if (fake_write_status == HAL_OK) {
        fake_pages_written++;
        memcpy(fake_screen[page], data, GFX_WIDTH);
    }
    return fake_write_status;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static const UiIo fake_io = {
    .write_page = fake_write_page,
    .get_ms     = fake_get_ms,
};

static void setup(bool display_ok)
{
    fake_now           = 1000u;
    fake_pages_written = 0;
    fake_write_status  = HAL_OK;
    memset(fake_screen, 0, sizeof fake_screen);
    CHECK_EQ(HAL_OK, ui_init(&fake_io, display_ok));
}

static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        ui_step();
    }
}

static void test_init_rejects_missing_functions(void)
{
    UiIo incomplete = fake_io;
    incomplete.write_page = 0;
    CHECK_EQ(HAL_ERR_PARAM, ui_init(&incomplete, true));
}

static void test_screen_reaches_the_display(void)
{
    setup(true);
    run_for(1);
    for (uint8_t p = 0; p < GFX_PAGES; p++) {
        CHECK(memcmp(fake_screen[p], gfx_get_page(p), GFX_WIDTH) == 0);
    }
}

static void test_no_display_no_writes(void)
{
    setup(false);
    run_for(1000);
    CHECK_EQ(0, fake_pages_written);
}

static void test_full_refresh_every_period(void)
{
    setup(true);
    run_for(1000);
    /* PASSO 22: 5 ridisegni al secondo x 8 pagine, anche se nulla e' cambiato */
    CHECK_EQ((1000 / UI_REFRESH_MS) * GFX_PAGES, fake_pages_written);
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_screen_reaches_the_display);
    RUN_TEST(test_no_display_no_writes);
    RUN_TEST(test_full_refresh_every_period);
    return TEST_SUMMARY();
}
```

10. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 4 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7,45-46,143
cmake_minimum_required(VERSION 3.20)

# PASSO 06: il compilatore non si sceglie qui ma nel toolchain file
# (cmake/arm-none-eabi.cmake), passato dal preset "firmware".
# PASSO 14: senza toolchain file (preset "host") si compila per il PC
# e si costruiscono i test invece del firmware (guida par. 16.2).
project(nucleo474_blink VERSION 0.22.0 LANGUAGES C ASM)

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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

Girate il potenziometro: valore, periodo e barra si aggiornano. Premete B1:
compare "PAUSA".

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 5`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step22 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step22 -- .`, poi `git commit -am "passo 22"`.

**Risultato:** Leggete **UI MAX**: circa 100 ms (valore indicativo). Otto pagine da 129
byte a 100 kHz significano che ogni 200 ms il super-loop resta fermo per circa 100 ms. Il LED e il
pulsante non ne soffrono ancora in modo evidente, ma è la stessa trappola del ritardo bloccante del
passo 08, solo più piccola. E il display riceve 40 pagine al secondo anche quando non cambia nulla:
lo dice il test `test_full_refresh_every_period`.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| LED e pulsante rispondono a scatti | Il refresh completo blocca il loop per circa 100 ms | È atteso: è il problema che risolve il passo 23 |
| Il display non si aggiorna | `ui_step()` non viene chiamata nel loop, o `display_ok` è falso | Controllate i 2 lampi lenti all'avvio e la chiamata in `main.c` |
| `test_full_refresh_every_period` fallisce | Il periodo di refresh non è 200 ms | Confrontate `UI_REFRESH_MS` con il test |

## Esercizio 23: refresh incrementale e ricollegamento (versione finale)

**Durata stimata:** 30 minuti. **Tag della soluzione:** `lab4-step23`.

**Scenario e riferimenti alla dispensa**

- 📖 §27.3: spezzare un lavoro lungo in pezzi corti mantiene breve il tempo di ciclo.
- 📖 §18.2 e §3.3: il componente non critico si degrada e si ripristina da solo, senza mai
  disturbare quello critico.

**Cosa farete**

- `gfx` tiene una **copia** di ciò che il display mostra già. `gfx_next_changed_page()` restituisce
  solo le pagine cambiate, **una alla volta**.
- `ui_step()` invia al massimo **una pagina per giro**.
- Se una scrittura fallisce (display staccato), la UI riprova ogni 2 s con `UiIo.reconnect`, che è
  `sh1106_init`. Quando il display torna, lo ridisegna tutto (`gfx_invalidate()`).
- Test aggiornati:
  - a schermo fermo si inviano **0 pagine al secondo** (prima erano 40);
  - test del ricollegamento.

Le attività principali di questo esercizio sono:

1. Scrivere il codice.
2. Compilare e caricare il firmware.
3. Provare sulla scheda.
4. Eseguire i test sul PC.
5. Confrontare il lavoro con la soluzione.

### Attività 1: scrivere il codice

Eseguite le operazioni nell'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.

1. **Sostituite tutto il contenuto** di `services/gfx.h` con il seguente. Le 12 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=10-11,45-54
/*
 * gfx.h -- grafica minima su framebuffer monocromatico 128x64.
 * Livello: Services (guida par. 7): logica pura, nessun hardware, testabile sul PC.
 *
 * PASSO 21: si disegna in RAM (framebuffer); poi chi possiede il display
 * prende le pagine con gfx_get_page() e le manda al driver SH1106.
 * Il framebuffer ha la stessa organizzazione della RAM del display:
 * [pagina][colonna], ogni byte = 8 pixel in verticale (bit 0 = in alto).
 * PASSO 22: rettangoli e barra proporzionale.
 * PASSO 23: copia di cio' che il display mostra gia'; gfx_next_changed_page()
 *   restituisce solo le pagine cambiate, una alla volta.
 */
#ifndef GFX_H
#define GFX_H

#include <stdbool.h>
#include <stdint.h>

#define GFX_WIDTH    128u
#define GFX_HEIGHT    64u
#define GFX_PAGES    (GFX_HEIGHT / 8u)
#define GFX_CHAR_W     6u   /**< 5 pixel + 1 di spazio */
#define GFX_LINE_H     8u

/** Cancella il framebuffer (non il display). */
void gfx_clear(void);

/** Accende/spegne un pixel. Fuori dallo schermo: ignorato (clipping). */
void gfx_set_pixel(int x, int y, bool on);
bool gfx_get_pixel(int x, int y);

/** Scrive testo con font 5x7; (x, y) = angolo in alto a sinistra. Ritorna la x finale. */
int gfx_text(int x, int y, const char *text);

/** Rettangolo pieno (on = acceso/spento) o solo bordo. Le parti fuori schermo vengono tagliate. */
void gfx_fill_rect(int x, int y, int w, int h, bool on);
void gfx_rect(int x, int y, int w, int h);

/** Barra orizzontale: bordo + riempimento proporzionale a value/max. */
void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max);

/** I 128 byte della pagina `page` (0..7), pronti per sh1106_write_page(). */
const uint8_t *gfx_get_page(uint8_t page);

/**
 * PASSO 23: cerca una pagina diversa da quella inviata l'ultima volta. Se la trova:
 * la segna come inviata, mette il numero in *page e il puntatore ai 128 byte
 * in *data e ritorna true. Una pagina per chiamata: non blocca il super-loop.
 */
bool gfx_next_changed_page(uint8_t *page, const uint8_t **data);

/** PASSO 23: considera tutte le pagine "da inviare" (es. display appena ricollegato). */
void gfx_invalidate(void);

#endif /* GFX_H */
```

2. **Sostituite tutto il contenuto** di `services/gfx.c` con il seguente. Le 30 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=11-15,92-116
/*
 * gfx.c -- implementazione di gfx.h.
 * Livello: Services (logica pura).
 */
#include <string.h>
#include "gfx.h"
#include "font5x7.h"

/* 8 x 128 = 1 KB di RAM: allocazione statica, niente malloc (guida par. 2.2) */
static uint8_t framebuffer[GFX_PAGES][GFX_WIDTH];

/* PASSO 23: copia di cio' che il display sta mostrando (altro KB di RAM) */
static uint8_t sent[GFX_PAGES][GFX_WIDTH];
static uint8_t next_scan;               /* da dove riprendere la ricerca (giro circolare) */
static bool    sent_valid;              /* false = "sent" non affidabile: inviare tutto */

void gfx_clear(void)
{
    memset(framebuffer, 0, sizeof framebuffer);
}

void gfx_set_pixel(int x, int y, bool on)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return;                          /* clipping: niente scritture fuori dall'array */
    }
    uint8_t mask = (uint8_t)(1u << (y % 8));
    if (on) framebuffer[y / 8][x] |= mask;
    else    framebuffer[y / 8][x] &= (uint8_t)~mask;
}

bool gfx_get_pixel(int x, int y)
{
    if (x < 0 || y < 0 || x >= (int)GFX_WIDTH || y >= (int)GFX_HEIGHT) {
        return false;
    }
    return (framebuffer[y / 8][x] & (1u << (y % 8))) != 0u;
}

int gfx_text(int x, int y, const char *text)
{
    for (; text != 0 && *text != '\0'; text++) {
        const uint8_t *glyph = font5x7_glyph(*text);
        for (int col = 0; col < (int)FONT5X7_WIDTH; col++) {
            for (int row = 0; row < (int)FONT5X7_HEIGHT; row++) {
                gfx_set_pixel(x + col, y + row, (glyph[col] >> row) & 1u);
            }
        }
        x += (int)GFX_CHAR_W;
    }
    return x;
}

void gfx_fill_rect(int x, int y, int w, int h, bool on)
{
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            gfx_set_pixel(xx, yy, on);
        }
    }
}

void gfx_rect(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    gfx_fill_rect(x, y, w, 1, true);
    gfx_fill_rect(x, y + h - 1, w, 1, true);
    gfx_fill_rect(x, y, 1, h, true);
    gfx_fill_rect(x + w - 1, y, 1, h, true);
}

void gfx_bar(int x, int y, int w, int h, uint32_t value, uint32_t max)
{
    gfx_rect(x, y, w, h);
    if (max == 0u || w <= 4 || h <= 4) {
        return;
    }
    if (value > max) {
        value = max;
    }
    int inner  = w - 4;                  /* 1 px di bordo + 1 px di spazio per lato */
    int filled = (int)(((uint32_t)inner * value + max / 2u) / max);   /* arrotondato */
    gfx_fill_rect(x + 2, y + 2, filled, h - 4, true);
}

const uint8_t *gfx_get_page(uint8_t page)
{
    return (page < GFX_PAGES) ? framebuffer[page] : 0;
}

bool gfx_next_changed_page(uint8_t *page, const uint8_t **data)
{
    for (uint8_t n = 0; n < GFX_PAGES; n++) {
        uint8_t p = (uint8_t)((next_scan + n) % GFX_PAGES);
        if (!sent_valid || memcmp(framebuffer[p], sent[p], GFX_WIDTH) != 0) {
            memcpy(sent[p], framebuffer[p], GFX_WIDTH);
            next_scan = (uint8_t)((p + 1u) % GFX_PAGES);
            if (p == GFX_PAGES - 1u) {
                sent_valid = true;      /* completato un giro intero: ora "sent" e' affidabile */
            }
            *page = p;
            *data = sent[p];            /* copia stabile: resta valida anche se si ridisegna */
            return true;
        }
    }
    sent_valid = true;
    return false;
}

void gfx_invalidate(void)
{
    sent_valid = false;
    next_scan  = 0u;
}
```

3. **Sostituite tutto il contenuto** di `app/main.c` con il seguente. Le 5 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=21-22,64,118,122
/*
 * main.c  --  Nucleo-G474RE: lampeggio LED (LD2 / PA5) con periodo letto da A0 (PA0 / ADC1_IN1)
 *
 * PASSO 12 -- main.c contiene solo l'ordine di avvio e il super-loop.
 *   La logica e' in blink_app.c (Application), che usa driver e servizi.
 *   Storia dei passi precedenti: git log --oneline lab4-step0..HEAD
 * PASSO 13 -- main.c "cabla" l'applicazione: inizializza i driver e passa
 *   a blink_app le funzioni da usare, raccolte nella struct BlinkAppIo.
 * PASSO 15 -- Watchdog avviato per ultimo e servito a ogni giro del loop.
 *   Se la MCU riparte per colpa del watchdog, al boot il LED fa 5 lampi rapidi.
 * PASSO 16 -- Fault handler dedicati (hal/hal_fault.c). Dopo un fault il LED
 *   resta acceso 2 secondi; con il debugger si legge la causa in last_fault.
 *   La stringa fw_id identifica la versione dentro il file .bin.
 * PASSO 17 -- Pulsante B1: pausa / ripresa del lampeggio.
 * PASSO 18 -- blink_app e' una macchina a stati (RUNNING / PAUSED / FAULT).
 * PASSO 19 -- Bus I2C e ricerca del display: al boot 2 lampi lenti = display
 *   trovato, 10 lampi rapidi = display assente (il firmware funziona lo stesso).
 * PASSO 20 -- Driver SH1106: il display si accende con tutti i pixel bianchi.
 * PASSO 21 -- Framebuffer e font (services/gfx): sul display compare "HELLO".
 * PASSO 22 -- La UI (app/ui.c) mostra stato, periodo e potenziometro.
 * PASSO 23 -- Refresh incrementale (una pagina cambiata per giro) e
 *   ricollegamento automatico del display. Versione finale del laboratorio.
 *
 * Difetti del codice di partenza (git show lab4-step0:main.c):
 *   [NO-01] monolitico .................... risolto al passo 06
 *   [NO-02] numeri magici ................. passi 05 e 10
 *   [NO-03] variabili globali ............. passo 07
 *   [NO-04] un solo handler per i fault ... passo 16
 *   [NO-05] delay a ciclo vuoto ........... passo 03
 *   [NO-06] clock implicito ............... passo 04
 *   [NO-07] MODER sovrascritto ............ passo 02
 *   [NO-08] attese senza timeout .......... passo 08
 *   [NO-09] loop bloccante ................ passo 09
 *   [NO-10] nessun filtro ................. passo 10
 *   [NO-11] ODR read-modify-write ......... passo 02
 *   [NO-12] nessun watchdog ............... passo 15
 */

#include <stdbool.h>
#include "hal_system.h"
#include "hal_timer.h"
#include "hal_watchdog.h"
#include "hal_i2c.h"
#include "board.h"
#include "led_driver.h"
#include "pot_driver.h"
#include "button_driver.h"
#include "sh1106_driver.h"
#include "blink_app.h"
#include "ui.h"

/* PASSO 13: la "vtable" dell'applicazione, compilata con i driver veri.
   const: sta in flash, non puo' essere modificata per errore. */
static const BlinkAppIo app_io = {
    .read_pot = pot_read_raw,
    .set_led  = led_set,
    .get_ms      = hal_timer_get_ms,
    .read_button = button_read,
};

/* PASSO 16: identificativo leggibile nel .bin (strings firmware.bin | grep nucleo).
   section + KEEP nel linker script: il linker non lo scarta anche se nessuno lo usa. */
__attribute__((used, section(".fw_id")))
static const char fw_id[] = "nucleo474_blink lab4-step23 " __DATE__ " " __TIME__;

/* PASSO 16: copia della scatola nera, volatile e globale-di-file perche' il
   debugger la possa leggere (watch: last_fault) anche con l'ottimizzazione attiva */
static volatile HalFaultRecord last_fault;

#define WATCHDOG_TIMEOUT_MS  500u   /* il loop gira ogni ~1 ms: 500 ms e' un margine ampio */

/* PASSO 15: 5 lampi rapidi = "sono ripartito perche' mi ero bloccato".
   Bloccante, ma va bene: siamo nell'init e il watchdog non e' ancora avviato. */
static void segnala_reset_da_watchdog(void)
{
    for (int i = 0; i < 5; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(80);
        (void)led_set(false);
        hal_timer_delay_ms(80);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 16: LED acceso fisso per 2 s = "sono ripartito dopo un fault" */
static void segnala_reset_da_fault(void)
{
    HalFaultRecord rec;
    if (hal_system_get_last_fault(&rec)) {
        last_fault = rec;                    /* <- breakpoint qui per leggere cfsr e pc */
    }
    (void)led_set(true);
    hal_timer_delay_ms(2000);
    (void)led_set(false);
    hal_timer_delay_ms(500);
}

/* PASSO 19: configurazione con campi nominati (guida par. 21.3) */
static const I2cConfig oled_i2c = {
    .bus      = BOARD_OLED_I2C_BUS,
    .speed_hz = BOARD_OLED_I2C_HZ,
};

/* PASSO 19: il display risponde? Bloccante, ma siamo nell'init (watchdog spento) */
static void segnala_display(bool trovato)
{
    uint32_t lampi = trovato ? 2u : 10u;
    uint32_t ms    = trovato ? 300u : 60u;
    for (uint32_t i = 0; i < lampi; i++) {
        (void)led_set(true);
        hal_timer_delay_ms(ms);
        (void)led_set(false);
        hal_timer_delay_ms(ms);
    }
    hal_timer_delay_ms(500);
}

/* PASSO 22/23: la vtable della UI, con il driver vero del display */
static const UiIo ui_io = {
    .write_page = sh1106_write_page,
    .get_ms     = hal_timer_get_ms,
    .reconnect  = sh1106_init,          /* PASSO 23 */
};

int main(void)
{
    /* Ordine di avvio: clock -> base dei tempi -> driver -> applicazione.
       Gli esiti si ignorano in modo esplicito con (void): il caso di errore e'
       gia' gestito dall'applicazione (lampeggio di guasto). */
    (void)hal_system_init();
    (void)hal_timer_init();
    (void)led_init();
    (void)pot_init();
    (void)button_init();

    switch (hal_system_get_reset_cause()) {
    case HAL_RESET_WATCHDOG: segnala_reset_da_watchdog(); break;
    case HAL_RESET_FAULT:    segnala_reset_da_fault();    break;
    default:                 break;
    }

    (void)hal_i2c_init(&oled_i2c);
    bool display_ok = (sh1106_init() == HAL_OK);   /* PASSO 20: probe + sequenza di accensione */
    segnala_display(display_ok);

    (void)blink_app_init(&app_io);
    (void)ui_init(&ui_io, display_ok);       /* PASSO 22 */

    (void)hal_watchdog_start(WATCHDOG_TIMEOUT_MS);   /* PER ULTIMO (guida par. 29.3) */

    while (1) {
        blink_app_step();
        ui_step();                           /* PASSO 22 */
        hal_watchdog_feed();                 /* "sono vivo": se non arriva entro 500 ms -> reset */
        hal_timer_delay_ms(1);               /* niente da fare: la CPU dorme fino al prossimo tick */
    }
}
```

4. **Sostituite tutto il contenuto** di `app/ui.h` con il seguente. Le 5 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=9-11,24,30
/*
 * ui.h -- interfaccia operatore sul display OLED.
 * Livello: Application (guida par. 6).
 *
 * PASSO 22: ogni UI_REFRESH_MS ridisegna la schermata nel framebuffer e la
 * invia TUTTA al display (8 pagine). Sullo schermo compare anche "UI MAX":
 * il tempo massimo trascorso dentro ui_step(), cioe' quanto il super-loop
 * resta bloccato dalla UI. Guardatelo: al passo 23 lo faremo crollare.
 * PASSO 23: si invia solo cio' che e' cambiato, al massimo UNA pagina per
 *   giro del loop (~3 ms invece di ~30). Se il display viene staccato, la UI
 *   riprova a ricollegarlo ogni UI_RETRY_MS; quando torna, lo ridisegna tutto.
 *
 * Il display NON e' indispensabile: se manca, il LED continua a lampeggiare
 * (separare il non critico dal critico: guida par. 18.2).
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>
#include "hal_common.h"

#define UI_REFRESH_MS  200u    /**< ridisegno della schermata (5 volte al secondo) */
#define UI_RETRY_MS   2000u    /**< PASSO 23: senza display, nuovo tentativo ogni 2 s */

/** Cio' di cui la UI ha bisogno dal mondo esterno (stessa idea di BlinkAppIo). */
typedef struct {
    HalStatus (*write_page)(uint8_t page, const uint8_t *data);   /**< invia 128 byte al display */
    uint32_t  (*get_ms)(void);                                     /**< millisecondi dal boot */
    HalStatus (*reconnect)(void);                                  /**< PASSO 23: riaccende il display */
} UiIo;

/** display_ok: esito di sh1106_init() eseguita in main. HAL_ERR_PARAM se manca un puntatore. */
HalStatus ui_init(const UiIo *io, bool display_ok);

/** Da chiamare a ogni giro del super-loop. */
void ui_step(void);

#endif /* UI_H */
```

5. **Sostituite tutto il contenuto** di `app/ui.c` con il seguente. Le 25 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=24,85,91,93,99-100,102-109,115-125
/*
 * ui.c -- implementazione di ui.h.
 * Livello: Application. Usa blink_app (getter) e il servizio gfx;
 * il display lo raggiunge solo attraverso UiIo.
 */
#include "ui.h"
#include "blink_app.h"
#include "blink_rate.h"
#include "gfx.h"

/* Righe della schermata (y in pixel; il font e' alto 7) */
#define ROW_TITLE    0
#define ROW_STATE   13
#define ROW_PERIOD  23
#define ROW_POT     33
#define ROW_BAR     43
#define BAR_HEIGHT  10
#define ROW_TIMING  56
#define COL_VALUE   54           /* colonna dei valori: 9 caratteri dopo l'etichetta */

static const UiIo *io;
static bool        available;
static uint32_t    t_draw;
static uint32_t    t_retry;      /* PASSO 23: ultimo tentativo di ricollegamento */
static uint32_t    max_step_ms;  /* tempo massimo speso in ui_step() */

/* ---- Numeri in testo senza printf (printf di newlib: +20 KB di flash) ---- */

static char *put_str(char *dst, const char *src)
{
    while (*src != '\0') {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

static char *put_u32(char *dst, uint32_t v)
{
    char tmp[10];
    int n = 0;
    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    while (n > 0) {
        *dst++ = tmp[--n];
    }
    *dst = '\0';
    return dst;
}

/* ---- Disegno: solo RAM, velocissimo ---- */

static void draw_screen(void)
{
    char buf[16];
    gfx_clear();

    gfx_text(0, ROW_TITLE, "LAB4 BLINK");
    gfx_fill_rect(0, 9, (int)GFX_WIDTH, 1, true);

    gfx_text(0, ROW_STATE, "STATO:");
    gfx_text(COL_VALUE, ROW_STATE, blink_app_state_name(blink_app_get_state()));

    gfx_text(0, ROW_PERIOD, "PERIODO:");
    (void)put_str(put_u32(buf, blink_app_get_period_ms()), " MS");
    gfx_text(COL_VALUE, ROW_PERIOD, buf);

    gfx_text(0, ROW_POT, "POT:");
    (void)put_u32(buf, blink_app_get_pot_value());
    gfx_text(COL_VALUE, ROW_POT, buf);

    gfx_bar(0, ROW_BAR, (int)GFX_WIDTH, BAR_HEIGHT, blink_app_get_pot_value(), ADC_FULL_SCALE);

    gfx_text(0, ROW_TIMING, "UI MAX:");
    (void)put_str(put_u32(buf, max_step_ms), " MS");
    gfx_text(COL_VALUE, ROW_TIMING, buf);
}

/* ---- API ---- */

HalStatus ui_init(const UiIo *ui_io, bool display_ok)
{
    if (ui_io == 0 || ui_io->write_page == 0 || ui_io->get_ms == 0 || ui_io->reconnect == 0) {
        return HAL_ERR_PARAM;
    }
    io          = ui_io;
    available   = display_ok;
    t_draw      = io->get_ms() - UI_REFRESH_MS;   /* primo disegno subito */
    t_retry     = io->get_ms();
    max_step_ms = 0u;
    gfx_invalidate();                    /* al primo giro il display va riempito tutto */
    return HAL_OK;
}

void ui_step(void)
{
    uint32_t start = io->get_ms();

    if (!available) {
        /* PASSO 23: display assente o staccato -> ogni tanto si riprova */
        if ((start - t_retry) >= UI_RETRY_MS) {
            t_retry = start;
            if (io->reconnect() == HAL_OK) {
                available = true;
                gfx_invalidate();            /* il display riparte vuoto: va ridisegnato tutto */
            }
        }
        return;
    }

    if ((start - t_draw) >= UI_REFRESH_MS) {
        t_draw = start;
        draw_screen();                       /* solo RAM: microsecondi */
    }

    /* PASSO 23: al massimo UNA pagina (129 byte, ~3 ms a 400 kHz) per giro,
       e solo se e' cambiata. Il super-loop non resta mai fermo a lungo. */
    uint8_t page;
    const uint8_t *data;
    if (gfx_next_changed_page(&page, &data)) {
        if (io->write_page(page, data) != HAL_OK) {
            available = false;               /* display staccato: si riprovera' tra UI_RETRY_MS */
            t_retry   = start;
        }
    }

    uint32_t elapsed = io->get_ms() - start;
    if (elapsed > max_step_ms) {
        max_step_ms = elapsed;
    }
}
```

6. **Sostituite tutto il contenuto** di `test/test_gfx.c` con il seguente. Le 45 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=71-113,123-124
/*
 * test_gfx.c -- test su PC del servizio grafico (logica pura, guida par. 32.3).
 */
#include "gfx.h"
#include "font5x7.h"
#include "unit_test.h"

static void test_pixel_set_and_clear(void)
{
    gfx_clear();
    gfx_set_pixel(10, 20, true);
    CHECK(gfx_get_pixel(10, 20));
    gfx_set_pixel(10, 20, false);
    CHECK(!gfx_get_pixel(10, 20));
}

static void test_pixel_lands_in_the_right_byte(void)
{
    gfx_clear();
    gfx_set_pixel(3, 20, true);           /* riga 20 -> pagina 2, bit 20 % 8 = 4 */
    CHECK_EQ(1u << 4, gfx_get_page(2)[3]);
    CHECK_EQ(0, gfx_get_page(1)[3]);
}

static void test_out_of_screen_is_clipped(void)
{
    gfx_clear();
    gfx_set_pixel(-1, 0, true);           /* con i sanitizer, un accesso fuori array farebbe fallire il test */
    gfx_set_pixel(128, 0, true);
    gfx_set_pixel(0, 64, true);
    gfx_text(124, 60, "WWW");             /* testo che esce dallo schermo */
    CHECK(!gfx_get_pixel(-1, 0));
    CHECK(gfx_get_page(8) == 0);
}

static void test_text_draws_glyph_columns(void)
{
    gfx_clear();
    int end = gfx_text(0, 0, "1");
    CHECK_EQ(6, end);
    /* '1' = {0x00,0x42,0x7F,0x40,0x00}: colonna 2 tutta accesa (righe 0..6) */
    for (int row = 0; row < 7; row++) {
        CHECK(gfx_get_pixel(2, row));
    }
    CHECK(!gfx_get_pixel(0, 3));          /* colonna 0 vuota */
    CHECK(!gfx_get_pixel(5, 3));          /* colonna di spaziatura */
}

static void test_lowercase_renders_as_uppercase(void)
{
    CHECK(font5x7_glyph('m') == font5x7_glyph('M'));
    CHECK(font5x7_glyph('~') == font5x7_glyph('?'));
}

static void test_bar_fill_is_proportional(void)
{
    gfx_clear();
    gfx_bar(0, 0, 104, 10, 50u, 100u);    /* interno 100 px: meta' = 50 px */
    CHECK(gfx_get_pixel(2 + 49, 5));      /* ultimo pixel pieno */
    CHECK(!gfx_get_pixel(2 + 50, 5));     /* primo vuoto */
    CHECK(gfx_get_pixel(103, 5));         /* bordo destro */
}

static void test_rect_partly_off_screen_is_clipped(void)
{
    gfx_clear();
    gfx_fill_rect(120, 60, 50, 50, true);
    CHECK(gfx_get_pixel(127, 63));
}

static void drain(void)
{
    uint8_t page;
    const uint8_t *data;
    while (gfx_next_changed_page(&page, &data)) {
    }
}

static void test_only_changed_pages_are_reported(void)
{
    uint8_t page;
    const uint8_t *data;
    gfx_clear();
    gfx_invalidate();
    int first = 0;
    while (gfx_next_changed_page(&page, &data)) first++;
    CHECK_EQ(8, first);                   /* dopo gfx_invalidate si invia tutto */

    CHECK(!gfx_next_changed_page(&page, &data));   /* niente di nuovo */

    gfx_set_pixel(0, 20, true);           /* riga 20 -> pagina 2 */
    CHECK(gfx_next_changed_page(&page, &data));
    CHECK_EQ(2, page);
    CHECK_EQ(1u << 4, data[0]);           /* 20 % 8 = bit 4 */
    CHECK(!gfx_next_changed_page(&page, &data));

    gfx_clear();                          /* ridisegno identico: nessun invio */
    gfx_set_pixel(0, 20, true);
    CHECK(!gfx_next_changed_page(&page, &data));
}

static void test_all_white_page_is_sent_after_invalidate(void)
{
    uint8_t page;
    const uint8_t *data;
    gfx_clear();
    gfx_fill_rect(0, 0, 128, 8, true);    /* pagina 0 tutta a 0xFF */
    drain();
    gfx_invalidate();
    CHECK(gfx_next_changed_page(&page, &data));
    CHECK_EQ(0, page);                    /* anche se uguale alla copia, va reinviata */
}

int main(void)
{
    RUN_TEST(test_pixel_set_and_clear);
    RUN_TEST(test_pixel_lands_in_the_right_byte);
    RUN_TEST(test_out_of_screen_is_clipped);
    RUN_TEST(test_text_draws_glyph_columns);
    RUN_TEST(test_lowercase_renders_as_uppercase);
    RUN_TEST(test_bar_fill_is_proportional);
    RUN_TEST(test_rect_partly_off_screen_is_clipped);
    RUN_TEST(test_only_changed_pages_are_reported);
    RUN_TEST(test_all_white_page_is_sent_after_invalidate);
    return TEST_SUMMARY();
}
```

7. **Sostituite tutto il contenuto** di `test/test_ui.c` con il seguente. Le 48 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```c hl=4-5,31-39,43,51-52,75,88,91-100,102-120,128-130
/*
 * test_ui.c -- test su PC della UI con un display FINTO (UiIo).
 * Il display finto conta le pagine ricevute e ne conserva una copia.
 * PASSO 23: i test del refresh completo sono sostituiti da quelli del refresh
 *   incrementale e del ricollegamento.
 */
#include <string.h>
#include "unit_test.h"
#include "ui.h"
#include "gfx.h"

static uint32_t  fake_now;
static int       fake_pages_written;
static HalStatus fake_write_status;
static uint8_t   fake_screen[GFX_PAGES][GFX_WIDTH];

static HalStatus fake_write_page(uint8_t page, const uint8_t *data)
{
    if (fake_write_status == HAL_OK) {
        fake_pages_written++;
        memcpy(fake_screen[page], data, GFX_WIDTH);
    }
    return fake_write_status;
}

static uint32_t fake_get_ms(void)
{
    return fake_now;
}

static HalStatus fake_reconnect_status;
static int       fake_reconnect_calls;

static HalStatus fake_reconnect(void)
{
    fake_reconnect_calls++;
    return fake_reconnect_status;
}

static const UiIo fake_io = {
    .write_page = fake_write_page,
    .get_ms     = fake_get_ms,
    .reconnect  = fake_reconnect,
};

static void setup(bool display_ok)
{
    fake_now           = 1000u;
    fake_pages_written = 0;
    fake_write_status  = HAL_OK;
    fake_reconnect_status = HAL_ERR_NACK;
    fake_reconnect_calls  = 0;
    memset(fake_screen, 0, sizeof fake_screen);
    CHECK_EQ(HAL_OK, ui_init(&fake_io, display_ok));
}

static void run_for(uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) {
        fake_now++;
        ui_step();
    }
}

static void test_init_rejects_missing_functions(void)
{
    UiIo incomplete = fake_io;
    incomplete.write_page = 0;
    CHECK_EQ(HAL_ERR_PARAM, ui_init(&incomplete, true));
}

static void test_screen_reaches_the_display(void)
{
    setup(true);
    run_for(GFX_PAGES);                       /* PASSO 23: una pagina per giro */
    for (uint8_t p = 0; p < GFX_PAGES; p++) {
        CHECK(memcmp(fake_screen[p], gfx_get_page(p), GFX_WIDTH) == 0);
    }
}

static void test_no_display_no_writes(void)
{
    setup(false);
    run_for(1000);
    CHECK_EQ(0, fake_pages_written);
}

static void test_one_page_per_step(void)
{
    setup(true);
    ui_step();
    CHECK_EQ(1, fake_pages_written);
}

static void test_unchanged_screen_is_not_resent(void)
{
    setup(true);
    run_for(100);
    CHECK_EQ(GFX_PAGES, fake_pages_written);  /* il primo disegno: tutte le pagine */
    fake_pages_written = 0;
    run_for(1000);
    /* PASSO 22 qui c'erano 40 pagine al secondo; ora niente e' cambiato, niente si invia */
    CHECK_EQ(0, fake_pages_written);
}

static void test_reconnects_and_redraws_everything(void)
{
    setup(true);
    run_for(100);
    fake_write_status = HAL_ERR_NACK;         /* display staccato */
    gfx_invalidate();                         /* forza un invio, che fallira' */
    run_for(1);
    fake_write_status = HAL_OK;
    run_for(UI_RETRY_MS - 10u);
    CHECK_EQ(0, fake_reconnect_calls);        /* non si martella il bus a ogni giro */
    fake_reconnect_status = HAL_OK;           /* display riattaccato */
    fake_pages_written = 0;
    run_for(100);
    CHECK_EQ(1, fake_reconnect_calls);
    CHECK_EQ(GFX_PAGES, fake_pages_written);  /* ridisegnato tutto */
}

int main(void)
{
    RUN_TEST(test_init_rejects_missing_functions);
    RUN_TEST(test_screen_reaches_the_display);
    RUN_TEST(test_no_display_no_writes);
    RUN_TEST(test_one_page_per_step);
    RUN_TEST(test_unchanged_screen_is_not_resent);
    RUN_TEST(test_reconnects_and_redraws_everything);
    return TEST_SUMMARY();
}
```

8. **Sostituite tutto il contenuto** di `CMakeLists.txt` con il seguente. Le 1 righe evidenziate sono nuove o cambiate rispetto al passo precedente.

```cmake hl=7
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
    COMMAND st-flash --reset write firmware.bin 0x08000000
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
```

### Attività 2: compilare e caricare il firmware

1. Collegate la Nucleo via USB e lanciate:

```bash
cmake --preset firmware && cmake --build --preset firmware --target flash
```

2. Verificate l'output:

- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);
- `st-flash` termina con `Flash written and verified! jolly good!`.

> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e riattaccate l'USB e usate `st-flash --connect-under-reset --reset write build/firmware/firmware.bin 0x08000000`.

### Attività 3: provare sulla scheda

1. Leggete **UI MAX**: ora circa 12–13 ms (valore indicativo), cioè **otto volte meno**: una
   pagina sola invece di otto.
2. Staccate il filo SDA, poi girate il potenziometro, così la UI prova a scrivere e si accorge del
   guasto. Il LED continua normalmente.
3. Ricollegate SDA: entro 2 secondi la schermata ricompare.

> Limite noto: se lo schermo non cambia, la UI non scrive e quindi non si accorge che il display è
> stato staccato. **Esercizio:** aggiungete un indicatore che cambia ogni secondo (un punto
> lampeggiante in un angolo). Chi rileva ora il distacco, e dopo quanto tempo?

### Attività 4: eseguire i test sul PC

1. Compilate ed eseguite i test (non serve la scheda):

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

2. Verificate che l'ultima riga sia `100% tests passed, 0 tests failed out of 5`.

3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio `./build/host/test_blink_app`.

### Attività 5: confrontare il lavoro con la soluzione

1. Mostrate le differenze tra il vostro codice e quello di riferimento:

```bash
git diff lab4-step23 -- . ':!docs'
```

2. Se l'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, leggetele: possono essere solo commenti, oppure il motivo di un problema.

3. Per ripartire dalla soluzione: `git checkout lab4-step23 -- .`, poi `git commit -am "passo 23"`.

**Risultato:** al termine di questo esercizio il firmware si comporta come richiesto nell'attività di prova.

### Risoluzione dei problemi

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Staccando il display non succede nulla | Se lo schermo non cambia, la UI non scrive e non si accorge del guasto | Limite noto: è l'esercizio del passo |
| Il display non ricompare dopo averlo ricollegato | `reconnect` non impostato nella vtable | `.reconnect = sh1106_init` in `ui_io` |
| UI MAX resta circa 100 ms | Si inviano ancora tutte le pagine | `ui_step()` deve inviare una sola pagina per giro |

# Appendice A: problem solving di base

## Il metodo

1. **Osservate** il sintomo con precisione: cosa fa il LED, cosa dice il compilatore, quale test fallisce.
2. **Formulate una sola ipotesi** alla volta (cablaggio, build, codice, sonda).
3. **Verificatela con una sola modifica**, poi tornate indietro se non era quella.
4. **Confrontate con la soluzione**: `git diff lab4-stepNN` riduce il problema alle righe diverse.
5. **Annotate** cosa avete trovato: lo stesso problema tornerà.

## Problemi generali

| Sintomo | Causa probabile | Cosa fare |
|---|---|---|
| Qualsiasi errore dopo un cambio di tag | Build vecchia in cache | `rm -rf build` e ricompilate |
| Non so cosa ho sbagliato rispetto alla soluzione | - | `git diff lab4-stepNN` mostra le differenze tra il vostro codice e quello di riferimento |
| La sonda ST-LINK non risponde (`LIBUSB_ERROR_TIMEOUT`) | Sonda bloccata o porta USB instabile | Staccate e riattaccate l'USB direttamente al PC; poi `st-info --probe` |
| `Failed to enter SWD mode` | Il micro è in sleep (`WFI`) o in un fault | `st-flash --connect-under-reset --reset write ...`, oppure tenete premuto RESET mentre lanciate il comando |
| Funziona con il debugger, non senza | Il debugger cambia i tempi o tiene vivo il clock in sleep | Provate sempre anche dopo un RESET senza debugger collegato |
| Il compilatore dà un warning | Il lab richiede zero warning | Leggetelo e correggetelo: ogni warning è un bug potenziale |

## Cosa dice il LED

| Comportamento del LED LD2 | Significato | Dal passo |
|---|---|---|
| Lampeggio con periodo da 150 ms a 2,2 s | Funzionamento normale | 00 |
| Lampeggio velocissimo (50 ms) | Errore di lettura del sensore | 08 |
| 5 lampi rapidi all'avvio | Il reset precedente è stato causato dal watchdog | 15 |
| Acceso fisso per 2 s all'avvio | Il reset precedente è stato causato da un fault | 16 |
| 2 lampi lenti all'avvio | Display trovato sul bus I2C | 19 |
| 10 lampi rapidi all'avvio | Display non trovato (il firmware continua senza) | 19 |

## Il display I2C non funziona

1. **I 10 lampi rapidi** dicono che nessuno risponde all'indirizzo: alimentazione (3V3, GND), SCL su D15 (PB8), SDA su D14 (PB9), indirizzo 0x3C o 0x3D.
2. **Display trovato ma immagine sbagliata**: controllate il controller. I moduli da 1.3" usano l'SH1106 (RAM a 132 colonne, solo indirizzamento a pagine); quelli da 0.96" l'SSD1306. Il driver del lab usa solo comandi validi su entrambi; per un SSD1306 vero mettete `BOARD_OLED_COL_OFFSET` a 0.
3. **Il bus si blocca** (`HAL_ERR_TIMEOUT`): un trasferimento interrotto può lasciare SDA basso. Togliete alimentazione al display.
4. **La scheda non parte con il display collegato**: PB8 è anche BOOT0 (vedi Esercizio 19).

# Appendice B: difetti del passo 00 e dove vengono risolti


| Difetto del passo 00 | Risolto al passo |
|---|---|
| [NO-01] Monolitico: tutto in `main.c` | 01 → 06 (completato al 06) |
| [NO-02] Numeri magici, indirizzi a mano | 05 (registri), 10 (formula) |
| [NO-03] Variabili globali | 03 (contatori), 07 |
| [NO-04] Un solo handler muto per tutti i fault | 16 |
| [NO-05] Delay a ciclo vuoto | 03 |
| [NO-06] Clock implicito | 04 |
| [NO-07] `MODER` sovrascritto | 02 |
| [NO-08] Attese senza timeout | 08 |
| [NO-09] Super-loop bloccante | 09 (e 23 per il display) |
| [NO-10] Nessun filtro | 10 |
| [NO-11] `ODR ^=` non atomico | 02 |
| [NO-12] Nessun watchdog | 15 |


# Appendice C: struttura finale del progetto


```
app/          Application   main.c (avvio + loop), blink_app (stati), ui (display)
services/     Services      blink_rate, debounce, gfx, font5x7      <- testati sul PC
drivers/      Drivers       board.h, led, pot, button, sh1106
hal/          HAL           system, timer, gpio, adc, i2c, watchdog, fault
platform/     startup CMSIS, system_stm32g4xx.c, linker script
third_party/  CMSIS (SOUP)
test/         test su PC con test double (vtable finte)
```

Verificate il risultato con la checklist di code review del 📖 §34.4:

- nessun registro fuori dalla HAL;
- nessuna globale non `static`;
- ogni funzione di I/O restituisce un codice di errore;
- include guard in ogni `.h`.
