#include "hal.h"

#if defined(BENCH_BACKEND_ESPIDF)

#include <stdio.h>

#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_mac.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_oneshot.h"
#if defined(CONFIG_IDF_TARGET_ESP32)
#include "driver/dac.h"
#endif
#include "soc/gpio_reg.h"
#include "soc/soc.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#ifndef BENCH_GPIO_PIN
#define BENCH_GPIO_PIN 4
#endif

static void gpio_bench_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << BENCH_GPIO_PIN,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io);
}

void bench_hal_init(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    gpio_bench_init();
}

void hal_print(const char *s)
{
    fputs(s, stdout);
    fflush(stdout);
}

uint32_t hal_micros(void)
{
    return (uint32_t)esp_timer_get_time();
}

uint32_t hal_cpu_hz(void)
{
    return (uint32_t)esp_rom_get_cpu_ticks_per_us() * 1000000u;
}

const char *hal_arch_name(void)
{
    return "esp32";
}

static char s_features[64];

static void feat_append(char *buf, unsigned *len, const char *name)
{
    unsigned n = *len;
    if (n != 0u) {
        buf[n++] = ',';
    }
    while (*name != '\0' && n < 62u) {
        buf[n++] = *name++;
    }
    buf[n] = '\0';
    *len = n;
}

void hal_get_info(hal_info_t *info)
{
    esp_chip_info_t chip;
    uint8_t mac[6] = { 0 };
    uint32_t flash_size = 0;
    unsigned flen = 0;

    esp_chip_info(&chip);

    s_features[0] = '\0';
#ifdef CHIP_FEATURE_WIFI_BGN
    if (chip.features & CHIP_FEATURE_WIFI_BGN) {
        feat_append(s_features, &flen, "wifi");
    }
#endif
#ifdef CHIP_FEATURE_BT
    if (chip.features & CHIP_FEATURE_BT) {
        feat_append(s_features, &flen, "bt");
    }
#endif
#ifdef CHIP_FEATURE_BLE
    if (chip.features & CHIP_FEATURE_BLE) {
        feat_append(s_features, &flen, "ble");
    }
#endif
#ifdef CHIP_FEATURE_IEEE802154
    if (chip.features & CHIP_FEATURE_IEEE802154) {
        feat_append(s_features, &flen, "ieee802154");
    }
#endif
#ifdef CHIP_FEATURE_EMB_PSRAM
    if (chip.features & CHIP_FEATURE_EMB_PSRAM) {
        feat_append(s_features, &flen, "emb_psram");
    }
#endif
    feat_append(s_features, &flen, "adc");
#if defined(CONFIG_IDF_TARGET_ESP32)
    feat_append(s_features, &flen, "dac");
#endif
    info->features = s_features;

    info->chip = "esp32";
    if (chip.model == CHIP_ESP32) {
        info->chip = "esp32";
    }
#if defined(CHIP_ESP32S2)
    if (chip.model == CHIP_ESP32S2) {
        info->chip = "esp32-s2";
    }
#endif
#if defined(CHIP_ESP32S3)
    if (chip.model == CHIP_ESP32S3) {
        info->chip = "esp32-s3";
    }
#endif
#if defined(CHIP_ESP32C3)
    if (chip.model == CHIP_ESP32C3) {
        info->chip = "esp32-c3";
    }
#endif
#if defined(CHIP_ESP32C6)
    if (chip.model == CHIP_ESP32C6) {
        info->chip = "esp32-c6";
    }
#endif
    info->sdk = esp_get_idf_version();
    info->chip_rev = chip.revision;
    if (esp_flash_get_size(NULL, &flash_size) != ESP_OK) {
        flash_size = 0;
    }
    info->flash_bytes = flash_size;
    info->ram_bytes =
        (uint32_t)heap_caps_get_total_size(MALLOC_CAP_INTERNAL);
    info->heap_free = esp_get_free_heap_size();
#if defined(CONFIG_SPIRAM)
    info->psram_bytes = (uint32_t)esp_psram_get_size();
#else
    info->psram_bytes = 0u;
#endif
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
        info->uid = ((uint64_t)mac[0] << 40) | ((uint64_t)mac[1] << 32) |
                    ((uint64_t)mac[2] << 24) | ((uint64_t)mac[3] << 16) |
                    ((uint64_t)mac[4] << 8) | (uint64_t)mac[5];
    } else {
        info->uid = 0u;
    }
}

static adc_oneshot_unit_handle_t s_adc_unit;
static adc_channel_t s_adc_channel;
static bool s_adc_ready;

