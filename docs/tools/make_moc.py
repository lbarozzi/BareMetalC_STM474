#!/usr/bin/env python3
"""Genera docs/LAB4_MOC.md: il laboratorio in stile "esercitazione MOC", con
tutto il codice di ogni passo preso dai tag git lab4-step00..23.

Uso (dalla radice del repository):  python3 docs/tools/make_moc.py
"""
import difflib
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from moc_data import MINUTES, HOST_TESTS, TROUBLE, GENERAL  # noqa: E402

GUIDE = 'docs/LAB4_GUIDA.md'
OUT = 'docs/LAB4_MOC.md'
LAST = 23

VENDOR_NOTE = {
    'third_party': (
        "Copiate la cartella `third_party/cmsis` dal repository del corso: "
        "`git checkout lab4-step05 -- third_party`. Sono file di ARM e di ST che **non si modificano** "
        "(header CMSIS 5 Core e `cmsis_device_g4` v1.2.x di STMicroelectronics, licenza Apache-2.0): "
        "il loro contenuto non è riportato qui. Il file `third_party/cmsis/README.md` ne annota origine e versione, "
        "come richiesto per il software SOUP (📖 §18.4)."),
    'platform_vendor': (
        "Copiate i due file di avvio di ST dal repository del corso: "
        "`git checkout lab4-step06 -- platform/stm32g474/startup_stm32g474xx.s platform/stm32g474/system_stm32g4xx.c`. "
        "Sono i file standard del pacchetto `cmsis_device_g4` (cartella `Source/Templates`), non modificati: "
        "il loro contenuto non è riportato qui."),
}
PLATFORM_VENDOR = {'platform/stm32g474/startup_stm32g474xx.s', 'platform/stm32g474/system_stm32g4xx.c'}


def git(*args):
    return subprocess.run(['git', *args], check=True, capture_output=True, text=True).stdout


def tag(n):
    return f'lab4-step{n:02d}'


def show(n, path):
    return git('show', f'{tag(n)}:{path}')


# ---------------------------------------------------------------- guida esistente
guide = open(GUIDE, encoding='utf-8').read().splitlines()


def section(start_re, stop_re=r'^(#{1,2} |---\s*$)'):
    """Righe dopo il titolo che corrisponde a start_re, fino al prossimo titolo o ---."""
    for i, line in enumerate(guide):
        if re.match(start_re, line):
            out = []
            for line2 in guide[i + 1:]:
                if re.match(stop_re, line2):
                    break
                out.append(line2)
            return guide[i], out
    raise KeyError(start_re)


MARKERS = ('Cosa cambia', 'Perché', 'Prova sulla scheda', 'Prova sul PC', 'Cosa osservare',
           'Esercizio', 'Domanda', 'Con il debugger')


def step_blocks(n):
    title, lines = section(rf'^## Passo {n:02d}:')
    blocks, key = {'_': []}, '_'
    for line in lines:
        m = re.match(r'^\*\*([^*]+?)[.:]?\*\*\s*(.*)$', line)
        if m and m.group(1).startswith(MARKERS):
            key = m.group(1).rstrip('.:')
            blocks.setdefault(key, [])
            if m.group(2):
                blocks[key].append(m.group(2))
        else:
            blocks[key].append(line)
    clean = {k: '\n'.join(v).strip() for k, v in blocks.items()}
    return title.split(':', 1)[1].strip(), clean


def find_block(blocks, prefix):
    return [(k, v) for k, v in blocks.items() if k.startswith(prefix) and v]


# ---------------------------------------------------------------- codice
LANG = {'.c': 'c', '.h': 'c', '.cmake': 'cmake', '.ld': 'ld', '.json': 'json', '.md': 'markdown', '.s': 'asm'}
ORDER = ['hal/', 'drivers/', 'services/', 'app/', 'test/', 'platform/', 'cmake/', 'main.c',
         'stm32g474re.ld', 'CMakeLists.txt', 'CMakePresets.json', 'readme.md', '.gitignore']


def lang_of(path):
    base = os.path.basename(path)
    if base == 'CMakeLists.txt':
        return 'cmake'
    return LANG.get(os.path.splitext(base)[1], 'text')


