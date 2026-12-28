#include "../../port/shared/memlog.h"

void log_frame(void) {
#ifdef BAD_LOG_ARGUMENT
    PSPNativeMemLog("frame=%u", "wrong");
#else
    PSPNativeMemLog("frame=%u", 42u);
#endif
}
