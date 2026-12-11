"""Converte uno o piu' file Markdown in docx con il formato di Guida_Firmware_Embedded_C.docx.

Uso:
  python3 md2docx.py REF_DIR OUT_DIR "TITOLO|SOTTOTITOLO|RIGA IN CORSIVO" file1.md [file2.md ...]

REF_DIR: la dispensa estratta, per esempio
  python3 -c "import zipfile,sys; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])" Guida.docx ref
OUT_DIR: copia di REF_DIR; il suo word/document.xml e word/numbering.xml vengono riscritti.
Poi:  cd OUT_DIR && zip -qXrD ../out.docx .

Il primo titolo "# " del primo file viene sostituito dalla copertina.
Blocchi di codice:  ```c hl=3,5-9   evidenzia le righe 3 e da 5 a 9.
"""
import os
import re
import sys
from xml.sax.saxutils import escape

REF, OUT, COVER = sys.argv[1:4]
MDS = sys.argv[4:]

TEXT_W = 9026              # larghezza utile, come le tabelle della dispensa
HL_FILL = 'D5F2EF'         # righe di codice evidenziate: tinta chiara del turchese 4ECDC4
LINE = '<w:spacing w:line="240" w:lineRule="auto"/>'  # interlinea proporzionale (LibreOffice)


def FONT(f):
    return f'<w:rFonts w:ascii="{f}" w:cs="{f}" w:eastAsia="{f}" w:hAnsi="{f}"/>'


def run(text, bold=False, italic=False, code=False, color="333333", sz=22, font="Calibri"):
    if code:
        rpr = (FONT("Consolas") + '<w:color w:val="1E2761"/><w:sz w:val="18"/><w:szCs w:val="18"/>'
               '<w:shd w:fill="F0F4F8" w:color="auto" w:val="clear"/>')
    else:
        rpr = (FONT(font) + ('<w:b/><w:bCs/>' if bold else '') + ('<w:i/><w:iCs/>' if italic else '')
               + f'<w:color w:val="{color}"/><w:sz w:val="{sz}"/><w:szCs w:val="{sz}"/>')
    return f'<w:r><w:rPr>{rpr}</w:rPr><w:t xml:space="preserve">{escape(text)}</w:t></w:r>'


INLINE = re.compile(r'(`[^`]+`|\*\*.+?\*\*|\*[^*\s][^*]*?\*|\[[^\]]+\]\([^)]+\))')


def inline(text, bold=False, color="333333", sz=22):
    out = []
    for tok in INLINE.split(text):
        if not tok:
            continue
        if tok.startswith('`') and tok.endswith('`') and len(tok) > 1:
            out.append(run(tok[1:-1], code=True))
        elif tok.startswith('**') and tok.endswith('**') and len(tok) > 4:
            out.append(inline(tok[2:-2], True, color, sz))
        elif tok.startswith('*') and tok.endswith('*') and len(tok) > 2:
            out.append(run(tok[1:-1], bold, True, color=color, sz=sz))
        elif tok.startswith('[') and '](' in tok:
            out.append(inline(tok[1:tok.index('](')], bold, color, sz))
        else:
            out.append(run(tok, bold, color=color, sz=sz))
    return ''.join(out)


def para(runs, ppr='<w:spacing w:after="120" w:before="60"/>'):
    return f'<w:p><w:pPr>{ppr}</w:pPr>{runs}</w:p>'


def heading(level, text):
    if level == 1:
        ppr = ('<w:pStyle w:val="Heading1"/><w:pageBreakBefore/><w:pBdr><w:top w:val="none"/><w:left w:val="none"/>'
               '<w:bottom w:val="single" w:color="4ECDC4" w:sz="4"/><w:right w:val="none"/></w:pBdr>'
               '<w:spacing w:after="240" w:before="0" w:line="240" w:lineRule="auto"/>')
        sz = 36
    elif level == 2:
        ppr = ('<w:pStyle w:val="Heading2"/><w:keepNext/>'
               '<w:spacing w:after="160" w:before="360" w:line="240" w:lineRule="auto"/>')
        sz = 28
    else:
        ppr = ('<w:pStyle w:val="Heading3"/><w:keepNext/>'
               '<w:spacing w:after="120" w:before="240" w:line="240" w:lineRule="auto"/>')
        sz = 24
    plain = re.sub(r'`([^`]+)`', r'\1', text)
    return para(run(plain, True, color="1E2761", sz=sz, font="Georgia"), ppr)


