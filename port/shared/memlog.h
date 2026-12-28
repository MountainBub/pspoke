#pragma once

#ifdef __cplusplus
extern "C"
#endif
void PSPNativeMemLog(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
