#!/usr/bin/env python3
"""Compare a local reference with a replay. Do not store game images in Git."""
import argparse
import re
from pathlib import Path
from screenshot import png_rgb

# PPSSPP can include 32 padding columns after the 480 visible pixels.
# Compare the effect itself
# so an otherwise identical background cannot hide a missing portal.
REGIONS = {
    'spear-pillar': (195, 0, 330, 106),
    'floaroma-gate': (150, 108, 337, 205),
    'dowsing': (52, 25, 295, 248),
}


def compare(name, reference, actual):
    w, h, step, rows = png_rgb(reference)
    aw, ah, astep, other = png_rgb(actual)
    if (w, h) != (aw, ah) or (w not in (480, 512) or h != 272):
        raise ValueError(f"{name}: incompatible screenshot dimensions")
    x0, y0, x1, y1 = REGIONS.get(name, (0, 0, 480, h))
    changed = 0
    for y in range(y0, y1):
        a, b = rows[y], other[y]
        for x in range(x0, x1):
            if any(abs(a[x * step + c] - b[x * astep + c]) > 8 for c in range(3)):
                changed += 1
    return changed / ((x1 - x0) * (y1 - y0))


def budgets(log):
    # A PERF line averages 600 frames. It cannot establish worst-frame latency.
    lists = re.findall(r'\[GU-LIST\] frame=\d+ high_water=(\d+) capacity=(\d+)', log)
    lists += re.findall(r'gulist_high=(\d+)/(\d+)', log)
    fps = [float(v) for v in re.findall(r'\[PERF\] frames=\d+ fps=([0-9.]+)', log)]
    return [(int(used), int(cap)) for used, cap in lists], min(fps, default=None)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('results', type=Path)
    parser.add_argument('names', nargs='+')
    parser.add_argument('--max-change', type=float, default=0.01)
    parser.add_argument('--min-fps', type=float, help='Require DEV timing samples from a physical PSP')
    args = parser.parse_args()
    if not 0 <= args.max_change <= 1:
        parser.error('--max-change must be a fraction between 0 and 1')
    failed = False
    for name in args.names:
        png = name + '.png'
        ref = args.reference / png
        actual = args.results / png
        if ref.samefile(actual):
            parser.error('Reference and result must be separate files')
        delta = compare(name, ref, actual)
        lists, fps = budgets((args.results / (name + '.log')).read_text(errors='replace'))
        ok = delta <= args.max_change and bool(lists) and all(u < c for u, c in lists)
        if args.min_fps is not None:
            ok = ok and fps is not None and fps >= args.min_fps
        print('PASS' if ok else 'FAIL', name, f'changed={delta:.3%}',
              'GU peak (bytes)=', max((u for u, _ in lists), default=None), 'lowest window fps=', fps)
        failed |= not ok
    return int(failed)


if __name__ == '__main__':
    raise SystemExit(main())
