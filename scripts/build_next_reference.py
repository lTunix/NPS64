#!/usr/bin/env python3
"""Build the pinned Mupen64Plus-Next reference without altering the PS4 core.

This is the migration baseline, not a public package builder. Output and the
checkout may live on another disk via --work-dir and --source. No ROMs, saves,
or frontend preferences are copied into the reference directory.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work-dir', type=Path, default=ROOT / 'build/next-reference')
    parser.add_argument('--source', type=Path, default=ROOT / 'vendor/mupen64plus-next')
    parser.add_argument('--headers', type=Path, help='Additional native OpenGL headers')
    parser.add_argument('--jobs', type=int, default=4)
    parser.add_argument('--rsp-ps4-allocator', action='store_true',
                        help='Exercise the PS4 RSP arena in a native game run')
    parser.add_argument('--compressed-memory', action='store_true',
                        help='Exercise the aligned compressed RDRAM map used on PS4')
    parser.add_argument('--hle', action='store_true', help='Adapt the validated graphics/audio HLE path to Next Vulkan')
    parser.add_argument('--geometry-fast', action='store_true', help='Use validated exact HLE geometry fast paths')
    parser.add_argument('--triangle-batch', action='store_true', help='Experimental streaming triangle jobs; requires geometry-fast')
    parser.add_argument('--target', choices=['native', 'ps4-core'], default='native')
    parser.add_argument('--sdk', type=Path, default=ROOT / 'toolchain/OpenOrbis/PS4Toolchain')
    parser.add_argument('--reference-work', type=Path, default=ROOT.parent / 'xuperPS4/.ps4-work')
    parser.add_argument('--rdp-reference-build', type=Path,
                        help='Reuse the previously validated PS4 paraLLEl-RDP implementation, keeping Next core/RSP/plugins')
    args = parser.parse_args()
    if args.triangle_batch and not args.geometry_fast:
        parser.error('--triangle-batch requires --geometry-fast')
    if args.geometry_fast and not args.hle:
        parser.error('--geometry-fast requires --hle')
    if args.hle and not args.rdp_reference_build:
        parser.error('--hle requires the preserved --rdp-reference-build')
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    entry = json.loads((ROOT / 'sources.lock.json').read_text())['mupen64plus-next']
    rdp_reference = None
    if args.rdp_reference_build:
        reference_build = args.rdp_reference_build.resolve()
        rdp_reference = json.loads((reference_build / 'manifest.json').read_text())
        reference_hash = hashlib.sha256((reference_build / 'core/parallel_n64.a').read_bytes()).hexdigest()
        if reference_hash != rdp_reference['core_sha256'] or rdp_reference['profile']['version'] != '00.75':
            raise SystemExit('Expected the preserved 00.75 reference build and matching archive')
    source = args.source.resolve()
    if not source.exists():
        subprocess.run(['git', 'init', str(source)], check=True)
        subprocess.run(['git', '-C', str(source), 'remote', 'add', 'origin', entry['url']], check=True)
        subprocess.run(['git', '-C', str(source), 'fetch', '--depth', '1', 'origin', entry['revision']], check=True)
        subprocess.run(['git', '-C', str(source), 'checkout', '--detach', 'FETCH_HEAD'], check=True)
    revision = subprocess.check_output(['git', '-C', str(source), 'rev-parse', 'HEAD'], text=True).strip()
    if revision != entry['revision']:
        raise SystemExit('Unexpected Mupen64Plus-Next revision: ' + revision)
    # Refuse modified upstream sources; all adaptations belong in the build copy.
    if subprocess.check_output(['git', '-C', str(source), 'diff', 'HEAD', '--'], text=True):
        raise SystemExit('Mupen64Plus-Next source contains tracked modifications')
    work = args.work_dir.resolve()
    core = work / 'core'
    if source == core or source in core.parents or core in source.parents:
        raise SystemExit('Source and build copy must be separate directories')
    stamp = work / 'source-revision'
    stamp_value = revision if args.target == 'native' else revision + ':ps4-core'
    if rdp_reference:
        stamp_value += ':rdp-' + rdp_reference['core_sha256']
    if args.rsp_ps4_allocator:
        stamp_value += ':rsp-ps4-allocator'
    if args.hle:
        stamp_value += ':hle'
    if args.geometry_fast:
        stamp_value += ':geometry-fast'
    if args.triangle_batch:
        stamp_value += ':triangle-batch'
    if core.exists() and (not stamp.exists() or stamp.read_text().strip() != stamp_value):
        raise SystemExit('Build copy revision differs; use a fresh --work-dir')
    if not core.exists():
        shutil.copytree(source, core, ignore=shutil.ignore_patterns('.git', '*.o', '*.d', '*.a', '*.so'))
        if rdp_reference:
            target_rdp = core / 'mupen64plus-video-paraLLEl/parallel-rdp'
            shutil.rmtree(target_rdp)
            shutil.copytree(reference_build / 'core/mupen64plus-video-paraLLEl/parallel-rdp', target_rdp,
                            ignore=shutil.ignore_patterns('*.o', '*.d', '*.a', '*.so'))
        stamp.write_text(stamp_value + '\n')
    if rdp_reference:
        # The validated renderer uses the newer lock-free/eventcount helpers.
        # Keep Next's libretro/Vulkan ABI headers; import only these helpers.
        for relative in ['include/retro_common_api.h', 'include/retro_atomic.h', 'include/queues/mpsc_stack.h',
                         'include/rthreads/retro_eventcount.h', 'include/rthreads/rthreads.h',
                         'rthreads/rthreads.c', 'rthreads/retro_eventcount.c', 'features/cpu_class.h']:
            target = core / 'libretro-common' / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(reference_build / 'core/libretro-common' / relative, target)
        common = core / 'Makefile.common'
        text = common.read_text()
        if '# NPS64 validated RDP worker dependencies' not in text:
            common.write_text(text + '\n# NPS64 validated RDP worker dependencies\n'
                              'SOURCES_C += $(LIBRETRO_COMM_DIR)/rthreads/rthreads.c $(LIBRETRO_COMM_DIR)/rthreads/retro_eventcount.c\n')
    from patch_next_rsp_jit import patch as patch_rsp_jit
    patch_rsp_jit(core)
    # Preserve the frontend's real device check, rather than supplying a fake
    # success stub. This is the only reference adaptation and changes no shaders.
    rdp = core / 'mupen64plus-video-paraLLEl/rdp.cpp'
    text = rdp.read_text()
    if 'int nps64_parallel_ready(void)' not in text:
        rdp.write_text(text + '\nextern "C" int nps64_parallel_ready(void) {\n'
                       '    return RDP::frontend && RDP::frontend->device_is_supported();\n}\n')
    text = rdp.read_text()
    if 'int nps64_next_renderer_prepare(void)' not in text:
        rdp.write_text(text + '\nextern "C" void retro_run(void);\n'
                       'extern "C" int nps64_next_renderer_prepare(void) {\n'
                       '    if (!RDP::frontend) retro_run();\n'
                       '    return nps64_parallel_ready();\n}\n')
    text = rdp.read_text()
    if rdp_reference and 'int nps64_parallel_resolution(unsigned factor)' not in text:
        old = 'void deinit()\n{'
        assert text.count(old) == 1
        rdp.write_text(text.replace(old, '''extern "C" int nps64_parallel_resolution(unsigned factor)
{
    if (!frontend || !device || cmd_cur != cmd_ptr) return 0;
    if (!frontend->nps64_set_live_upscaling(factor)) return 0;
    upscaling = factor;
    log_cb(RETRO_LOG_INFO, "[resolution-live] factor=%u core_and_rdp_state_preserved=1\\n", factor);
    return 1;
}

''' + old))
    env = dict(os.environ)
    if args.target == 'ps4-core':
        from patch_next_ps4 import patch
        patch(core)
        sdk, reference = args.sdk.resolve(), args.reference_work.resolve()
        gpu = reference / 'gpu'
        base = ['--target=x86_64-pc-freebsd12-elf', '-fPIC', '-funwind-tables',
                '-D__ORBIS__', '-D__PS4__', '-D_GNU_SOURCE', '-isysroot', str(sdk),
                '-isystem', str(sdk / 'include'), '-isystem', str(gpu / 'sysroot/libc-overlay'),
                '-isystem', str(reference / 'DolphinPS4-reference/port/mesa-overlay')]
        for name, compiler, extra in [('cc', 'clang-18', []),
                                      ('cxx', 'clang++-18', ['-nostdinc++', '-isystem', str(sdk / 'include/c++/v1'), '-std=c++17'])]:
            wrapper = work / name
            wrapper.write_text('#!/bin/sh\nexec ' + shlex.join([str(reference / 'llvm/usr/bin' / compiler), *base, *extra]) + ' "$@"\n')
            wrapper.chmod(0o755)
        env['CC'], env['CXX'] = str(work / 'cc'), str(work / 'cxx')
        env['LD_LIBRARY_PATH'] = str(reference / 'llvm/usr/lib/x86_64-linux-gnu') + ':' + env.get('LD_LIBRARY_PATH', '')
    from patch_next_boot import patch as patch_boot
    patch_boot(core)
    from patch_next_rom_compat import patch as patch_rom_compat
    patch_rom_compat(core)
    from patch_next_widescreen import patch as patch_widescreen
    patch_widescreen(core)
    from patch_draw_distance import patch as patch_distance
    patch_distance(core)
    if args.hle:
        from patch_next_hle import patch as patch_hle
        patch_hle(core, reference_build / 'core')
        from patch_next_async_hle import patch as patch_async_hle
        patch_async_hle(core)
    if args.geometry_fast:
        from patch_next_geometry import patch as patch_geometry
        patch_geometry(core)
    if args.triangle_batch:
        from patch_next_triangle_batch import patch as patch_triangle_batch
        patch_triangle_batch(core)
    memory_stamp = work / 'compressed-memory.flag'
    memory_flag = '1' if args.compressed_memory or args.target == 'ps4-core' else '0'
    if not memory_stamp.exists() or memory_stamp.read_text() != memory_flag:
        (core / 'mupen64plus-core/src/device/memory/memory.o').unlink(missing_ok=True)
        memory_stamp.write_text(memory_flag)
    args_make = ['make', '-C', str(core), 'all', '-j' + str(args.jobs),
                 'platform=unix', 'ARCH=x86_64', 'WITH_DYNAREC=x86_64',
                 'HAVE_PARALLEL_RDP=1', 'HAVE_PARALLEL_RSP=1', 'HAVE_THR_AL=1',
                 'LLE=1', 'STATIC_LINKING=1', 'TARGET=mupen64plus_next.a',
                 'CC=' + env.get('CC', 'gcc'), 'CXX=' + env.get('CXX', 'g++'),
                 'AR=' + env.get('AR', 'ar'), 'GIT_VERSION=' + revision[:7]]
    nasm = shutil.which('nasm') or ROOT / 'build/tools/usr/bin/nasm'
    args_make.append('NASM=' + str(nasm))
    cppflags = ['-I' + str(args.headers.resolve())] if args.headers else []
    if args.rsp_ps4_allocator:
        cppflags += ['-DNPS64_RSP_JIT_TEST=1']
    if args.compressed_memory:
        cppflags += ['-DNPS64_NEXT_FORCE_COMPRESSED_MEMORY=1']
    if cppflags:
        args_make.append('CPPFLAGS=' + ' '.join(cppflags))
    if args.target == 'ps4-core':
        args_make += ['NPS64_NEXT_VULKAN_ONLY=1', 'HAVE_THR_AL=0', 'LLE=0',
                      'CPUOPTS=-O3 -march=btver2 -mtune=btver2 -DNDEBUG']
    # ar replaces named members but retains omitted members after a source-list
    # change (e.g. removing GLideN64). Always create a fresh archive.
    (core / 'mupen64plus_next.a').unlink(missing_ok=True)
    with (work / 'build.log').open('w') as log:
        subprocess.run(args_make, env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    archive = core / 'mupen64plus_next.a'
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    if args.target == 'ps4-core':
        manifest = {'core': 'Mupen64Plus-Next', 'revision': revision, 'url': entry['url'],
                    'target': 'ps4-core-compile-only', 'archive': str(archive), 'sha256': digest,
                    'ps4_validated': False, 'make': args_make,
                    'shader_resource_validation': 'pending', 'frontend_integration': 'pending',
                    'draw_distance': True, 'hle_graphics': args.hle, 'geometry_fast': args.geometry_fast, 'triangle_batch': args.triangle_batch,
                    'triangle_batch_profile_sha256': (core / 'mupen64plus-video-angrylion/.nps64-triangle-batch-profile').read_text().strip() if args.triangle_batch else None,
                    'geometry_profile_sha256': (core / 'mupen64plus-video-angrylion/.nps64-geometry-profile').read_text().strip() if args.geometry_fast else None,
                    'geometry_sources_sha256': hashlib.sha256(b''.join((core / 'mupen64plus-video-angrylion' / name).read_bytes() for name in ['rdp_emit_frontend.c','rdp_emit_rsp.c','nps64_hle_cbfd_direct.h'])).hexdigest() if args.geometry_fast else None,
                    'rdp_reference_core_sha256': rdp_reference['core_sha256'] if rdp_reference else None}
        (work / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
        print(json.dumps(manifest, indent=2))
        return
    includes = ['-I' + str(ROOT / 'src'), '-I' + str(core / 'libretro-common/include'),
                '-I' + str(core / 'mupen64plus-video-paraLLEl/parallel-rdp/vulkan-headers/include')]
    if args.hle:
        includes += ['-I' + str(core / 'mupen64plus-video-angrylion')]
    objects = []
    with (work / 'probe-build.log').open('w') as log:
        probe_sources = [ROOT / 'tests/next_reference_probe.c', ROOT / 'src/gpu_vulkan.c']
        if rdp_reference:
            probe_sources += [ROOT / ('src/' + name + '.c') for name in ['gpu_recipes', 'gpu_cache_store', 'sha256', 'storage']]
        for unit in probe_sources:
            obj = work / (unit.stem + '.o')
            style = [] if unit.name == 'next_reference_probe.c' else ['-Wno-misleading-indentation']
            subprocess.run([env.get('CC', 'gcc'), '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                            *style, *(['-DNPS64_NEXT_HLE'] if args.hle else []), *(['-DNPS64_NEXT_GEOMETRY_FAST'] if args.geometry_fast else []), *(['-DNPS64_NEXT_TRIANGLE_BATCH'] if args.triangle_batch else []), '-D_GNU_SOURCE', '-DNPS64_GPU', *includes, '-c', str(unit), '-o', str(obj)],
                           env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
            objects.append(str(obj))
        subprocess.run([env.get('CXX', 'g++'), *objects, str(archive), *(['-Wl,--wrap=rdp_emit_set_backend'] if args.hle else []), '-ldl', '-lpthread', '-lm',
                        '-l:libGL.so.1', '-o', str(work / 'next-reference-probe')],
                       env=env, stdout=log, stderr=subprocess.STDOUT, check=True)
    manifest = {'core': 'Mupen64Plus-Next', 'revision': revision, 'url': entry['url'],
                'target': 'native-reference', 'rdp': 'paraLLEl-RDP Vulkan',
                'rsp': 'paraLLEl-RSP', 'cpu': 'Ari64 x86-64',
                'archive': str(archive), 'sha256': digest, 'probe': str(work / 'next-reference-probe'),
                'ps4_validated': False, 'make': args_make,
                'rdp_reference_core_sha256': rdp_reference['core_sha256'] if rdp_reference else None,
                'rsp_ps4_allocator': args.rsp_ps4_allocator,
                'compressed_memory': args.compressed_memory,
                'draw_distance': True, 'hle_graphics': args.hle, 'geometry_fast': args.geometry_fast, 'triangle_batch': args.triangle_batch,
                    'triangle_batch_profile_sha256': (core / 'mupen64plus-video-angrylion/.nps64-triangle-batch-profile').read_text().strip() if args.triangle_batch else None,
                    'geometry_profile_sha256': (core / 'mupen64plus-video-angrylion/.nps64-geometry-profile').read_text().strip() if args.geometry_fast else None,
                    'geometry_sources_sha256': hashlib.sha256(b''.join((core / 'mupen64plus-video-angrylion' / name).read_bytes() for name in ['rdp_emit_frontend.c','rdp_emit_rsp.c','nps64_hle_cbfd_direct.h'])).hexdigest() if args.geometry_fast else None,
                'adaptation': 'renderer readiness query and deferred first coroutine step'}
    (work / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps(manifest, indent=2))


if __name__ == '__main__':
    main()
