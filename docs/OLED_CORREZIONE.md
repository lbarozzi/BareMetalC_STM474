# Correzione del driver OLED (passi 20–23)

Questo documento spiega perché il display non funzionava e cosa è stato cambiato.

> **Stato attuale:** la correzione è stata provata sulla scheda e integrata nella storia del lab.
> Dal passo 20 il driver si chiama `drivers/sh1106_driver.h/.c` (funzioni `sh1106_init()`,
> `sh1106_write_page()`), e `board.h` ha già 100 kHz e `BOARD_OLED_COL_OFFSET = 2`. I nomi
> `ssd1306_*` qui sotto si riferiscono alla prima versione, ed è rimasto come esempio di
> problem solving.

## 1. Sintomo

- Il display viene trovato sul bus I2C: risponde all'indirizzo 0x3C.
- L'immagine però è sbagliata (pixel casuali, parti mancanti o tutto su una riga), oppure il display resta vuoto.

## 2. Codice di riferimento funzionante

Progetto `bare_test/stmblack_board`, su STM32F407 con HAL ST:

- `Core/Src/graphi2c.c`: sequenza di accensione e invio delle pagine.
- `Core/Src/graphi2c_stm32_hal.c`: scrittura con `HAL_I2C_Master_Transmit`.
- `Core/Src/main.c`:
  - I2C2 a **100 kHz**;
  - pannello `GRAPHI2C_PANEL_128X64_RAM132_OFFSET2`.
- `Core/Src/stm32f4xx_hal_msp.c`: pin open-drain con pull-up interni.

## 3. Confronto riga per riga

| Aspetto | Nostro driver (passo 20) | Riferimento | Effetto |
|---|---|---|---|
| Controller | dato per scontato SSD1306 | pannello "RAM 132, offset 2", cioè un **SH1106** (moduli da 1.3") | vedi sotto |
| Modo di indirizzamento | orizzontale (`0x20 0x00`) | a pagine (`0x20 0x02`) | l'SH1106 non ha il modo orizzontale |
| Posizionamento | finestra `0x21` (colonne) e `0x22` (pagine) | `0xB0+pagina`, `0x00+col_bassa`, `0x10+col_alta` | **l'SH1106 non conosce `0x21`/`0x22`**: i dati finivano nel posto sbagliato |
| Prima colonna | 0 | 2 | sull'SH1106 la RAM ha 132 colonne e il vetro parte dalla 2 |
| Comandi di accensione | tutti in un'unica scrittura I2C | un comando per scrittura | più robusto; uguale al riferimento |
| Comando `0x2E` (scroll off) | presente | assente | non esiste sull'SH1106: tolto |
| Contrasto | `0xCF` | `0x8F` | allineato al riferimento |
| Velocità I2C | 400 kHz | 100 kHz | allineata al riferimento per la prima prova |
| Pin | open-drain, AF4, pull-up | open-drain, AF4, pull-up | uguale: la HAL I2C non c'entra |

**Conclusione.**

- La HAL I2C (`hal/hal_i2c.c`) era corretta: il probe riesceva e i byte partivano.
- Il problema era nel **driver del display**: usava comandi che esistono solo sull'SSD1306.
- Il modulo collegato è invece un SH1106, oppure un clone che si comporta allo stesso modo.

## 4. Modifiche

### `drivers/ssd1306_driver.c`

- La sequenza di accensione è una tabella `init_cmds`, e ogni comando viene inviato con una propria scrittura I2C (`send_cmd`).
- I comandi sono gli stessi del riferimento:
  - modo a pagine `0x02`;
  - contrasto `0x8F`;
  - niente `0x2E`.
- `ssd1306_write_page()` non usa più la finestra `0x21`/`0x22`. Ora invia:
  1. `0xB0 | pagina`;
  2. `0x00 | (colonna & 0x0F)`;
  3. `0x10 | (colonna >> 4)`;
  4. i 128 byte di dati, come prima.
- Questi comandi sono validi **sia su SSD1306 sia su SH1106**.
- L'interfaccia (`ssd1306_driver.h`) non cambia: gfx, ui e i test non vanno toccati.

### `drivers/board.h`

- `BOARD_OLED_I2C_HZ` è passato da 400000 a **100000**.
- È stato aggiunto `BOARD_OLED_COL_OFFSET 2u`. Per un SSD1306 vero (0.96") va messo a `0u`: se l'immagine è spostata di 2 pixel, si cambia solo qui.

## 5. Verifica

```bash
cmake --preset firmware && cmake --build --preset firmware
```

```bash
cmake --preset host && cmake --build --preset host && ctest --preset host
```

Compilazione senza warning; 5/5 test passano. **Sulla scheda non è ancora stato provato.**

Cosa controllare sulla scheda:

1. Al passo 20 lo schermo diventa tutto bianco, bordi compresi.
2. Al passo 21 la scritta "HELLO" è nitida e in alto a sinistra.
   - Se è spostata di 2 pixel, mettere `BOARD_OLED_COL_OFFSET` a 0.
3. Se funziona, provare `BOARD_OLED_I2C_HZ 400000u`. Il TIMINGR per 400 kHz a 16 MHz c'è già in `hal_i2c.c`.

## 6. Conseguenze sulla guida

A 100 kHz una pagina (129 byte) richiede circa 12 ms invece di circa 3 ms. I valori "UI MAX" in `LAB4_GUIDA.md` cambiano:

- passo 22 (8 pagine ogni volta): circa **100 ms** invece di 25–30;
- passo 23 (una pagina per giro): circa **12–13 ms** invece di 3–4.

Il LED continua comunque a lampeggiare: il watchdog è a 500 ms. Se si torna a 400 kHz, valgono di nuovo i valori della guida.

## 7. Attenzione: PB8 è anche BOOT0

Sullo STM32G474 il pin PB8 (SCL, D15) è anche il pin BOOT0.

- Se le opzioni di fabbrica usano il pin BOOT0 (`nSWBOOT0 = 1`), all'accensione il pull-up del modulo OLED porta PB8 alto.
- In quel caso il micro parte nel bootloader di sistema invece che nel nostro firmware.
- Sintomo: con il display collegato la scheda "non parte" dopo un reset o un'accensione, mentre senza display parte.

Rimedi (da decidere, non applicati):

- spostare l'I2C su altri pin, per esempio I2C1 su PA15/PB7;
- oppure programmare le option byte con `nSWBOOT0 = 0`, con STM32CubeProgrammer.

## 8. Fatto

- Provato sulla scheda: funziona.
- Correzione riportata nel passo 20 (driver rinominato `sh1106_driver`), tag `lab4-step20…23` spostati.
- Tempi "UI MAX" aggiornati in `LAB4_GUIDA.md` per 100 kHz.
