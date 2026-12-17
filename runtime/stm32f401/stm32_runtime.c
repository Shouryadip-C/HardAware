/*
 * STM32F401RE runtime for the Nucleo-F401RE.
 * Register-level, no HAL. Implements hw_runtime.h.
 */
#define HW_TARGET_TABLES
#include "hw_runtime.h"
#include "hw_target_stm32f401re.h"
#include "stm32f401_regs.h"

/* ---------------------------------------------------------------- helpers */
static uint32_t port_base(hw_pin_t p)
{
    return GPIOA_BASE + 0x400u * (uint32_t)(hw_pin_name[p][1] - 'A');
}

static uint32_t pin_num(hw_pin_t p)
{
    const char *s = hw_pin_name[p] + 2;
    uint32_t    n = 0;
    while (*s) n = n * 10u + (uint32_t)(*s++ - '0');
    return n;
}

static void set_field(volatile uint32_t *r, uint32_t shift, uint32_t width, uint32_t v)
{
    uint32_t mask = ((1u << width) - 1u) << shift;
    *r            = (*r & ~mask) | ((v << shift) & mask);
}

static void hse_on(void)
{
    if (RCC_CR & RCC_CR_HSERDY) return;
#if HW_BOARD_HSE_BYPASS
    RCC_CR |= RCC_CR_HSEBYP;
#endif
    RCC_CR |= RCC_CR_HSEON;
    while (!(RCC_CR & RCC_CR_HSERDY)) {}
}

static uint32_t src_hz(hw_clk_t c)
{
    return c == HW_CLK_HSE ? HW_BOARD_HSE_HZ : 16000000u;
}

/* ---------------------------------------------------------------- clocks */
void hw_flash_wait_states(uint32_t ws)
{
    FLASH_ACR = ws | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    while ((FLASH_ACR & 0xFu) != ws) {} /* RM0368 3.4.1: read back before raising the clock */
}

void hw_bus_div(hw_clk_t d, uint32_t div)
{
    uint32_t code = 0;
    if (d == HW_CLK_AHB) {
        /* HPRE: 0xxx = /1, 1000 = /2 ... 1111 = /512 (no /32) */
        static const uint16_t v[] = { 2, 4, 8, 16, 64, 128, 256, 512 };
        for (uint32_t i = 0; i < 8; i++)
            if (v[i] == div) code = 8u + i;
        set_field(&RCC_CFGR, 4, 4, code);
    }
    else {
        /* PPREx: 0xx = /1, 100 = /2 ... 111 = /16 */
        for (uint32_t i = 0, v = 2; i < 4; i++, v *= 2)
            if (v == div) code = 4u + i;
        set_field(&RCC_CFGR, d == HW_CLK_APB1 ? 10 : 13, 3, code);
    }
}

void hw_pll_config(hw_clk_t pll, hw_clk_t src, const uint32_t *f, uint32_t n)
{
    (void)pll;
    (void)n; /* always 3: M, N, P (model stage order) */
    if (src == HW_CLK_HSE) hse_on();
    uint32_t m = f[0], nn = f[1], p = f[2];
    /* PLLQ must be 2..15 and PLL48CK <= 48 MHz even though USB is unused */
    uint32_t vco = src_hz(src) / m * nn;
    uint32_t q   = (vco + 47999999u) / 48000000u;
    if (q < 2) q = 2;
    if (q > 15) q = 15;
    RCC_PLLCFGR = m | (nn << 6) | ((p / 2u - 1u) << 16) | (src == HW_CLK_HSE ? RCC_PLLCFGR_SRC_HSE : 0u) | (q << 24);
}

void hw_pll_enable_wait(hw_clk_t pll)
{
    (void)pll;
    RCC_CR |= RCC_CR_PLLON;
    while (!(RCC_CR & RCC_CR_PLLRDY)) {}
}

void hw_mux_select(hw_clk_t mux, hw_clk_t src)
{
    (void)mux; /* only SYSCLK is a mux on this model */
    uint32_t sw = src == HW_CLK_HSI ? 0u : src == HW_CLK_HSE ? 1u : 2u;
    if (sw == 1) hse_on();
    set_field(&RCC_CFGR, 0, 2, sw);
    while (((RCC_CFGR >> 2) & 3u) != sw) {}
}

