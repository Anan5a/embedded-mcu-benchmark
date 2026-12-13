#include "hal.h"

#if defined(BENCH_BACKEND_ARDUINO)

#include <Arduino.h>

#if defined(PLATFORM_ESP32)
#include <driver/gpio.h>
#include <esp32-hal-dac.h>
#include <esp32-hal-ledc.h>
#include <esp_chip_info.h>
#include <soc/gpio_reg.h>
#include <soc/soc.h>
#endif

#ifndef BENCH_SERIAL
#define BENCH_SERIAL Serial
#endif
#ifndef BENCH_SERIAL_WAIT_MS
#define BENCH_SERIAL_WAIT_MS 0
#endif

#ifndef BENCH_GPIO_PIN
#ifdef LED_BUILTIN
#define BENCH_GPIO_PIN LED_BUILTIN
#else
#define BENCH_GPIO_PIN 0
#endif
#endif

#ifndef BENCH_ADC_PIN
#define BENCH_ADC_PIN 4
#endif
#ifndef BENCH_DAC_PIN
#define BENCH_DAC_PIN 25
#endif

#define BENCH_STR2_(x) #x
#define BENCH_STR_(x)  BENCH_STR2_(x)

#if defined(PLATFORM_ESP32)
namespace {
struct ParJob {
    bench_worker_fn fn;
    void *arg;
    SemaphoreHandle_t done;
};
void par_trampoline(void *p)
{
    ParJob *job = (ParJob *)p;
    job->fn(job->arg);
    xSemaphoreGive(job->done);
    vTaskDelete(NULL);
}
} /* namespace */
#endif

extern "C" {

void bench_hal_init(void)
{
    uint32_t t0;

    BENCH_SERIAL.begin(115200);
    t0 = millis();
    while (!BENCH_SERIAL && (uint32_t)(millis() - t0) < BENCH_SERIAL_WAIT_MS) {
        delay(10);
    }
    delay(20);
}

void hal_print(const char *s)
{
    BENCH_SERIAL.print(s);
    BENCH_SERIAL.flush();
}

uint32_t hal_micros(void)
{
    return (uint32_t)micros();
}

uint32_t hal_cpu_hz(void)
{
#if defined(PLATFORM_ESP32)
    return (uint32_t)getCpuFrequencyMhz() * 1000000u;
#elif defined(F_CPU)
    return (uint32_t)F_CPU;
#elif defined(BENCH_CPU_HZ)
    return (uint32_t)BENCH_CPU_HZ;
#else
    return 0u;
#endif
}

const char *hal_arch_name(void)
{
#if defined(PLATFORM_ESP32)
    return "esp32";
#elif defined(PLATFORM_STM32)
    return "stm32";
#elif defined(PLATFORM_CH32)
    return "ch32";
#else
    return "arduino";
#endif
}

uint8_t hal_cpu_cores(void)
{
#if defined(PLATFORM_ESP32)
    return (uint8_t)portNUM_PROCESSORS;
#else
    return 1u;
#endif
}

void hal_get_info(hal_info_t *info)
{
    info->chip = "unknown";
    info->sdk = "arduino";
    info->features = "";
    info->chip_rev = 0u;
    info->flash_bytes = 0u;
    info->ram_bytes = 0u;
    info->psram_bytes = 0u;
    info->heap_free = 0u;
    info->uid = 0u;

#if defined(PLATFORM_ESP32)
    info->chip = ESP.getChipModel();
    info->sdk = ESP.getSdkVersion();
    info->chip_rev = (uint32_t)ESP.getChipRevision();
    info->flash_bytes = (uint32_t)ESP.getFlashChipSize();
    info->ram_bytes = (uint32_t)ESP.getHeapSize();
    info->psram_bytes = (uint32_t)ESP.getPsramSize();
    info->heap_free = (uint32_t)ESP.getFreeHeap();
    info->uid = (uint64_t)ESP.getEfuseMac();

    static char feat[64];
    esp_chip_info_t ci;
    unsigned len = 0;
    feat[0] = '\0';
    esp_chip_info(&ci);
#define FEAT_ADD(cond, name)                                              \
    do {                                                                  \
        if ((cond) && len < 60u) {                                        \
            if (len != 0u) { feat[len++] = ','; }                         \
            for (const char *s_ = (name); *s_ && len < 62u; s_++) {       \
                feat[len++] = *s_;                                        \
            }                                                             \
            feat[len] = '\0';                                             \
        }                                                                 \
    } while (0)
    FEAT_ADD(ci.features & CHIP_FEATURE_WIFI_BGN, "wifi");
    FEAT_ADD(ci.features & CHIP_FEATURE_BT, "bt");
    FEAT_ADD(ci.features & CHIP_FEATURE_BLE, "ble");
    FEAT_ADD(ci.features & CHIP_FEATURE_EMB_PSRAM, "emb_psram");
    FEAT_ADD(true, "adc");
#if defined(CONFIG_IDF_TARGET_ESP32)
    FEAT_ADD(true, "dac");
#endif
#undef FEAT_ADD
    info->features = feat;
#else
#ifdef BENCH_CHIP_NAME
    info->chip = BENCH_STR_(BENCH_CHIP_NAME);
#endif
#ifdef BENCH_FEATURES
    info->features = BENCH_FEATURES;
#endif
#ifdef BENCH_FLASH_BYTES
    info->flash_bytes = (uint32_t)BENCH_FLASH_BYTES;
#endif
#ifdef BENCH_RAM_BYTES
    info->ram_bytes = (uint32_t)BENCH_RAM_BYTES;
#endif
#endif
}

bool hal_adc_init(uint8_t pin)
{
#if defined(PLATFORM_ESP32)
    (void)pin;
    analogReadResolution(12);
    (void)analogRead((uint8_t)BENCH_ADC_PIN);
    return true;
#else
    (void)pin;
    return false;
#endif
}

uint16_t hal_adc_read(void)
{
#if defined(PLATFORM_ESP32)
    return (uint16_t)analogRead((uint8_t)BENCH_ADC_PIN);
#else
    return 0u;
#endif
}

#if defined(PLATFORM_ESP32)
static uint8_t s_pwm_pin = (uint8_t)BENCH_PWM_PIN;
#endif

#if defined(CONFIG_IDF_TARGET_ESP32)
static uint8_t s_dac_pin = (uint8_t)BENCH_DAC_PIN;
#endif

bool hal_dac_init(uint8_t pin)
{
#if defined(CONFIG_IDF_TARGET_ESP32)
    s_dac_pin = pin;
    dacWrite(pin, 0);
    return true;
#else
    (void)pin;
    return false;
#endif
}

void hal_dac_write(uint8_t value)
{
#if defined(CONFIG_IDF_TARGET_ESP32)
    dacWrite(s_dac_pin, value);
#else
    (void)value;
#endif
}

bool hal_pwm_init(uint8_t pin, uint32_t freq_hz, uint8_t bits)
{
#if defined(PLATFORM_ESP32)
    if (bits != 8u) {
        return false;
    }
    (void)ledcDetach(pin);
    if (!ledcAttach(pin, freq_hz, bits)) {
        return false;
    }
    s_pwm_pin = pin;
    ledcWrite(pin, 0);
    return true;
#else
    (void)pin;
    (void)freq_hz;
    (void)bits;
    return false;
#endif
}

void hal_pwm_write(uint32_t duty)
{
#if defined(PLATFORM_ESP32)
    ledcWrite(s_pwm_pin, duty);
#else
    (void)duty;
#endif
}

uint32_t hal_pwm_max_freq(uint8_t pin, uint8_t bits)
{
#if defined(PLATFORM_ESP32)
    static const uint32_t candidates[] = {
        80000000u, 40000000u, 20000000u, 10000000u, 5000000u,
        2000000u, 1000000u, 500000u, 250000u, 125000u, 62500u,
    };
    unsigned i;

    if (bits != 8u) {
        return 0u;
    }
    for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        (void)ledcDetach(pin);
        if (ledcAttach(pin, candidates[i], bits)) {
            return ledcReadFreq(pin);
        }
    }
    return 0u;
#else
    (void)pin;
    (void)bits;
    return 0u;
#endif
}

