# Runtime ABI and simulator

The ABI is `runtime/include/hw_runtime.h`. Read it; it's short. This page covers what the header can't say.

## Who provides what
| Piece | Provided by |
|---|---|
| `hw_runtime.h` (functions, types) | frozen |
| `hw_target_<name>.h` (enum ids, callback prototypes, model tables) | **generated** from the model: `hardaware target-header models/X.json`. The checked-in copies are tested to be up to date. |
| `program.c` (`hw_init`, callbacks, `main`) | the compiler |
| `hawk_runtime.c` / `stm32_runtime.c` | the runtime, one per target |

Ids are indexes into the model's lists: `HW_PIN_PA0 = 0`, … in `pins` order; clocks, gates, peripherals and IRQs likewise.

## Call order the compiler guarantees
`hw_flash_wait_states` → `hw_bus_div` (every divider, model topo order) → `hw_pll_config` + `hw_pll_enable_wait` (active PLLs) → `hw_mux_select` (every mux) → `hw_clock_gate` (ports, then peripherals, model order) → `hw_pin_output/input/af` (pin order) → `hw_uart_init`, `hw_spi_init`, `hw_timer_init` → `hw_irq_enable` (timers, then UART RX) → `hw_irq_global_enable`. From reset this only ever speeds clocks up, so every intermediate state is legal.

## Callbacks
`void hw_on_timer_<TIMER>(void)` and `void hw_on_receive_<UART>(uint8_t b)`, prototypes in the target header. With `HW_TARGET_TABLES` defined, the header also provides weak empty defaults and the dispatch tables `hw_timer_cb[]`, `hw_receive_cb[]` (index = peripheral id). The runtime clears flags, reads the byte, then calls them.

## HAWK simulator behaviour (`runtime/hawk/hawk_runtime.c`)
- **Generic**: computes frequencies from the model tables, so model edits (kata K4) need no code change.
- **Invariants → `FAULT:` and exit 2:** any clock above its max even for one call (e.g. the IMP-03 order bug), too few wait states, PLL reconfigured while selected, mux selecting a stopped PLL, peripheral used with its gate off, pin configured with its port gate off, driving a non-output pin, reading a non-input, registers too wide, IRQ enabled before init.
- `hw_fault` → `FAULT line N:` and exit 3.
- **Virtual time**: handlers take 0 time except `hw_uart_write` (10 bit times) and `hw_spi_transfer` (8 SCK periods). A timer due while a handler runs fires late; a full period missed prints `OVERRUN`.
- **Events**: stimulus before timers on equal times; timers in model order.
- **SPI** talks to an *echo device*: MISO returns the byte from the previous transfer.
- **Env**: `HW_UNTIL=2s|500ms|…` (default 2 s), `HW_STIM=file`:
  ```
  # time  target  event
  0.612s  UART0   rx 'r'
  700ms   UART0   rx 0x41
  1s      PA2     high
  ```
- **Trace** (stable, golden-tested): `[s.micros] EVENT …`, actions inside a handler indented by two spaces, last line `END`.

## STM32 runtime notes (`runtime/stm32f401/`)
Register level (own minimal `stm32f401_regs.h`), C startup and linker script, `make PROG=… flash`. HSE is switched on (bypass per `HW_BOARD_HSE_BYPASS`) on demand by `hw_pll_config`/`hw_mux_select`. PLLQ is set to keep PLL48CK ≤ 48 MHz. All IRQs share NVIC priority 0. `hw_fault` → `bkpt`.
