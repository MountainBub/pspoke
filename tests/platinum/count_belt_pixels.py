#!/usr/bin/env python3
"""Count blue conveyor belt pixels inside the main panel."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from screenshot import png_rgb

width, height, bpp, rows = png_rgb(sys.argv[1])
count = 0
for row in rows:
    for x in range(min(width, 363)):
        red, green, blue = row[x * bpp:x * bpp + 3]
        if blue >= 120 and blue > red + 60 and green > red + 20:
            count += 1
minimum = int(sys.argv[2]) if len(sys.argv) > 2 else 2000
print('teal pixels:', count)
sys.exit(0 if count >= minimum else 1)
