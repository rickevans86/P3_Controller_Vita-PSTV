#ifndef P3_FIRMWARE_H
#define P3_FIRMWARE_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

/* User-mode firmware reporting may be spoofed by HENkaku. This is advisory
 * only: the unchanged kernel payload separately checks firmware and SceBt
 * signatures before it installs any hooks. */
static inline int firmware_warning_needed(int query_result, uint32_t version) {
    return query_result < 0 || version != 0x03650000u;
}
static inline void firmware_message(char *out, size_t size, int result, uint32_t version) {
    if (result < 0)
        snprintf(out,size,"WARNING: Firmware could not be read. Verify actual 3.65.");
    else if (firmware_warning_needed(result,version))
        snprintf(out,size,"WARNING: Reported FW %08X (possibly spoofed). Requires actual 3.65.",
                 (unsigned)version);
    else
        snprintf(out,size,"Reported firmware: 3.65");
}
#endif
