#include "bench.h"
#include "hal.h"

static char *put_str(char *p, const char *s)
{
    while (*s != '\0') {
        *p++ = *s++;
    }
    return p;
}

static char *put_hex64(char *p, uint64_t v)
{
    static const char digits[] = "0123456789abcdef";
    int shift;
    int started = 0;

    for (shift = 60; shift >= 0; shift -= 4) {
        unsigned nib = (unsigned)((v >> shift) & 0xFu);
        if (nib != 0u || started || shift == 0) {
            *p++ = digits[nib];
            started = 1;
        }
    }
    return p;
}

void bench_info(void)
{
    hal_info_t info;
    char uid[24];
    char *p = uid;

    hal_get_info(&info);

    if (info.chip != NULL) {
        bench_config_str("chip", info.chip);
    }
    if (info.sdk != NULL) {
        bench_config_str("sdk", info.sdk);
    }
    if (info.features != NULL) {
        /* Feature lists use commas for readability; keep the transport
         * delimiter-safe by emitting '|' instead. */
        char features[64];
        unsigned i = 0;
        while (info.features[i] != '\0' && i + 1u < sizeof(features)) {
            features[i] = (info.features[i] == ',') ? '|' : info.features[i];
            i++;
        }
        features[i] = '\0';
        bench_config_str("features", features);
    }
    bench_config_u32("chip_rev", info.chip_rev);
    bench_config_u32("flash_bytes", info.flash_bytes);
    bench_config_u32("ram_bytes", info.ram_bytes);
    bench_config_u32("psram_bytes", info.psram_bytes);
    bench_config_u32("heap_free", info.heap_free);

    p = put_str(p, "0x");
    p = put_hex64(p, info.uid);
    *p = '\0';
    bench_config_str("uid", uid);
}
