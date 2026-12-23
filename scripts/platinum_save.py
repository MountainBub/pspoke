"""Convert legacy PSP Platinum saves to raw DS saves without overwriting files."""
import argparse
from binascii import crc_hqx
from pathlib import Path
from struct import pack, unpack_from

DS = (0xcf2c, 0x121e4)
PSP = (0xcf40, 0x121ec)


def valid(data, layout, slot, kind):
    start = slot * 0x40000 + (layout[0] if kind else 0)
    end = start + layout[kind] - 20
    size, signature, block, crc = unpack_from('<IIBxH', data, end + 8)
    return (size, signature, block) == (layout[kind], 0x20060623, kind) and crc_hqx(data[start:end], 0xffff) == crc


def convert(data):
    if len(data) != 0x80000:
        raise ValueError('Expected a 512 KiB raw save')
    result = bytearray(data)
    for kind in (0, 1):
        if not any(valid(data, PSP, slot, kind) for slot in (0, 1)):
            raise ValueError('Missing valid legacy PSP block')
    for slot in (0, 1):
        base = slot * 0x40000
        if any(valid(data, DS, slot, k) for k in (0, 1)):
            raise ValueError('Already DS format or mixed layouts')
        result[base:base+sum(PSP)] = b'\xff' * sum(PSP)
        for kind in (0, 1):
            if not valid(data, PSP, slot, kind):
                continue
            start = base + (PSP[0] if kind else 0)
            old = data[start:start+PSP[kind]]
            if kind:
                # Remove alignment before the first boxed Pokemon and tail padding.
                body = old[:4] + old[8:0x121cc] + old[0x121d0:-20]
            else:
                # System timestamps, GameTime and SystemData each had four extra bytes.
                body = old[:52] + old[56:76] + old[80:100] + old[104:0x1660]
                # DaycareMon stride was 240 instead of 236.
                body += old[0x1660:0x174c] + old[0x1750:0x183c] + old[0x1840:-20]
            if len(body) != DS[kind] - 20:
                raise ValueError('Unexpected layout')
            footer = old[-20:-12] + pack('<I', DS[kind]) + old[-8:-2] + pack('<H', crc_hqx(body, 0xffff))
            dest = base + (DS[0] if kind else 0)
            result[dest:dest+DS[kind]] = body + footer
            if not valid(result, DS, slot, kind):
                raise ValueError('Conversion failed validation')
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path)
    args = parser.parse_args()
    converted = convert(args.source.read_bytes())
    with args.destination.open('xb') as output:
        output.write(converted)