def parse_hl(spec):
    out = set()
    for part in (spec or '').split(','):
        if '-' in part:
            a, b = part.split('-')
            out.update(range(int(a), int(b) + 1))
        elif part:
            out.add(int(part))
    return out


def code_block(lines, lang, indent=0, hl=None):
    hl = hl or set()
    out = []
    if lang:
        out.append(para(run(lang.upper(), True, color="4ECDC4", sz=16, font="Consolas"),
                        f'<w:keepNext/><w:spacing w:after="0" w:before="200"/><w:ind w:left="{indent}"/>'))
    else:
        out.append(para('', '<w:spacing w:after="0" w:before="120"/>'))
    n = len(lines)
    for i, line in enumerate(lines):
        top = '<w:top w:val="single" w:color="D0D8E0" w:sz="1"/>' if i == 0 else '<w:top w:val="none" w:sz="0"/>'
        bot = ('<w:bottom w:val="single" w:color="D0D8E0" w:sz="1"/>' if i == n - 1
               else '<w:bottom w:val="none" w:sz="0"/>')
        keep = '<w:keepNext/><w:keepLines/>' if n <= 25 and i < n - 1 else ''
        fill = HL_FILL if i + 1 in hl else 'F0F4F8'
        ppr = (f'{keep}<w:pBdr>{top}<w:left w:val="single" w:color="D0D8E0" w:sz="1"/>{bot}'
               '<w:right w:val="single" w:color="D0D8E0" w:sz="1"/></w:pBdr>'
               f'<w:shd w:fill="{fill}" w:color="auto" w:val="clear"/>'
               f'<w:spacing w:after="0" w:before="0" w:line="276" w:lineRule="auto"/><w:ind w:left="{215 + indent}"/>')
        out.append(para(run(line if line else ' ', font="Consolas", sz=18), ppr))
    out.append(para('', '<w:spacing w:after="120" w:before="0"/>'))
    return ''.join(out)


def callout(text):
    ppr = ('<w:pBdr><w:left w:val="single" w:color="4ECDC4" w:sz="24" w:space="8"/></w:pBdr>'
           '<w:shd w:fill="F4F6FF" w:color="auto" w:val="clear"/><w:spacing w:after="160" w:before="120"/>'
           '<w:ind w:left="215" w:right="215"/>')
    return para(inline(text), ppr)


def table(rows):
    cells = [[c.strip() for c in r.strip().strip('|').split('|')] for r in rows]
    cells = [r for r in cells if not all(re.fullmatch(r':?-+:?', c) for c in r)]
    ncol = len(cells[0])
    lens = [max(len(re.sub(r'[*`]', '', r[j])) if j < len(r) else 0 for r in cells) for j in range(ncol)]
    lens = [max(8, min(ln, 60)) for ln in lens]
    widths = [int(TEXT_W * ln / sum(lens)) for ln in lens]
    widths[-1] += TEXT_W - sum(widths)
    border = ''.join(f'<w:{s} w:val="single" w:color="auto" w:sz="4"/>'
                     for s in ('top', 'left', 'bottom', 'right', 'insideH', 'insideV'))
    x = [f'<w:tbl><w:tblPr><w:tblW w:type="dxa" w:w="{TEXT_W}"/><w:tblBorders>{border}</w:tblBorders></w:tblPr><w:tblGrid>'
         + ''.join(f'<w:gridCol w:w="{w}"/>' for w in widths) + '</w:tblGrid>']
    for i, r in enumerate(cells):
        hdr = i == 0
        fill = '1E2761' if hdr else ('F4F6FF' if i % 2 else 'FFFFFF')
        m = 60 if hdr else 40
        x.append('<w:tr>' + ('<w:trPr><w:tblHeader/></w:trPr>' if hdr else '<w:trPr><w:cantSplit/></w:trPr>'))
        for j in range(ncol):
            t = r[j] if j < len(r) else ''
            x.append(f'<w:tc><w:tcPr><w:tcW w:type="dxa" w:w="{widths[j]}"/><w:shd w:fill="{fill}" w:color="auto" w:val="clear"/>'
                     f'<w:tcMar><w:top w:type="dxa" w:w="{m}"/><w:left w:type="dxa" w:w="80"/>'
                     f'<w:bottom w:type="dxa" w:w="{m}"/><w:right w:type="dxa" w:w="80"/></w:tcMar></w:tcPr>'
                     + para(inline(t, hdr, 'FFFFFF' if hdr else '333333', 20), '<w:spacing w:after="0" w:before="0"/>')
                     + '</w:tc>')
        x.append('</w:tr>')
    x.append('</w:tbl>')
    x.append(para('', '<w:spacing w:after="120" w:before="0"/>'))
    return ''.join(x)


