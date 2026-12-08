#!/usr/bin/env python3
"""Package the isolated Next migration test after a native adapted-RDP run.

Supports the original title after explicit public-mode linking; never publishes.
"""
import argparse
import hashlib
import json
import os
import re
from pathlib import Path
import shutil
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def sfo_fields(data):
    magic, version, keys, values, count = struct.unpack_from('<IIIII', data)
    assert magic == 0x46535000 and 20 + count * 16 <= len(data)
    result = {}
    for i in range(count):
        key, kind, length, capacity, value = struct.unpack_from('<HHIII', data, 20 + i * 16)
        assert length <= capacity and values + value + length <= len(data)
        result[data[keys + key:].split(b'\0', 1)[0]] = data[values + value:values + value + length]
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--work-dir', type=Path, required=True)
    p.add_argument('--native-result', type=Path, required=True)
    p.add_argument('--tennis-result', type=Path, required=True)
    p.add_argument('--reference-stage', type=Path, default=ROOT / 'build/gpu-game-test/stage')
    p.add_argument('--sdk', type=Path, default=ROOT / 'toolchain/OpenOrbis/PS4Toolchain')
    p.add_argument('--reference-work', type=Path, default=ROOT.parent / 'xuperPS4/.ps4-work')
    p.add_argument('--public-release', action='store_true')
    args = p.parse_args()
    result = next(json.loads(line) for line in reversed(args.native_result.read_text().splitlines()) if line.startswith('{'))
    if not result.get('ok') or result['frames_requested'] < 6000 or not result['video_frames'] or not result['audio_nonzero_samples']:
        raise SystemExit('A successful adapted Next Vulkan game run of at least 6000 frames is required')
    build, sdk, reference = args.work_dir.resolve(), args.sdk.resolve(), args.reference_work.resolve()
    manifest = json.loads((build / 'manifest.json').read_text())
    native_manifest = json.loads((args.native_result.parent / 'manifest.json').read_text())
    if not native_manifest.get('geometry_sources_sha256') or native_manifest['geometry_sources_sha256'] != manifest['core'].get('geometry_sources_sha256'):
        raise SystemExit('Native and PS4 generated geometry sources must match exactly')
    if not native_manifest.get('geometry_profile_sha256') or native_manifest['geometry_profile_sha256'] != manifest['core'].get('geometry_profile_sha256'):
        raise SystemExit('Native and PS4 builds must use the identical geometry source profile')
    if not manifest['core'].get('geometry_fast') or not native_manifest.get('geometry_fast') or not result.get('geometry_direct_triangles'):
        raise SystemExit('The exact geometry profile must execute in the native Conker regression')
    if (native_manifest['revision'] != manifest['core']['revision'] or
        native_manifest.get('rdp_reference_core_sha256') != manifest['core']['rdp_reference_core_sha256']):
        raise SystemExit('Native run must use the same Next revision and adapted RDP reference')
    if not native_manifest.get('rsp_ps4_allocator'):
        raise SystemExit('The corrected RSP allocator must pass a native game run before packaging')
    if not native_manifest.get('compressed_memory') or not result.get('rdram_aligned_64k') or not result.get('recovered_startup_failure'):
        raise SystemExit('Aligned compressed RDRAM and failed-startup recovery must pass together')
    if not native_manifest.get('hle_graphics') or not manifest['core'].get('hle_graphics'):
        raise SystemExit('This package requires the tested Next HLE Vulkan route')
    for run in [args.native_result, args.tennis_result]:
        policy_log = run.with_name(run.name.replace('-result.log', '.log'))
        if not policy_log.exists() or '[next-reference] actual_rdp_policy=31 expected=31' not in policy_log.read_text():
            raise SystemExit('Actual Next RDP synchronization/filter policy must pass before packaging')
    tennis = next(json.loads(line) for line in reversed(args.tennis_result.read_text().splitlines()) if line.startswith('{'))
    if not tennis.get('ok') or tennis['frames_requested'] < 1200 or not tennis['audio_nonzero_samples']:
        raise SystemExit('Mario Tennis must pass a real boot and gameplay/intro run')
    if manifest['public_release'] != args.public_release or hashlib.sha256((build / 'nps64.elf').read_bytes()).hexdigest() != manifest['elf_sha256']:
        raise SystemExit('Unexpected ELF or manifest')
    public_version = manifest.get('version', '00.76')
    if not re.fullmatch(r'[0-9]{2}\.[0-9]{2}', public_version):
        raise SystemExit('Invalid public version in manifest')
    stage = build / 'stage'
    if stage.exists():
        raise SystemExit('Stage already exists; inspect it before replacing it')
    shutil.copytree(args.reference_stage, stage, ignore=shutil.ignore_patterns('*.gp4', 'TEST-NOTES.txt'))
    env = dict(os.environ, OO_PS4_TOOLCHAIN=str(sdk), DOTNET_SYSTEM_GLOBALIZATION_INVARIANT='1',
               DOTNET_BUNDLE_EXTRACT_BASE_DIR=str(build / 'pkgtool-runtime'))
    env['LD_LIBRARY_PATH'] = str(reference / 'llvm/usr/lib/x86_64-linux-gnu') + ':' + env.get('LD_LIBRARY_PATH', '')
    tools = sdk / 'bin/linux'
    pkgtool = tools / 'PkgTool.Core'
    with (build / 'package.log').open('w') as log:
        def run(command, cwd=ROOT):
            subprocess.run([str(x) for x in command], cwd=cwd, env=env, stdout=log,
                           stderr=subprocess.STDOUT, check=True)
        run([tools / 'create-fself', '-in=' + str(build / 'nps64.elf'), '-out=' + str(build / 'nps64.oelf'),
             '--eboot', stage / 'eboot.bin', '--paid', '0x3800000000000011'])
        run(['python3', ROOT / 'scripts/check_elf.py', build])
        run(['python3', ROOT / 'scripts/check_gpu_boot.py', build / 'nps64.elf'])
        (stage / 'TEST-NOTES.txt').write_text(
            'NPS64 Next migration test 00.30. Core: Mupen64Plus-Next, Ari64 x86-64, HLE with paraLLEl-RSP fallback.\n'
            'Exact geometry fast paths: guarded triangle specialization, packed CBFD lighting and direct stored-vertex emission.\n'
            'Next RDP boolean values corrected; actual renderer FullSync/VI/native-texture policy checked.\n'
            'Graphics HLE emits host-buffer RDP commands into the validated Vulkan renderer; guest RDRAM is not scratch storage.\n'
            'Strictly identified Mario Tennis VC boot repair applies only to its in-memory cartridge copy.\n'
            'RSP JIT: bounded 64MiB near-ELF arena, independent 16KiB RW/RX pages.\n'
            'Compressed RDRAM stays aligned to 64KiB; failed plugin startup yields safely to the frontend.\n'
            'Vulkan uses the preserved PS4 paraLLEl-RDP implementation and existing resource guards.\n'
            'Live experimental draw-distance profile ported to Next; guarded SM64 USA rev0 coin formations.\n'
            'Hardware validation pending. This is a separate test title, not a public update.\n'
            'ROM directory: /data/NPS64/games. Saves: /data/NPS64/next-test-saves.\n'
            'Settings: /data/NPS64/next-test-settings.cfg. Log: /data/NPS64/next-game-test.log.\n'
            'Prior core save states are not loaded. Feature parity is pending. No ROMs included.\n')
        if args.public_release:
            (stage / 'TEST-NOTES.txt').unlink()
            shutil.copyfile(ROOT / ('docs/RELEASE-' + public_version + '.md'), stage / 'RELEASE-NOTES.txt')
        # Regenerate shipped assets from the current checkout, never from stale staging.
        from PIL import Image
        shutil.copyfile(ROOT / 'assets/font.bin', stage / 'font.bin')
        run(['python3', ROOT / 'scripts/ui_font.py', stage / 'ui-font.bin'])
        run(['python3', ROOT / 'scripts/compile_ui_audio.py', stage / 'insert-cartridge.pcm'])
        run(['python3', ROOT / 'scripts/compile_cheat_database.py', ROOT / 'assets/mupencheat.txt', stage / 'cheats.db'])
        run(['python3', ROOT / 'scripts/compile_cover_roms.py', stage / 'cover-roms.txt'])
        shutil.copyfile(ROOT / 'assets/cover-catalog.txt', stage / 'cover-catalog.txt')
        shutil.copyfile(ROOT / 'docs/CREDITS.md', stage / 'CREDITS.txt')
        with Image.open(ROOT / 'assets/cover-default.png') as source:
            image = source.convert('RGBA'); image.thumbnail((512, 512), Image.Resampling.LANCZOS)
            image.save(stage / 'cover-default.png')
        core = Path(manifest['core']['archive']).parent
        shutil.copyfile(core / 'LICENSE', stage / 'MUPEN64PLUS-NEXT-LICENSE.txt')
        content, title_id, version = 'IV0000-NPSN00064_00-NPS64NEXTTEST000', 'NPSN00064', '00.30'
        if args.public_release:
            content, title_id, version = 'IV0000-NPSX00064_00-NPS64PS400000000', 'NPSX00064', public_version
        assert len(content) == 36
        sfo = stage / 'sce_sys/param.sfo'
        sfo.unlink()
        run([pkgtool, 'sfo_new', sfo])
        values = {'APP_TYPE': ('Integer', 4, '1'), 'APP_VER': ('Utf8', 8, version),
                  'ATTRIBUTE': ('Integer', 4, '0'), 'CATEGORY': ('Utf8', 4, 'gd'),
                  'CONTENT_ID': ('Utf8', 48, content), 'DOWNLOAD_DATA_SIZE': ('Integer', 4, '0'),
                  'SYSTEM_VER': ('Integer', 4, '0'), 'TITLE': ('Utf8', 128, 'NPS64 by lTunix' if args.public_release else 'NPS64 - Mupen64Plus-Next Test'),
                  'TITLE_ID': ('Utf8', 12, title_id), 'VERSION': ('Utf8', 8, version)}
        for key, (kind, size, value) in values.items():
            run([pkgtool, 'sfo_setentry', sfo, key, '--type', kind, '--maxsize', size, '--value', value])
        files = sorted(str(f.relative_to(stage)) for f in stage.rglob('*') if f.is_file() and f.suffix != '.gp4')
        run([tools / 'create-gp4', '-out', 'next.gp4', '--content-id=' + content, '--files', ' '.join(files)], stage)
        out = build / 'packages'
        out.mkdir(exist_ok=True)
        run([pkgtool, 'pkg_build', 'next.gp4', out], stage)
        pkg = out / (('NPS64-by-lTunix-' + public_version + '.pkg') if args.public_release else 'NPS64-Next-Game-Test-00.30.pkg')
        (out / (content + '.pkg')).rename(pkg)
        with (build / 'pkg-validation.log').open('w') as validation:
            subprocess.run([str(pkgtool), 'pkg_validate', '--verbose', str(pkg)], env=env, stdout=validation, check=True)
        checks = [line for line in (build / 'pkg-validation.log').read_text().splitlines() if line.startswith('[')]
        assert len(checks) > 20 and all(line.startswith('[OK]') for line in checks)
        run([pkgtool, 'pkg_extract', pkg, build / 'extracted'])
        for name in files:
            if name not in ['sce_sys/param.sfo', 'sce_sys/icon0.png']:
                assert (stage / name).read_bytes() == (build / 'extracted/uroot' / name).read_bytes(), name
        entries = subprocess.check_output([str(pkgtool), 'pkg_listentries', str(pkg)], env=env, text=True)
        data = pkg.read_bytes()
        for name, expected in [('PARAM_SFO', sfo.read_bytes()), ('ICON0_PNG', (stage / 'sce_sys/icon0.png').read_bytes())]:
            row = next(line.split() for line in entries.splitlines() if line.endswith(' ' + name))
            offset, size = int(row[0], 16), int(row[1], 16)
            actual = data[offset:offset + size]
            if name == 'PARAM_SFO':
                fields = sfo_fields(actual)
                assert all(fields.get(key) == value for key, value in sfo_fields(expected).items()), name
            else:
                assert actual == expected, name
    digest = hashlib.sha256(data).hexdigest()
    pkg.with_suffix('.sha256').write_text(digest + '  ' + pkg.name + '\n')
    manifest.update(package=str(pkg), package_sha256=digest, package_bytes=len(data),
                    title_id=title_id, version=version, native_test=result, tennis_test=tennis)
    (build / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({'package': str(pkg), 'sha256': digest, 'bytes': len(data)}, indent=2))


if __name__ == '__main__':
    main()
