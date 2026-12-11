# Lab Modulo 4: dal firmware monolitico all'architettura a livelli, in 23 passi

**Corso:** C / Embedded per El.En. (NobleProg Italia), Modulo 4, *Architettura del firmware in C*
**Scheda:** STM32 Nucleo-G474RE
**Dispensa di riferimento:** *Architettura del firmware embedded in C* (`Guida_Firmware_Embedded_C.docx`)

---

## Come usare questa guida

Si parte da un firmware **volutamente scritto male**: un solo `main.c` che fa lampeggiare il LED
verde con un periodo deciso da un potenziometro. In 23 passi piccoli lo trasformiamo in un firmware
a livelli, testabile sul PC, robusto e con un display OLED.

In ogni passo si cambia **una cosa sola**: la si carica sulla scheda e se ne vede subito l'effetto,
o il vantaggio. È esattamente il percorso incrementale che la dispensa raccomanda al 📖 §4.3:
*estrarre la HAL → separare i driver → creare le interfacce → introdurre i test*.

Ogni passo ha la stessa struttura:

| Sezione | Contenuto |
|---|---|
| **Cosa cambia** | i file toccati e cosa fanno |
| **Perché** | il problema risolto, con il riferimento alla dispensa (📖 §N.M) |
| **Prova sulla scheda** | cosa fare con le mani |
| **Cosa osservare** | il vantaggio visibile |
| **Esercizio** (facoltativo) | per chi finisce prima |

Simboli:

