# STM32F446RE documents

Every number in `models/stm32f446re.json` and `runtime/stm32f446/` cites one of these documents as `DOC section` (for example `RM0390 6.3.2`).

| File | Document | Rev | Use it for |
|---|---|---|---|
| `RM0390_STM32F446_reference_manual_rev6.pdf` | RM0390, STM32F446xx reference manual | 6 (Mar 2021) | registers, clock tree, PLL ranges, flash wait states, PWR voltage scaling |
| `DS10693_STM32F446xC-E_datasheet_rev10.pdf` | DS10693, STM32F446xC/E datasheet | 10 | pinout, alternate-function table, operating conditions, memory map |
| *(to add)* `UM1724` | STM32 Nucleo-64 boards user manual | | HSE/MCO solder bridges, LD2, B1, ST-LINK VCP |
| *(to add)* `PM0214` | Cortex-M4 programming manual | | NVIC, SysTick, `WFI`, fault handling |
| *(to add)* `ES0298` | STM32F446xC/E errata sheet | | known silicon bugs |

Official sources: <https://www.st.com/en/microcontrollers-microprocessors/stm32f446re.html#documentation> and <https://www.st.com/en/evaluation-tools/nucleo-f446re.html#documentation>.

## Facts already checked

| Fact | Value | Where |
|---|---|---|
| PLLM | 2–63; VCO input 1–2 MHz (2 MHz recommended) | RM0390 6.3.2 |
| PLLN | 50–432; VCO output 100–432 MHz | RM0390 6.3.2 |
| PLLP | 2, 4, 6, 8 | RM0390 6.3.2 |
| PLLR | 2–7 | RM0390 6.3.2 |
| RCC_PLLCFGR reset | `0x2400 3010` (PLLR = 2, PLLQ = 4) | RM0390 6.3.2 |
| AHB / APB2 / APB1 max | 180 / 90 / 45 MHz | RM0390 6.3.3 (HPRE, PPRE2, PPRE1) |
| HCLK max, over-drive off | 168 MHz (180 MHz needs over-drive) | DS10693 6.3.1, Table 16 |
| Voltage scale | Scale 1 for 144–180 MHz; over-drive only at 180 MHz | DS10693 6.3 (flash and voltage-scaling notes) |
| PWR_CR VOS reset | `11` = Scale 1 | RM0390 5.4.1 |
| Flash wait states, 2.7–3.6 V | 0 WS ≤ 30, 1 ≤ 60, 2 ≤ 90, 3 ≤ 120, 4 ≤ 150, 5 ≤ 180 MHz | RM0390 Table 5 |
| System SRAM | 128 KB at `0x2000 0000` (SRAM2 16 KB at `0x2001 C000`) | RM0390 2.2.2 |

Still to check (task P7-01, P7-02): the alternate-function numbers for USART1/2, SPI1 and TIM2/3 (DS10693 Table 11), which pins the LQFP64 package bonds, and the IRQ numbers.