def order_key(path):
    for i, p in enumerate(ORDER):
        if path.startswith(p) or path == p:
            # .h prima del .c con lo stesso nome
            return (i, os.path.splitext(path)[0], 0 if path.endswith('.h') else 1)
    return (len(ORDER), path, 0)


def ranges(nums):
    out, start, prev = [], None, None
    for x in nums:
        if start is None:
            start = prev = x
        elif x == prev + 1:
            prev = x
        else:
            out.append((start, prev)); start = prev = x
    if start is not None:
        out.append((start, prev))
    return ','.join(f'{a}' if a == b else f'{a}-{b}' for a, b in out)


def code_fence(text, lang, highlight=None):
    info = lang + (f' hl={highlight}' if highlight else '')
    return f'```{info}\n{text.rstrip(chr(10))}\n```'


def changed_lines(old, new):
    sm = difflib.SequenceMatcher(None, old.splitlines(), new.splitlines(), autojunk=False)
    nums = []
    for op, _a1, _a2, b1, b2 in sm.get_opcodes():
        if op in ('replace', 'insert'):
            nums.extend(range(b1 + 1, b2 + 1))
    return nums


def file_tasks(n):
    """Istruzioni file per file per passare da step n-1 a step n."""
    out = []
    status = git('diff', '--name-status', '-M', tag(n - 1), tag(n)).splitlines()
    entries = []
    for line in status:
        parts = line.split('\t')
        st = parts[0][0]
        if st == 'R':
            entries.append(('R', parts[2], parts[1]))
        else:
            entries.append((st, parts[1], None))
    entries = [e for e in entries if not e[1].startswith('docs/')]
    vendor_tp = [e for e in entries if e[1].startswith('third_party/')]
    vendor_pf = [e for e in entries if e[1] in PLATFORM_VENDOR]
    entries = [e for e in entries if e not in vendor_tp and e not in vendor_pf]
    entries.sort(key=lambda e: order_key(e[1]))
    k = 0
    if vendor_tp:
        k += 1
        out.append(f'{k}. **File di terze parti.** ' + VENDOR_NOTE['third_party'])
    if vendor_pf:
        k += 1
        out.append(f'{k}. **File di avvio di ST.** ' + VENDOR_NOTE['platform_vendor'])
    for st, path, old in entries:
        k += 1
        if st == 'D':
            out.append(f'{k}. **Eliminate** il file `{path}`: `git rm {path}`.')
            continue
        new = show(n, path)
        lang = lang_of(path)
        if st == 'A':
            nl = len(new.splitlines())
            out.append(f'{k}. **Create** il file `{path}` ({nl} righe) con questo contenuto:')
            out.append(code_fence(new, lang))
        else:
            prev = show(n - 1, old or path)
            hl = changed_lines(prev, new)
            if st == 'R':
                head = (f'{k}. **Spostate** `{old}` in `{path}` (`git mv {old} {path}`), poi sostituite tutto '
                        f'il contenuto con il seguente.')
            else:
                head = f'{k}. **Sostituite tutto il contenuto** di `{path}` con il seguente.'
            head += (f' Le {len(hl)} righe evidenziate sono nuove o cambiate rispetto al passo precedente.'
                     if hl else ' Cambiano solo righe eliminate.')
            out.append(head)
            out.append(code_fence(new, lang, ranges(hl)))
    return out


# ---------------------------------------------------------------- comandi
def build_cmds(n):
    if n <= 5:
        return ('```bash\ncmake -S . -B build && cmake --build build --target flash\n```', 'build/firmware.bin')
    return ('```bash\ncmake --preset firmware && cmake --build --preset firmware --target flash\n```',
            'build/firmware/firmware.bin')


def trouble_table(rows):
    out = ['| Sintomo | Causa probabile | Cosa fare |', '|---|---|---|']
    for a, b, c in rows:
        out.append(f'| {a} | {b} | {c} |')
    return out


