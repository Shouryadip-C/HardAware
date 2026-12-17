/* Using a peripheral before its clock gate is on must FAULT (exit 2). */
#include "hw_runtime.h"
#include "hw_target_hawk_m0.h"

int main(void) {
    hw_uart_init(HW_UART0, 139);
    return 0;
}
