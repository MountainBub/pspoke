"""Synthetic images keep renderer comparison tests independent of game assets."""
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from checkpoint import budgets, compare, main


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def image(path, color, band):
    header = struct.pack(">IIBBBBB", 480, 272, 8, 2, 0, 0, 0)
    pixels = b''.join(b'\0' + (bytes([color if y in band else 0, 0, 0]) * 480) for y in range(272))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
                     chunk(b'IDAT', zlib.compress(pixels)) + chunk(b'IEND', b''))


base = Path(sys.argv[1])
ref = base / 'reference'
ref.mkdir()
name = 'spear-pillar'
a = ref / (name + '.png')
b = base / a.name
image(a, 0, range(272))
image(b, 255, range(150, 272))
assert compare(name, a, b) == 0 and compare('full', a, b) > 0.4
image(b, 8, range(100))
assert compare(name, a, b) == 0
image(b, 9, range(100))
assert compare(name, a, b) > 0.9
log = '[GU-LIST] frame=600 high_water=900 capacity=1024\n'
timing = '[PERF] frames=600 fps=30.00\n[PERF] frames=1200 fps=28.44\n'
assert budgets(log + timing) == ([(900, 1024)], 28.44)
assert budgets('[MEM] gulist_high=120/256') == ([(120, 256)], None)
sys.argv = ['checkpoint.py', str(ref), str(base), name]
report = base / (name + '.log')
report.write_text(log)
assert main() == 1
image(b, 0, range(272))
assert main() == 0
sys.argv += ['--min-fps', '28']
assert main() == 1
report.write_text(log + timing)
assert main() == 0
report.write_text(log.replace('900', '1024') + timing)
assert main() == 1