bool hal_adc_init(uint8_t pin)
{
    adc_unit_t unit_id;
    adc_oneshot_unit_init_cfg_t unit_cfg;
    adc_oneshot_chan_cfg_t chan_cfg;

    if (s_adc_ready) {
        return true;
    }
    if (adc_oneshot_io_to_channel((int)pin, &unit_id,
                                  &s_adc_channel) != ESP_OK) {
        return false;
    }
    unit_cfg.unit_id = unit_id;
    unit_cfg.ulp_mode = ADC_ULP_MODE_DISABLE;
    if (adc_oneshot_new_unit(&unit_cfg, &s_adc_unit) != ESP_OK) {
        return false;
    }
    chan_cfg.atten = ADC_ATTEN_DB_12;
    chan_cfg.bitwidth = ADC_BITWIDTH_12;
    if (adc_oneshot_config_channel(s_adc_unit, s_adc_channel,
                                   &chan_cfg) != ESP_OK) {
        return false;
    }
    s_adc_ready = true;
    return true;
}

uint16_t hal_adc_read(void)
{
    int value = 0;

    adc_oneshot_read(s_adc_unit, s_adc_channel, &value);
    return (uint16_t)value;
}

#if defined(CONFIG_IDF_TARGET_ESP32)
static dac_channel_t s_dac_channel = DAC_CHANNEL_1;
#endif

bool hal_dac_init(uint8_t pin)
{
#if defined(CONFIG_IDF_TARGET_ESP32)
    s_dac_channel = (pin == 25) ? DAC_CHANNEL_1 : DAC_CHANNEL_2;
    if (dac_output_enable(s_dac_channel) != ESP_OK) {
        return false;
    }
    dac_output_voltage(s_dac_channel, 0);
    return true;
#else
    (void)pin;
    return false;
#endif
}

void hal_dac_write(uint8_t value)
{
#if defined(CONFIG_IDF_TARGET_ESP32)
    dac_output_voltage(s_dac_channel, value);
#else
    (void)value;
#endif
}

bool hal_pwm_init(uint8_t pin, uint32_t freq_hz, uint8_t bits)
{
    ledc_timer_config_t timer;
    ledc_channel_config_t chan;

    if (bits != 8u) {
        return false;
    }
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = LEDC_TIMER_8_BIT;
    timer.timer_num = LEDC_TIMER_0;
    timer.freq_hz = freq_hz;
    timer.clk_cfg = LEDC_AUTO_CLK;
    if (ledc_timer_config(&timer) != ESP_OK) {
        return false;
    }
    chan.gpio_num = pin;
    chan.speed_mode = LEDC_LOW_SPEED_MODE;
    chan.channel = LEDC_CHANNEL_0;
    chan.intr_type = LEDC_INTR_DISABLE;
    chan.timer_sel = LEDC_TIMER_0;
    chan.duty = 0;
    chan.hpoint = 0;
    return ledc_channel_config(&chan) == ESP_OK;
}

void hal_pwm_write(uint32_t duty)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

uint32_t hal_pwm_max_freq(uint8_t pin, uint8_t bits)
{
    static const uint32_t candidates[] = {
        80000000u, 40000000u, 20000000u, 10000000u, 5000000u,
        2000000u, 1000000u, 500000u, 250000u, 125000u,
    };
    ledc_timer_config_t timer;
    unsigned i;

    if (bits != 8u) {
        return 0u;
    }
    timer.speed_mode = LEDC_LOW_SPEED_MODE;
    timer.duty_resolution = LEDC_TIMER_8_BIT;
    timer.timer_num = LEDC_TIMER_0;
    timer.clk_cfg = LEDC_AUTO_CLK;
    for (i = 0; i < sizeof(candidates) / sizeof(candidates[0]); i++) {
        timer.freq_hz = candidates[i];
        if (ledc_timer_config(&timer) == ESP_OK) {
            (void)pin;
            return ledc_get_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0);
        }
    }
    return 0u;
}

typedef struct {
    bench_worker_fn fn;
    void *arg;
    SemaphoreHandle_t done;
} par_job_t;

static void par_trampoline(void *p)
{
    par_job_t *job = (par_job_t *)p;
    job->fn(job->arg);
    xSemaphoreGive(job->done);
    vTaskDelete(NULL);
}

uint8_t hal_cpu_cores(void)
{
    return (uint8_t)portNUM_PROCESSORS;
}

bool hal_parallel_run(bench_worker_fn worker, void *const *args,
                      uint8_t cores)
{
    par_job_t jobs[2];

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
}

uint8_t hal_gpio_default_pin(void)
{
    return (uint8_t)BENCH_GPIO_PIN;
}

void hal_gpio_init_output(uint8_t pin)
{
    (void)pin;
    gpio_bench_init();
}

void hal_gpio_write(uint8_t pin, uint8_t level)
{
    (void)pin;
    gpio_set_level((gpio_num_t)BENCH_GPIO_PIN, level ? 1 : 0);
}

bool hal_gpio_fast_supported(void)
{
    return true;
}

bool hal_gpio_toggle_fast(uint8_t pin)
{
    const uint32_t mask = 1u << BENCH_GPIO_PIN;

    (void)pin;
    REG_WRITE(GPIO_OUT_W1TS_REG, mask);
    REG_WRITE(GPIO_OUT_W1TC_REG, mask);
    return true;
}

#endif /* BENCH_BACKEND_ESPIDF */
