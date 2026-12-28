"""Exercise the FullDex SDK loop guard without a PSP or ROM."""
from pathlib import Path
import runpy
import os
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
safe_loop = runpy.run_path(str(root / "scripts/fulldex-g2d.py"))["safe_loop"]
guard = safe_loop("if( pAnimCtrl->pCurrent->frames == 0 || pAnimCtrl->pActiveCurrent->frames == 0 )")
program = """
#include <assert.h>
typedef unsigned u32;
typedef struct { unsigned frames; } Frame;
typedef struct { unsigned loopStartFrameIdx, numFrames; Frame *pAnmFrameArray; } NNSG2dAnimSequence;
typedef struct { NNSG2dAnimSequence *pAnimSequence; } Controller;
static int playable(Controller *pAnimCtrl) {
    """ + guard + """
        return 0;
    return 1;
}
int main(void) {
    Frame frames[] = {{6}, {0}, {6}, {0}};
    NNSG2dAnimSequence seq = {0, 4, frames};
    Controller controller = {&seq};
    assert(playable(&controller));
    seq.loopStartFrameIdx = 1;
    assert(playable(&controller));
    frames[2].frames = 0;
    assert(!playable(&controller));
    seq.loopStartFrameIdx = 4;
    assert(!playable(&controller));
    seq.numFrames = seq.loopStartFrameIdx = 0;
    assert(!playable(&controller));
}
"""
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "loop"
    subprocess.run([os.environ.get("CC", "cc"), *sys.argv[1:], "-std=c99", "-Wall", "-Werror", "-x", "c", "-", "-o", binary],
                   input=program, text=True, check=True)
    subprocess.run([binary], check=True)
