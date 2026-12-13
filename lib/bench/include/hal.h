#ifndef MCU_BENCH_HAL_H
#define MCU_BENCH_HAL_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Called once before any benchmark. Initializes clocks, console and the
 * benchmark GPIO if the backend needs it. */
void bench_hal_init(void);

/* Blocking console write. Must not buffer across calls. */
void hal_print(const char *s);

/* Microsecond timebase, free-running, wrap-safe for unsigned differences. */
uint32_t hal_micros(void);

/* Effective CPU/core clock in Hz (0 if unknown). */
uint32_t hal_cpu_hz(void);

/* Short architecture name used in the report header. */
const char *hal_arch_name(void);

/* Number of CPU cores available to run benchmark workers. */
uint8_t hal_cpu_cores(void);

typedef void (*bench_worker_fn)(void *arg);

/* Run worker(args[i]) concurrently on `cores` cores and return when all
 * workers finished. args[0] runs on the calling core. */
bool hal_parallel_run(bench_worker_fn worker, void *const *args,
                      uint8_t cores);

/* Device inventory, filled at startup. String pointers must stay valid. */
typedef struct {
    const char *chip;      /* silicon name, e.g. "esp32-s3" */
    const char *sdk;       /* SDK/Arduino core version */
    const char *features;  /* notable hw: "wifi,ble,fpu,dsp,usb,..." */
    uint32_t chip_rev;
    uint32_t flash_bytes;
    uint32_t ram_bytes;
    uint32_t psram_bytes;
    uint32_t heap_free;
    uint64_t uid;          /* 0 when unavailable */
} hal_info_t;

void hal_get_info(hal_info_t *info);

/* ADC: read the benchmark pin at 12-bit where supported. */
bool hal_adc_init(uint8_t pin);
uint16_t hal_adc_read(void);

/* DAC: 8-bit writes scaled to the hardware resolution where needed. */
bool hal_dac_init(uint8_t pin);
void hal_dac_write(uint8_t value);

/* PWM (LEDC on ESP). One fixed channel; duty range 0..(2^bits - 1). */
bool hal_pwm_init(uint8_t pin, uint32_t freq_hz, uint8_t bits);
void hal_pwm_write(uint32_t duty);
uint32_t hal_pwm_max_freq(uint8_t pin, uint8_t bits);

/* Benchmark GPIO. Native backends use the board's compile-time port/pin;
 * Arduino backends use BENCH_GPIO_PIN. */
uint8_t hal_gpio_default_pin(void);
void hal_gpio_init_output(uint8_t pin);
void hal_gpio_write(uint8_t pin, uint8_t level);

/* Cheapest register-level GPIO toggle available on the target. */
bool hal_gpio_fast_supported(void);
bool hal_gpio_toggle_fast(uint8_t pin);

#ifdef __cplusplus
}
#endif

#endif /* MCU_BENCH_HAL_H */
