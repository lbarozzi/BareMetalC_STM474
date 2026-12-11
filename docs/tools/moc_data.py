"""Dati scritti a mano per la guida MOC: durata stimata, test attesi e
tabella "Risoluzione dei problemi" di ogni esercizio.
Ogni riga dei problemi e' (sintomo, causa probabile, cosa fare)."""

# Minuti stimati per esercizio (passo)
MINUTES = {
    0: 30, 1: 20, 2: 20, 3: 25, 4: 20, 5: 25, 6: 30, 7: 10, 8: 25, 9: 20, 10: 20,
    11: 25, 12: 20, 13: 20, 14: 35, 15: 25, 16: 30, 17: 30, 18: 35, 19: 30, 20: 25,
    21: 30, 22: 35, 23: 30,
}

# Numero di test su PC attesi dopo ogni passo (ctest)
HOST_TESTS = {14: 2, 15: 2, 16: 2, 17: 3, 18: 3, 19: 3, 20: 3, 21: 4, 22: 5, 23: 5}

TROUBLE = {
    0: [
        ("`arm-none-eabi-gcc: command not found`", "Toolchain non installata o non nel PATH",
         "`sudo apt install gcc-arm-none-eabi`, poi aprite un nuovo terminale"),
        ("`LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode` durante il flash",
         "La sonda ST-LINK è bloccata, o il micro dorme e la sonda non lo aggancia",
         "Staccate e riattaccate l'USB (porta del PC, non un hub), poi "
         "`st-flash --connect-under-reset --reset write build/firmware.bin 0x08000000`"),
        ("`st-info --probe` riporta `chipid: 0x000`", "La sonda risponde ma non vede il micro",
         "Tenete premuto RESET (pulsante nero) mentre lanciate il comando; controllate i ponticelli CN4 "
         "della ST-LINK"),
        ("Il LED non lampeggia", "Firmware non caricato, o scheda diversa dalla Nucleo-G474RE",
         "Rilanciate il flash e leggete l'ultima riga: deve dire `Flash written and verified!`"),
        ("Il potenziometro non cambia nulla", "Cursore non collegato ad A0, o estremi non alimentati",
         "Controllate: estremi a 3V3 e GND, cursore ad A0. Mai a 5 V"),
    ],
    1: [
        ("`undefined reference to 'hal_adc_read_an0'`", "`hal/hal_adc.c` non è nella build",
         "Aggiungetelo a `add_executable` in `CMakeLists.txt`"),
        ("`fatal error: hal_adc.h: No such file or directory`", "Manca il percorso degli include",
         "`target_include_directories(... hal)` in `CMakeLists.txt`"),
        ("Warning `assignment to ... from incompatible pointer type`",
         "La firma della funzione non coincide con quella del puntatore",
         "Il puntatore è `uint16_t (*)(void)`: la funzione deve restituire `uint16_t` e non avere parametri"),
        ("Il LED lampeggia sempre lento", "È rimasto il puntatore alla funzione finta dell'esercizio",
         "Rimettete `read_analog_value = hal_adc_read_an0;`"),
    ],
    2: [
        ("Il LED non si accende più", "Codice del pin sbagliato", "PA5 = porta 1, pin 5 = `0x0105`"),
        ("Si spengono altri pin della porta A", "Maschera di `MODER` sbagliata",
         "Va cancellata solo la coppia di bit del pin: `~(3u << (2u * pin))`"),
        ("`implicit declaration of function 'hal_gpio_write'`", "Manca l'include",
         "`#include \"hal_gpio.h\"` in `main.c`"),
    ],
    3: [
        ("Il LED resta acceso o spento per sempre", "`SysTick_Handler` scritto male: l'interrupt finisce "
         "nell'handler di default, che è un ciclo infinito",
         "Il nome deve essere esattamente `SysTick_Handler` (confrontatelo con la tabella vettori)"),
        ("Il periodo è doppio o metà di quello atteso", "Il SysTick è caricato con una frequenza sbagliata",
         "Il clock è 16 MHz: `SYST_RVR = TICKS_PER_MS - 1` con `TICKS_PER_MS = 16000` dà 1 ms"),
        ("Il LED lampeggia diverso dal passo 00 anche senza toccare il potenziometro",
         "La build è passata da Release a `-Og`", "È atteso: è proprio ciò che il passo dimostra"),
    ],
    4: [
        ("Il LED lampeggia due volte più veloce o più lento", "`HAL_SYSTEM_CLOCK_HZ` non corrisponde al clock reale",
         "Deve valere 16000000 (HSI16, prescaler 1)"),
        ("La scheda si blocca all'avvio", "Il ciclo che aspetta `HSIRDY` non termina",
         "Controllate il bit testato; dal passo 08 ogni attesa avrà un timeout"),
    ],
    5: [
        ("`stm32g4xx.h: No such file or directory`", "Cartella `third_party/cmsis` mancante o percorso errato",
         "`git checkout lab4-step05 -- third_party` e controllate `target_include_directories` di `cmsis`"),
        ("`#error \"Please select first the target STM32G4xx device\"`", "Manca la definizione del modello",
         "`target_compile_definitions(cmsis INTERFACE STM32G474xx)`"),
        ("`main.c` non compila se include `stm32g4xx.h`", "È voluto: CMSIS è PRIVATE alla libreria `hal`",
         "Togliete l'include: fuori dalla HAL i registri non devono comparire"),
    ],
    6: [
        ("`CMake Error: Could not read presets`", "CMake troppo vecchio per i preset",
         "Serve CMake 3.21 o successivo: `cmake --version`"),
        ("`No CMAKE_C_COMPILER could be found`", "Il preset non trova il toolchain file",
         "Controllate `cmake/arm-none-eabi.cmake` e `toolchainFile` in `CMakePresets.json`"),
        ("Compila, si carica, ma il LED è morto", "Tabella vettori non all'inizio della flash",
         "`arm-none-eabi-objdump -h build/firmware/firmware.elf`: `.isr_vector` deve stare a `0x08000000`"),
        ("Errori strani dopo il cambio di tag", "Cache di CMake della struttura precedente",
         "`rm -rf build` e ricompilate"),
    ],
    7: [
        ("`'valore' undeclared`", "La variabile è diventata locale ma è usata fuori dal suo blocco",
         "Dichiaratela nella funzione che la usa"),
        ("`nm` mostra ancora simboli con la lettera B o D maiuscola", "È rimasta una globale non `static`",
         "Rendetela `static` o locale"),
    ],
    8: [
        ("Il LED lampeggia velocissimo (50 ms)", "La lettura dell'ADC restituisce errore",
         "Controllate che `hal_adc_init()` sia chiamata e restituisca `HAL_OK`"),
        ("Warning `unused variable 'st'`", "L'esito è letto ma non usato", "Usatelo, o scartatelo esplicitamente con `(void)`"),
        ("La scheda si blocca ancora in un'attesa", "È rimasto un `while` senza timeout",
         "Cercate `while (` nella HAL: ogni attesa deve confrontare `hal_timer_get_ms()` con un limite"),
    ],
    9: [
        ("Il LED non cambia velocità subito", "La lettura avviene una volta per periodo",
         "La lettura deve avere il suo periodo (20 ms), separato da quello del LED"),
        ("Dopo circa 49 giorni il LED si fermerebbe", "Confronto `now >= t0 + periodo`",
         "Usate sempre `(now - t0) >= periodo` (vedi test del passo 14)"),
    ],
    10: [
        ("Il periodo resta fisso", "Il filtro non viene alimentato o è inizializzato male",
         "Controllate che ogni campione passi per il filtro prima di `blink_period_from_adc()`"),
        ("`undefined reference to 'blink_period_from_adc'`", "La libreria `services` non è collegata",
         "`target_link_libraries(firmware.elf ... services)`"),
    ],
    11: [
        ("`board.h: No such file or directory`", "Manca l'include dei driver",
         "`target_include_directories(drivers PUBLIC .../drivers)`"),
        ("`multiple definition of ...`", "Una funzione è definita in un `.h` senza `static inline`",
         "Le definizioni vanno nel `.c`, nel `.h` solo i prototipi"),
    ],
    12: [
        ("`undefined reference to 'blink_app_step'`", "`app/blink_app.c` non è nella build",
         "Aggiungetelo alla libreria `app` in `CMakeLists.txt`"),
        ("Il LED non lampeggia", "`blink_app_init()` non viene chiamata prima del loop", "Chiamatela in `main()`"),
    ],
    13: [
        ("`initialization of ... from incompatible pointer type`", "La firma di una funzione non coincide con il campo della vtable",
         "`read_pot` vuole `HalStatus (*)(uint16_t *)`: confrontate le firme in `blink_app.h`"),
        ("Il LED resta fermo (acceso o spento) subito dopo l'avvio", "Un campo della vtable è `NULL`: "
         "`blink_app_init()` restituisce `HAL_ERR_PARAM` (ignorato in `main`) e il primo `blink_app_step()` "
         "va in fault", "Compilate tutti e tre i campi di `app_io`"),
    ],
    14: [
        ("`cmake --preset host` fallisce: nessun compilatore C", "Manca il compilatore del PC",
         "`sudo apt install build-essential`"),
        ("`stm32g4xx.h: No such file` nella build host", "Un servizio include un header della HAL",
         "I servizi e l'applicazione non devono includere la HAL: è la regola che rende possibile il test"),
        ("`test_works_across_counter_wraparound` fallisce", "Confronto dei tempi sbagliato",
         "`(now - t0) >= periodo`, mai `now >= t0 + periodo`"),
        ("`No tests were found!!!`", "Test non registrati", "Controllate `enable_testing()` e `add_test()` nel ramo host di `CMakeLists.txt`"),
        ("`AddressSanitizer` segnala un errore", "Lettura o scrittura fuori da un array",
         "Leggete file e riga nel messaggio: è un bug vero"),
    ],
    15: [
        ("5 lampi rapidi a ogni avvio, in continuazione", "Il watchdog scade: il loop non lo serve in tempo",
         "Controllate che `hal_watchdog_feed()` sia nel loop; ricompilate con `-DLAB_PROVA_BLOCCO=OFF`"),
        ("Si riavvia anche senza l'esercizio", "L'opzione `LAB_PROVA_BLOCCO` è rimasta ON nella cache",
         "`cmake --preset firmware -DLAB_PROVA_BLOCCO=OFF` oppure `rm -rf build/firmware`"),
        ("Con il debugger fermo la scheda si riavvia", "Il watchdog non è congelato in debug",
         "`hal_watchdog_start()` imposta il bit di freeze in `DBGMCU`"),
    ],
    16: [
        ("LED acceso 2 s a ogni avvio", "C'è stato un fault: l'opzione `LAB_PROVA_FAULT` è ON",
         "Ricompilate con `-DLAB_PROVA_FAULT=OFF`"),
        ("`last_fault` vale sempre zero", "La sezione `.noinit` viene azzerata dallo startup",
         "Controllate che il linker script tenga `.noinit` fuori da `.bss`"),
        ("La CPU resta ferma dopo un fault", "Un `BKPT` senza debugger collegato",
         "Il fault handler del lab non usa `BKPT`: controllate di non averlo aggiunto"),
    ],
    17: [
        ("La pausa è attiva quando NON premete", "Polarità del pulsante opposta",
         "Cambiate `BOARD_BUTTON_PRESSED_LEVEL` in `board.h`: è l'unica riga da toccare"),
        ("Una pressione cambia stato due volte", "Debounce assente o troppo corto",
         "3 campioni stabili ogni 10 ms; `test_debounce` deve passare"),
        ("`hal_gpio_read` restituisce sempre lo stesso valore", "Pin non configurato come ingresso o clock della porta C spento",
         "`hal_gpio_init_input()` abilita il clock della porta"),
    ],
    18: [
        ("Il sistema resta in FAULT", "È voluto: dal guasto si esce solo con B1 **e** sensore di nuovo buono",
         "Ripristinate il sensore, poi premete B1"),
        ("Un test della macchina a stati fallisce", "Manca la guardia o un evento non è gestito in uno stato",
         "Ogni `case` deve gestire tutti e tre gli eventi; leggete il nome del test che fallisce"),
    ],
    19: [
        ("10 lampi rapidi all'avvio con il display collegato", "Il display non risponde all'indirizzo 0x3C",
         "SCL→D15 (PB8), SDA→D14 (PB9), VCC→3V3, GND; provate `0x3D` in `board.h`"),
        ("Con il display collegato la scheda non parte, senza sì", "PB8 è anche BOOT0: il pull-up del modulo fa partire il bootloader",
         "Verificate con STM32CubeProgrammer l'option byte `nSWBOOT0`; con `nSWBOOT0 = 0` BOOT0 non dipende più da PB8"),
        ("`HAL_ERR_TIMEOUT` sul bus", "SDA tenuto basso da un trasferimento interrotto",
         "Togliete e ridate alimentazione al display"),
    ],
    20: [
        ("Display trovato ma schermo nero", "Pompa di carica spenta o sequenza di accensione incompleta",
         "Controllate che tutti i 16 comandi di `init_cmds` vengano inviati con esito `HAL_OK`"),
        ("Pixel casuali, immagine a pezzi", "Driver per SSD1306 su un modulo SH1106 (comandi `0x21`/`0x22`)",
         "Usate l'indirizzamento a pagine: `0xB0`+pagina, `0x00`/`0x10`+colonna"),
        ("Una striscia di 2 pixel spenta o sporca su un bordo", "Offset di colonna sbagliato",
         "`BOARD_OLED_COL_OFFSET`: 2 per SH1106, 0 per un SSD1306 vero"),
    ],
    21: [
        ("Scritta specchiata", "Rimappatura delle colonne", "Nella sequenza di init cambiate `0xA1` con `0xA0`"),
        ("Scritta capovolta", "Direzione di scansione delle righe", "Cambiate `0xC8` con `0xC0`"),
        ("Lettere illeggibili", "Ordine dei bit del font", "Ogni byte è una colonna: bit 0 = riga in alto"),
        ("`test_gfx` fallisce sul clipping", "Pixel fuori schermo scritti in memoria",
         "`gfx_set_pixel()` deve ignorare x ≥ 128 o y ≥ 64"),
    ],
    22: [
        ("LED e pulsante rispondono a scatti", "Il refresh completo blocca il loop per circa 100 ms",
         "È atteso: è il problema che risolve il passo 23"),
        ("Il display non si aggiorna", "`ui_step()` non viene chiamata nel loop, o `display_ok` è falso",
         "Controllate i 2 lampi lenti all'avvio e la chiamata in `main.c`"),
        ("`test_full_refresh_every_period` fallisce", "Il periodo di refresh non è 200 ms", "Confrontate `UI_REFRESH_MS` con il test"),
    ],
    23: [
        ("Staccando il display non succede nulla", "Se lo schermo non cambia, la UI non scrive e non si accorge del guasto",
         "Limite noto: è l'esercizio del passo"),
        ("Il display non ricompare dopo averlo ricollegato", "`reconnect` non impostato nella vtable",
         "`.reconnect = sh1106_init` in `ui_io`"),
        ("UI MAX resta circa 100 ms", "Si inviano ancora tutte le pagine", "`ui_step()` deve inviare una sola pagina per giro"),
    ],
}

GENERAL = [
    ("Qualsiasi errore dopo un cambio di tag", "Build vecchia in cache", "`rm -rf build` e ricompilate"),
    ("Non so cosa ho sbagliato rispetto alla soluzione", "-",
     "`git diff lab4-stepNN` mostra le differenze tra il vostro codice e quello di riferimento"),
    ("La sonda ST-LINK non risponde (`LIBUSB_ERROR_TIMEOUT`)", "Sonda bloccata o porta USB instabile",
     "Staccate e riattaccate l'USB direttamente al PC; poi `st-info --probe`"),
    ("`Failed to enter SWD mode`", "Il micro è in sleep (`WFI`) o in un fault",
     "`st-flash --connect-under-reset --reset write ...`, oppure tenete premuto RESET mentre lanciate il comando"),
    ("Funziona con il debugger, non senza", "Il debugger cambia i tempi o tiene vivo il clock in sleep",
     "Provate sempre anche dopo un RESET senza debugger collegato"),
    ("Il compilatore dà un warning", "Il lab richiede zero warning", "Leggetelo e correggetelo: ogni warning è un bug potenziale"),
]