void hw_clock_gate(hw_gate_t g, bool on)
{
    volatile uint32_t *r;
    uint32_t           bit;
    switch (g) {
        case HW_GATE_GPIOAEN:
            r   = &RCC_AHB1ENR;
            bit = 0;
            break;
        case HW_GATE_GPIOBEN:
            r   = &RCC_AHB1ENR;
            bit = 1;
            break;
        case HW_GATE_GPIOCEN:
            r   = &RCC_AHB1ENR;
            bit = 2;
            break;
        case HW_GATE_TIM2EN:
            r   = &RCC_APB1ENR;
            bit = 0;
            break;
        case HW_GATE_TIM3EN:
            r   = &RCC_APB1ENR;
            bit = 1;
            break;
        case HW_GATE_USART2EN:
            r   = &RCC_APB1ENR;
            bit = 17;
            break;
        case HW_GATE_USART1EN:
            r   = &RCC_APB2ENR;
            bit = 4;
            break;
        case HW_GATE_SPI1EN:
            r   = &RCC_APB2ENR;
            bit = 12;
            break;
        default: hw_fault("unknown clock gate", 0);
    }
    if (on)
        *r |= 1u << bit;
    else
        *r &= ~(1u << bit);
    (void)*r; /* RM0368 6.3: dummy read so the clock is on before first access */
}

/* ---------------------------------------------------------------- gpio */
void hw_pin_output(hw_pin_t p)
{
    uint32_t b = port_base(p), n = pin_num(p);
    set_field(&GPIO_MODER(b), 2 * n, 2, 1);
}

void hw_pin_input(hw_pin_t p, bool pull_up)
{
    uint32_t b = port_base(p), n = pin_num(p);
    set_field(&GPIO_MODER(b), 2 * n, 2, 0);
    set_field(&GPIO_PUPDR(b), 2 * n, 2, pull_up ? 1u : 0u);
}

void hw_pin_af(hw_pin_t p, uint32_t af)
{
    uint32_t b = port_base(p), n = pin_num(p);
    set_field(&GPIO_AFR(b, n / 8), 4 * (n % 8), 4, af);
    set_field(&GPIO_OSPEEDR(b), 2 * n, 2, 2); /* high speed; push-pull is the reset default */
    set_field(&GPIO_MODER(b), 2 * n, 2, 2);
}

void hw_pin_set(hw_pin_t p)
{
    GPIO_BSRR(port_base(p)) = 1u << pin_num(p);
}
void hw_pin_clear(hw_pin_t p)
{
    GPIO_BSRR(port_base(p)) = 1u << (pin_num(p) + 16);
}
void hw_pin_toggle(hw_pin_t p)
{
    GPIO_ODR(port_base(p)) ^= 1u << pin_num(p);
} /* handlers never preempt */
bool hw_pin_read(hw_pin_t p)
{
    return (GPIO_IDR(port_base(p)) >> pin_num(p)) & 1u;
}

/* ---------------------------------------------------------------- uart */
static uint32_t uart_base(hw_periph_t u)
{
    return u == HW_USART1 ? USART1_BASE : USART2_BASE;
}

