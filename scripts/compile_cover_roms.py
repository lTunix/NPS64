#!/usr/bin/env python3
"""Small independent cover identity index from the bundled GPL ROM metadata.
No cheat codes are loaded or enabled by this index.
"""
import re,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
entries={};key=None
for line in (root/'assets/mupencheat.txt').read_text(encoding='utf-8-sig').splitlines():
    match=re.fullmatch(r'crc ([0-9A-Fa-f]{8})-([0-9A-Fa-f]{8})-C:([0-9A-Fa-f]{2})',line.strip())
    if match:key='-'.join(match.groups()).lower()
    elif line.startswith('gn ') and key:
        title=line[3:].strip()
        if title and '|' not in title and len(title.encode())<256:entries.setdefault(key,title)
        key=None
output=Path(sys.argv[1]) if len(sys.argv)>1 else root/'assets/cover-roms.txt'
output.parent.mkdir(parents=True,exist_ok=True)
output.write_text('# Header CRC1-CRC2-country | title; GPL-2.0-or-later, from bundled Mupen64Plus metadata\n'+''.join(k+'|'+v+'\n' for k,v in sorted(entries.items())))
print(f'Cover ROM header index: {len(entries)} entries -> {output}')
