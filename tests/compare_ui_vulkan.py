"""Check GPU rasterization against the retained CPU reference, then retain PNGs."""
from pathlib import Path
from PIL import Image, ImageChops
root = Path('build/ui-vulkan')
count = 0
for path in sorted(root.glob('cpu-*.ppm')):
    other = path.with_name(path.name.replace('cpu-', 'gpu-'))
    cpu, gpu = Image.open(path), Image.open(other)
    diff = ImageChops.difference(cpu, gpu)
    histogram = diff.histogram()
    mean = sum((i % 256) * value for i, value in enumerate(histogram)) / (1280 * 720 * 3)
    r, g, b = diff.split()
    maximum = ImageChops.lighter(ImageChops.lighter(r, g), b)
    changed = sum(value for i, value in enumerate(maximum.histogram()) if i > 3)
    # Perspective interpolation can round differently at a few edge pixels.
    # Text, color channels, alpha ordering and launch must remain recognizable.
    assert mean < .03 and changed < 1000, (path, mean, changed)
    if 'language-' in path.stem or 'modal' in path.stem:
        assert changed == 0, (path, changed)
    if 'launch-6' in path.stem:
        assert diff.getbbox() is None
        assert gpu.getextrema() == ((0, 0), (0, 0), (0, 0))
    cpu.save(path.with_suffix('.png'))
    gpu.save(other.with_suffix('.png'))
    path.unlink()
    other.unlink()
    print(f'PASS {path.stem}: mean channel difference={mean:.5f}; pixels differing >3={changed}')
    count += 1
assert count == 18, count
