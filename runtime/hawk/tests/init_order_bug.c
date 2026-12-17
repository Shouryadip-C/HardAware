/* runtime test original init order set
 * the APB1 prescaler AFTER switching SYSCLK to 80 MHz, so APB1 briefly ran at
 * 80 MHz (> 50 MHz max). The simulator must catch it. Expected: FAULT, exit 2. */
#include "hw_runtime.h"
#include "hw_target_hawk_m0.h"

int main(void)
{
    static const uint32_t f[] = { 5, 1 };
    hw_flash_wait_states(1);
    hw_pll_config(HW_CLK_PLL, HW_CLK_HSI, f, 2);
    hw_pll_enable_wait(HW_CLK_PLL);
    hw_mux_select(HW_CLK_SYSCLK, HW_CLK_PLL); /* APB1 still /1 -> 80 MHz: FAULT here */
    hw_bus_div(HW_CLK_APB1, 2);
    return 0;
}
