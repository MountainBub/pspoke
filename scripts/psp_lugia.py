#!/usr/bin/env python3
"""PSPLink 3.2.1 hardware runs. Launch bridge on Fedora, then status and run.

run uses the staged Build 10 by default. Pass --pbp to transfer a new dev
PRX. Use a fresh PSPLink launch for each run. Collect screenshots in a separate
pass with shot, since USB capture perturbs timings. No automatic console reset.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import time

from check_native_pbp import check

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / '.cache/pspdev/bin'
HOST = ROOT / '.work/psplink-lab/host'
CARD = 'ms0:/SSBenchmark'
MODULE = 'Native SS boot proof'


def shell(command, timeout=8):
    result = subprocess.run([BIN / 'pspsh', '-i', '127.0.0.1', '-n', '-h',
                             '/dev/null', '-e', command], cwd=HOST,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            timeout=timeout, text=True, errors='replace')
    out = result.stdout.strip()
    if result.returncode or re.search(r"Failed to|Couldn't open|Error |Invalid frame", out):
        raise RuntimeError(out or f'{command} failed')
    return out


def fetch(name):
    dest = HOST / f'{time.time_ns()}-{name}'
    shell(f'cp {CARD}/{name} host0:/{dest.name}', 60)
    if not dest.stat().st_size:
        raise RuntimeError(f'Empty transfer for {name}')
    return dest


def upload(pbp, *, require_dev=True):
    info = check(pbp)
    if info['errors'] or info['module'] != MODULE:
        raise ValueError(info)
    data = pbp.read_bytes()
    start, end = struct.unpack_from('<II', data, 32)
    prx = data[start:end]
    if require_dev and (b"input-replay.txt" not in prx or b"[FRAME-WINDOW]" not in prx):
        raise ValueError('Expected a dev build with replay and frame logging')
    name = ("dev-" if require_dev else "game-") + hashlib.sha256(prx).hexdigest()[:16] + '.prx'
    with (HOST / name).open('wb') as f:
        f.write(prx)
    shell(f'cp host0:/{name} {CARD}/{name}', 60)
    if fetch(name).read_bytes() != prx:
        raise RuntimeError('PRX round trip failed')
    return name


def launch(pbp):
    modules = shell('modlist')
    if '<Module List' not in modules or MODULE in modules:
        raise RuntimeError('Start a fresh PSPLink session before launching')
    shell(f'cd {CARD}')
    if CARD.lower() not in {line.strip().lower().rstrip('/') for line in shell('pwd').splitlines()}:
        raise RuntimeError('Unexpected PSP working directory')
    files = shell('ls').lower()
    for name in ('SoulSilver.nds', 'SoulSilver.native.sav', 'pspoke.cfg', 'input-replay.txt'):
        if name.lower() not in files:
            raise RuntimeError(f'Missing {name}')
    for fixture in ('pspoke.cfg', 'input-replay.txt'):
        if fetch(fixture).read_bytes() != (HOST.parent / 'SSBenchmark' / fixture).read_bytes():
            raise RuntimeError(f'Benchmark fixture changed on PSP: {fixture}')
    name = upload(pbp) if pbp else 'lugia10.prx'
    out = shell(f'ldstart {CARD}/{name}', 30)
    print(out, flush=True)
    if 'Load/Start' not in out:
        raise RuntimeError('Launch unconfirmed')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['bridge', 'status', 'run', 'shot', 'log'])
    parser.add_argument('--pbp', type=Path)
    parser.add_argument('--seconds', type=int, default=70, help='quiet period before collecting log')
    args = parser.parse_args()
    HOST.mkdir(parents=True, exist_ok=True)
    if args.action == 'bridge':
        os.chdir(HOST)
        os.execl(BIN / 'usbhostfs_pc', 'usbhostfs_pc')
    version = shell('ver')
    if 'PSPLink v' not in version:
        raise RuntimeError(f'No PSPLink response. {version}')
    print(version, flush=True)
    if args.action == 'status':
        print(shell('pspver'), shell('meminfo 2'), shell(f'ls {CARD}'), sep='\n')
    elif args.action == 'shot':
        image = HOST / f'{time.time_ns()}.bmp'
        shell(f'scrshot host0:/{image.name}')
        if image.read_bytes()[:2] != b'BM':
            raise RuntimeError('Invalid screenshot')
        print(image)
    else:
        if args.action == 'run':
            launch(args.pbp)
            time.sleep(args.seconds)
        log = fetch('native-memlog.txt')
        print(log)
        for line in log.read_text(errors='replace').splitlines():
            if line.startswith(('[FRAME-WINDOW]', '[PERF]', '[FullDex]', '[FATAL]', '[SS-INPUT]')):
                print(line)


if __name__ == '__main__':
    try:
        main()
    except subprocess.TimeoutExpired:
        raise SystemExit('PSPLink timed out. Check the USB bridge, device permissions and PSP screen.')
    except (OSError, RuntimeError, ValueError) as exc:
        raise SystemExit(str(exc))
