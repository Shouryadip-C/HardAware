# HardAware language

Every rule here is exercised by a file in `tests/ui/`.

## Program
An optional `target NAME;` followed by items in **any order** (the compiler computes init order): `clock`, `gpio`, `uart`, `spi`, `buffer`, `var`, `every`, `on`. `--target` on the command line must agree with `target` if both are given (E101).

## Tokens
- Comments `// …`; whitespace separates tokens.
- `IDENT` `[A-Za-z_][A-Za-z0-9_]*`, not a keyword. Keywords: `target clock gpio uart spi buffer var in every using on receive toggle set clear let if else true false auto read write byte int`.
- `INT` decimal or `0x` hex, `_` allowed (`1_000`), fits u64 (else E003).
- `FREQ` = INT + `Hz|kHz|MHz` (stored as integer Hz). `DURATION` = INT + `us|ms|s` (stored as integer µs). **Case-sensitive, no space**: `80Mhz` is E002 with a did-you-mean; `80 MHz` lexes as INT then IDENT.
- `CHAR` `'x'` or `'\n' '\r' '\t' '\0' '\\' '\'' '\xHH'` (E004 otherwise); type `byte`.
- No decimal frequencies (`1.5MHz`) in v1.

## Grammar
```ebnf
program     ::= target_decl? item* EOF
item        ::= clock_decl | periph_decl | buffer_decl | var_decl | every_blk | on_blk
clock_decl  ::= "clock" "{" (IDENT "=" value ";")* "}"
periph_decl ::= ("gpio" | "uart" | "spi") IDENT "{" (IDENT "=" value ";")* "}"
value       ::= IDENT | INT | FREQ | "auto"
buffer_decl ::= "buffer" IDENT "[" INT "]" "in" IDENT ";"
var_decl    ::= "var" IDENT "=" ("-"? INT | CHAR | "true" | "false") ";"
every_blk   ::= "every" DURATION ("using" IDENT)? block
on_blk      ::= "on" IDENT "." "receive" "(" IDENT ")" block
block       ::= "{" stmt* "}"
stmt        ::= ("toggle" | "set" | "clear") IDENT ";"
              | IDENT "." "write" "(" expr ")" ";"
              | "let" IDENT "=" expr ";"
              | lvalue "=" expr ";"
              | "if" expr block ("else" (block | if_stmt))?
lvalue      ::= IDENT ("[" expr "]")?
expr        ::= and_expr ("||" and_expr)*
and_expr    ::= cmp ("&&" cmp)*
cmp         ::= sum (("=="|"!="|"<"|">"|"<="|">=") sum)?      // a < b < c is E014
sum         ::= unary (("+"|"-") unary)*
unary       ::= ("!" | "-") unary | atom
atom        ::= INT | CHAR | "true" | "false" | IDENT "." "read" "(" ")"
              | ("byte" | "int") "(" expr ")" | lvalue | "(" expr ")"
```
Error recovery: after an error, skip to `;`, the `}` closing the current block, or an item keyword at depth 0. A missing `;` right before `}` or an item keyword is reported once (E010) and treated as present. A declaration whose property list had a syntax error does not also report missing properties.

## Declarations
**`clock { … }`** (at most one; a second is E106). Keys come from the model (E307 otherwise):
- a frequency key for every clock node with `"user": true` (`sysclk`, `apb1`, …): a FREQ or `auto`;
- a select key for every mux/PLL with `select_key` (`sysclk_src`, `pll_src`): an input name or `auto`;
- `flash_wait_states = N;` overrides the computed value (E403 if too low).

**Omitted keys keep the chip's reset value** (`reset` in the model). An omitted divider whose reset divisor would push its bus over the limit is **E301**. A mux given a frequency but no select key uses the first input (model order) that can produce it. A mux whose select key names a PLL needs a frequency (E305).

**`gpio NAME { pin = P | auto; mode = output | input | input_pullup; }`**: `pin` may be a board alias (`LD2`). Pins reserved by the board are E206.

**`uart INST { tx = …; rx = …; baud = N; }`**: INST must be a model `uart` (E103/E104); each required signal must be given (E203); `baud` is a plain integer (E107 if missing, E108 if wrong shape). The RX interrupt is enabled iff an `on INST.receive` exists.

**`spi INST { sclk mosi miso cs = …; freq = F; }`**: `freq` is the **maximum** SCK; the compiler picks the smallest prescaler with SCK ≤ freq (E404 if none). `freq = auto` is E108. CS is a software GPIO, low around each byte. Mode 0, 8-bit, MSB first, master.

**`buffer NAME[N] in REGION;`**: N zero-initialised bytes. The region must exist (E501), be writable and non-device (E503), and have room after `reserved`, all `var`s and earlier buffers (E502).

**`var NAME = literal;`**: global, persistent, mutable. Type from the literal: INT → int (4 B), CHAR → byte, bool. Placed in `default_data_region`.

**`every DURATION (using TIMER)? { … }`**: one hardware timer per block (E204 if too few; E205 for a bad or duplicate `using`). The period must be **exact** on the timer (E402). Without `using`: the solver picks if the program has any `auto`, else the lowest free timer on which the period is exact. 0 is E405; < 10 µs is W004.

**`on UART.receive(b) { … }`**: UART must be a declared uart (E607); one per uart (E106); `b : byte`, read-only (E604).

## Types
`byte` (0..255, wraps), `int` (32-bit two's complement, **wraps**; no C UB), `bool`; handles `pin<output>`, `pin<input>`, `uart`, `spi`, `buffer[N]`.
- Integer literals are untyped: a literal ≤ 255 becomes `byte` where a byte is expected, else `int`.
- `byte ⊕ byte → byte`, `byte ⊕ int → int`, `+ -` only; comparisons on numbers (promoted) or `==`/`!=` on bools; `&& || !` on bool.
- Assignment needs equal types (literal adaptation allowed): use `byte(e)` (truncate) / `int(e)` (zero-extend).
- `if` needs bool (E606).
- `toggle/set/clear` need `pin<output>` (E601). `X.read()`: input pin → bool, spi → byte (sends 0x00), uart → E605.
- `X.write(e)`: uart or spi, `e : byte`.
- `buf[i]`: constant `i ≥ N` is E504; dynamic indexes are checked at run time (`hw_bounds`).
- `let` is local to its block (E106 if repeated in the same block); unknown names are E603 with did-you-mean.

## Execution model
After init, `main` sleeps (`hw_wait_for_interrupt`). Handlers are interrupts of **one priority, run to completion, never preempted**, so `var`s need no locks. `UART.write` blocks until the byte is sent. `let` locals reset on every run; `var`s persist.