# ---------------------------------------------------------------- documento
def esercizio(n, md):
    title, b = step_blocks(n)
    tests = n >= 14
    md.append(f'## Esercizio {n}: {title}')
    md.append('')
    md.append(f'**Durata stimata:** {MINUTES[n]} minuti. **Tag della soluzione:** `{tag(n)}`.')
    md.append('')
    if b.get('Perché'):
        md += ['**Scenario e riferimenti alla dispensa**', '', b['Perché'], '']
    if b.get('Cosa cambia'):
        md += ['**Cosa farete**', '', b['Cosa cambia'], '']
    attivita = ['Scrivere il codice', 'Compilare e caricare il firmware', 'Provare sulla scheda']
    if tests:
        attivita.append('Eseguire i test sul PC')
    attivita.append('Confrontare il lavoro con la soluzione')
    md.append('Le attività principali di questo esercizio sono:')
    md.append('')
    md += [f'{i}. {a}.' for i, a in enumerate(attivita, 1)]
    md.append('')

    a = 1
    md += [f'### Attività {a}: scrivere il codice', '']
    md.append('Eseguite le operazioni nell\'ordine indicato. Il percorso dei file è relativo alla cartella del progetto.')
    md.append('')
    for item in file_tasks(n):
        md += [item, '']

    a += 1
    cmd, binfile = build_cmds(n)
    md += [f'### Attività {a}: compilare e caricare il firmware', '']
    if n == 6:
        md += ['1. La struttura della build cambia: cancellate prima la vecchia cartella.', '',
               '```bash\nrm -rf build\n```', '']
        md += ['2. Collegate la Nucleo via USB e lanciate:', '', cmd, '']
    else:
        md += ['1. Collegate la Nucleo via USB e lanciate:', '', cmd, '']
    md += [f'{"3" if n == 6 else "2"}. Verificate l\'output:', '',
           '- la compilazione termina **senza warning** e stampa la dimensione del firmware (`text`, `data`, `bss`);',
           '- `st-flash` termina con `Flash written and verified! jolly good!`.', '']
    md += [f'> Se il flash fallisce con `LIBUSB_ERROR_TIMEOUT` o `Failed to enter SWD mode`, staccate e '
           f'riattaccate l\'USB e usate `st-flash --connect-under-reset --reset write {binfile} 0x08000000`.', '']

    a += 1
    prova = find_block(b, 'Prova sulla scheda') + find_block(b, 'Prova sul PC') + find_block(b, 'Con il debugger')
    md += [f'### Attività {a}: provare sulla scheda', '']
    for k, v in prova:
        if k != 'Prova sulla scheda':
            md += [f'**{k}**', '']
        md += [v, '']
    if not prova:
        md += ['Caricate il firmware: il comportamento deve restare quello del passo precedente.', '']

    if tests:
        a += 1
        md += [f'### Attività {a}: eseguire i test sul PC', '']
        md += ['1. Compilate ed eseguite i test (non serve la scheda):', '',
               '```bash\ncmake --preset host && cmake --build --preset host && ctest --preset host\n```', '',
               f'2. Verificate che l\'ultima riga sia `100% tests passed, 0 tests failed out of {HOST_TESTS[n]}`.', '',
               '3. Se un test fallisce, rilanciatelo da solo per leggere il messaggio completo, per esempio '
               '`./build/host/test_blink_app`.', '']

    a += 1
    md += [f'### Attività {a}: confrontare il lavoro con la soluzione', '']
    md += [f'1. Mostrate le differenze tra il vostro codice e quello di riferimento:', '',
           f'```bash\ngit diff {tag(n)} -- . \':!docs\'\n```', '',
           '2. Se l\'output è vuoto, il vostro codice coincide con la soluzione. Se ci sono differenze, '
           'leggetele: possono essere solo commenti, oppure il motivo di un problema.', '',
           f'3. Per ripartire dalla soluzione: `git checkout {tag(n)} -- .`, poi `git commit -am "passo {n:02d}"`.', '']

    risultato = b.get('Cosa osservare')
    md += ['**Risultato:** ' + (risultato if risultato else
           'al termine di questo esercizio il firmware si comporta come richiesto nell\'attività di prova.'), '']

    extra = find_block(b, 'Esercizio') + find_block(b, 'Domanda')
    if extra:
        md += ['### Attività facoltativa', '']
        for k, v in extra:
            md += [f'**{k}.** ' + v, '']

    md += ['### Risoluzione dei problemi', '']
    md += trouble_table(TROUBLE[n])
    md.append('')


