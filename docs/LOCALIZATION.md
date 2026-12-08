# Interface localization

The default is English. The saved numeric language IDs remain compatible with
existing `NPS64CFG6` settings: English 0, Spanish 1, Japanese 2, French 3,
German 4, Portuguese (Brazil) 5. Language changes apply immediately; game ROM
language and the upstream GameShark code names are independent.

`src/i18n_strings.inc` contains Spanish lookup keys followed by English,
Japanese, French, German and Portuguese translations. Keep every translation
and its printf arguments in the same order. `src/i18n.c` provides the native
language names and uses English for invalid language IDs. Unknown strings
(e.g. ROM names) are returned unchanged. Updater status is stored for all six
languages so changing language also updates an existing update notice.

## Fonts and packaging

The UI reads UTF-8 and uses a UIF2 bitmap atlas. The atlas includes every
character in the catalog and language names at four UI sizes plus a compact
font for the PS4 overlay/backend. ASCII lookup retains a direct index; other
characters use a binary search. Missing characters use one question-mark glyph,
not one per UTF-8 byte. Malformed UTF-8 and incomplete atlas files fail safely.

Generate with `python3 scripts/ui_font.py build/stage/ui-font.bin`. The public
asset builder and diagnostic packager generate the same atlas. Host dependencies
are Python 3, Pillow, DejaVu Sans and Noto Sans CJK Regular (JP, collection index
0). On Debian/Ubuntu the font packages are `fonts-dejavu-core` and
`fonts-noto-cjk`. The expected font paths are defined in `scripts/ui_font.py`.
Both package paths include `assets/FONT-LICENSE.txt`; no font library or font
rasterization runs on the console. The generated atlas is approximately 4 MB.

## Validation

Using the project's local build environment:

```sh
bash build/run-local.sh bash scripts/test_settings.sh
bash build/run-local.sh bash scripts/test_frontend_settings.sh
bash build/run-local.sh bash scripts/test_updater.sh
bash build/run-local.sh bash scripts/test_gpu_platform.sh
```

These cover all catalog entries and printf placeholders, invalid/truncated
UTF-8, every catalog glyph, settings migration and persistence, live switching,
local frontend screenshots, updater messages in every locale, and Unicode text
through the mocked PS4 backend with address/undefined-behavior sanitizers.
Screenshots are local validation artifacts, not console performance evidence.

README translations are `README.md`, `README.es.md`, `README.ja.md`,
`README.fr.md`, `README.de.md` and `README.pt.md`. Keep compatibility warnings,
download links and the donation link synchronized. Rebuild their decorative
buttons with `python3 scripts/generate_readme_assets.py`.
