#!/usr/bin/env python3
"""Align compressed RDRAM and return failed plugin startup to the frontend."""
from pathlib import Path
import sys


def patch(root):
    root = Path(root).resolve()
    project = Path(__file__).resolve().parents[1]
    if (root / '.git').exists() or root in (project / 'vendor/mupen64plus-next', project / 'vendor/parallel-n64'):
        raise SystemExit('Use a build copy')
    path = root / 'mupen64plus-core/src/device/memory/memory.c'
    text = path.read_text()
    original = '    if (posix_memalign(&mem_base, MB_RDRAM_DRAM_ALIGNMENT_REQUIREMENT, MB_MAX_SIZE_FULL) != 0)\n        mem_base = NULL;'
    legacy = '/* NPS64 Next: use the supported compressed memory map on PS4. */\n    mem_base = NULL;'
    marker = '/* NPS64 Next: aligned compressed RDRAM, including the PS4 path. */'
    if marker not in text:
        old = legacy if legacy in text else original
        assert text.count(old) == 1
        text = text.replace(old, marker + '''
#if defined(__ORBIS__) || defined(NPS64_NEXT_FORCE_COMPRESSED_MEMORY)
    mem_base = NULL;
#else
''' + original + '\n#endif')
        old = '        mem_base = malloc(MB_MAX_SIZE);'
        assert text.count(old) == 1
        text = text.replace(old, '''#ifdef _WIN32
''' + old + '''
#else
        if (posix_memalign(&mem_base, MB_RDRAM_DRAM_ALIGNMENT_REQUIREMENT, MB_MAX_SIZE) != 0)
            mem_base = NULL;
#endif''')
        old = '            DebugMessage(M64MSG_INFO, "Using compressed mem base");'
        assert text.count(old) == 1
        text = text.replace(old, old + '''
            DebugMessage(M64MSG_INFO, "[next-memory] compressed base=%p alignment=65536",
                         MEM_BASE_PTR(mem_base));''')
        path.write_text(text)
    path = root / 'libretro/libretro.c'
    text = path.read_text()
    marker = '/* NPS64 Next: never return from a failed coroutine entrypoint. */'
    if marker not in text:
        old = 'static void* EmuThreadFunction(void* param)'
        assert text.count(old) == 1
        text = text.replace(old, marker + '\nstatic bool nps64_next_execution_failed;\n'
                            'int nps64_next_execution_ok(void) { return !nps64_next_execution_failed; }\n\n' + old)
        old = '    CoreDoCommand(M64CMD_EXECUTE, 0, NULL);'
        assert text.count(old) == 1
        text = text.replace(old, '''    m64p_error nps64_execute_result = CoreDoCommand(M64CMD_EXECUTE, 0, NULL);
    if (nps64_execute_result != M64ERR_SUCCESS)
    {
        nps64_next_execution_failed = true;
        if (log_cb) log_cb(RETRO_LOG_ERROR, "[next-boot] execute failed result=%d; returning to frontend\\n", nps64_execute_result);
        if (current_rdp_type != RDP_PLUGIN_GLIDEN64 || !EnableThreadedRenderer)
            for (;;) co_switch(retro_thread);
    }''')
        old = 'void retro_init(void)\n{'
        assert text.count(old) == 1
        text = text.replace(old, old + '\n    nps64_next_execution_failed = false;\n    load_game_successful = false;')
        old = '    CoreShutdown();'
        assert text.count(old) == 1
        text = text.replace(old, old + '''
    if ((current_rdp_type != RDP_PLUGIN_GLIDEN64 || !EnableThreadedRenderer) && game_thread)
    {
        co_delete(game_thread);
        game_thread = NULL;
    }
    load_game_successful = false;''')
        path.write_text(text)
    path = root / 'mupen64plus-video-paraLLEl/parallel.cpp'
    text = path.read_text()
    marker = '/* NPS64 native-only startup failure injection. */'
    if marker in text:
        start = text.index('    ' + marker)
        end = text.index('#endif', start) + len('#endif')
        path.write_text(text[:start] + text[end:])
    path = root / 'mupen64plus-video-paraLLEl/rdp.cpp'
    text = path.read_text()
    marker = '/* NPS64 native-only rejection after graphics device setup. */'
    if marker not in text:
        old = '\tuintptr_t aligned_rdram = reinterpret_cast<uintptr_t>(gfx_info.RDRAM);'
        assert text.count(old) == 1
        text = '#include <stdlib.h>\n' + text.replace(old, '''    /* NPS64 native-only rejection after graphics device setup. */
#ifndef __ORBIS__
    if (getenv("NPS64_NEXT_TEST_FAIL_GFX_OPEN"))
    {
        log_cb(RETRO_LOG_WARN, "[next-boot-test] rejecting renderer after device setup\\n");
        return false;
    }
#endif
''' + old)
    if 'nps64_next_execution_ok();' not in text:
        old = 'extern "C" int nps64_next_renderer_prepare(void) {'
        assert text.count(old) == 1
        text = text.replace(old, 'extern "C" int nps64_next_execution_ok(void);\n' + old)
        old = '    return nps64_parallel_ready();\n}'
        assert text.count(old) == 1
        text = text.replace(old, '    return nps64_parallel_ready() && nps64_next_execution_ok();\n}')
    if text != path.read_text():
        path.write_text(text)

    text = path.read_text()
    if 'unsigned nps64_next_rdp_policy(void)' not in text:
        path.write_text(text + '\nextern "C" unsigned nps64_next_rdp_policy(void) {\n    return unsigned(RDP::synchronous) | (unsigned(RDP::vi_aa) << 1) | (unsigned(RDP::vi_scale) << 2) | (unsigned(RDP::native_texture_lod) << 3) | (unsigned(RDP::native_tex_rect) << 4);\n}\n')


if __name__ == '__main__':
    patch(Path(sys.argv[1]))