def main():
    md = []
    md += ['# Lab Modulo 4: dal firmware monolitico all\'architettura a livelli (esercitazione guidata)', '']
    md += ['**Corso:** C / Embedded per El.En. (NobleProg Italia), Modulo 4, *Architettura del firmware in C*',
           '**Scheda:** STM32 Nucleo-G474RE, potenziometro, display OLED 1.3" SH1106 I2C',
           '**Dispensa di riferimento:** *Architettura del firmware embedded in C* (`Guida_Firmware_Embedded_C.docx`)', '']

    md += ['## Scenario', '',
           'Vi è stato consegnato un firmware che funziona ma è **scritto tutto in un file**: fa lampeggiare il LED '
           'verde della Nucleo con un periodo deciso da un potenziometro. Il prodotto deve evolvere: un pulsante, '
           'un display, test automatici, robustezza contro i blocchi. Prima di aggiungere funzioni, va data al '
           'codice una struttura a livelli (Application, Services, Drivers, HAL) che permetta di cambiarlo e '
           'testarlo senza paura.', '']
    md += ['## Obiettivi', '', 'Al termine di questo laboratorio sarete in grado di:', '',
           '- separare l\'accesso all\'hardware in una HAL, usando puntatori a funzione e poi una vtable;',
           '- organizzare un firmware C in moduli e livelli con dipendenze controllate da CMake;',
           '- scrivere un super-loop che non si blocca, con timeout, watchdog e gestione dei fault;',
           '- testare la logica sul PC con *test double*, senza la scheda;',
           '- aggiungere una periferica nuova (display I2C) senza toccare la logica esistente;',
           '- diagnosticare i problemi più comuni di build, flash, I2C e display.', '']
    tot = sum(MINUTES.values())
    md += ['## Configurazione del laboratorio', '',
           f'**Durata stimata:** circa {tot // 60} ore e {tot % 60} minuti in totale, divisi in tre parti.', '']
    _t, mat = section(r'^## Materiale e collegamenti')
    md += mat + ['']

    md += ['## Come si lavora in questo laboratorio', '',
           'Ogni esercizio corrisponde a un passo, e ogni passo ha la sua soluzione in un *tag* git '
           '(`lab4-step00` … `lab4-step23`).', '',
           '1. Create il vostro branch di lavoro dal punto di partenza:', '',
           '```bash\ngit switch -c mio-lab lab4-step00\n```', '',
           '2. In ogni esercizio scrivete il codice indicato, compilate, provate.', '',
           '3. Alla fine di ogni esercizio fate un commit: `git commit -am "passo NN"`.', '',
           '4. Confrontate con la soluzione: `git diff lab4-stepNN`.', '',
           '**Convenzioni**', '',
           '- Ogni file è riportato **per intero**: sostituite tutto il contenuto, non cercate di "incollare a pezzi".',
           '- Nei file modificati le **righe evidenziate** sono nuove o cambiate rispetto al passo precedente.',
           '- 📖 §N.M rimanda a un paragrafo della dispensa.',
           '- **[NO-xx]** rimanda ai 12 difetti elencati in fondo al `main.c` di partenza.', '']

    # Esercizio 0
    _t, b0 = section(r'^## Passo 00:')
    md += ['# Parte 0: il punto di partenza', '',
           '## Esercizio 0: preparare l\'ambiente e leggere il monolite', '',
           f'**Durata stimata:** {MINUTES[0]} minuti. **Tag della soluzione:** `lab4-step00`.', '',
           'Le attività principali di questo esercizio sono:', '',
           '1. Installare gli strumenti.', '2. Creare il progetto di partenza.', '3. Compilare e caricare.',
           '4. Leggere il codice e trovare i difetti.', '',
           '### Attività 1: installare gli strumenti', '',
           '1. Su Linux (Ubuntu/Debian) installate compilatore, CMake e strumenti di flash:', '',
           '```bash\nsudo apt install gcc-arm-none-eabi cmake stlink-tools openocd build-essential git\n```', '',
           '2. Collegate la Nucleo via USB e verificate che la sonda veda il micro:', '',
           '```bash\nst-info --probe\n```', '',
           '3. L\'output deve contenere `chipid: 0x469` (STM32G47x/48x). Se compare `0x000`, vedete la tabella '
           '"Risoluzione dei problemi" di questo esercizio.', '',
           '### Attività 2: creare il progetto di partenza', '',
           '1. Se avete il repository del corso, create il branch di lavoro: `git switch -c mio-lab lab4-step00`. '
           'Tutti i file seguenti sono già presenti: leggeteli.', '',
           '2. Se partite da una cartella vuota, create questi file:', '']
    k = 0
    for path in ['.gitignore', 'CMakeLists.txt', 'stm32g474re.ld', 'main.c']:
        k += 1
        content = show(0, path)
        md += [f'**File `{path}`** ({len(content.splitlines())} righe)', '', code_fence(content, lang_of(path)), '']
    md += ['### Attività 3: compilare e caricare', '',
           '1. Compilate e caricate:', '', build_cmds(0)[0], '',
           '2. Il LED verde LD2 lampeggia; girando il potenziometro cambia velocità.', '',
           '### Attività 4: leggere il codice e trovare i difetti', '']
    md += ['\n'.join(b0).strip(), '']
    md += ['**Risultato:** il firmware di partenza è compilato, caricato e funzionante, e conoscete i suoi difetti.', '',
           '### Risoluzione dei problemi', '']
    md += trouble_table(TROUBLE[0]) + ['']

    parts = {1: 'Parte 1: struttura e livelli (Sessione 1)',
             13: 'Parte 2: astrazione hardware e logica applicativa (Sessione 2)',
             19: 'Parte 3: una periferica nuova sull\'architettura pulita (display I2C)'}
    for n in range(1, LAST + 1):
        if n in parts:
            md += [f'# {parts[n]}', '']
        esercizio(n, md)

    md += ['# Appendice A: problem solving di base', '',
           '## Il metodo', '',
           '1. **Osservate** il sintomo con precisione: cosa fa il LED, cosa dice il compilatore, quale test fallisce.',
           '2. **Formulate una sola ipotesi** alla volta (cablaggio, build, codice, sonda).',
           '3. **Verificatela con una sola modifica**, poi tornate indietro se non era quella.',
           '4. **Confrontate con la soluzione**: `git diff lab4-stepNN` riduce il problema alle righe diverse.',
           '5. **Annotate** cosa avete trovato: lo stesso problema tornerà.', '',
           '## Problemi generali', '']
    md += trouble_table(GENERAL) + ['']
    md += ['## Cosa dice il LED', '',
           '| Comportamento del LED LD2 | Significato | Dal passo |', '|---|---|---|',
           '| Lampeggio con periodo da 150 ms a 2,2 s | Funzionamento normale | 00 |',
           '| Lampeggio velocissimo (50 ms) | Errore di lettura del sensore | 08 |',
           '| 5 lampi rapidi all\'avvio | Il reset precedente è stato causato dal watchdog | 15 |',
           '| Acceso fisso per 2 s all\'avvio | Il reset precedente è stato causato da un fault | 16 |',
           '| 2 lampi lenti all\'avvio | Display trovato sul bus I2C | 19 |',
           '| 10 lampi rapidi all\'avvio | Display non trovato (il firmware continua senza) | 19 |', '']
    md += ['## Il display I2C non funziona', '',
           '1. **I 10 lampi rapidi** dicono che nessuno risponde all\'indirizzo: alimentazione (3V3, GND), '
           'SCL su D15 (PB8), SDA su D14 (PB9), indirizzo 0x3C o 0x3D.',
           '2. **Display trovato ma immagine sbagliata**: controllate il controller. I moduli da 1.3" usano '
           'l\'SH1106 (RAM a 132 colonne, solo indirizzamento a pagine); quelli da 0.96" l\'SSD1306. Il driver del lab '
           'usa solo comandi validi su entrambi; per un SSD1306 vero mettete `BOARD_OLED_COL_OFFSET` a 0.',
           '3. **Il bus si blocca** (`HAL_ERR_TIMEOUT`): un trasferimento interrotto può lasciare SDA basso. '
           'Togliete alimentazione al display.',
           '4. **La scheda non parte con il display collegato**: PB8 è anche BOOT0 (vedi Esercizio 19).', '']
    _t, ns = section(r'^## Riepilogo: difetti e passi')
    md += ['# Appendice B: difetti del passo 00 e dove vengono risolti', ''] + ns + ['']
    _t, sf = section(r'^## Struttura finale')
    md += ['# Appendice C: struttura finale del progetto', ''] + sf + ['']

    open(OUT, 'w', encoding='utf-8').write('\n'.join(md).rstrip() + '\n')
    print(OUT, len(md), 'righe')


if __name__ == '__main__':
    main()
