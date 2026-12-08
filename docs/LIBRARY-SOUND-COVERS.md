# Cartridge sound and regional cover recovery

This local change builds on the Vulkan library accepted in 00.73.

## Insertion sound

The supplied original is `assets/audio/insert-cartridge.mp3` (moved from the
project root). `scripts/compile_ui_audio.py` decodes it at build time to stereo
48 kHz signed 16-bit PCM. About 250 ms of leading silence and trailing silence
are removed, retaining a 2 ms margin and a short boundary fade. The packaged
clip is about 0.42 seconds long. The original MP3 remains unchanged.

The PS4 backend preloads `insert-cartridge.pcm` before its AudioOut thread
starts. A one-shot request fires at the existing insertion-complete time,
1.25 seconds into the 2.8-second animation. It does not fire on initial
selection, repeat every frame, or delay the animation/ROM startup. Cancellation
or ROM startup stops the effect. The consumer applies a short cancellation
fade and saturates additions. Absent or malformed audio assets disable the
effect without preventing startup.

`ui_audio.h` keeps all playback cursor state on the existing audio consumer;
the main thread only publishes play/cancel requests. It bypasses the N64 FIFO,
prefill, resampler and underrun recovery. With no effect active, the game PCM is
left byte-for-byte unchanged. No MP3 decoder or file IO runs during insertion.

## Regional cover selection

The user chose cover art by each ROM's region/language, independently of the
interface language. `assets/cover-catalog.txt` now lists 1,115 available PNGs,
including Japanese, European country-specific and Brazilian editions. The
upstream repository/tree are recorded in `assets/cover-catalog-source.json`.
The snapshot is packaged; ordinary builds never fetch a new online catalog.

Selection recognizes full and legacy country tags (Japan/J, France/F,
Germany/G/D, Spain/S, Italy/I, Brazil/B, Europe/E, USA/U, combined regions and
other supported countries), plus language tags such as En/Fr/De/Es/Ja/Pt.
Exact country precedes broader region, then the available fallback edition.
A small explicit alias table links known localized titles, such as Mario
Story/Paper Mario and Biohazard 2/Resident Evil 2. There is no fuzzy cross-title
matching. Empty/unknown Japanese strings must not match the first catalog item.
UTF-8 filenames are preserved in `rom_info` and in cache/manual-cover keys.

The independent `assets/cover-roms.txt` index contains 555 CRC1/CRC2/country
identities derived from the already bundled GPL Mupen64Plus game metadata.
Rebuild with `scripts/compile_cover_roms.py`. It contains no cheat codes and
does not activate cheats. The local cover worker can read the 64-byte ROM
header to recognize known identities even after a ROM has been renamed or its
frontend key has become a content hash. Byte-swapped ROM headers are normalized
by `rom_info`. Where the index cannot identify an available cover, ordinary
filename matching remains the fallback. This index is supplementary, not a
complete database of all ROMs or translated hacks.

Manual `<ROM basename>.png` files always take precedence. Downloaded hash PNGs
have a `.source` sidecar naming the selected catalog image. Legacy or mismatched
automatic images remain visible while a background refresh corrects the
edition. A failed refresh retains the previous image; it never deletes manual
covers or blocks local cover loading. The thumbnail server is tried first;
the same image in the upstream GitHub repository is the fallback when needed.
If no artwork exists, the standard default cartridge remains available.

## Validation

- `scripts/test_ui_audio.sh`: short-clip playback, one-shot/restart/cancellation,
  saturation and exact unchanged idle/game PCM.
- `scripts/test_gpu_platform.sh`: preload and real AudioOut-worker effect output
  in the mocked PS4 backend, plus its previous audio/video lifecycle checks.
- `scripts/test_frontend_settings.sh`: exactly one insertion sound per completed
  launch, none on an early cancellation, correct timing and existing behavior.
- `scripts/test_covers.sh`: regional/language choices, Unicode and unknown names,
  exact header matching, renamed Japanese ROM after content hashing, manual
  priority, legacy regional refresh, offline preservation and previous cache
  concurrency checks.
- `tests/test_storage.c`: UTF-8 filename preservation and unchanged ROM/save
  identity behavior.

The user accepted candidate 00.74 on PS4 after testing. The local validations
above cover the individual timing, matching and fallback cases. No public
release has been authorized.
