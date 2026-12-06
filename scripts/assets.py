from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

root = Path(__file__).resolve().parents[1]
stage = root / 'build/stage'
(stage / 'sce_sys').mkdir(parents=True, exist_ok=True)
font_path = '/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf'
font = ImageFont.truetype(font_path, 14)
data = bytearray()
for code in range(128):
    im = Image.new('L', (8, 16))
    ImageDraw.Draw(im).text((0, -1), chr(code) if code >= 32 else ' ', font=font, fill=255)
    data.extend(im.tobytes())
(root / 'assets/font.bin').write_bytes(data)
# Package the supplied artwork, trimming only its empty outer margins.
logo = Image.open(root / 'icon.jpeg').convert('RGBA')
bounds = logo.convert('RGB').getbbox()
if bounds:
    logo = logo.crop(bounds)
logo.thumbnail((480, 480), Image.LANCZOS)
icon = Image.new('RGBA', (512, 512), (0, 0, 0, 255))
icon.alpha_composite(logo, ((512-logo.width)//2, (512-logo.height)//2))
icon.convert('RGB').save(stage / 'sce_sys/icon0.png')

# Unicode UI atlas shared with the in-game diagnostics.
from ui_font import build_font
build_font(stage/'ui-font.bin')
(stage/'cover-catalog.txt').write_bytes((root/'assets/cover-catalog.txt').read_bytes())

import subprocess
subprocess.run(['python3',str(root/'scripts/compile_ui_audio.py'),str(stage/'insert-cartridge.pcm')],check=True)
subprocess.run(['python3',str(root/'scripts/compile_cover_roms.py'),str(stage/'cover-roms.txt')],check=True)
