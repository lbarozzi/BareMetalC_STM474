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
