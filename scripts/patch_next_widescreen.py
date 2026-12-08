#!/usr/bin/env python3
"""Port NPS64 experimental SM64 widescreen support (cheat_4096) to Mupen64Plus-Next."""
from pathlib import Path


FUNCTION = r'''/* NPS64 bounded GameShark parser. Parse all input before changing state. */
void retro_cheat_set(unsigned index, bool enabled, const char *text)
{
    char name[32];
    m64p_cheat_code codes[128];
    unsigned count = 0;
    snprintf(name, sizeof(name), "cheat_%u", index);
    if (!enabled) { cheat_set_enabled(&g_cheat_ctx, name, 0); return; }
    if (!text) return;
    const char *p = text;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '+') p++;
        if (!*p) break;
        if (count == 128) return;
        unsigned long values[2] = {0, 0};
        for (unsigned part = 0; part < 2; part++) {
            unsigned digits = 0;
            while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') || (*p >= 'A' && *p <= 'F')) {
                unsigned v = *p <= '9' ? (unsigned)(*p-'0') : *p <= 'F' ? (unsigned)(*p-'A'+10) : (unsigned)(*p-'a'+10);
                if (++digits > (part ? 4u : 8u)) return;
                values[part] = (values[part]<<4) | v; p++;
            }
            if (digits != (part ? 4u : 8u)) return;
            if (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && *p != '+') return;
            while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n' || *p == '+') p++;
        }
        codes[count].address = (uint32_t)values[0];
        codes[count].value = (int)values[1]; count++;
    }
    if (count && cheat_add_new(&g_cheat_ctx, name, codes, (int)count)) cheat_set_enabled(&g_cheat_ctx, name, 1);
}
int nps64_widescreen_enable(int active) { return cheat_set_enabled(&g_cheat_ctx, "cheat_4096", active != 0); }
void nps64_cheat_button(int active) { extern void event_set_gameshark(int); event_set_gameshark(active); }
'''


def patch(core):
    core = Path(core)
    libretro = core / 'libretro/libretro.c'
    s = libretro.read_text()
    if '/* NPS64 bounded GameShark parser.' not in s:
        a = s.index('void retro_cheat_set(')
        b = s.index('\nvoid retro_return(', a)
        s = s[:a] + FUNCTION + '\n' + s[b:]
        libretro.write_text(s)

    cheat_c = core / 'mupen64plus-core/src/main/cheat.c'
    s = cheat_c.read_text()
    header = Path(__file__).resolve().parents[1] / 'src/widescreen_sm64.h'
    target = cheat_c.parent / header.name
    if not target.exists() or target.read_bytes() != header.read_bytes():
        target.write_bytes(header.read_bytes())

    if '#include "widescreen_sm64.h"' not in s:
        s = '#include "widescreen_sm64.h"\n' + s

    if 'NPS64 SM64 trusted instruction originals' not in s:
        anchor = '    list_for_each_entry_t(cheat, &ctx->active_cheats, cheat_t, list) {\n        if (cheat->enabled)'
        assert s.count(anchor) == 1
        s = s.replace(anchor, '''    list_for_each_entry_t(cheat, &ctx->active_cheats, cheat_t, list) {
        /* NPS64 SM64 trusted instruction originals: admit the real NOP,
         * recover legacy states, and restore a first-loaded patched state. */
        if (!strcmp(cheat->name, "cheat_4096") &&
            nps64_sm64_wide_ready(r4300->rdram->dram, r4300->rdram->dram_size)) {
            list_for_each_entry_t(code, &cheat->cheat_codes, cheat_code_t, list) {
                uint16_t original;
                if (!nps64_sm64_wide_original(code->address, code->value, &original)) continue;
                uint16_t current = read_address_16bit(r4300, code->address);
                int legacy = code->address == 0x8127d55e && current == 0x47e0;
                if (current != original && current != (uint16_t)code->value && !legacy) continue;
                code->old_value = original;
                if (legacy || (!cheat->enabled && current != (uint16_t)original))
                    execute_cheat(r4300, code->address, original, NULL);
            }
        }
        if (cheat->enabled)''', 1)

    if 'uint16_t current = read_address_16bit(r4300, code->address);' not in s:
        marker = '                            if ((code->address & 0xF0000000) != 0xF0000000) {\n                                execute_cheat(r4300, code->address, code->value, &code->old_value);'
        assert s.count(marker) == 1
        s = s.replace(marker, '''                            if ((code->address & 0xF0000000) != 0xF0000000) {
                                if (strcmp(cheat->name, "cheat_4096") == 0 && (code->address >> 24) == 0x81) {
                                    uint16_t current = read_address_16bit(r4300, code->address);
                                    if (code->old_value == CHEAT_CODE_MAGIC_VALUE) {
                                        if (!current || current == 0xffff) break;
                                    } else if (current != (uint16_t)code->old_value && current != (uint16_t)code->value) break;
                                }
                                execute_cheat(r4300, code->address, code->value, &code->old_value);''', 1)

    if 'Widescreen: do not overwrite' not in s:
        marker = '''                    if(code->old_value != CHEAT_CODE_MAGIC_VALUE)
                    {
                        execute_cheat(r4300, code->address, code->old_value, NULL);
                        code->old_value = CHEAT_CODE_MAGIC_VALUE;
                    }'''
        assert s.count(marker) == 1
        s = s.replace(marker, '''                    if(code->old_value != CHEAT_CODE_MAGIC_VALUE)
                    {
                        /* Widescreen: do not overwrite an overlay replaced by the game/state. */
                        int wide = strcmp(cheat->name, "cheat_4096") == 0;
                        if (!wide || ((code->address >> 24) == 0x81 &&
                            read_address_16bit(r4300, code->address) == (uint16_t)code->value))
                            execute_cheat(r4300, code->address, code->old_value, NULL);
                        if (!wide) code->old_value = CHEAT_CODE_MAGIC_VALUE;
                    }''', 1)

    cheat_c.write_text(s)
