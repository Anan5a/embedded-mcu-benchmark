#include "hal.h"

#if defined(BENCH_BACKEND_CH32_SDK)

/* debug.h pulls in the WCH device header and the standard peripheral
 * library headers for the selected family. */
#include "debug.h"

#ifndef BENCH_CH32_IS_V003
#define BENCH_CH32_IS_V003 0
#endif
#ifndef BENCH_GPIO_PORT
#error "BENCH_GPIO_PORT is not defined"
#endif
#ifndef BENCH_GPIO_PIN_NUM
#error "BENCH_GPIO_PIN_NUM is not defined"
#endif
#ifndef BENCH_GPIO_CLK
#error "BENCH_GPIO_CLK is not defined"
#endif

#define BENCH_USART_BAUD 115200u

#ifndef BENCH_CHIP_NAME
#define BENCH_CHIP_NAME ch32v
#endif
#ifndef BENCH_FLASH_BYTES
#define BENCH_FLASH_BYTES 0u
#endif
#ifndef BENCH_RAM_BYTES
#define BENCH_RAM_BYTES 0u
#endif

#define BENCH_STR2_(x) #x
#define BENCH_STR_(x)  BENCH_STR2_(x)

/* 1 ms software tick on the WCH SysTick (HCLK/8). */
static volatile uint32_t g_ms;

void SysTick_Handler(void)
{
    SysTick->SR = 0;
    SysTick->CNT = 0;
    g_ms++;
}

static void systick_init(void)
{
    SysTick->CTLR = 0;
    SysTick->SR = 0;
    SysTick->CNT = 0;
    SysTick->CMP = SystemCoreClock / 8000u;

#if BENCH_CH32_IS_V003
    SysTick->CTLR = (1u << 1) | (1u << 0);          /* STIE | STE */
#else
    SysTick->CTLR |= (1u << 4);
    SysTick->CTLR |= (1u << 5) | (1u << 1) | (1u << 0);
#endif
}

static void uart_init(void)
{
    GPIO_InitTypeDef gpio = { 0 };
    USART_InitTypeDef uart = { 0 };

#if BENCH_CH32_IS_V003
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1,
                           ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_5;             /* USART1 TX = PD5 */
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOD, &gpio);
#else
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1,
                           ENABLE);
    gpio.GPIO_Pin = GPIO_Pin_9;             /* USART1 TX = PA9 */
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &gpio);
#endif

    uart.USART_BaudRate = BENCH_USART_BAUD;
    uart.USART_WordLength = USART_WordLength_8b;
    uart.USART_StopBits = USART_StopBits_1;
    uart.USART_Parity = USART_Parity_No;
    uart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    uart.USART_Mode = USART_Mode_Tx;
    USART_Init(USART1, &uart);
    USART_Cmd(USART1, ENABLE);
}

static void gpio_bench_init(void)
{
    GPIO_InitTypeDef gpio = { 0 };

    RCC_APB2PeriphClockCmd(BENCH_GPIO_CLK, ENABLE);

    GPIO_ResetBits(BENCH_GPIO_PORT, (uint16_t)(1u << BENCH_GPIO_PIN_NUM));

    gpio.GPIO_Pin = (uint16_t)(1u << BENCH_GPIO_PIN_NUM);
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(BENCH_GPIO_PORT, &gpio);
}

void bench_hal_init(void)
{
    uart_init();
    systick_init();
    gpio_bench_init();
}

void hal_print(const char *s)
{
    while (*s != '\0') {
        while ((USART1->STATR & USART_STATR_TXE) == 0) {
        }
        USART1->DATAR = (uint8_t)*s++;
    }
}

uint32_t hal_micros(void)
{
    return g_ms * 1000u;
}

uint32_t hal_cpu_hz(void)
{
    return SystemCoreClock;
}

const char *hal_arch_name(void)
{
    return "ch32v";
}

void hal_get_info(hal_info_t *info)
{
    info->chip = BENCH_STR_(BENCH_CHIP_NAME);
    info->sdk = "ch32-noneos";
#ifdef BENCH_FEATURES
    info->features = BENCH_FEATURES;
#else
    info->features = "rv32";
#endif
    info->chip_rev = 0u;
    info->flash_bytes = (uint32_t)BENCH_FLASH_BYTES;
    info->ram_bytes = (uint32_t)BENCH_RAM_BYTES;
    info->psram_bytes = 0u;
    info->heap_free = 0u;
    info->uid = 0u;
}

#if BENCH_CH32_IS_V003
#define BENCH_ADC_PIN     GPIO_Pin_1
#define BENCH_ADC_CHANNEL ADC_Channel_1
#define BENCH_ADC_SAMPLE  ADC_SampleTime_3Cycles
#else
#define BENCH_ADC_PIN     GPIO_Pin_0
#define BENCH_ADC_CHANNEL ADC_Channel_0
#define BENCH_ADC_SAMPLE  ADC_SampleTime_28Cycles5
#endif

bool hal_adc_init(uint8_t pin)
{
    GPIO_InitTypeDef gpio = { 0 };
    ADC_InitTypeDef adc = { 0 };

    (void)pin;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1,
                           ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8);

    gpio.GPIO_Pin = BENCH_ADC_PIN;
    gpio.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(GPIOA, &gpio);

    adc.ADC_Mode = ADC_Mode_Independent;
    adc.ADC_ScanConvMode = DISABLE;
    adc.ADC_ContinuousConvMode = DISABLE;
    adc.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
    adc.ADC_DataAlign = ADC_DataAlign_Right;
    adc.ADC_NbrOfChannel = 1;
    ADC_Init(ADC1, &adc);
    ADC_Cmd(ADC1, ENABLE);

    ADC_RegularChannelConfig(ADC1, BENCH_ADC_CHANNEL, 1,
                             BENCH_ADC_SAMPLE);
    return true;
}

uint16_t hal_adc_read(void)
{
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while (ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) == RESET) {
    }
    return ADC_GetConversionValue(ADC1);
}

bool hal_dac_init(uint8_t pin)
{
#if defined(BENCH_CH32_HAS_DAC)
    GPIO_InitTypeDef gpio = { 0 };
    DAC_InitTypeDef dac = { 0 };

    (void)pin;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_DAC, ENABLE);

    gpio.GPIO_Pin = GPIO_Pin_4;
    gpio.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(GPIOA, &gpio);

    dac.DAC_Trigger = DAC_Trigger_None;
    dac.DAC_WaveGeneration = DAC_WaveGeneration_None;
    dac.DAC_OutputBuffer = DAC_OutputBuffer_Enable;
    DAC_Init(DAC_Channel_1, &dac);
    DAC_Cmd(DAC_Channel_1, ENABLE);
    DAC_SetChannel1Data(DAC_Align_8b_R, 0);
    return true;
#else
    (void)pin;
    return false;
#endif
}

void hal_dac_write(uint8_t value)
{
#if defined(BENCH_CH32_HAS_DAC)
    DAC_SetChannel1Data(DAC_Align_8b_R, value);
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
    GPIO_WriteBit(BENCH_GPIO_PORT,
                  (uint16_t)(1u << BENCH_GPIO_PIN_NUM),
                  level ? Bit_SET : Bit_RESET);
}

bool hal_gpio_fast_supported(void)
{
    return true;
}

bool hal_gpio_toggle_fast(uint8_t pin)
{
    (void)pin;
    BENCH_GPIO_PORT->OUTDR ^= (uint32_t)(1u << BENCH_GPIO_PIN_NUM);
    return true;
}

#endif /* BENCH_BACKEND_CH32_SDK */
