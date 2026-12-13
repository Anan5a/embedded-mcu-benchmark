#include "bench.h"

#if defined(BENCH_USE_ARDUINO_MAIN)

#include <Arduino.h>

void setup()
{
    bench_main();
}

void loop()
{
    /* Re-run periodically so a host that attaches late still gets a full
     * sample without needing to reset the board. Scripts stop at the first
     * BENCH_END. */
    delay(15000);
    bench_main();
}

#endif /* BENCH_USE_ARDUINO_MAIN */
