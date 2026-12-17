/* blink.hw written by hand against the ABI, before any codegen existed
 * Expected: same trace as the
 * compiled examples/hawk/blink.hw. */
#include "hw_runtime.h"
#include "hw_target_hawk_m0.h"

void hw_on_timer_TIM0(void)
{
    hw_pin_toggle(HW_PIN_PC0);
}

int main(void)
{
    hw_flash_wait_states(0);
    hw_bus_div(HW_CLK_APB1, 1);
    hw_bus_div(HW_CLK_APB2, 1);
    hw_mux_select(HW_CLK_SYSCLK, HW_CLK_HSI);
    hw_clock_gate(HW_GATE_GPIOCEN, true);
    hw_clock_gate(HW_GATE_TIM0EN, true);
    hw_pin_output(HW_PIN_PC0);
    hw_timer_init(HW_TIM0, 159, 24999); /* 16 MHz / 160 / 25000 = 250 ms */
    hw_irq_enable(HW_IRQ_TIM0);
    hw_irq_global_enable();
    for (;;) hw_wait_for_interrupt();
}
