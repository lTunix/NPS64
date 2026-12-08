#!/usr/bin/env python3
"""Carry the strictly identified Mario Tennis VC in-memory boot repair to Next."""
from pathlib import Path


def patch(root):
    root = Path(root).resolve()
    if (root / '.git').exists():
        raise SystemExit('Use a build copy')
    project = Path(__file__).resolve().parents[1]
    path = root / 'mupen64plus-core/src/main/rom.c'
    header = path.with_name('nps64_rom_compat.h')
    data = (project / 'src/rom_compat.h').read_bytes()
    if not header.exists() or header.read_bytes() != data:
        header.write_bytes(data)
        path.with_suffix('.o').unlink(missing_ok=True)
    text = path.read_text()
    if '#include "nps64_rom_compat.h"' not in text:
        text = '#include "nps64_rom_compat.h"\n' + text
        old = '    DebugMessage(M64MSG_VERBOSE, "Save type: %d", ROM_SETTINGS.savetype);'
        assert text.count(old) == 1
        path.write_text(text.replace(old, old + '''
    if (nps64_rom_compat((uint8_t*)mem_base_u32(g_mem_base, MM_CART_ROM), g_rom_size, digest))
        DebugMessage(M64MSG_INFO, "[rom-compat] Mario Tennis VC in-memory boot repair; original identity retained");'''))
