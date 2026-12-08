#!/usr/bin/env python3
"""Connect the validated HLE command emitter to Next's Vulkan plugin.

Keeps Next's R4300, device model, libretro lifecycle and RDP frontend. The
imported HLE sources retain the 00.75 fixes; unsupported tasks can still use
Next's paraLLEl-RSP fallback. No guest RDRAM is used as command scratch space.
"""
from pathlib import Path
import shutil


def patch(root, reference):
    root, reference = Path(root).resolve(), Path(reference).resolve()
    if (root / '.git').exists():
        raise SystemExit('Use a build copy')
    marker = root / '.nps64-next-hle-imported'
    if not marker.exists():
        target = root / 'mupen64plus-rsp-hle/src'
        shutil.rmtree(target)
        shutil.copytree(reference / 'mupen64plus-rsp-hle/src', target,
                        ignore=shutil.ignore_patterns('*.o', '*.d', '*.a'))
        emitter = root / 'mupen64plus-video-angrylion'
        for source in (reference / 'mupen64plus-video-angrylion').glob('rdp_emit*'):
            if source.suffix in ['.c', '.h']:
                shutil.copyfile(source, emitter / source.name)
        shutil.copyfile(reference / 'mupen64plus-video-angrylion/nps64_gsp_culldl.h', emitter / 'nps64_gsp_culldl.h')
        shutil.copyfile(reference / 'mupen64plus-video-paraLLEl/parallel_hle.cpp',
                        root / 'mupen64plus-video-paraLLEl/parallel_hle.cpp')
        marker.write_text('Validated 00.75 HLE emitter and RSP HLE sources\n')
    path = root / 'mupen64plus-rsp-hle/src/hle_plugin.c'
    text = path.read_text()
    if '#include <stdlib.h>' not in text:
        text = '#include <stdlib.h>\n' + text
        path.write_text(text)
    text = path.read_text()
    if 'unsigned int saved_status = *l_ForwardRspInfo.SP_STATUS_REG;' not in text:
        old = '        unsigned int saved_pc = *l_ForwardRspInfo.SP_PC_REG;'
        assert text.count(old) == 1
        text = text.replace(old, old + '\n        unsigned int saved_status = *l_ForwardRspInfo.SP_STATUS_REG;')
        old = '        *l_ForwardRspInfo.SP_PC_REG = saved_pc;'
        assert text.count(old) == 1
        text = text.replace(old, old + '\n        *l_ForwardRspInfo.SP_STATUS_REG = saved_status;')
        path.write_text(text)
    if '/* Next paraLLEl-RSP fallback. */' not in text:
        text = text.replace('#ifdef HAVE_LLE', '#if defined(HAVE_LLE) || defined(HAVE_PARALLEL_RSP)')
        text = '''/* Next paraLLEl-RSP fallback. */
#ifdef HAVE_PARALLEL_RSP
#define cxd4InitiateRSP parallelRSPInitiateRSP
#define cxd4DoRspCycles parallelRSPDoRspCycles
#endif
''' + text
        path.write_text(text)
    text = path.read_text()
    if '/* Native mixed HLE/LLE regression probe. */' not in text:
        old = '    hle_execute(&g_hle);'
        assert text.count(old) == 1
        text = text.replace(old, '''    /* Native mixed HLE/LLE regression probe. */
#ifndef __ORBIS__
    static int forwarded_graphics_task;
    if (getenv("NPS64_NEXT_TEST_HLE_FORWARD") && !forwarded_graphics_task &&
        *(uint32_t *)(g_hle.dmem + 0xfc0) == 1)
    {
        forwarded_graphics_task = 1;
        HleForwardTask(NULL);
    }
    else
#endif
    hle_execute(&g_hle);''')
        path.write_text(text)
    text = path.read_text()
    if 'void nps64_next_rsp_perf_take(' not in text:
        old = 'EXPORT unsigned int CALL hleDoRspCycles(unsigned int Cycles)'
        assert text.count(old) == 1
        text = text.replace(old, '''extern double nps64_profile_time(void);
static double nps64_rsp_seconds, nps64_rsp_fallback_seconds;
static unsigned nps64_rsp_tasks, nps64_rsp_fallback_tasks;
void nps64_next_rsp_perf_take(double *total, double *fallback, unsigned *tasks, unsigned *fallback_tasks)
{
    *total=nps64_rsp_seconds; *fallback=nps64_rsp_fallback_seconds;
    *tasks=nps64_rsp_tasks; *fallback_tasks=nps64_rsp_fallback_tasks;
    nps64_rsp_seconds=nps64_rsp_fallback_seconds=0;
    nps64_rsp_tasks=nps64_rsp_fallback_tasks=0;
}

''' + old)
        old = '    hle_execute(&g_hle);'
        assert text.count(old) == 1
        text = text.replace(old, '''    double start = nps64_profile_time();
    hle_execute(&g_hle);
    nps64_rsp_seconds += nps64_profile_time() - start;
    ++nps64_rsp_tasks;''')
        # Forward declarations are above the fallback routine as well.
        declaration = 'extern double nps64_profile_time(void);'
        pos = text.index(declaration)
        end = text.index('void nps64_next_rsp_perf_take(', pos)
        declarations = text[pos:end]
        text = text[:pos] + text[end:]
        text = declarations + text
        old = '    cxd4DoRspCycles(0xFFFFFFFF);'
        assert text.count(old) == 1
        text = text.replace(old, '''    double fallback_start = nps64_profile_time();
    cxd4DoRspCycles(0xFFFFFFFF);
    nps64_rsp_fallback_seconds += nps64_profile_time() - fallback_start;
    ++nps64_rsp_fallback_tasks;''')
        path.write_text(text)
    # Timing must start before the native conditional. A declaration cannot
    # be the unbraced else statement, and forwarded tasks belong in the scope.
    text = path.read_text()
    bad = '#endif\n    double start = nps64_profile_time();\n    hle_execute(&g_hle);'
    if bad in text:
        text = text.replace(bad, '#endif\n    hle_execute(&g_hle);')
        entry = 'EXPORT unsigned int CALL hleDoRspCycles(unsigned int Cycles)\n{'
        assert text.count(entry) == 1
        text = text.replace(entry, entry + '\n    double start = nps64_profile_time();')
        path.write_text(text)
    common = root / 'Makefile.common'
    text = common.read_text()
    if '# NPS64 Next HLE sources' not in text:
        # Replace Next's RSP HLE source list: its source filenames and private
        # structures differ from the imported implementation.
        text += '''
# NPS64 Next HLE sources
SOURCES_C := $(filter-out $(RSPDIR)/%,$(SOURCES_C))
SOURCES_C += $(wildcard $(RSPDIR)/src/*.c) $(wildcard $(VIDEODIR_ANGRYLION)/rdp_emit*.c)
SOURCES_CXX += $(VIDEODIR_PARALLEL)/parallel_hle.cpp
COREFLAGS += -DNPS64_NEXT_HLE
'''
        common.write_text(text)
    text = common.read_text()
    if 'SOURCES_C += $(LIBRETRO_COMM_DIR)/encodings/encoding_crc32.c' not in text:
        common.write_text(text + '\nSOURCES_C += $(LIBRETRO_COMM_DIR)/encodings/encoding_crc32.c\n')
    path = root / 'mupen64plus-video-paraLLEl/parallel.cpp'
    text = path.read_text()
    if 'void parallel_hle_bind_backend(void);' not in text:
        text = 'void parallel_hle_bind_backend(void);\nvoid parallel_hle_process_dlist(void);\n' + text
        for old, new in [
            ('void parallelProcessDList(void)\n{\n}', 'void parallelProcessDList(void)\n{\n    parallel_hle_process_dlist();\n}'),
            ('int parallelInitiateGFX(GFX_INFO Gfx_Info)\n{', 'int parallelInitiateGFX(GFX_INFO Gfx_Info)\n{\n    parallel_hle_bind_backend();'),
            ('int parallelRomOpen(void)\n{', 'int parallelRomOpen(void)\n{\n    parallel_hle_bind_backend();')]:
            assert text.count(old) == 1, old
            text = text.replace(old, new)
        path.write_text(text)
    path = root / 'mupen64plus-video-paraLLEl/rdp.hpp'
    text = path.read_text()
    if 'void set_hle_cmd_buffer(' not in text:
        old = 'void process_commands();'
        assert text.count(old) == 1
        path.write_text(text.replace(old, old + '\nvoid set_hle_cmd_buffer(const uint8_t *, uint32_t, uint32_t);'))
    path = root / 'mupen64plus-video-paraLLEl/rdp.cpp'
    text = path.read_text()
    if 'static const uint8_t *hle_cmd_buf' not in text:
        old = 'static uint32_t cmd_data[0x00040000 >> 2];'
        assert text.count(old) == 1
        text = text.replace(old, old + '''
static const uint8_t *hle_cmd_buf = nullptr;
static uint32_t hle_cmd_base, hle_cmd_len;
void set_hle_cmd_buffer(const uint8_t *buffer, uint32_t base, uint32_t bytes)
{
    hle_cmd_buf = buffer; hle_cmd_base = base; hle_cmd_len = bytes;
}
''')
        # Use the same checked host FIFO ingestion as the validated frontend.
        reference_text = (reference / 'mupen64plus-video-paraLLEl/rdp.cpp').read_text()
        start = reference_text.index('\t\t\t/* Source the command words from the HLE host buffer')
        end = reference_text.index('\n\t\t}', start)
        old = '''\t\t\tdo
\t\t\t{
\t\t\t\toffset &= 0xFFFFF8;
\t\t\t\tcmd_data[2 * cmd_ptr + 0] = *reinterpret_cast<const uint32_t *>(DRAM + offset);
\t\t\t\tcmd_data[2 * cmd_ptr + 1] = *reinterpret_cast<const uint32_t *>(DRAM + offset + 4);
\t\t\t\toffset += sizeof(uint64_t);
\t\t\t\tcmd_ptr++;
\t\t\t} while (--length > 0);'''
        assert text.count(old) == 1
        text = text.replace(old, reference_text[start:end])
        path.write_text(text)
    path = root / 'libretro/libretro.c'
    text = path.read_text()
    if '/* NPS64 Next HLE plugin selection. */' not in text:
        text = '/* NPS64 Next HLE plugin selection. */\n' + text
        text = text.replace('current_rdp_type != RDP_PLUGIN_ANGRYLION && current_rdp_type != RDP_PLUGIN_PARALLEL',
                            'current_rdp_type != RDP_PLUGIN_ANGRYLION')
        text = text.replace('current_rsp_type != RSP_PLUGIN_PARALLEL)',
                            '(current_rsp_type != RSP_PLUGIN_HLE && current_rsp_type != RSP_PLUGIN_PARALLEL))')
        text = text.replace('requires paraLLEl-RDP and paraLLEl-RSP.', 'requires paraLLEl-RDP with HLE or paraLLEl-RSP.')
    if 'int nps64_next_hle_selected(void)' not in text:
        text += '\nint nps64_next_hle_selected(void) { return current_rsp_type == RSP_PLUGIN_HLE; }\n'
    if text != path.read_text():
        path.write_text(text)
