#!/usr/bin/env python3
"""Isolated PSPLink runs. Each launch needs a fresh session and unused directory.

Example from the repository root:
  python3 -B scripts/psp_primo.py trial1 run --pbp .work/ss-primo/dev/EBOOT.PBP
  python3 -B scripts/psp_primo.py trial1 shot
  python3 -B scripts/psp_primo.py trial1 dump

Omit --replay for physical input. Use --replay .work/ss-primo/Fixed.txt
for Primo. The ROM is copied on-card from the isolated Lugia benchmark.
"""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import time

import psp_lugia as link

WORK = link.ROOT / '.work/ss-primo'
BENCHMARK = link.CARD


def run(args):
    if link.MODULE in link.shell('modlist'):
        raise RuntimeError('Start a fresh PSPLink session')
    fixtures = {'SoulSilver.native.sav': args.save, 'pspoke.cfg': args.config}
    if args.replay:
        fixtures['input-replay.txt'] = args.replay
    if args.save.stat().st_size != 512 * 1024:
        raise ValueError('Expected a 512 KiB SoulSilver save')
    for src in fixtures.values():
        if not src.is_file():
            raise FileNotFoundError(src)
    if link.CARD[5:].lower() in link.shell('ls ms0:/').lower():
        raise RuntimeError('Choose an unused run name to protect existing files')
    link.shell('mkdir ' + link.CARD)
    link.shell(f'cp {BENCHMARK}/SoulSilver.nds {link.CARD}/SoulSilver.nds', 600)
    if not re.search(r'\b134217728\b.*SoulSilver\.nds', link.shell('ls ' + link.CARD), re.I):
        raise RuntimeError('Incomplete ROM copy')
    for name, src in fixtures.items():
        staged = link.HOST / f'{time.time_ns()}-{name}'
        shutil.copyfile(src, staged)
        link.shell(f'cp host0:/{staged.name} {link.CARD}/{name}', 60)
        if link.fetch(name).read_bytes() != src.read_bytes():
            raise RuntimeError(f'Transfer mismatch for {name}')
    prx = link.upload(args.pbp, require_dev=False)
    link.shell('cd ' + link.CARD)
    if link.CARD.lower() not in {s.strip().lower().rstrip('/') for s in link.shell('pwd').splitlines()}:
        raise RuntimeError('Unexpected PSP directory')
    print(link.shell('meminfo 2'))
    print(link.shell(f'ldstart {link.CARD}/{prx}', 30))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name', help='Alphanumeric suffix for ms0:/SSPrimo')
    actions = parser.add_subparsers(dest='action', required=True)
    launch = actions.add_parser('run')
    launch.add_argument('--pbp', type=Path, required=True)
    launch.add_argument('--save', type=Path, default=WORK / 'yes/runs/fixture.sav')
    launch.add_argument('--config', type=Path, default=WORK / 'yes/pspoke.cfg')
    launch.add_argument('--replay', type=Path)
    actions.add_parser('shot')
    actions.add_parser('dump')
    args = parser.parse_args()
    if not re.fullmatch('[a-zA-Z0-9_-]{1,32}', args.name):
        parser.error('Use a short directory suffix')
    link.CARD = 'ms0:/SSPrimo' + args.name
    link.HOST.mkdir(parents=True, exist_ok=True)
    if 'PSPLink v' not in link.shell('ver'):
        raise RuntimeError('PSPLink unavailable')
    if args.action == 'run':
        run(args)
        return
    dest = WORK / ('hw-' + args.name) / str(time.time_ns())
    dest.mkdir(parents=True)
    print(dest)
    if args.action == 'shot':
        path = link.HOST / (dest.name + '.bmp')
        link.shell('scrshot host0:/' + path.name)
        shutil.copyfile(path, dest / 'screen.bmp')
        return
    for cmd in ['exlist', 'exprint', 'thlist', 'modlist', 'meminfo 2']:
        try:
            output = link.shell(cmd)
            (dest / (cmd + '.txt')).write_text(output)
            if cmd == 'exprint':
                print(output)
        except (RuntimeError, subprocess.TimeoutExpired) as error:
            print(cmd, error)
    shutil.copyfile(link.fetch('native-memlog.txt'), dest / 'native-memlog.txt')


if __name__ == '__main__':
    main()
