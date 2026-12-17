# Error code registry

`hardaware explain <CODE>` prints the text.

## Lexical & syntax

| Code | Meaning | Explanation |
|---|---|---|
| E001 | unexpected character | The lexer found a character that cannot start any token, e.g. `@` or `#`. |
| E002 | unknown unit suffix | A number was followed directly by letters that are not a unit. Units are case-sensitive: Hz kHz MHz for frequencies, us ms s for durations. `80Mhz` is wrong; write `80MHz`. |
| E003 | number too large | An integer literal (after applying its unit) does not fit in 64 bits. |
| E004 | invalid character literal | A character literal is unterminated, empty, has more than one character, or uses an unknown escape. Valid escapes: \n \r \t \0 \\ \' \xHH. |
| E010 | unexpected token | The parser expected one thing and found another. It skips to the next `;`, `}` or item keyword and continues, so later errors are still reported. |
| E011 | unexpected end of file | The file ended in the middle of a declaration or block; usually a missing `}`. |
| E012 | expected an item | At the top level only `target`, `clock`, `gpio`, `uart`, `spi`, `buffer`, `var`, `every` and `on` may appear. |
| E013 | invalid statement | Statements are: toggle/set/clear X; X.write(e); let x = e; x = e; buf[i] = e; if ... {}. |
| E014 ★ | chained comparison | Comparisons do not associate: `a < b < c` is an error. Write `a < b && b < c`. |

## Names

| Code | Meaning | Explanation |
|---|---|---|
| E101 | target problem | No target was given (`target x;` or `--target x`), the two disagree, or no model file models/<x>.json exists. |
| E102 | unknown pin | The pin name is not in the target model's `pins` list or the board's `aliases`. |
| E103 | unknown peripheral instance | The target model has no peripheral with this name. |
| E104 | peripheral kind mismatch | The instance exists but is a different kind, e.g. `uart SPI0 { ... }`. |
| E105 | unknown property | This declaration kind has no such property. The help line suggests the closest valid name. |
| E106 | duplicate declaration | A name, instance, property, clock block or receive handler was declared twice. The first declaration is labelled. |
| E107 ★ | missing required property | A non-signal property that has no default was left out, e.g. `baud` on a uart or `mode` on a gpio. |
| E108 | invalid property value | The value has the wrong shape for the property, e.g. `baud = PA0;` or `freq = auto;` (SPI freq cannot be auto). |

## Resources

| Code | Meaning | Explanation |
|---|---|---|
| E201 | pin cannot carry signal | The target model does not route this signal to this pin. The label lists what the pin supports; the help lists the valid pins. |
| E202 | pin conflict | Two declarations claim the same physical pin. |
| E203 | missing required signal | A required signal (e.g. uart `rx`) was not given. Write a pin or `auto`. |
| E204 | too few timers | Each `every` block needs its own hardware timer and the target has fewer timers than blocks. |
| E205 | bad `using` timer | `using X` names something that is not a timer, or a timer already used by another `every` block. |
| E206 ★ | pin reserved by the board | The board model reserves this pin (e.g. PA13/PA14 are the ST-LINK debug pins). Using it would cut off the debugger. |

## Clocks

| Code | Meaning | Explanation |
|---|---|---|
| E301 | clock above limit | The clock node would run faster than the model's `max_hz` for it. This includes omitted settings: an omitted divider keeps its reset value, which may be too fast once its parent speeds up. |
| E302 | child clock faster than parent | A divider can only slow its input down, so a child clock cannot be faster than its source. |
| E303 | clock not reachable | No legal divider/PLL setting produces exactly this frequency. The label lists the nearest reachable values. |
| E304 | PLL range violated | The frequency would be reachable if the PLL's intermediate (VCO) frequency ranges were ignored, but every setting that produces it violates them. |
| E305 ★ | PLL frequency undetermined | A mux selects a PLL but no frequency was given, so the compiler cannot choose PLL factors. Set the mux's frequency (e.g. `sysclk = 80MHz;`). |
| E307 | unknown clock key | The key is not a settable clock of this target. Settable keys are clock nodes marked `user` plus each mux/PLL `select_key` and `flash_wait_states`. |

## Timing

| Code | Meaning | Explanation |
|---|---|---|
| E401 | baud error too high | round(f_clk / baud) gives an actual baud rate whose error exceeds the UART's tolerance, or the divisor is out of range. |
| E402 | timer period not representable | The period must be produced exactly by (psc+1)*(arr+1)/f_timer within the prescaler and counter widths. Remember the timer x2 rule. |
| E403 | too few flash wait states | `flash_wait_states` is set by hand lower than the core clock needs. |
| E404 | SPI frequency unreachable | Even the largest SPI prescaler gives an SCK faster than the requested maximum `freq`. |
| E405 | zero duration | `every 0ms` would run continuously; periods must be > 0. |

## Memory

| Code | Meaning | Explanation |
|---|---|---|
| E501 | unknown memory region | The buffer names a region that is not in the model's memory map. |
| E502 | region full | The buffer does not fit in the region after the reserved bytes, vars and earlier buffers. |
| E503 | region not writable | Buffers need a writable, non-device region (not flash, not the peripheral space). |
| E504 | constant index out of bounds | A constant buffer index is >= the buffer size. Dynamic indexes are checked at run time instead. |

## Types

| Code | Meaning | Explanation |
|---|---|---|
| E601 | invalid operation for handle | e.g. toggling an input pin, reading an output pin, writing to a gpio, or using a name that is not a handle. |
| E602 | type mismatch | Operand or argument types do not match the rules. Use byte(e) / int(e) to convert. |
| E603 | unknown name | The name is not a local, var, buffer or declared handle. The help suggests a close match. |
| E604 | not assignable | Only `let` locals, `var`s and buffer elements can be assigned. Handles and the receive parameter are read-only. |
| E605 | uart read not allowed | UART bytes arrive only through `on X.receive(b)`. A polling read inside a handler could block forever. |
| E606 | condition is not bool | `if` conditions must be bool; there is no integer truthiness. Write `if n != 0`. |
| E607 | receive on non-uart | `on X.receive` needs X to be a declared uart. |

## Solver

| Code | Meaning | Explanation |
|---|---|---|
| E700 | no assignment (fallback) | The backtracking fallback found no solution; it cannot name a minimal conflict. Install z3 for an explanation. |
| E701 | pin requirements conflict | No pin assignment satisfies all listed requirements (Z3 unsat core). |
| E702 | clock requirements conflict | No clock configuration satisfies all listed requirements (Z3 unsat core). |
| E703 | solver unavailable or timed out | `auto` needs the z3 executable (or --no-solver). Check `z3 --version` or pass --z3 <path>. |
| E704 | timer requirements conflict | No timer allocation satisfies all listed requirements (Z3 unsat core). |

## Warnings

| Code | Meaning | Explanation |
|---|---|---|
| W001 | unused declaration | A declared gpio/buffer/var is never used by any handler. |
| W002 | baud error above half tolerance | The baud error is legal but more than half the tolerance; communication may be marginal. |
| W004 | very short period | Periods below 10 us leave almost no time for the handler to run. |
