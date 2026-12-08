#!/usr/bin/env python3
"""Link an isolated Next PS4 frontend against the adapted reference core.

Public mode retains the original application identity and persistent paths.
Use only after validating the exact core on hardware; this command never publishes.
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core-work', type=Path, required=True)
    parser.add_argument('--work-dir', type=Path, required=True)
    parser.add_argument('--sdk', type=Path, default=ROOT / 'toolchain/OpenOrbis/PS4Toolchain')
    parser.add_argument('--reference-work', type=Path, default=ROOT.parent / 'xuperPS4/.ps4-work')
    parser.add_argument('--public-release', action='store_true', help='Link the validated core with public saves and updater')
    args = parser.parse_args()
    core_work, build = args.core_work.resolve(), args.work_dir.resolve()
    manifest = json.loads((core_work / 'manifest.json').read_text())
    archive = Path(manifest['archive'])
    if manifest['target'] != 'ps4-core-compile-only' or not manifest.get('rdp_reference_core_sha256'):
        raise SystemExit('Use the PS4 Next core with the preserved 00.75 RDP implementation')
    if hashlib.sha256(archive.read_bytes()).hexdigest() != manifest['sha256']:
        raise SystemExit('Next core archive changed after validation')
    core = archive.parent
    sdk, reference = args.sdk.resolve(), args.reference_work.resolve()
    build.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, OO_PS4_TOOLCHAIN=str(sdk))
    env['LD_LIBRARY_PATH'] = str(reference / 'llvm/usr/lib/x86_64-linux-gnu') + ':' + env.get('LD_LIBRARY_PATH', '')
    gpu = reference / 'gpu'
    probe = ROOT / 'build/compute-probe-ps4'
    tested = json.loads((probe / 'manifest.json').read_text())
    for filename, digest in tested['library_members'].items():
        if hashlib.sha256(Path(filename).read_bytes()).hexdigest() != digest:
            raise SystemExit('Tested GPU library changed: ' + filename)
    libraries = [Path(p) for p in json.loads((gpu / 'libraries.json').read_text())]
    libraries = [probe / 'libamd_common.a' if p.name == 'libamd_common.a' else p for p in libraries]
    version = re.search(r'^#define NPS64_VERSION "([0-9]{2}\.[0-9]{2})"$',
                        (ROOT / 'src/version.h').read_text(), re.M).group(1)
    flags = ['-DNPS64_CORE_NEXT', '-DNPS64_VULKAN_UI', '-DNPS64_GPU', '-DNPS64_GPU_GAME_TEST',
             '-DNPS64_GPU_PRESENT_TEST', '-DNPS64_AUDIO_BUFFER_TEST', '-DNPS64_AUDIO_CLEAN_TEST',
             '-DNPS64_IMAGE_SMOOTH_TEST', '-DNPS64_INTERNAL_2X_TEST', '-DNPS64_GPU_BORROW_TEST',
             '-DNPS64_AUDIO_DIRECT_TEST', '-DNPS64_AUDIO_RECOVERY_TEST', '-DNPS64_HD_UI',
             '-DNPS64_THREAD_PLACEMENT',
             '-DNPS64_UI_VERSION="Next 00.30"', '-std=c11', '-O3', '-march=btver2', '-mtune=btver2',
             '-Wall', '-Wextra', '-Werror', '-I' + str(ROOT / 'src'),
             '-I' + str(core / 'libretro-common/include'), '-I' + str(core / 'mupen64plus-core/src/api'),
             '-I' + str(core / 'mupen64plus-video-paraLLEl/parallel-rdp/vulkan-headers/include')]
    if args.public_release:
        flags += ['-DNPS64_PUBLIC_RELEASE', '-DNPS64_UPDATES']
        flags = [f for f in flags if not f.startswith('-DNPS64_UI_VERSION=')]
        flags += ['-DNPS64_UI_VERSION="' + version + '"']
    if manifest.get('hle_graphics'):
        flags += ['-DNPS64_NEXT_HLE']
    if manifest.get('geometry_fast'):
        flags += ['-DNPS64_NEXT_GEOMETRY_FAST']
    units = ['ui_gpu', 'ps4_thread_roles', 'cheats', 'i18n', 'settings', 'library_ui', 'covers', 'cover_match',
             'update_http_ps4', 'frontend', 'gpu_presenter', 'gpu_vulkan', 'gpu_pipeline_guard',
             'gpu_compile_worker', 'gpu_api_trace', 'gpu_cache_store', 'gpu_recipes',
             'gpu_crashlog', 'sha256', 'gpu_boot', 'platform_ps4', 'storage', 'runtime_ps4', 'log']
    if args.public_release:
        units += ['updater', 'update_feed']
    objects = []
    # OpenOrbis create-fself attempts to import undefined weak symbols too.
    # These hooks belong to the old HLE core and are intentionally absent in
    # Next. Resolve their addresses to NULL, preserving the frontend's normal
    # feature checks instead of supplying fake successful implementations.
    absent_hooks = ['nps64_core_game_profile', 'nps64_draw_distance_set',
                    'nps64_draw_distance_update', 'nps64_hle_cpu_perf_take', 'nps64_hle_detail_take',
                    'nps64_hle_stream_fallback_take', 'nps64_parallel_perf_take',
                    'nps64_parallel_stage_log']
    if manifest.get('draw_distance'):
        absent_hooks = [name for name in absent_hooks if name not in ['nps64_draw_distance_set', 'nps64_draw_distance_update']]
    if args.public_release and not manifest.get('draw_distance'):
        raise SystemExit('Public Next requires the ported draw-distance hooks')
    if manifest.get('hle_graphics'):
        absent_hooks = [name for name in absent_hooks if name not in ['nps64_hle_cpu_perf_take', 'nps64_hle_stream_fallback_take']]
    with (build / 'build.log').open('w') as log:
        def run(command):
            subprocess.run([str(x) for x in command], cwd=ROOT, env=env, stdout=log,
                           stderr=subprocess.STDOUT, check=True)
        for unit in units:
            obj = build / (unit + '.o')
            extra = ['-DNPS64_LOG_ASYNC'] if unit == 'log' else []
            if unit == 'frontend': extra += ['-mssse3']
            if unit == 'covers': extra += ['-Wno-unused-function']
            run([core_work / 'cc', *flags, *extra, '-c', ROOT / ('src/' + unit + '.c'), '-o', obj])
            objects.append(obj)
        for unit, extra in [('ps4_malloc', ['-DNPS64_GPU', '-DNPS64_GPU_GAME_TEST']), ('ps4_dlmalloc', [])]:
            obj = build / (unit + '.o')
            run([core_work / 'cc', *extra, '-O2', '-c', ROOT / ('src/third_party/' + unit + '.c'), '-o', obj])
            objects.append(obj)
        run([reference / 'llvm/usr/bin/ld.lld-18', '-m', 'elf_x86_64', '-pie', '-z', 'max-page-size=0x4000',
             '--script', ROOT / 'scripts/ps4-gpu-link.x', '--eh-frame-hdr', '--wrap=pthread_once', '--wrap=mprotect',
             *['--defsym=' + name + '=0' for name in absent_hooks],
             '-L' + str(sdk / 'lib'), sdk / 'lib/crt1.o', *objects, '--start-group', archive,
             '--whole-archive', *libraries, '--no-whole-archive', '-lc++', '-lc++abi', '-lunwind', '-lc', '-lm',
             '-lkernel', '-lSceLibcInternal', '-lSceGnmDriver', '-lSceVideoOut', '-lScePad', '-lSceUserService',
             '-lSceAudioOut', '-lSceNet', '-lSceSsl', '-lSceHttp', '-lSceSystemService', '-lSceSysmodule',
             '--end-group', '-o', build / 'nps64.elf'])
        run(['python3', ROOT / 'scripts/check_gpu_boot.py', build / 'nps64.elf'])
    result = {'core': manifest, 'elf': str(build / 'nps64.elf'),
              'elf_sha256': hashlib.sha256((build / 'nps64.elf').read_bytes()).hexdigest(),
              'version': version if args.public_release else '00.30',
              'hardware_validated': False, 'save_directory': '/data/NPS64/saves' if args.public_release else '/data/NPS64/next-test-saves',
              'log': '/data/NPS64/nps64.log' if args.public_release else '/data/NPS64/next-game-test.log', 'updater_enabled': args.public_release,
              'feature_validation': 'user-confirmed PS4 core; public package integration checked separately' if args.public_release else 'pending', 'public_release': args.public_release}
    (build / 'manifest.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