# ---- numerazione: una nuova istanza per ogni elenco numerato
num_xml = open(os.path.join(OUT, 'word/numbering.xml'), encoding='utf-8').read()
ABS_DEC = re.search(r'<w:num w:numId="3"[^>]*>\s*<w:abstractNumId w:val="(\d+)"/>', num_xml).group(1)
next_num = [100]
new_nums = []


def new_numbered(start=1):
    n = next_num[0]
    next_num[0] += 1
    new_nums.append(f'<w:num w:numId="{n}"><w:abstractNumId w:val="{ABS_DEC}"/>'
                    f'<w:lvlOverride w:ilvl="0"><w:startOverride w:val="{start}"/></w:lvlOverride></w:num>')
    return n


def list_item(text, level, numid):
    ppr = (f'<w:pStyle w:val="ListParagraph"/><w:numPr><w:ilvl w:val="{level}"/><w:numId w:val="{numid}"/></w:numPr>'
           '<w:spacing w:after="40" w:before="40"/>')
    return para(inline(text), ppr)


LIST_RE = re.compile(r'^(\s*)([-*]|\d+\.)\s+(.*)$')
FENCE_RE = re.compile(r'^(\s*)```(\w*)(?:\s+hl=([\d,-]+))?\s*$')
BOLD_LABEL = re.compile(r'^\*\*[^*]+:\*\*')


