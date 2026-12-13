#include "hal.h"

#if defined(BENCH_BACKEND_STM32CUBE)

#include <stddef.h>

#include "stm32f4xx_hal.h"

#ifndef BENCH_UART_TX_PIN
#error "BENCH_UART_TX_PIN is not defined"
#endif
#ifndef BENCH_UART_RX_PIN
#error "BENCH_UART_RX_PIN is not defined"
#endif
#ifndef BENCH_UART_AF
#error "BENCH_UART_AF is not defined"
#endif
#ifndef BENCH_GPIO_PORT
#error "BENCH_GPIO_PORT is not defined"
#endif
#ifndef BENCH_GPIO_PIN_NUM
#error "BENCH_GPIO_PIN_NUM is not defined"
#endif
#ifndef BENCH_UART_GPIO
#error "BENCH_UART_GPIO is not defined"
#endif
#ifndef BENCH_UART_GPIO_CLK_ENABLE
#error "BENCH_UART_GPIO_CLK_ENABLE is not defined"
#endif
#ifndef BENCH_GPIO_CLK_ENABLE
#error "BENCH_GPIO_CLK_ENABLE is not defined"
#endif

#define BENCH_BAUD 115200u

#ifndef BENCH_CHIP_NAME
#define BENCH_CHIP_NAME unknown
#endif
#ifndef BENCH_FLASH_BYTES
#define BENCH_FLASH_BYTES 0u
#endif
#ifndef BENCH_RAM_BYTES
#define BENCH_RAM_BYTES 0u
#endif

#define BENCH_STR2_(x) #x
#define BENCH_STR_(x)  BENCH_STR2_(x)

#if defined(BENCH_UART_IS_USART1)
#define BENCH_UART              USART1
#define BENCH_UART_CLK_ENABLE() __HAL_RCC_USART1_CLK_ENABLE()
#elif defined(BENCH_UART_IS_USART2)
#define BENCH_UART              USART2
#define BENCH_UART_CLK_ENABLE() __HAL_RCC_USART2_CLK_ENABLE()
#else
#error "Define BENCH_UART_IS_USART1 or BENCH_UART_IS_USART2"
#endif

static UART_HandleTypeDef g_uart;
static uint32_t g_hz_per_us;

static void fault_loop(void)
{
    __disable_irq();
    for (;;) {
    }
}

static void clock_init(void)
{
    RCC_OscInitTypeDef osc = { 0 };
    RCC_ClkInitTypeDef clk = { 0 };

    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_ON;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    osc.PLL.PLLM = 16u;

#if defined(STM32F411xE)
    /* HSI 16 MHz / 16 * 200 / 2 = 100 MHz */
    osc.PLL.PLLN = 200u;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = 4u;
#elif defined(STM32F446xx)
    /* HSI 16 MHz / 16 * 360 / 2 = 180 MHz */
    osc.PLL.PLLN = 360u;
    osc.PLL.PLLP = RCC_PLLP_DIV2;
    osc.PLL.PLLQ = 8u;
#else
#error "This HAL supports STM32F411xE and STM32F446xx"
#endif

    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        fault_loop();
    }

#if defined(STM32F446xx)
    if (HAL_PWREx_EnableOverDrive() != HAL_OK) {
        fault_loop();
    }
#endif

    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;

#if defined(STM32F411xE)
    clk.APB1CLKDivider = RCC_HCLK_DIV2;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_3) != HAL_OK) {
        fault_loop();
    }
#else
    clk.APB1CLKDivider = RCC_HCLK_DIV4;
    clk.APB2CLKDivider = RCC_HCLK_DIV2;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_5) != HAL_OK) {
        fault_loop();
    }
#endif

    SystemCoreClockUpdate();
    g_hz_per_us = SystemCoreClock / 1000000u;
}

static void uart_init(void)
{
    GPIO_InitTypeDef gpio = { 0 };

    BENCH_UART_GPIO_CLK_ENABLE();
    BENCH_UART_CLK_ENABLE();

    gpio.Pin = BENCH_UART_TX_PIN | BENCH_UART_RX_PIN;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = BENCH_UART_AF;
    HAL_GPIO_Init(BENCH_UART_GPIO, &gpio);

    g_uart.Instance = BENCH_UART;
    g_uart.Init.BaudRate = BENCH_BAUD;
    g_uart.Init.WordLength = UART_WORDLENGTH_8B;
    g_uart.Init.StopBits = UART_STOPBITS_1;
    g_uart.Init.Parity = UART_PARITY_NONE;
    g_uart.Init.Mode = UART_MODE_TX_RX;
    g_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    g_uart.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&g_uart) != HAL_OK) {
        fault_loop();
    }
}

static void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static void gpio_bench_init(void)
{
    GPIO_InitTypeDef gpio = { 0 };

    BENCH_GPIO_CLK_ENABLE();

    HAL_GPIO_WritePin(BENCH_GPIO_PORT,
                      (uint16_t)(1u << BENCH_GPIO_PIN_NUM),
                      GPIO_PIN_RESET);

    gpio.Pin = (uint16_t)(1u << BENCH_GPIO_PIN_NUM);
    gpio.Mode = GPIO_MODE_OUTPUT_PP;
    gpio.Pull = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(BENCH_GPIO_PORT, &gpio);
}

void bench_hal_init(void)
{
    HAL_Init();
    clock_init();
    uart_init();
    dwt_init();
    gpio_bench_init();
}

void hal_print(const char *s)
{
    size_t len = 0;

    while (s[len] != '\0') {
        len++;
    }
    if (len != 0) {
        HAL_UART_Transmit(&g_uart, (uint8_t *)s, (uint16_t)len, 1000u);
    }
}

