"""Build the UTF-8 UI atlas from the complete translation catalog (Pillow)."""
import json
import os
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
ROOT = Path(__file__).resolve().parents[1]
LATIN = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
JAPANESE = '/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc'


def build_font(destination):
    rows = [json.loads('[' + line[1:-2] + ']') for line in
            (ROOT / 'src/i18n_strings.inc').read_text().splitlines() if line.startswith('{')]
    chars = set(range(32, 128))
    for row in rows:
        for text in row:
            chars.update(map(ord, text))
    chars.update(map(ord, 'EnglishEspañol日本語FrançaisDeutschPortuguês'))
    # DejaVu covers Latin accents; Noto Sans CJK JP provides Japanese glyphs.
    faces = {size: (ImageFont.truetype(LATIN, size),
                   ImageFont.truetype(JAPANESE, size, index=0)) for size in (14, 16, 22, 32, 44)}
    data = bytearray(b'UIF2' + struct.pack('<I', len(chars)))
    for code in sorted(chars):
        data.extend(struct.pack('<I', code))
        char = chr(code)
        for size in (16, 22, 32, 44, 14):
            face = faces[size][code >= 0x3000]
            small = size == 14
            width, height = (16, 16) if small else (48, 56)
            glyph = Image.new('L', (width, height))
            # Ascender-relative positioning keeps kana, kanji and Latin aligned.
            baseline = 13 if small else round(size * .98)
            ImageDraw.Draw(glyph).text((0, baseline), char, font=face, anchor='ls', fill=255)
            data.append(min(width, max(1, round(face.getlength(char)))))
            data.extend(glyph.tobytes())
    destination = Path(destination)
    destination.parent.mkdir(parents=True, exist_ok=True)
    temporary = destination.with_name(destination.name + f'.{os.getpid()}.tmp')
    try:
        temporary.write_bytes(data)
        temporary.replace(destination)
    finally:
        temporary.unlink(missing_ok=True)
    print(f'UIF2: {len(chars)} glyphs, {len(data)} bytes -> {destination}')


if __name__ == '__main__':
    import sys
    build_font(sys.argv[1])
