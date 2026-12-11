#!/bin/bash
# Rigenera docs/LAB4_MOC.md e i due .docx nel formato della dispensa.
# Uso (dalla radice del repository, con il branch lab4-passi):
#   docs/tools/build_docs.sh "/percorso/Guida_Firmware_Embedded_C.docx"
# Richiede: python3, zip, git (per i tag lab4-step00..23).
set -euo pipefail
REF_DOCX=${1:?"indicare il percorso di Guida_Firmware_Embedded_C.docx"}
ROOT=$(git rev-parse --show-toplevel)
TOOLS=$ROOT/docs/tools
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

cd "$ROOT"
python3 "$TOOLS/make_moc.py"

python3 -I -c "import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" "$REF_DOCX" "$TMP/ref"

# Appendice della guida: correzione I2C/OLED + codice attuale del driver
python3 - "$TMP/appendice.md" <<'PY'
import sys
src = open('docs/OLED_CORREZIONE.md', encoding='utf-8').read()
src = src.replace('# Correzione del driver OLED (passi 20–23)',
                  "# Appendice A: modifiche per avere l'I2C e il display funzionanti", 1)
src = src.replace('Questo documento spiega', 'Questa appendice spiega', 1)
drv = open('drivers/sh1106_driver.c', encoding='utf-8').read()
brd = open('drivers/board.h', encoding='utf-8').read()
board = brd[brd.index('/* PASSO 19: display OLED'):brd.index('/* Il potenziometro')].rstrip()
src += f"""
## Il codice attuale

Le modifiche riguardano solo due file del livello Drivers: HAL, servizi, applicazione e test restano
invariati (📖 §8).

### `drivers/board.h`

```c
{board}
```

### `drivers/sh1106_driver.c`

```c
{drv.rstrip()}
```
"""
open(sys.argv[1], 'w', encoding='utf-8').write(src)
PY

build() {  # build <out.docx> <copertina> <file.md...>
    local out=$1 cover=$2; shift 2
    rm -rf "$TMP/out" && cp -r "$TMP/ref" "$TMP/out"
    python3 "$TOOLS/md2docx.py" "$TMP/ref" "$TMP/out" "$cover" "$@"
    rm -f "$out"
    (cd "$TMP/out" && zip -qXrD "$out" .)
    echo "scritto $out"
}

build "$ROOT/docs/LAB4_GUIDA.docx" \
  "LABORATORIO MODULO 4|DAL FIRMWARE MONOLITICO ALL'ARCHITETTURA A LIVELLI|23 passi su STM32 Nucleo-G474RE: HAL, driver, servizi, test su PC e display OLED I2C" \
  docs/LAB4_GUIDA.md "$TMP/appendice.md"

build "$ROOT/docs/LAB4_MOC.docx" \
  "LABORATORIO MODULO 4|ESERCITAZIONE GUIDATA PASSO PASSO|Tutto il codice, i test e la risoluzione dei problemi, dal monolite al display SH1106" \
  docs/LAB4_MOC.md
