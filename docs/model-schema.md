# Target model

A model is one JSON file of **static** chip facts (`models/<name>.json`). Structure: `models/schema/target.schema.json` (JSON Schema 2020-12). Meaning: `hardaware model-lint` (rules at the end). The compiler has no chip-specific code; adding a chip = adding a file.

## Top level
| Field | Meaning |
|---|---|
| `name`, `schema_version` (=1), `description` | |
| `pins` | all pin names **in solver preference order** (index = solver id, lowest preferred) |
| `gpio_ports` | `PORT: {pins, gate}`: which clock gate a pin's port needs |
| `gpio_modes` | allowed `mode =` values |
| `clocks` | clock tree nodes (below), any order |
| `flash_clock` | node the wait-state table is keyed by (default `sysclk`; STM32: `ahb` = HCLK) |
| `flash_wait_states` | `[[max_hz, ws], …]` ascending: first row with f ≤ max_hz |
| `peripherals` | `NAME: {kind, clock, gate, irqs, signals, …}` |
| `irqs` | interrupt names the runtime understands |
| `memory` | `[{name, start, end, perm, reserved, device}]` |
| `default_data_region` | where `var`s live |
| `board` | optional: `{name, clocks: {hse: {hz, bypass}}, aliases: {LD2: PA5}, reserved: {PA13: "SWDIO"}}` |
| `ref` / `*_ref` | document + section for every number (real chips) |

## Clock nodes
Every intermediate frequency is integer Hz (non-integer settings are skipped).

| `kind` | Fields | Output |
|---|---|---|
| `fixed` | `hz`, or `board: true` (from `board.clocks.<name>.hz`) | constant |
| `pll` | `inputs` (fixed nodes), `select_key?`, `reset` (input), `max_hz`, `stages: [{name, op: mul\|div, range:[lo,hi] \| set:[…], out_hz?:[lo,hi]}]` | input through each stage in order; each stage output inside its `out_hz` |
| `mux` | `inputs`, `select_key`, `max_hz`, `reset` (input), `user` | the selected input |
| `divider` | `input`, `set`, `max_hz`, `reset` (divisor), `timer_x2`, `user` | input ÷ d; timers on it run ×2 when d ≠ 1 if `timer_x2` |

`user: true` makes the node's name a frequency key in `clock { }`. PLL witness rule: the lexicographically smallest stage values (in stage order) that produce the frequency.

## Peripherals
| `kind` | Extra fields | Compiler formula |
|---|---|---|
| `uart` | `baud: {divisor_min, divisor_max, max_error_pct}`, `irqs.receive` | d = round(f/baud), error = (f/d − baud)/baud |
| `spi` | `prescalers` | smallest p with f/p ≤ freq |
| `timer` | `width`, `prescaler_bits`, `irqs.update` | (psc+1)(arr+1) = f_tim·T, exact; finest decimal tick that fits |

`signals: {tx: {required, pins: {PA0: AF}, software?, any_pin?}}`. A signal's `pins` map is the **only** source of truth for E201. `software: true` = driven as a GPIO by the runtime (SPI CS); `any_pin: true` = any GPIO pin allowed (needs `software`).

## Lint rules (`hardaware model-lint`)
Pins in ports/signals/aliases/reserved exist; every pin is in a port · clock inputs exist, tree is acyclic, `reset` values legal, PLL inputs are fixed nodes, no divider fed directly by a PLL · `flash_clock` exists, WS table ascending and covers its max · regions don't overlap, `reserved` < size, `default_data_region` exists · peripheral clocks exist, gates unique, irqs listed · kind-specific fields present · real-chip models: warning for any clock or peripheral without `ref`.

## Kata K4 (proves targets are data)
Add `GPIOD` (`PD0–PD3`, gate `GPIODEN`) and a `UART2` to `hawk_m0.json`, regenerate the header (`hardaware target-header models/hawk_m0.json > runtime/hawk/hw_target_hawk_m0.h`), write a program using them: it compiles **and simulates** with no code change, because the simulator is driven by the generated tables.
