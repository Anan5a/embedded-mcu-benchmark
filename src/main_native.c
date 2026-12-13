#include "bench.h"
#include "hal.h"

#if defined(BENCH_USE_NATIVE_MAIN)

#if defined(USE_ESPIDF)
/* ESP-IDF entry point. The benchmark suite runs in its own task so the
 * default main-task stack size is not a constraint. */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static void bench_task(void *arg)
{
    (void)arg;
    bench_main();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void app_main(void)
{
    xTaskCreate(bench_task, "bench", 8192, NULL, 5, NULL);
}
#else
int main(void)
{
    bench_main();
    for (;;) {
    }
}
#endif

#endif /* BENCH_USE_NATIVE_MAIN */
