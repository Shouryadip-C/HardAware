/*
 * hw_runtime.h - the runtime ABI.
 *
 * Generated code calls ONLY these functions. Every target's runtime
 * implements all of them. Ids (hw_pin_t etc.) are the enum values from the
 * generated hw_target_<name>.h, i.e. indexes in the model's lists.
 *
 */
#ifndef HW_RUNTIME_H
#define HW_RUNTIME_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t hw_pin_t;
typedef uint32_t hw_clk_t;
typedef uint32_t hw_gate_t;
typedef uint32_t hw_periph_t;
typedef uint32_t hw_irq_t;

/* ---- clocks (called in this order by generated code ---- */
void hw_flash_wait_states(uint32_t ws);
void hw_bus_div(hw_clk_t divider, uint32_t div);
/* factors[] in model stage order, e.g. HAWK {mul, div}, STM32 {M, N, P} */
void hw_pll_config(hw_clk_t pll, hw_clk_t src, const uint32_t *factors, uint32_t n);
void hw_pll_enable_wait(hw_clk_t pll);
void hw_mux_select(hw_clk_t mux, hw_clk_t src);
void hw_clock_gate(hw_gate_t gate, bool on);

/* ---- gpio ---- */
void hw_pin_output(hw_pin_t p);
void hw_pin_input(hw_pin_t p, bool pull_up);
void hw_pin_af(hw_pin_t p, uint32_t af);
void hw_pin_set(hw_pin_t p);
void hw_pin_clear(hw_pin_t p);
void hw_pin_toggle(hw_pin_t p);
bool hw_pin_read(hw_pin_t p);

/* ---- peripherals ---- */
void hw_uart_init(hw_periph_t u, uint32_t divisor);
void hw_uart_write(hw_periph_t u, uint8_t b); /* blocking */
/* SPI mode 0, 8-bit, MSB first, master; cs is a software chip-select GPIO */
void    hw_spi_init(hw_periph_t s, uint32_t prescaler, hw_pin_t cs);
uint8_t hw_spi_transfer(hw_periph_t s, uint8_t out); /* CS low around the byte */
/* period = (psc+1)*(arr+1) / f_timer; starts the timer */
void hw_timer_init(hw_periph_t t, uint32_t psc, uint32_t arr);
void hw_irq_enable(hw_irq_t irq);
void hw_irq_global_enable(void);

/* ---- misc ---- */
void hw_wait_for_interrupt(void);
void hw_fault(const char *msg, uint32_t line); /* never returns */
/* returns i if 0 <= i < n, else calls hw_fault (dynamic buffer index, IMP-17) */
uint32_t hw_bounds(int32_t i, uint32_t n, uint32_t line);

/*
 * Callbacks: the generated program defines
 *     void hw_on_timer_<TIMER>(void);
 *     void hw_on_receive_<UART>(uint8_t b);
 * The runtime owns the real interrupt vectors, clears flags, reads the
 * received byte, then calls these. All handlers run at one priority, to
 * completion; no handler preempts another.
 */

#endif /* HW_RUNTIME_H */
