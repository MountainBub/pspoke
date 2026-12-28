"""Check the store dispatch emitted by the SoulSilver Thumb translator."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'port/soulsilver-native-play/maploader'))
import translate2


def translate(address, extra=''):
    body = f"""push {{r4, lr}}
ldr r1, _ptr
str r0, [r1]
strh r0, [r1]
strb r0, [r1]
pop {{r4, pc}}
_ptr: .word {address}
{extra}"""
    return translate2.emit('sample', body)[0]


for extra, dispatch in [('', 'vram_'), ('_io: .word 0x04000064', 'vram_ssio_')]:
    code = translate('0x06840000', extra)
    for width in (8, 16, 32):
        assert f'{dispatch}st{width}(r1,r0)' in code
    assert dispatch + 'st32(sp' not in code

ordinary = translate('0x06000000')
assert 'vram_' not in ordinary and 'st32(r1,r0)' in ordinary
