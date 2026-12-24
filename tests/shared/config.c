#include "../../port/shared/config.h"
#include <assert.h>

int main(void) {
    assert(PSPokeReadConfig(NULL, 1).single);
    PSPokeConfig defaults = PSPokeReadConfig(NULL, 0);
#ifdef PSPOKE_FULLDEX
    assert(defaults.single && defaults.wideField);
    assert(defaults.display == 4);
#else
    assert(!defaults.single);
#endif
    FILE *f = tmpfile();
    assert(f);
    fputs("layout=fulldex\r\ndisplay=area\naudio=sas\nadhoc=off\nsharpness=47\n", f);
    rewind(f);
    PSPokeConfig cfg = PSPokeReadConfig(f, 0);
    assert(cfg.single && cfg.wideField && cfg.display == 4);
    assert(!cfg.pcm && !cfg.wireless && cfg.sharpness == 47);
    fseek(f, 0, SEEK_END);
    fputs("layout=dual\n", f);
    rewind(f);
    cfg = PSPokeReadConfig(f, 1);
    assert(!cfg.single && !cfg.wideField);
    fclose(f);
    return 0;
}
