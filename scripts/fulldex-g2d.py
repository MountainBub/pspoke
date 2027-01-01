"""Build FullDex's G2D loaders with bounded resource cleanup scans."""
from pathlib import Path
import subprocess
import sys


def bounded(source, table, limit):
    # Preserve slot order and the SDK's first-match rule, even for holes.
    # The registration search retains the original capacity.
    def insert_once(key, replacement):
        nonlocal source
        if source.count(key) != 1:
            raise ValueError(f"Unexpected SDK loader layout: {key}")
        source = source.replace(key, replacement)

    declaration = f"{table}[{limit}] = {{0}};"
    insert_once(declaration, declaration + "\nstatic int liveEnd;")
    insert_once(f"{table}[i].origAddr = pp",
                f"if (liveEnd <= i) liveEnd = i + 1;\n            {table}[i].origAddr = pp")
    loop = f"for(int i=0; i < {limit}; i++)"
    if source.count(loop) != 2:
        raise ValueError(f"Unexpected SDK loader loops: {table}")
    prefix, suffix = source.rsplit(loop, 1)
    source = prefix + "for(int i=0; i < liveEnd; i++)" + suffix
    clear = f"{table}[i].origAddr = NULL;"
    insert_once(clear, clear + f"\n            while (liveEnd && !{table}[liveEnd - 1].origAddr) --liveEnd;")
    return source


def safe_loop(source):
    # MoveNext_ has already stepped outside the sequence here. Check the
    # playable range for a zero-duration cycle before Reset recursively ticks.
    old = "if( pAnimCtrl->pCurrent->frames == 0 || pAnimCtrl->pActiveCurrent->frames == 0 )"
    if source.count(old) != 1:
        raise ValueError("Unexpected SDK animation loop guard")
    return source.replace(old, """const NNSG2dAnimSequence *seq = pAnimCtrl->pAnimSequence;
    u32 index = seq->loopStartFrameIdx;
    while (index < seq->numFrames && !seq->pAnmFrameArray[index].frames)
        ++index;
    if (index >= seq->numFrames)""")


def build(tree, *, loaders_only=False):
    config = tree / 'native-sdk-probe/compile.py'
    ns = {'__file__': str(config)}
    exec(config.read_text().split('entries=[]')[0], ns)
    folder = tree / 'native-probe/libntrsystem/libraries/g2d/src/load'
    out = tree / 'native-audio-app'
    if not loaders_only:
        controller = folder.parent / 'g2d_Animation.c'
        generated = out / 'fulldex_Animation.c'
        generated.write_text(safe_loop(controller.read_text()))
        subprocess.run(['psp-gcc', *ns['flags'], '-I', str(controller.parent), '-c', str(generated),
                        '-o', str(generated.with_suffix('.o'))], cwd=controller.parent, check=True)
    for kind, table, limit in [
        ('NAN', 's_allocatedAnimBanksTbl', 'NAN_ALLOCATED_ANIM_BANKS_MAX'),
        ('NOB', 's_allocatedCellBanksTbl', 'NOB_ALLOCATED_CELL_BANKS_MAX'),
        ('NCG', 's_allocatedCharDataTbl', 'NCG_ALLOCATED_CHAR_DATA_MAX'),
    ]:
        source = (folder / f'g2d_{kind}_load.c').read_text()
        generated = out / f'fulldex_{kind}.c'
        generated.write_text(bounded(source, table, limit))
        subprocess.run(['psp-gcc', *ns['flags'], '-I', str(folder), '-c', str(generated),
                        '-o', str(generated.with_suffix('.o'))], cwd=folder, check=True)


if __name__ == '__main__':
    build(Path(sys.argv[1]).resolve(), loaders_only='--loaders-only' in sys.argv[2:])
