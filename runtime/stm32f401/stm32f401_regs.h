/*
 * Minimal STM32F401 register map
 */
#ifndef STM32F401_REGS_H
#define STM32F401_REGS_H
#include <stdint.h>

#define REG(addr) (*(volatile uint32_t *)(addr))

/* RCC — RM0368 6.3 (base: 2.3 memory map) */
#define RCC_BASE            0x40023800u
#define RCC_CR              REG(RCC_BASE + 0x00)
#define RCC_PLLCFGR         REG(RCC_BASE + 0x04)
#define RCC_CFGR            REG(RCC_BASE + 0x08)
#define RCC_AHB1ENR         REG(RCC_BASE + 0x30)
#define RCC_APB1ENR         REG(RCC_BASE + 0x40)
#define RCC_APB2ENR         REG(RCC_BASE + 0x44)
#define RCC_CR_HSION        (1u << 0)
#define RCC_CR_HSIRDY       (1u << 1)
#define RCC_CR_HSEON        (1u << 16)
#define RCC_CR_HSERDY       (1u << 17)
#define RCC_CR_HSEBYP       (1u << 18)
#define RCC_CR_PLLON        (1u << 24)
#define RCC_CR_PLLRDY       (1u << 25)
#define RCC_PLLCFGR_SRC_HSE (1u << 22)
/* CFGR: SW[1:0] SWS[3:2] HPRE[7:4] PPRE1[12:10] PPRE2[15:13] */

/* FLASH — RM0368 3.8.1 */
#define FLASH_ACR        REG(0x40023C00u)
#define FLASH_ACR_PRFTEN (1u << 8)
#define FLASH_ACR_ICEN   (1u << 9)
#define FLASH_ACR_DCEN   (1u << 10)

/* GPIO — RM0368 8.4; ports 0x400 apart from GPIOA */
#define GPIOA_BASE      0x40020000u
#define GPIO_MODER(b)   REG((b) + 0x00)
#define GPIO_OTYPER(b)  REG((b) + 0x04)
#define GPIO_OSPEEDR(b) REG((b) + 0x08)
#define GPIO_PUPDR(b)   REG((b) + 0x0C)
#define GPIO_IDR(b)     REG((b) + 0x10)
#define GPIO_ODR(b)     REG((b) + 0x14)
#define GPIO_BSRR(b)    REG((b) + 0x18)
#define GPIO_AFR(b, i)  REG((b) + 0x20 + 4u * (i))

/* USART — RM0368 19.6 */
#define USART1_BASE      0x40011000u
#define USART2_BASE      0x40004400u
#define USART_SR(b)      REG((b) + 0x00)
#define USART_DR(b)      REG((b) + 0x04)
#define USART_BRR(b)     REG((b) + 0x08)
#define USART_CR1(b)     REG((b) + 0x0C)
#define USART_SR_RXNE    (1u << 5)
#define USART_SR_TXE     (1u << 7)
#define USART_CR1_RE     (1u << 2)
#define USART_CR1_TE     (1u << 3)
#define USART_CR1_RXNEIE (1u << 5)
#define USART_CR1_UE     (1u << 13)

/* SPI — RM0368 20.5 */
#define SPI1_BASE    0x40013000u
#define SPI_CR1(b)   REG((b) + 0x00)
#define SPI_SR(b)    REG((b) + 0x08)
#define SPI_DR(b)    REG((b) + 0x0C)
#define SPI_CR1_MSTR (1u << 2)
#define SPI_CR1_SPE  (1u << 6)
#define SPI_CR1_SSI  (1u << 8)
#define SPI_CR1_SSM  (1u << 9)
#define SPI_SR_RXNE  (1u << 0)
#define SPI_SR_TXE   (1u << 1)
#define SPI_SR_BSY   (1u << 7)

/* TIM2/TIM3 — RM0368 13.4 */
#define TIM2_BASE   0x40000000u
#define TIM3_BASE   0x40000400u
#define TIM_CR1(b)  REG((b) + 0x00)
#define TIM_DIER(b) REG((b) + 0x0C)
#define TIM_SR(b)   REG((b) + 0x10)
#define TIM_EGR(b)  REG((b) + 0x14)
#define TIM_PSC(b)  REG((b) + 0x28)
#define TIM_ARR(b)  REG((b) + 0x2C)

/* NVIC (Cortex-M4, PM0214) and IRQ numbers (RM0368 Table 38) */
#define NVIC_ISER(i) REG(0xE000E100u + 4u * (i))
#define IRQN_TIM2    28
#define IRQN_TIM3    29
#define IRQN_SPI1    35
#define IRQN_USART1  37
#define IRQN_USART2  38

#endif