bool hal_parallel_run(bench_worker_fn worker, void *const *args,
                      uint8_t cores)
{
#if defined(PLATFORM_ESP32)
    ParJob jobs[2];

    if (cores <= 1u) {
        worker(args[0]);
        return true;
    }
    if (cores > portNUM_PROCESSORS) {
        cores = (uint8_t)portNUM_PROCESSORS;
    }

    SemaphoreHandle_t done = xSemaphoreCreateCounting(cores - 1u, 0);
    if (done == NULL) {
        return false;
    }

    const uint8_t caller = (uint8_t)xPortGetCoreID();
    for (uint8_t i = 1; i < cores; i++) {
        uint8_t target =
            (uint8_t)((caller + i) % (uint8_t)portNUM_PROCESSORS);
        jobs[i].fn = worker;
        jobs[i].arg = (void *)args[i];
        jobs[i].done = done;
        if (xTaskCreatePinnedToCore(par_trampoline, "bench", 4096,
                                    &jobs[i], 1, NULL, target) != pdPASS) {
            vSemaphoreDelete(done);
            return false;
        }
    }

    worker(args[0]);
    for (uint8_t i = 1; i < cores; i++) {
        xSemaphoreTake(done, portMAX_DELAY);
    }
    vSemaphoreDelete(done);
    return true;
#else
    (void)args;
    (void)cores;
    worker(args[0]);
    return cores == 1u;
#endif
}

uint8_t hal_gpio_default_pin(void)
{
#ifdef BENCH_GPIO_PIN
    return (uint8_t)BENCH_GPIO_PIN;
#elif defined(LED_BUILTIN)
    return (uint8_t)LED_BUILTIN;
#else
    return 0;
#endif
}

void hal_gpio_init_output(uint8_t pin)
{
    pinMode(pin, OUTPUT);
}

void hal_gpio_write(uint8_t pin, uint8_t level)
{
    digitalWrite(pin, level ? HIGH : LOW);
}

bool hal_gpio_fast_supported(void)
{
#if defined(PLATFORM_ESP32) || defined(PLATFORM_STM32)
    return true;
#else
    return false;
#endif
}

bool hal_gpio_toggle_fast(uint8_t pin)
{
#if defined(PLATFORM_ESP32)
    const uint32_t mask = 1u << pin;
    REG_WRITE(GPIO_OUT_W1TS_REG, mask);
    REG_WRITE(GPIO_OUT_W1TC_REG, mask);
    return true;
#elif defined(PLATFORM_STM32)
    BENCH_GPIO_PORT->ODR ^=
        (uint32_t)(1u << BENCH_GPIO_PIN_NUM);
    (void)pin;
    return true;
#else
    (void)pin;
    return false;
#endif
}

} /* extern "C" */

#endif /* BENCH_BACKEND_ARDUINO */