void hw_uart_init(hw_periph_t u, uint32_t divisor)
{
    uint32_t b   = uart_base(u);
    USART_BRR(b) = divisor; /* OVER8 = 0: BRR = round(f / baud) (IMP-08) */
    USART_CR1(b) = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void hw_uart_write(hw_periph_t u, uint8_t c)
{
    uint32_t b = uart_base(u);
    while (!(USART_SR(b) & USART_SR_TXE)) {}
    USART_DR(b) = c;
}

/* ---------------------------------------------------------------- spi */
static hw_pin_t spi_cs;

void hw_spi_init(hw_periph_t s, uint32_t prescaler, hw_pin_t cs)
{
    (void)s; /* SPI1 only */
    uint32_t br = 0;
    while ((2u << br) < prescaler) br++;
    spi_cs = cs;
    hw_pin_output(cs);
    hw_pin_set(cs);
    /* mode 0, 8-bit, MSB first, master, software NSS (IMP-45) */
    SPI_CR1(SPI1_BASE) = SPI_CR1_MSTR | (br << 3) | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI_CR1(SPI1_BASE) |= SPI_CR1_SPE;
}

uint8_t hw_spi_transfer(hw_periph_t s, uint8_t out)
{
    (void)s;
    hw_pin_clear(spi_cs);
    while (!(SPI_SR(SPI1_BASE) & SPI_SR_TXE)) {}
    *(volatile uint8_t *)&SPI_DR(SPI1_BASE) = out;
    while (!(SPI_SR(SPI1_BASE) & SPI_SR_RXNE)) {}
    uint8_t in = *(volatile uint8_t *)&SPI_DR(SPI1_BASE);
    while (SPI_SR(SPI1_BASE) & SPI_SR_BSY) {}
    hw_pin_set(spi_cs);
    return in;
}

/* ---------------------------------------------------------------- timers */
static uint32_t tim_base(hw_periph_t t)
{
    return t == HW_TIM2 ? TIM2_BASE : TIM3_BASE;
}

void hw_timer_init(hw_periph_t t, uint32_t psc, uint32_t arr)
{
    uint32_t b  = tim_base(t);
    TIM_PSC(b)  = psc;
    TIM_ARR(b)  = arr;
    TIM_EGR(b)  = 1u; /* UG: load PSC now */
    TIM_SR(b)   = 0u; /* ...and drop the update flag UG just set */
    TIM_DIER(b) = 1u; /* UIE */
    TIM_CR1(b)  = 1u; /* CEN */
}

/* ---------------------------------------------------------------- irqs */
static void nvic_enable(uint32_t n)
{
    NVIC_ISER(n / 32u) = 1u << (n % 32u);
}

void hw_irq_enable(hw_irq_t i)
{
    switch (i) {
        case HW_IRQ_TIM2: nvic_enable(IRQN_TIM2); break;
        case HW_IRQ_TIM3: nvic_enable(IRQN_TIM3); break;
        case HW_IRQ_USART1_RX:
            USART_CR1(USART1_BASE) |= USART_CR1_RXNEIE;
            nvic_enable(IRQN_USART1);
            break;
        case HW_IRQ_USART2_RX:
            USART_CR1(USART2_BASE) |= USART_CR1_RXNEIE;
            nvic_enable(IRQN_USART2);
            break;
        default: hw_fault("unknown irq", 0);
    }
}

void hw_irq_global_enable(void)
{
    __asm volatile("cpsie i" ::: "memory");
}

/* All IRQs share one NVIC priority (reset value 0), so handlers never
 * preempt each other */
void TIM2_IRQHandler(void)
{
    if (TIM_SR(TIM2_BASE) & 1u) {
        TIM_SR(TIM2_BASE) = ~1u;
        hw_on_timer_TIM2();
    }
}

void TIM3_IRQHandler(void)
{
    if (TIM_SR(TIM3_BASE) & 1u) {
        TIM_SR(TIM3_BASE) = ~1u;
        hw_on_timer_TIM3();
    }
}

void USART1_IRQHandler(void)
{
    if (USART_SR(USART1_BASE) & USART_SR_RXNE) hw_on_receive_USART1((uint8_t)USART_DR(USART1_BASE));
}

void USART2_IRQHandler(void)
{
    if (USART_SR(USART2_BASE) & USART_SR_RXNE) hw_on_receive_USART2((uint8_t)USART_DR(USART2_BASE));
}

/* ---------------------------------------------------------------- misc */
void hw_wait_for_interrupt(void)
{
    __asm volatile("wfi");
}

void hw_fault(const char *msg, uint32_t line)
{
    (void)msg;
    (void)line; /* visible in the debugger: r0/r1 */
    __asm volatile("bkpt #0");
    for (;;) {}
}

uint32_t hw_bounds(int32_t i, uint32_t n, uint32_t line)
{
    if (i < 0 || (uint32_t)i >= n) hw_fault("buffer index out of bounds", line);
    return (uint32_t)i;
}