def convert(lines, body):
    i, n = 0, len(lines)
    cur_num = None          # numId dell'elenco numerato aperto
    in_list = False
    while i < n:
        line = lines[i]
        s = line.strip()
        if not s:
            i += 1
            continue
        m = FENCE_RE.match(line)
        if m:
            ind, lang, hl = len(m.group(1)), m.group(2), parse_hl(m.group(3))
            i += 1
            code = []
            while i < n and not FENCE_RE.match(lines[i]):
                code.append(lines[i][ind:] if lines[i][:ind].strip() == '' else lines[i])
                i += 1
            i += 1
            nested = in_list and ind > 0
            body.append(code_block(code, lang, 360 if nested else 0, hl))
            if not nested:
                in_list = False
            continue
        if re.match(r'^#{1,3} ', s) and not line.startswith(' '):
            lvl = len(s.split(' ')[0])
            body.append(heading(lvl, s[lvl + 1:]))
            in_list = False
            cur_num = None
            i += 1
            continue
        if re.fullmatch(r'-{3,}', s):
            i += 1
            continue
        if s.startswith('|'):
            rows = []
            while i < n and lines[i].strip().startswith('|'):
                rows.append(lines[i])
                i += 1
            body.append(table(rows))
            in_list = False
            cur_num = None
            continue
        if s.startswith('>'):
            txt = []
            while i < n and lines[i].strip().startswith('>'):
                txt.append(lines[i].strip()[1:].strip())
                i += 1
            body.append(callout(' '.join(txt)))
            in_list = False
            continue
        m = LIST_RE.match(line)
        if m:
            ind, mark, txt = len(m.group(1)), m.group(2), m.group(3)
            level = 1 if ind >= 2 else 0
            i += 1
            while (i < n and lines[i].strip() and not LIST_RE.match(lines[i]) and not FENCE_RE.match(lines[i])
                   and lines[i].startswith(' ') and not lines[i].strip().startswith(('|', '>'))):
                txt += ' ' + lines[i].strip()
                i += 1
            if mark[0].isdigit():
                start = int(mark[:-1])
                if level == 0 and (cur_num is None or start == 1):
                    cur_num = new_numbered(start)
                elif cur_num is None:
                    cur_num = new_numbered(1)
                numid = cur_num
            else:
                numid = 2
                if level == 0:
                    cur_num = None
            body.append(list_item(txt, level, numid))
            in_list = True
            continue
        # paragrafo normale (o continuazione rientrata di un elemento di elenco)
        nested = in_list and line.startswith('   ')
        txt = [s]
        i += 1
        while (i < n and lines[i].strip() and not LIST_RE.match(lines[i]) and not FENCE_RE.match(lines[i])
               and not lines[i].strip().startswith(('|', '>', '#')) and not BOLD_LABEL.match(lines[i])):
            txt.append(lines[i].strip())
            i += 1
        if nested:
            body.append(para(inline(' '.join(txt)), '<w:spacing w:after="80" w:before="40"/><w:ind w:left="720"/>'))
        else:
            body.append(para(inline(' '.join(txt))))
            in_list = False


def cover(body):
    title, subtitle, tagline = (COVER.split('|') + ['', '', ''])[:3]
    body.append('<w:p><w:pPr><w:spacing w:before="2600"/></w:pPr></w:p>')
    body.append(para(run(title, True, color="1E2761", sz=56, font="Georgia"),
                     '<w:spacing w:after="120" w:line="240" w:lineRule="auto"/><w:jc w:val="center"/>'))
    body.append(para(run(subtitle, True, color="1E2761", sz=32, font="Georgia"),
                     '<w:spacing w:after="200" w:line="240" w:lineRule="auto"/><w:jc w:val="center"/>'))
    body.append(para(run('  ', sz=12), '<w:pBdr><w:top w:val="none"/><w:left w:val="none"/>'
                     '<w:bottom w:val="single" w:color="4ECDC4" w:sz="6"/><w:right w:val="none"/></w:pBdr>'
                     '<w:spacing w:after="300"/><w:jc w:val="center"/>'))
    body.append(para(run(tagline, italic=True, color="666666", sz=26),
                     '<w:spacing w:after="100"/><w:jc w:val="center"/>'))
    body.append(para(run('NobleProg Italia — Corso C / Embedded per El.En.', color="1E2761"),
                     '<w:spacing w:before="2000"/><w:jc w:val="center"/>'))
    body.append(para(run('2026', color="666666"), '<w:spacing w:after="200"/><w:jc w:val="center"/>'))
    body.append('<w:p><w:r><w:br w:type="page"/></w:r></w:p>')


body = []
cover(body)
for k, path in enumerate(MDS):
    md = open(path, encoding='utf-8').read().splitlines()
    if k == 0:
        assert md[0].startswith('# ')
        md = md[1:]              # il titolo diventa la copertina
    convert(md, body)

doc_path = os.path.join(OUT, 'word/document.xml')
doc = open(doc_path, encoding='utf-8').read()
b0 = doc.index('<w:body>') + len('<w:body>')
sect = doc.rindex('<w:sectPr')
doc = doc[:b0] + ''.join(body) + doc[sect:]
open(doc_path, 'w', encoding='utf-8').write(doc)

num_xml = num_xml.replace('</w:numbering>', ''.join(new_nums) + '</w:numbering>')
open(os.path.join(OUT, 'word/numbering.xml'), 'w', encoding='utf-8').write(num_xml)
print('paragrafi:', len(body), 'elenchi numerati:', len(new_nums))
