#!/usr/bin/env python3
"""Builds the two maps from the manuals, French and English: docs/plan-touches.html (each key) and
docs/carte-encodeurs.html (each knob). Their tables are the manuals' own: change docs/MANUEL.md and docs/MANUAL.md,
then run this (python3 -B tools/doc_maps.py)."""
import html
import re
from pathlib import Path

DOCS = Path(__file__).resolve().parent.parent / 'docs'
MANUAL = {'fr': (DOCS / 'MANUEL.md').read_text(), 'en': (DOCS / 'MANUAL.md').read_text()}

# Each map: its file, titles, first lines, and the manuals' headings whose tables it shows (the same rank in both).
MAPS = [
    ('plan-touches.html', {'fr': 'EasyDAW : chaque touche', 'en': 'EasyDAW: every key'},
     {'fr': 'Deux doigts au plus. Une touche rappuyée referme son écran.', 'en': 'Two fingers at most. Pressing a key again closes its screen.'},
     {'fr': ['## 9. Touche par touche', '### `CLR` : effacer', '### Tenir une touche et en toucher une autre', '### Avec `FUNC`'],
      'en': ['## 9. Key by key', '### `CLR`: clearing', '### Holding one key and touching another', '### With `FUNC`']}),
    ('carte-encodeurs.html', {'fr': 'EasyDAW : chaque bouton', 'en': 'EasyDAW: every knob'},
     {'fr': 'Les boutons A, B, C, D, menu par menu, dans l\'ordre du son : MIDI, SYNTHESE, PISTE, GLOBAL. Chaque groupe tient sur les 4 boutons.',
      'en': 'Knobs A, B, C, D, menu by menu, along the sound\'s path: MIDI, SYNTH, TRACK, GLOBAL. Each group fits on the 4 knobs.'},
     {'fr': ['### Les 4 boutons prêts à jouer', '### Le menu MIDI', '### `STEP` tenu : chaque note à part', '### Le menu SYNTHESE', '## 5. PISTE : les effets de la piste', '### Les réglages du morceau'],
      'en': ['### The 4 knobs ready to play', '### The MIDI menu', '### `STEP` held: each note on its own', '### The SYNTH menu', '## 5. TRACK: the track\'s effects', '### The song\'s settings']}),
]
OTHER = {'fr': 'le manuel', 'en': 'the manual'}
FILE = {'fr': 'MANUEL.md', 'en': 'MANUAL.md'}


def inline(text):
    """A piece of Markdown as HTML: `code`, **bold**, [links](kept as their words)."""
    text = html.escape(text.strip(), quote=False)
    text = re.sub(r'\[([^]]*)\]\([^)]*\)', r'\1', text)
    text = re.sub(r'`([^`]*)`', r'<kbd>\1</kbd>', text)
    return re.sub(r'\*\*([^*]*)\*\*', r'<b>\1</b>', text)


def table_after(lang, heading):
    """The first table under that heading, as HTML."""
    lines = MANUAL[lang].splitlines()
    at = lines.index(heading) + 1                      # (ValueError: the heading was renamed, change MAPS)
    while not lines[at].startswith('|'):
        assert not lines[at].startswith('#'), f'{lang}: no table under {heading}'
        at += 1
    rows = []
    while at < len(lines) and lines[at].startswith('|'):
        rows.append([inline(c) for c in lines[at].strip('|').split('|')])
        at += 1
    head = ''.join(f'<th>{c}</th>' for c in rows[0])
    body = ''.join('<tr>' + ''.join(f'<td>{c}</td>' for c in r) + '</tr>\n' for r in rows[2:])
    title = inline(re.sub(r'^#+ (\d+\. )?', '', heading))
    return f'<h2>{title}</h2>\n<div class="t"><table><thead><tr>{head}</tr></thead>\n<tbody>{body}</tbody></table></div>\n'


STYLE = '''
:root{color-scheme:light dark;--bg:light-dark(#fff,#111418);--ink:light-dark(#14202e,#e8edf3);--line:light-dark(#d9e0e8,#2b333d);--key:light-dark(#eef2f6,#222a33);--band:#4fb3e8}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--ink);font:15px/1.5 system-ui,sans-serif}
header{background:var(--band);color:#10223a;padding:24px 16px}header div,main{max-width:1240px;margin:0 auto}main{padding:4px 16px 40px}
h1{margin:0 0 6px;font-size:30px}h2{font-size:20px;margin:28px 0 8px}header p{margin:0 0 10px}header a{color:inherit}
.t{overflow-x:auto}table{width:100%;border-collapse:collapse}th,td{text-align:left;vertical-align:top;padding:7px 9px;border-bottom:1px solid var(--line)}
kbd{font:600 .92em ui-monospace,monospace;background:var(--key);padding:1px 5px;border-radius:4px}
button{font:inherit;padding:4px 12px;border:1px solid #10223a;border-radius:6px;background:none;color:inherit;cursor:pointer}button[aria-pressed=true]{background:#10223a;color:#fff}
[data-l]{display:none}:root[lang=fr] [data-l=fr],:root[lang=en] [data-l=en]{display:block}
'''
SCRIPT = '''
const show = l => { document.documentElement.lang = l; for (const b of document.querySelectorAll('button')) b.setAttribute('aria-pressed', b.dataset.to === l); };
for (const b of document.querySelectorAll('button')) b.addEventListener('click', () => show(b.dataset.to));
show((navigator.language || 'en').startsWith('fr') ? 'fr' : 'en');
'''

for name, titles, intro, headings in MAPS:
    parts = {}
    for lang in ('fr', 'en'):
        tables = ''.join(table_after(lang, h) for h in headings[lang])
        parts[lang] = tables
    top = ''.join(f'<div data-l="{l}"><h1>{html.escape(titles[l])}</h1><p>{html.escape(intro[l], quote=False)} <a href="{FILE[l]}">{OTHER[l].capitalize()}</a></p></div>\n' for l in parts)
    page = f'''<!DOCTYPE html>
<html lang="fr">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{html.escape(titles['fr'])} / {html.escape(titles['en'].split(': ')[1])}</title>
<!-- Made by tools/doc_maps.py from MANUEL.md and MANUAL.md: change those, not this file. -->
<style>{STYLE}</style>
</head>
<body>
<header><div>
{top}<button type="button" data-to="fr">Français</button> <button type="button" data-to="en">English</button>
</div></header>
<main>
<div data-l="fr">
{parts['fr']}</div>
<div data-l="en">
{parts['en']}</div>
</main>
<script>{SCRIPT}</script>
</body>
</html>
'''
    (DOCS / name).write_text(page)
    print('wrote docs/' + name)
