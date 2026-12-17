/*
 * Cortex-M4 startup for STM32F401 in C: vector table, copy
 * .data, zero .bss, call main. Replaces ST's startup_stm32f401xe.s. Vector positions: RM0368 Table 38.
 */
#include <stdint.h>

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int             main(void);

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) *dst++ = *src++;
    for (uint32_t *dst = &_sbss; dst < &_ebss;) *dst++ = 0;
    main();
    for (;;) {}
}

void Default_Handler(void)
{
    for (;;) {} /* unexpected interrupt: break here in the debugger */
}

#define WEAK __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void) WEAK;
void HardFault_Handler(void) WEAK;
void MemManage_Handler(void) WEAK;
void BusFault_Handler(void) WEAK;
void UsageFault_Handler(void) WEAK;
void SVC_Handler(void) WEAK;
void DebugMon_Handler(void) WEAK;
void PendSV_Handler(void) WEAK;
void SysTick_Handler(void) WEAK;
void TIM2_IRQHandler(void) WEAK;
void TIM3_IRQHandler(void) WEAK;
void SPI1_IRQHandler(void) WEAK;
void USART1_IRQHandler(void) WEAK;
void USART2_IRQHandler(void) WEAK;

#define IRQ(n) (16 + (n))
__attribute__((section(".isr_vector"), used)) void (*const vectors[16 + 85])(void) = {
    [0]       = (void (*)(void))(&_estack),
    [1]       = Reset_Handler,
    [2]       = NMI_Handler,
    [3]       = HardFault_Handler,
    [4]       = MemManage_Handler,
    [5]       = BusFault_Handler,
    [6]       = UsageFault_Handler,
    [11]      = SVC_Handler,
    [12]      = DebugMon_Handler,
    [14]      = PendSV_Handler,
    [15]      = SysTick_Handler,
    [IRQ(28)] = TIM2_IRQHandler,
    [IRQ(29)] = TIM3_IRQHandler,
    [IRQ(35)] = SPI1_IRQHandler,
    [IRQ(37)] = USART1_IRQHandler,
    [IRQ(38)] = USART2_IRQHandler,
};