uint32_t hal_micros(void)
{
    return DWT->CYCCNT / g_hz_per_us;
}

uint32_t hal_cpu_hz(void)
{
    return SystemCoreClock;
}

const char *hal_arch_name(void)
{
    return "stm32";
}

void hal_get_info(hal_info_t *info)
{
    static const char feat[] =
#if (__FPU_PRESENT == 1)
        "fpu"
#else
        "softfp"
#endif
#if defined(__ARM_FEATURE_DSP)
        ",dsp"
#endif
        ",art";

    info->chip = BENCH_STR_(BENCH_CHIP_NAME);
    info->sdk = "stm32cube";
    info->features = feat;
    info->chip_rev = HAL_GetREVID();
    info->flash_bytes = (uint32_t)BENCH_FLASH_BYTES;
    info->ram_bytes = (uint32_t)BENCH_RAM_BYTES;
    info->psram_bytes = 0u;
    info->heap_free = 0u;
    info->uid = ((uint64_t)HAL_GetUIDw1() << 32) | HAL_GetUIDw0();
}

static ADC_HandleTypeDef s_adc;
static bool s_adc_ready;
#if defined(STM32F446xx)
static DAC_HandleTypeDef s_dac;
#endif

bool hal_adc_init(uint8_t pin)
{
    GPIO_InitTypeDef gpio = { 0 };
    ADC_ChannelConfTypeDef chan = { 0 };

    (void)pin;
    if (s_adc_ready) {
        return true;
    }

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_0;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    s_adc.Instance = ADC1;
    s_adc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    s_adc.Init.Resolution = ADC_RESOLUTION_12B;
    s_adc.Init.ScanConvMode = DISABLE;
    s_adc.Init.ContinuousConvMode = DISABLE;
    s_adc.Init.DiscontinuousConvMode = DISABLE;
    s_adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    s_adc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    s_adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    s_adc.Init.NbrOfConversion = 1;
    s_adc.Init.DMAContinuousRequests = DISABLE;
    s_adc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    if (HAL_ADC_Init(&s_adc) != HAL_OK) {
        return false;
    }

    chan.Channel = ADC_CHANNEL_0;
    chan.Rank = 1;
    chan.SamplingTime = ADC_SAMPLETIME_3CYCLES;
    if (HAL_ADC_ConfigChannel(&s_adc, &chan) != HAL_OK) {
        return false;
    }
    s_adc_ready = true;
    return true;
}

uint16_t hal_adc_read(void)
{
    uint32_t value = 0;

    HAL_ADC_Start(&s_adc);
    if (HAL_ADC_PollForConversion(&s_adc, 10u) == HAL_OK) {
        value = HAL_ADC_GetValue(&s_adc);
    }
    HAL_ADC_Stop(&s_adc);
    return (uint16_t)value;
}

bool hal_dac_init(uint8_t pin)
{
#if defined(STM32F446xx)
    GPIO_InitTypeDef gpio = { 0 };
    DAC_ChannelConfTypeDef chan = { 0 };

    (void)pin;
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_DAC_CLK_ENABLE();

    gpio.Pin = GPIO_PIN_4;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &gpio);

    s_dac.Instance = DAC;
    if (HAL_DAC_Init(&s_dac) != HAL_OK) {
        return false;
    }
    chan.DAC_Trigger = DAC_TRIGGER_NONE;
    chan.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
    if (HAL_DAC_ConfigChannel(&s_dac, &chan, DAC_CHANNEL_1) != HAL_OK) {
        return false;
    }
    HAL_DAC_Start(&s_dac, DAC_CHANNEL_1);
    HAL_DAC_SetValue(&s_dac, DAC_CHANNEL_1, DAC_ALIGN_8B_R, 0);
    return true;
#else
    (void)pin;
    return false;
#endif
}

void hal_dac_write(uint8_t value)
{
#if defined(STM32F446xx)
    HAL_DAC_SetValue(&s_dac, DAC_CHANNEL_1, DAC_ALIGN_8B_R, value);
#else
    (void)value;
#endif
}

bool hal_pwm_init(uint8_t pin, uint32_t freq_hz, uint8_t bits)
{
    (void)pin;
    (void)freq_hz;
    (void)bits;
    return false;
}

void hal_pwm_write(uint32_t duty)
{
    (void)duty;
}

uint32_t hal_pwm_max_freq(uint8_t pin, uint8_t bits)
{
    (void)pin;
    (void)bits;
    return 0u;
}

uint8_t hal_cpu_cores(void)
{
    return 1u;
}

bool hal_parallel_run(bench_worker_fn worker, void *const *args,
                      uint8_t cores)
{
    if (cores != 1u) {
        return false;
    }
    worker(args[0]);
    return true;
}

uint8_t hal_gpio_default_pin(void)
{
    return (uint8_t)BENCH_GPIO_PIN_NUM;
}

void hal_gpio_init_output(uint8_t pin)
{
    (void)pin;
    gpio_bench_init();
}

void hal_gpio_write(uint8_t pin, uint8_t level)
{
    (void)pin;
    HAL_GPIO_WritePin(BENCH_GPIO_PORT,
                      (uint16_t)(1u << BENCH_GPIO_PIN_NUM),
                      level ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

bool hal_gpio_fast_supported(void)
{
    return true;
}

bool hal_gpio_toggle_fast(uint8_t pin)
{
    (void)pin;
    BENCH_GPIO_PORT->ODR ^= (uint32_t)(1u << BENCH_GPIO_PIN_NUM);
    return true;
}

#endif /* BENCH_BACKEND_STM32CUBE */
