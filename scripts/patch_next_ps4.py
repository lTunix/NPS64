#!/usr/bin/env python3
"""Prepare a Next build copy for a Vulkan-only PS4 cross-compilation.

This does not certify the upstream shaders for the PS4 driver. A successful
archive build is an integration check, not authorization to package or run it.
"""
from pathlib import Path
import sys


def patch(root):
    root = Path(root).resolve()
    project = Path(__file__).resolve().parents[1]
    if (root / '.git').exists() or root in (project / 'vendor/mupen64plus-next', project / 'vendor/parallel-n64'):
        raise SystemExit('Use a build copy')
    path = root / 'mupen64plus-video-paraLLEl/parallel-rdp/util/aligned_alloc.cpp'
    text = path.read_text()
    if '#include <stdint.h>' not in text:
        path.write_text('#include <stdint.h>\n' + text)
    path = root / 'Makefile.common'
    text = path.read_text()
    marker = '# NPS64 Next: Vulkan-only platform build.'
    if marker in text:
        start = text.index(marker)
        end = text.index('\nendif\n', start) + len('\nendif\n')
        text = text[:start] + text[end:]
    if marker not in text:
        text = text.rstrip() + '\n'
        text += '''
# NPS64 Next: Vulkan-only platform build.
ifeq ($(NPS64_NEXT_VULKAN_ONLY),1)
SOURCES_CXX := $(filter-out $(VIDEODIR_GLIDEN64)/% $(ROOT_DIR)/custom/GLideN64/%,$(SOURCES_CXX))
SOURCES_C := $(filter-out $(VIDEODIR_GLIDEN64)/% $(LIBRETRO_COMM_DIR)/glsm/% $(LIBRETRO_COMM_DIR)/glsym/%,$(SOURCES_C))
SOURCES_C += $(VIDEODIR_GLIDEN64)/src/osal/osal_files_unix.c
GLFLAGS := $(filter-out -DHAVE_OPENGL,$(GLFLAGS))
COREFLAGS += -DNPS64_NEXT_VULKAN_ONLY=1
endif
'''
        path.write_text(text)
    path = root / 'mupen64plus-core/src/main/main.c'
    text = path.read_text()
    old = '    Config_LoadConfig();'
    if '#if !NPS64_NEXT_VULKAN_ONLY\n' + old not in text:
        assert text.count(old) == 1
        path.write_text(text.replace(old, '#if !NPS64_NEXT_VULKAN_ONLY\n' + old + '\n#endif'))
    path = root / 'mupen64plus-core/src/plugin/plugin.c'
    text = path.read_text()
    if '#if !NPS64_NEXT_VULKAN_ONLY\nDEFINE_GFX(gln64);' not in text:
        assert text.count('DEFINE_GFX(gln64);') == 1
        text = text.replace('DEFINE_GFX(gln64);', '#if !NPS64_NEXT_VULKAN_ONLY\nDEFINE_GFX(gln64);\n#endif')
        old = '       case RDP_PLUGIN_GLIDEN64:\n          gfx = gfx_gln64;\n          break;'
        assert text.count(old) == 1
        text = text.replace(old, '#if !NPS64_NEXT_VULKAN_ONLY\n' + old + '\n#endif')
        path.write_text(text)
    path = root / 'libretro/libretro.c'
    text = path.read_text()
    marker = '/* NPS64 Next: no OpenGL runtime on PS4. */'
    if marker not in text:
        # Constant-false OpenGL branches retain upstream declarations/types,
        # while eliminating their runtime symbol dependencies at -O3.
        text = marker + '\n' + text.replace(
            'current_rdp_type == RDP_PLUGIN_GLIDEN64',
            '(0 && current_rdp_type == RDP_PLUGIN_GLIDEN64)')
        old = '    update_variables(true);\n'
        assert text.count(old) == 1
        text = text.replace(old, old + '''
    if (current_rdp_type != RDP_PLUGIN_PARALLEL || current_rsp_type != RSP_PLUGIN_PARALLEL)
    {
       log_cb(RETRO_LOG_ERROR, "NPS64 Next PS4 requires paraLLEl-RDP and paraLLEl-RSP.\\n");
       return false;
    }
''')
        path.write_text(text)
    text = path.read_text()
    if 'int nps64_core_jit_supported(void)' not in text:
        path.write_text(text + '''
/* NPS64 Next frontend bridge: verify executable near-ELF Ari64 cache. */
#include <sys/mman.h>
int nps64_core_jit_supported(void)
{
#if defined(NEW_DYNAREC) && NEW_DYNAREC == 2
    return mprotect(g_dev.r4300.extra_memory, sizeof(g_dev.r4300.extra_memory),
                    PROT_READ | PROT_WRITE | PROT_EXEC) == 0;
#else
    return 0;
#endif
}
unsigned nps64_core_workers(void) { return 1; }
''')
    path = root / 'mupen64plus-video-paraLLEl/rdp.cpp'
    text = path.read_text()
    marker = '/* NPS64 Next integrated CPU-wall timings. */'
    if marker not in text:
        prefix = '''
/* NPS64 Next integrated CPU-wall timings. */
extern "C" double nps64_profile_time(void);
static double nps64_next_rdp_seconds, nps64_next_vi_seconds, nps64_next_vi_start;
struct Nps64NextRdpTimer {
    double start = nps64_profile_time();
    ~Nps64NextRdpTimer() { nps64_next_rdp_seconds += nps64_profile_time() - start; }
};
extern "C" void nps64_core_perf_take(double *rdp, double *vi) {
    *rdp = nps64_next_rdp_seconds; *vi = nps64_next_vi_seconds;
    nps64_next_rdp_seconds = nps64_next_vi_seconds = 0;
}
'''
        text = prefix + text
        for old, new in [
            ('void process_commands()\n{', 'void process_commands()\n{\n    Nps64NextRdpTimer nps64_timer;'),
            ('void profile_refresh_begin()\n{', 'void profile_refresh_begin()\n{\n    nps64_next_vi_start = nps64_profile_time();'),
            ('void profile_refresh_end()\n{', 'void profile_refresh_end()\n{\n    nps64_next_vi_seconds += nps64_profile_time() - nps64_next_vi_start;')]:
            assert text.count(old) == 1
            text = text.replace(old, new)
        path.write_text(text)
    path = root / 'mupen64plus-video-paraLLEl/parallel-rdp/parallel-rdp/rdp_data_structures.hpp'
    text = path.read_text()
    updated = text.replace('constexpr unsigned MaxSpanSetups = 32 * 1024;', 'constexpr unsigned MaxSpanSetups = 64 * 1024;')
    if updated != text:
        path.write_text(updated)
        (root / 'mupen64plus-video-paraLLEl/parallel-rdp/parallel-rdp/rdp_renderer.o').unlink(missing_ok=True)



if __name__ == '__main__':
    patch(Path(sys.argv[1]))