- 📖 rimanda a un paragrafo della dispensa;
- **[NO-xx]** rimanda ai 12 difetti elencati in fondo al `main.c` di partenza (tabella completa al
  [riepilogo](#riepilogo-difetti-e-passi)).

### Il codice di ogni passo è già pronto

Ogni passo ha un *tag* git: `lab4-step00`, `lab4-step01`, … `lab4-step23`.

Per vedere esattamente cosa cambia in un passo:

```bash
git diff lab4-step04 lab4-step05
```

Per caricare un passo sulla scheda:

```bash
git checkout lab4-step05
```

> **Suggerimento:** passando da un tag all'altro questo file sparisce (è stato aggiunto alla fine).
> Tenetelo aperto in una copia separata:
> `git worktree add ../lab4-guida lab4-passi`, poi aprite `../lab4-guida/docs/LAB4_GUIDA.md`.

### Il lab e il programma del corso

| Sessione del Modulo 4 | Passi | Output |
|---|---|---|
| **1** — Struttura e architettura di un progetto firmware in C | 01 → 12 | livelli Application / Services / Drivers / HAL, moduli `.h` + `.c` |
| **2** — Astrazione hardware e logica applicativa | 13 → 18 | HAL di riferimento, super-loop, inizializzazione, macchina a stati |
| **2** (applicazione) — Una periferica nuova sull'architettura pulita | 19 → 23 | display I2C aggiunto senza toccare la logica |
| **3** (eventuale) — Testabilità su host | 14, e i test dei passi 17, 18, 21–23 | test su PC con *test double* |

---

## Materiale e collegamenti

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

---

## Passo 00: il punto di partenza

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

---

# Sessione 1: struttura e livelli

## Passo 01: la lettura di A0 va nella HAL, tramite un puntatore a funzione

**Cosa cambia**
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

**Perché**
- 📖 §9.1–9.2: la HAL è lo strato che isola l'hardware, e ogni accesso ai registri deve stare lì.
- 📖 §11.1–11.2: un modulo è un `.h` (cosa fa) più un `.c` (come lo fa).
- 📖 §13 (introduzione): i puntatori a funzione sono il modo in cui il C simula le interfacce. Qui
  ne usiamo uno solo; al passo 13 li raccoglieremo in una struct.

**Prova sulla scheda.** Caricate il firmware: si comporta **esattamente** come il passo 00.

**Cosa osservare.** Il comportamento non cambia, ma ora la lettura sta in un posto preciso. I
difetti [NO-05] e [NO-08] sono ancora lì, ma da adesso si correggono in **un solo file**.

**Esercizio.** In `main.c` scrivete una funzione finta e usatela al posto di quella vera:

```c
static uint16_t pot_finto(void) { return 4095; }
...
read_analog_value = pot_finto;
```

Ricaricate: il LED lampeggia lento qualunque sia la posizione del potenziometro. Avete cambiato la
sorgente del dato **senza toccare il loop**: è l'idea su cui si basano i test dei passi successivi.
Ripristinate poi `hal_adc_read_an0`.

---

## Passo 02: lo stesso per l'uscita, e la HAL corregge due difetti

**Cosa cambia**
- Nuovo modulo `hal/hal_gpio.h` / `.c`:
  - `hal_gpio_init_output(pin)`;
  - `hal_gpio_write(pin, stato)`.
- Un pin si indica con un numero `0xPPNN` (porta, numero): `0x0105` = PA5.
- In `main.c` c'è il puntatore `set_output_pin`, impostato a `hal_gpio_write`.
- `main.c` non contiene più **nessun** registro GPIO.

**Perché**
- 📖 §20.1–20.2: è l'esempio di HAL GPIO della dispensa, con la stessa codifica dei pin.
- 📖 §19.1, principio 4: i nomi descrivono l'azione (`hal_gpio_write`), non il registro.
- Dentro la HAL, e senza che `main.c` se ne accorga, si correggono due difetti:
  - **[NO-07]**: `MODER` viene modificato solo nei 2 bit del pin (prima veniva sovrascritto tutto
    il registro della porta);
  - **[NO-11]**: l'uscita si scrive con `BSRR`, in modo atomico, invece di `ODR ^= …`
    (read-modify-write, che un interrupt può corrompere).

**Prova sulla scheda.** Il comportamento non cambia.

**Cosa osservare.** Abbiamo corretto due bug senza toccare la logica dell'applicazione. Lo stato
del LED ora lo ricorda `main` (variabile `led`), non il registro `ODR`.

**Esercizio.** Collegate un LED esterno (con una resistenza da 330 Ω) a **D12 = PA6** e
aggiungete:

```c
hal_gpio_init_output(0x0106);
```

Con il codice del passo 00 avreste dovuto ricalcolare a mano il valore `0xABFFF7FF`. Ora è una
riga.

---

## Passo 03: il tempo lo misura il SysTick

**Cosa cambia**
- Nuovo modulo `hal/hal_timer.h` / `.c`:
  - interrupt **SysTick** ogni 1 ms;
  - `hal_timer_get_ms()`;
  - `hal_timer_delay_ms()`, che durante l'attesa mette in sleep la CPU con l'istruzione `WFI`.
- In `main.c` c'è il puntatore `delay_ms`, e spariscono `aspetta()` e i contatori globali `i`, `j`.
- Nella tabella dei vettori, la posizione 15 ora è `SysTick_Handler`.
- La build di debug passa da `-O0` a `-Og`.

**Perché**
- **[NO-05]**: un ritardo a ciclo vuoto dipende dal clock e dal livello di ottimizzazione.
- 📖 §3.2 e §2.2: il firmware deve essere **deterministico** nel tempo.
- 📖 §9.3: `hal_timer` è una delle API tipiche della HAL.

**Prova sulla scheda.** Il LED lampeggia come prima.

**Cosa osservare.** Fate questo confronto, che è il vero vantaggio del passo.

1. Compilate il **passo 00** in Release, cioè con ottimizzazione alta:

   ```bash
   git checkout lab4-step00
   cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release
   cmake --build build-rel --target flash
   ```

   Il LED lampeggia **molto più veloce**: il ciclo vuoto è stato ottimizzato.

2. Fate lo stesso con il **passo 03**: la velocità **non cambia**.

**Esercizio.** Con il debugger, mettete un breakpoint in `SysTick_Handler` e verificate che
`ms_ticks` aumenti di 1 a ogni stop.

---

## Passo 04: il clock si dichiara, non si spera

**Cosa cambia**
- Nuovo modulo `hal/hal_system.h` / `.c`. `hal_system_init()` configura esplicitamente:
  - HSI16 come sorgente del clock;
  - prescaler a 1;
  - 0 wait-state di flash.
- `hal_system_clock_hz()` restituisce la frequenza scelta.
- `hal_timer` calcola il millisecondo da `hal_system_clock_hz()`, non più da un "16000" scritto a
  mano.

**Perché**
- **[NO-06]**: prima il clock era quello di default, senza che il codice lo dicesse.
- 📖 §29.1, fase 1: la sequenza di inizializzazione comincia dalla HAL, e il clock è la prima cosa.
- **Una sola fonte di verità:** chi ha bisogno della frequenza la chiede a `hal_system`.

**Prova sulla scheda.** Nessuna differenza visibile: è un passo di "chiarezza".

**Esercizio.** In `hal_system.h` cambiate `HAL_SYSTEM_CLOCK_HZ` in `8000000u` (un valore
**sbagliato**: il clock reale resta 16 MHz) e ricaricate. Il LED lampeggia il doppio più veloce,
perché il "millisecondo" del SysTick è diventato mezzo millisecondo. Un solo numero sbagliato, in un
solo posto: e si trova subito. Ripristinate il valore.

---

## Passo 05: i registri prendono un nome (CMSIS), ma solo dentro la HAL

**Cosa cambia**
- `third_party/cmsis/`: header standard ARM (core Cortex-M4) e ST (STM32G474), copiati nel
  progetto.
- Tutti i file `hal/*.c` usano i nomi CMSIS: `RCC->AHB2ENR`, `ADC1->CR`, `ADC_CR_ADCAL`,
  `GPIOA->BSRR`, `SysTick_Config()`, `__WFI()`.
- In `CMakeLists.txt` la HAL diventa una **libreria**, e gli header CMSIS sono `PRIVATE`: li vede
  solo lei.
- **`main.c` non cambia di una riga.**

**Perché**
- **[NO-02]**: niente più indirizzi scritti a mano.
- 📖 §19.1, principi 1 e 3: la HAL è uno strato sottile, con un'API stabile; cambia
  l'implementazione, non l'interfaccia.
- 📖 §10.3 e §16.1: le regole di dipendenza si fanno rispettare con gli include path. Qui lo fa
  CMake con `PRIVATE`.
- 📖 §18.4: il codice di terze parti (SOUP) va documentato: vedete `third_party/cmsis/README.md`.

**Prova sulla scheda.** Comportamento identico.

**Cosa osservare.**

1. Verificate che `main.c` non sia stato toccato:

   ```bash
   git diff lab4-step04 lab4-step05 -- main.c
   ```

   Non esce nulla: abbiamo riscritto tutta la HAL e chi la usa non se n'è accorto.

2. Aggiungete in cima a `main.c` la riga `#include "stm32g4xx.h"` e compilate. **Errore**: i
   registri non sono raggiungibili da fuori la HAL. È il comportamento voluto.

---

## Passo 06: lo startup esce da `main.c`

**Cosa cambia**
- `platform/stm32g474/`:
  - startup CMSIS (`startup_stm32g474xx.s`, con la tabella vettori completa e tutti gli handler
    "weak");
  - `system_stm32g4xx.c`;
  - un linker script completo.
- `cmake/arm-none-eabi.cmake` (toolchain file) e `CMakePresets.json` (preset `firmware`).
- `main.c` si sposta in **`app/main.c`** e perde la tabella dei vettori e `Reset_Handler`.

**Perché**
- **[NO-01]**: l'ultimo pezzo di "tutto in un file".
- 📖 §15.1: la struttura di cartelle di riferimento.
- 📖 §11: ogni file ha una responsabilità.

**Prova sulla scheda.** D'ora in poi si compila con i preset:

```bash
rm -rf build
cmake --preset firmware && cmake --build --preset firmware --target flash
```

Il comportamento è identico.

**Cosa osservare.**

- Alla fine della build vengono stampati l'uso di FLASH e RAM.
- `build/firmware/firmware.map` mostra dove il linker ha messo ogni funzione.
- Per vedere chi gestisce gli interrupt:

  ```bash
  arm-none-eabi-nm build/firmware/firmware.elf | grep Handler
  ```

  Gli handler marcati `W` (weak) sono quelli di default dello startup. `SysTick_Handler` è `T`: è
  il nostro.

---

## Passo 07: niente variabili globali

**Cosa cambia**
- `valore` e `ritardo` diventano variabili locali del loop, con tipi a dimensione esplicita
  (`uint16_t`, `uint32_t`).

**Perché**
- **[NO-03]** e 📖 §17.3: le variabili globali sono "accoppiamento silenzioso": non si sa chi le
  scrive e chi le legge.
- 📖 §34.1, regola 3: tutto ciò che è privato si dichiara `static`.

**Prova sulla scheda.** Comportamento identico.

**Cosa osservare.**

```bash
arm-none-eabi-nm build/firmware/firmware.elf | grep -E " [bBdD] "
```

Le nostre variabili compaiono tutte con la lettera **minuscola** (`b`). Significa che sono
`static`, cioè visibili solo nel loro file. Nessuna è globale (`B` maiuscola).

---

## Passo 08: ogni funzione HAL dice se è andata bene, e nessuna attesa è infinita

**Cosa cambia**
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

**Perché**
- **[NO-08]**: un `while` senza timeout trasforma un guasto in un blocco totale.
- 📖 §19.1, principio 5, e §34.3, regola 6: mai `void` per le funzioni di I/O, perché l'errore va
  propagato.
- 📖 §34.2: enum tipizzati invece di `#define`.
- Domanda: la dispensa (📖 §9.3) mostra `uint16_t hal_adc_read(...)`. In caso di timeout, che
  valore restituirebbe?

**Prova sulla scheda.** Normale lampeggio.

**Esercizio, che è la vera prova del passo.** In `app/main.c` commentate la riga
`(void)hal_adc_init();` e ricaricate:

- **ora**: il LED lampeggia velocissimo, perché il firmware **sa** di essere guasto e lo dice;
- **nel passo 00**: lo stesso errore avrebbe bloccato il programma in un `while` infinito, con il
  LED fermo.

Ripristinate la riga.

---

## Passo 09: il super-loop non si blocca più

**Cosa cambia**
- Nuovo puntatore `get_ms = hal_timer_get_ms`.
- Il loop ha due **attività**, ognuna con il proprio periodo:
  - lettura del potenziometro ogni 20 ms;
  - cambio di stato del LED ogni `ritardo` ms.
- Ogni attività si controlla con:

  ```c
  if ((now - t_ultima) >= periodo) { t_ultima = now; ... }
  ```

- A fine giro `delay_ms(1)` mette la CPU in sleep fino al tick successivo.

**Perché**
- **[NO-09]** e 📖 §27.1, §27.3: il tempo di ciclo del super-loop è quello della funzione più
  lenta. Con un'attesa di 2 secondi dentro il loop, tutto il resto aspetta 2 secondi.
- 📖 §28.2: con pochi task e latenze moderate, il super-loop basta, senza RTOS.
- `now - t0` con interi senza segno funziona anche quando il contatore ricomincia da zero (dopo
  circa 49 giorni). Lo verificheremo con un test al passo 14.

**Prova sulla scheda.** Portate il potenziometro tutto a destra (lampeggio lento, circa 2 s),
aspettate che il LED si accenda, poi giratelo tutto a sinistra.

**Cosa osservare.**
- **Passo 08:** il LED finisce il suo ritardo di 2 s prima di accorgersene.
- **Passo 09:** cambia ritmo **subito**.

---

## Passo 10: la formula ha un nome, e le letture sono filtrate

**Cosa cambia**
- Nuova cartella `services/`, con `blink_rate.h` / `.c`:
  - `blink_period_from_adc()` con costanti dal nome chiaro (`BLINK_PERIOD_MIN_MS`,
    `BLINK_PERIOD_MAX_MS`);
  - un filtro a media mobile su 8 campioni (`AdcFilter`).
- Il servizio è **logica pura**: nessun registro, nessun `#include` della HAL. In CMake la libreria
  `services` non è collegata a `hal`.

**Perché**
- **[NO-02]** e **[NO-10]**, insieme a 📖 §34.2: `valore / 2 + 150` non dice nulla, mentre
  `BLINK_PERIOD_MIN_MS + …` sì.
- 📖 §7 e §7.2: lo strato Services contiene la logica riusabile (calibrazioni, filtri), separata
  dall'hardware.
- Lo stato del filtro è una `struct` posseduta da chi la usa: nessuna variabile globale nascosta.

**Prova sulla scheda.** Il lampeggio va da 150 ms a 2,2 s.

**Cosa osservare.** Con un potenziometro di buona qualità la differenza è piccola. Si vede bene con
un collegamento "sporco":

1. In `blink_rate.h` impostate `ADC_FILTER_LEN` a **1** (cioè nessun filtro).
2. Toccate con un dito il cursore del potenziometro, o il filo di A0: il lampeggio diventa
   irregolare.
3. Rimettete 8 e rifate la prova.

**Esercizio.** Cambiate `BLINK_PERIOD_MIN_MS` in `50u`. Una riga, e il significato è evidente.

---

## Passo 11: i driver parlano la lingua del dispositivo

**Cosa cambia**
- Nuova cartella `drivers/`:
  - `board.h`: **dove** è collegato cosa (`BOARD_PIN_LED = PA5`). La mappa dei pin esce dalla HAL.
  - `led_driver`: `led_init()`, `led_set(bool acceso)`.
  - `pot_driver`: `pot_init()`, `pot_read_raw(&valore)`.
- `main.c` usa `set_led = led_set` e `read_analog_value = pot_read_raw`, e non conosce più nessun
  pin.

**Perché**
- 📖 §8 e §8.2: lo strato Drivers parla di "LED acceso", non di "pin alto".
- 📖 §30.1–30.3: le responsabilità di un driver.
- La HAL sa pilotare *un* pin. *Quale* pin sia il LED dipende dalla scheda, non dalla MCU.

**Prova sulla scheda.** Comportamento identico.

**Esercizio.** Collegate il LED esterno di prima a PA6 e cambiate **solo** `board.h`
(`BOARD_PIN_LED 0x0106u`). Lampeggia il LED esterno. Cambiare scheda vuol dire cambiare un file.

---

## Passo 12: `main.c` diventa il "quadro elettrico"

**Cosa cambia**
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

**Perché**
- 📖 §6 e §6.2: l'Application contiene la logica e non tocca mai i registri.
- 📖 §29.1: `main` è il posto dove si legge la **sequenza di inizializzazione**, e nient'altro.
- In cima a `main.c` c'è ora la tabella dei difetti risolti. Ne restano due: [NO-04] e [NO-12].

**Prova sulla scheda.** Comportamento identico.

**Cosa osservare.** Aprite i 4 livelli e controllate gli `#include` di ognuno. Ogni livello include
solo quelli sotto (📖 §5.2, §10.1).

*Fine della Sessione 1: avete lo schema dei livelli e delle interfacce del progetto.*

---

# Sessione 2: astrazione hardware e logica applicativa

## Passo 13: i puntatori diventano una struct (vtable)

**Cosa cambia**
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

**Perché**
- 📖 §13.1–13.3: è il pattern vtable della dispensa (`SensorInterface`). Il codice che usa
  l'interfaccia non sa quale implementazione c'è dietro.
- `const`: la tabella sta in flash e non si può modificare per errore.
- In CMake la libreria `app` è collegata solo a `services`. Se `blink_app.c` includesse un driver,
  la compilazione fallirebbe.

**Prova sulla scheda.** Comportamento identico.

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

---

## Passo 14: il primo test sul PC

**Cosa cambia**
- Lo **stesso** `CMakeLists.txt`, senza toolchain file (preset `host`), compila per il PC solo
  `services` e `app`, insieme ai test. HAL e driver non servono.
- `test/unit_test.h` è un mini framework di test.
- `test/test_blink_rate.c` testa il servizio puro, senza mock.
- `test/test_blink_app.c` testa l'applicazione con una **`BlinkAppIo` finta**:
  - potenziometro finto;
  - LED finto, che conta i cambi;
  - **tempo finto**: 10 secondi di funzionamento si simulano in microsecondi.
- I test girano con AddressSanitizer e UBSan.

**Perché**
- 📖 §13.4: la vtable permette di iniettare un mock.
- 📖 §32.1–32.3 e §33: strategia di test per livello.
- 📖 §16.2: due target di build, firmware e test.
- 📖 §34.3, regola 7: testabilità dal primo giorno.

**Prova sul PC.**

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
./build/host/test_blink_app
```

**Cosa osservare.**
- `test_works_across_counter_wraparound` simula il passaggio del contatore dei millisecondi per lo
  zero, cioè 49,7 giorni di funzionamento. Provatelo sulla scheda, se ci riuscite…
- **Esperimento:** in `blink_app.c` sostituite `(now - t_led) >= ritardo` con
  `now >= t_led + ritardo`, che sembra equivalente, e rilanciate `ctest`. Il test del wraparound
  **fallisce**: avete trovato un bug che sulla scheda si sarebbe visto dopo 49 giorni.

> Nota sul test: parte 1234 ms prima dello zero, non 1500. Con un multiplo del periodo (150 ms) il
> codice sbagliato passerebbe "per fortuna". Scrivere un test che fallisca davvero è parte del
> lavoro.

---

## Passo 15: il watchdog

**Cosa cambia**
- Nuovo modulo `hal/hal_watchdog.h` / `.c`: IWDG, con 1 conteggio = 1 ms. Il watchdog resta fermo
  quando il debugger è in pausa.
- `hal_system_get_reset_cause()` legge da `RCC->CSR` **perché** la MCU è ripartita.
- In `main.c`:
  - il watchdog si avvia **per ultimo**, con 500 ms di timeout;
  - viene servito a ogni giro del loop;
  - se il reset è stato causato dal watchdog, al boot il LED fa **5 lampi rapidi**.
- Nuova opzione CMake, `LAB_PROVA_BLOCCO`: con il potenziometro a fondo corsa il programma entra
  apposta in un `for(;;)`.

**Perché**
- **[NO-12]**.
- 📖 §29.3: il watchdog si attiva per ultimo, altrimenti un'inizializzazione lenta causa reset in
  loop.
- 📖 §27.2: il "feed" del watchdog è la fase *Timing* del ciclo.
- 📖 §3.2–3.3: un dispositivo medicale non può restare bloccato.

**Prova sulla scheda.**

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

**Cosa osservare.** Senza watchdog (passo 14) lo stesso blocco avrebbe lasciato il dispositivo
morto fino allo spegnimento.

---

## Passo 16: fault handler con "scatola nera"

**Cosa cambia**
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

**Perché**
- **[NO-04]**: prima ogni fault finiva in un unico `while(1)` muto: niente diagnosi e niente
  ripartenza.
- 📖 §3.3 e §34.3: robustezza e tracciabilità.
- Sapere **dove** è avvenuto il fault è il primo passo per un'analisi post-market.

**Prova sulla scheda.**

1. Compilate con la divisione per zero:

   ```bash
   cmake --preset firmware -DLAB_PROVA_FAULT=ON
   cmake --build --preset firmware --target flash
   ```

2. Girate tutto a destra: il LED resta acceso 2 s, poi il firmware riparte.

**Con il debugger** (facoltativo):
1. Mettete un breakpoint in `segnala_reset_da_fault` e leggete `last_fault`.
2. In `cfsr`, il bit 25 (`0x02000000`) è `DIVBYZERO`.
3. Poi trovate la riga colpevole:

   ```bash
   arm-none-eabi-addr2line -e build/firmware/firmware.elf 0x<valore di pc>
   ```

**Cosa osservare.**

```bash
strings build/firmware/firmware.bin | grep nucleo
```

Anche dal solo file binario si sa quale versione è installata.

Ricompilate con `-DLAB_PROVA_FAULT=OFF`.

---

## Passo 17: il pulsante, con debounce

**Cosa cambia**
- `hal_gpio`: `hal_gpio_init_input()` e `hal_gpio_read()`.
- `drivers/button_driver`: dice solo se B1 è premuto **adesso**. La polarità è in `board.h`.
- `services/debounce`: un cambio di stato è accettato solo dopo 3 campioni uguali, presi ogni
  10 ms. È logica pura, con il suo `test/test_debounce.c`.
- `BlinkAppIo` ha un nuovo campo, `read_button`. Ogni pressione alterna **pausa** (LED spento) e
  **ripresa**.

**Perché**
- 📖 §30.2 (cosa NON fa un driver): decidere quando un segnale è "stabile" è logica. Quindi sta nei
  Services ed è testabile sul PC.
- 📖 §7.1: servizi tipici.

**Prova sulla scheda.** Premete B1: il LED si spegne e resta spento. Premete di nuovo: riparte.

> ⚠️ **Se il pulsante non risponde, o funziona "al contrario"**, controllate
> `BOARD_BUTTON_PRESSED_LEVEL` in `board.h`. Sulla Nucleo-G474RE (MB1367) B1 dovrebbe essere attivo
> **alto**, ma su altre Nucleo è attivo basso. Ancora una volta, si cambia una riga in un solo file.

**Esercizio.**
1. In `blink_app.c` mettete `CAMPIONI_STABILI` a 1 e premete B1 più volte: ogni tanto una pressione
   viene contata due volte, perché il contatto rimbalza.
2. Lanciate `ctest`: `test_bouncing_press_counts_once` **fallisce**.
3. Rimettete 3.

**Domanda per il passo 18.** Ora lo stato dell'applicazione è dato da `in_pausa` più un "guasto"
implicito (`ritardo == 50`). Che cosa deve succedere se il sensore si guasta **mentre** si è in
pausa?

---

## Passo 18: la macchina a stati

**Cosa cambia**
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

**Perché**
- 📖 §23.1–23.2: perché le macchine a stati, e la terminologia (stato, evento, transizione, guard).
- 📖 §24.2–24.3: transizioni e guard condition.
- 📖 §25.1–25.2: l'implementazione `switch/case`, con il `default` che porta nello stato sicuro.
- 📖 §27.2: le fasi Input → Process → Output.
- 📖 §33.3: i test della macchina a stati.

**Prova sulla scheda.** RUNNING ↔ PAUSED con B1, come prima.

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

**Cosa osservare.**
- Quando arriva il guasto, il LED va in lampeggio rapido, **anche se eravate in pausa**.
- Quando il sensore torna a funzionare, il LED **resta** in guasto (*latch*).
- Se premete B1 mentre il sensore è ancora guasto, la pressione viene ignorata: la guard è falsa.
- Se premete B1 nei 5 s "buoni", si torna in RUNNING.

**Esercizio.** Disegnate la tabella stati × eventi, e confrontatela con l'approccio a tabella di
transizione del 📖 §26. Quando conviene una e quando l'altra?

*Fine della parte centrale della Sessione 2: avete la HAL di riferimento e la macchina a stati
applicativa.*

---

# Sessione 2, applicazione: una periferica nuova sull'architettura pulita

## Passo 19: HAL I2C, e il display risponde?

**Cosa cambia**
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

**Perché**
- 📖 §21: HAL per i bus di comunicazione (stessa idea di `hal_spi` e `hal_uart`).
- 📖 §21.3: configurazione con una struct a campi nominati (`I2cConfig`).
- 📖 §19.2: una HAL senza gestione degli errori produce bug silenti.

**Prova sulla scheda.**
1. Accendete **senza** display: 10 lampi rapidi, poi il lampeggio normale. Il firmware funziona lo
   stesso.
2. Collegate l'OLED (vedi [collegamenti](#materiale-e-collegamenti)) e premete RESET: 2 lampi lenti.

> Se non viene trovato, provate l'indirizzo `0x3D` in `board.h`. Alcuni moduli hanno il ponticello
> "ADDR" sul retro.

---

## Passo 20: driver SH1106, schermo tutto bianco

**Cosa cambia**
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

**Perché**
- 📖 §8.2 e §30.1: il driver conosce **solo** il protocollo del controller. Non sa cos'è una
  lettera: quello è compito di un servizio (passo 21).
- I moduli da 1.3" montano l'SH1106, quelli da 0.96" l'SSD1306. Si somigliano molto, ma l'SH1106
  conosce **solo** l'indirizzamento a pagine: i comandi "finestra" `0x21`/`0x22` dell'SSD1306 li
  ignora e l'immagine esce a caso. Il driver usa solo comandi validi su entrambi.
- 📖 §8: tutto questo resta chiuso nel driver e in `board.h`. HAL, servizi e applicazione non
  sanno quale controller c'è dietro.

**Prova sulla scheda.** Il display si accende tutto bianco, bordi compresi.

> Se l'immagine è specchiata o capovolta (passo 21), cambiate `0xA1`/`0xA0` (specchio orizzontale)
> o `0xC8`/`0xC0` (verticale) nella sequenza di init. Se la scritta è spostata di 2 pixel (modulo
> con un vero SSD1306), mettete `BOARD_OLED_COL_OFFSET` a 0.

---

## Passo 21: framebuffer e font, "HELLO"

**Cosa cambia**
- `services/gfx`:
  - un **framebuffer** da 1 KB in RAM, organizzato come la memoria del display;
  - `gfx_set_pixel()` con *clipping* (fuori dallo schermo non scrive niente);
  - `gfx_text()` con un font 5×7 (`services/font5x7`).
- `test/test_gfx.c`.
- In `main.c` si disegna nel framebuffer, poi si inviano le 8 pagine.

**Perché**
- 📖 §7: disegnare è logica, non hardware, quindi sta nei Services e si testa sul PC.
- 📖 §2.2 e §14.4: allocazione statica, niente `malloc`.
- 📖 §3.1: risorse limitate. Il framebuffer occupa più di 1 KB su 96: guardate la riga RAM della
  build.

**Prova sulla scheda.** Compaiono "HELLO" e "NUCLEO-G474RE".

**Esercizio.** Nel test `test_out_of_screen_is_clipped`, togliete il controllo dei limiti in
`gfx_set_pixel()` e lanciate `ctest`. AddressSanitizer segnala la scrittura fuori dall'array. Sulla
MCU avreste corrotto in silenzio la variabile successiva.

---

## Passo 22: la UI mostra i valori, ma blocca il loop

**Cosa cambia**
- `app/ui.h` / `.c`: un modulo Application con la sua vtable `UiIo` (`write_page`, `get_ms`).
  Ogni 200 ms ridisegna nel framebuffer:
  - stato;
  - periodo;
  - valore del potenziometro, con una barra;
  - "UI MAX", il tempo massimo passato dentro `ui_step()`.

  Poi invia **tutte** le 8 pagine.
- `gfx`: rettangoli e barra. `blink_app`: funzioni di lettura (*getter*) per la UI.
- `test/test_ui.c`, con un display finto.

**Perché**
- 📖 §6: la UI è logica applicativa, e dei dati legge solo i getter (📖 §17.3: niente globali).
- 📖 §18.2: separare i componenti non critici (il display) da quelli critici (il LED, il guasto).
  Se il display manca, il LED continua.
- 📖 §27.3: ora il tempo di ciclo lo decide la funzione più lenta…

**Prova sulla scheda.** Girate il potenziometro: valore, periodo e barra si aggiornano. Premete B1:
compare "PAUSA".

**Cosa osservare.** Leggete **UI MAX**: circa 100 ms (valore indicativo). Otto pagine da 129
byte a 100 kHz significano che ogni 200 ms il super-loop resta fermo per circa 100 ms. Il LED e il
pulsante non ne soffrono ancora in modo evidente, ma è la stessa trappola del ritardo bloccante del
passo 08, solo più piccola. E il display riceve 40 pagine al secondo anche quando non cambia nulla:
lo dice il test `test_full_refresh_every_period`.

---

## Passo 23: refresh incrementale e ricollegamento (versione finale)

**Cosa cambia**
- `gfx` tiene una **copia** di ciò che il display mostra già. `gfx_next_changed_page()` restituisce
  solo le pagine cambiate, **una alla volta**.
- `ui_step()` invia al massimo **una pagina per giro**.
- Se una scrittura fallisce (display staccato), la UI riprova ogni 2 s con `UiIo.reconnect`, che è
  `sh1106_init`. Quando il display torna, lo ridisegna tutto (`gfx_invalidate()`).
- Test aggiornati:
  - a schermo fermo si inviano **0 pagine al secondo** (prima erano 40);
  - test del ricollegamento.

**Perché**
- 📖 §27.3: spezzare un lavoro lungo in pezzi corti mantiene breve il tempo di ciclo.
- 📖 §18.2 e §3.3: il componente non critico si degrada e si ripristina da solo, senza mai
  disturbare quello critico.

**Prova sulla scheda.**
1. Leggete **UI MAX**: ora circa 12–13 ms (valore indicativo), cioè **otto volte meno**: una
   pagina sola invece di otto.
2. Staccate il filo SDA, poi girate il potenziometro, così la UI prova a scrivere e si accorge del
   guasto. Il LED continua normalmente.
3. Ricollegate SDA: entro 2 secondi la schermata ricompare.

> Limite noto: se lo schermo non cambia, la UI non scrive e quindi non si accorge che il display è
> stato staccato. **Esercizio:** aggiungete un indicatore che cambia ogni secondo (un punto
> lampeggiante in un angolo). Chi rileva ora il distacco, e dopo quanto tempo?

---

## Riepilogo: difetti e passi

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

## Struttura finale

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

---

## Note per il docente

- **Verificare sulla scheda reale prima del corso:**
  - la polarità di B1 (`BOARD_BUTTON_PRESSED_LEVEL`);
  - l'indirizzo e l'orientamento del modulo OLED in uso;
  - i tempi "UI MAX" dei passi 22 e 23, da annotare qui al posto dei valori indicativi.
- Le opzioni `LAB_PROVA_BLOCCO` / `LAB_PROVA_FAULT` restano nella cache di CMake: dopo gli esercizi
  dei passi 15 e 16, ricompilare con `=OFF` (oppure `rm -rf build/firmware`).
- Il fault handler **non** usa `BKPT`. Dopo un `st-flash` il bit di debug del core può restare
  attivo, e un `BKPT` senza debugger collegato fermerebbe la CPU per sempre (con il watchdog
  congelato).
- Ogni passo compila senza warning per il firmware. Dal passo 14 i test passano sul PC con ASan e
  UBSan.
