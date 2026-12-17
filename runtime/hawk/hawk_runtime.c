/*
 * HAWK-M0 host simulator.
 *
 * Implements hw_runtime.h on a laptop with virtual time. It is written
 * against the model tables in hw_target_hawk_m0.h (HW_TARGET_TABLES), so a
 * change to models/hawk_m0.json + regenerating the header is all it takes
 * to simulate a modified chip.
 *
 * Environment:
 *   HW_UNTIL=<seconds>   stop time (default 2)
 *   HW_STIM=<file>       stimulus file, one event per line:
 *                          0.612s  UART0 rx 'r'
 *                          700ms   UART0 rx 0x41
 *                          1s      PA2 high
 * SPI peripherals talk to a simulated echo device (see hw_spi_transfer).
 *
 * Output: a trace on stdout, stable format, compared against golden files.
 * Second line of defence: any hardware rule broken at run time (un-gated
 * peripheral, transient overclock, too few wait states, driving a non-output
 * pin) prints FAULT and exits with status 2. hw_fault() exits with 3.
 */
#define HW_TARGET_TABLES
#include "hw_runtime.h"
#include "hw_target_hawk_m0.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------------------------------------------------------------- state */
enum pin_mode { PIN_UNCONF, PIN_OUT, PIN_IN, PIN_AF, PIN_CS };

static uint64_t now_ns;
static uint64_t until_ns = 2000000000ull;
static int      in_handler;

static uint32_t clk_div[HW_CLK_COUNT];
static int32_t  clk_sel[HW_CLK_COUNT];
static uint32_t pll_f[HW_CLK_COUNT][4];
static bool     pll_on[HW_CLK_COUNT];
static uint32_t flash_ws;

static bool          gate_on[HW_GATE_COUNT];
static enum pin_mode pin_mode[HW_PIN_COUNT];
static bool          pin_level[HW_PIN_COUNT];

static struct
{
    bool     init;
    uint32_t div;      /* uart divisor / spi prescaler */
    hw_pin_t cs;       /* spi */
    uint8_t  last;     /* spi echo device: byte shifted in by the previous transfer */
    uint32_t psc, arr; /* timer */
    uint64_t period_ns, due_ns;
} per[HW_PERIPH_COUNT];

static bool irq_on[HW_IRQ_COUNT];
static bool irq_global;

/* ---------------------------------------------------------------- trace */
static void trace(const char *fmt, ...)
{
    va_list ap;
    printf("[%llu.%06llu] %s", (unsigned long long)(now_ns / 1000000000ull),
           (unsigned long long)(now_ns % 1000000000ull / 1000ull), in_handler ? "  " : "");
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
}

static void sim_abort(const char *fmt, ...)
{
    va_list ap;
    printf("[%llu.%06llu] FAULT: ", (unsigned long long)(now_ns / 1000000000ull),
           (unsigned long long)(now_ns % 1000000000ull / 1000ull));
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
    exit(2);
}

/* ---------------------------------------------------------------- clocks */
static uint64_t clk_hz(int n)
{
    switch (hw_clk_kind[n]) {
        case HW_CLK_KIND_FIXED: return hw_clk_fixed_hz[n];
        case HW_CLK_KIND_PLL:
        {
            if (!pll_on[n]) return 0;
            uint64_t f = clk_hz(clk_sel[n]);
            for (int i = 0; i < hw_pll_nstages[n]; i++)
                f = hw_pll_stage_op[n][i] == '*' ? f * pll_f[n][i] : f / pll_f[n][i];
            return f;
        }
        case HW_CLK_KIND_MUX: return clk_hz(clk_sel[n]);
        default: return clk_hz(hw_clk_input[n]) / clk_div[n];
    }
}

static uint64_t timer_clk(hw_periph_t t)
{
    int      c = hw_periph_clk[t];
    uint64_t f = clk_hz(c);
    if (hw_clk_kind[c] == HW_CLK_KIND_DIVIDER && hw_clk_timer_x2[c] && clk_div[c] != 1) f *= 2;
    return f;
}

/* Every node within its limit and enough wait states — checked after EVERY
 * clock change, so a transient overclock (IMP-03) is caught. */
static void check_clocks(void)
{
    for (int n = 0; n < HW_CLK_COUNT; n++) {
        uint64_t f = clk_hz(n);
        if (hw_clk_max_hz[n] && f > hw_clk_max_hz[n])
            sim_abort("%s at %llu Hz exceeds its maximum %llu Hz", hw_clk_name[n], (unsigned long long)f,
                      (unsigned long long)hw_clk_max_hz[n]);
    }
    uint64_t f = clk_hz(HW_FLASH_CLK);
    for (int i = 0; i < HW_FLASH_WS_COUNT; i++) {
        if (f <= hw_flash_ws_max_hz[i]) {
            if (flash_ws < hw_flash_ws[i])
                sim_abort("%s at %llu Hz needs %u flash wait states, have %u", hw_clk_name[HW_FLASH_CLK],
                          (unsigned long long)f, hw_flash_ws[i], flash_ws);
            return;
        }
    }
    sim_abort("%s at %llu Hz is above the wait-state table", hw_clk_name[HW_FLASH_CLK], (unsigned long long)f);
}

static void sim_reset(void)
{
    for (int n = 0; n < HW_CLK_COUNT; n++) {
        if (hw_clk_kind[n] == HW_CLK_KIND_DIVIDER)
            clk_div[n] = (uint32_t)hw_clk_reset[n];
        else
            clk_sel[n] = hw_clk_reset[n];
    }
}

static bool mux_uses(int pll)
{
    for (int n = 0; n < HW_CLK_COUNT; n++)
        if (hw_clk_kind[n] == HW_CLK_KIND_MUX && clk_sel[n] == pll) return true;
    return false;
}

void hw_flash_wait_states(uint32_t ws)
{
    flash_ws = ws;
    trace("FLASH wait_states=%u", ws);
    check_clocks();
}

void hw_bus_div(hw_clk_t d, uint32_t div)
{
    if (hw_clk_kind[d] != HW_CLK_KIND_DIVIDER) sim_abort("hw_bus_div on %s, which is not a divider", hw_clk_name[d]);
    clk_div[d] = div;
    trace("CLK %s div=%u -> %llu Hz", hw_clk_name[d], div, (unsigned long long)clk_hz(d));
    check_clocks();
}

void hw_pll_config(hw_clk_t pll, hw_clk_t src, const uint32_t *f, uint32_t n)
{
    if (mux_uses((int)pll)) sim_abort("reconfiguring %s while it is selected", hw_clk_name[pll]);
    if (n != hw_pll_nstages[pll]) sim_abort("%s needs %u factors, got %u", hw_clk_name[pll], hw_pll_nstages[pll], n);
    clk_sel[pll] = (int32_t)src;
    char buf[64] = "";
    for (uint32_t i = 0; i < n; i++) {
        pll_f[pll][i] = f[i];
        snprintf(buf + strlen(buf), sizeof buf - strlen(buf), "%s%c%u", i ? " " : "", hw_pll_stage_op[pll][i], f[i]);
    }
    trace("CLK %s src=%s %s", hw_clk_name[pll], hw_clk_name[src], buf);
}

void hw_pll_enable_wait(hw_clk_t pll)
{
    pll_on[pll] = true;
    trace("CLK %s locked -> %llu Hz", hw_clk_name[pll], (unsigned long long)clk_hz(pll));
    check_clocks();
}

void hw_mux_select(hw_clk_t mux, hw_clk_t src)
{
    if (hw_clk_kind[src] == HW_CLK_KIND_PLL && !pll_on[src])
        sim_abort("%s selects %s, which is not running", hw_clk_name[mux], hw_clk_name[src]);
    clk_sel[mux] = (int32_t)src;
    trace("CLK %s src=%s -> %llu Hz", hw_clk_name[mux], hw_clk_name[src], (unsigned long long)clk_hz(mux));
    check_clocks();
}

void hw_clock_gate(hw_gate_t g, bool on)
{
    gate_on[g] = on;
    trace("GATE %s %s", hw_gate_name[g], on ? "on" : "off");
}

/* ---------------------------------------------------------------- gpio */
static void need_port(hw_pin_t p)
{
    if (!gate_on[hw_pin_gate[p]])
        sim_abort("%s configured while its port clock %s is off", hw_pin_name[p], hw_gate_name[hw_pin_gate[p]]);
}

void hw_pin_output(hw_pin_t p)
{
    need_port(p);
    pin_mode[p]  = PIN_OUT;
    pin_level[p] = false;
    trace("PIN %s output", hw_pin_name[p]);
}

void hw_pin_input(hw_pin_t p, bool pull_up)
{
    need_port(p);
    pin_mode[p]  = PIN_IN;
    pin_level[p] = pull_up;
    trace("PIN %s input%s", hw_pin_name[p], pull_up ? " pull-up" : "");
}

void hw_pin_af(hw_pin_t p, uint32_t af)
{
    need_port(p);
    pin_mode[p] = PIN_AF;
    trace("PIN %s af=%u", hw_pin_name[p], af);
}

static void drive(hw_pin_t p, int how)
{
    if (pin_mode[p] != PIN_OUT) sim_abort("%s driven but it is not a gpio output", hw_pin_name[p]);
    pin_level[p] = how < 0 ? !pin_level[p] : how;
    trace("PIN %s %s -> %d", hw_pin_name[p], how < 0 ? "toggle" : how ? "set" : "clear", pin_level[p]);
}

void hw_pin_set(hw_pin_t p)
{
    drive(p, 1);
}
void hw_pin_clear(hw_pin_t p)
{
    drive(p, 0);
}
void hw_pin_toggle(hw_pin_t p)
{
    drive(p, -1);
}

bool hw_pin_read(hw_pin_t p)
{
    if (pin_mode[p] != PIN_IN) sim_abort("%s read but it is not an input", hw_pin_name[p]);
    return pin_level[p];
}

/* ---------------------------------------------------------------- peripherals */
static void need_gate(hw_periph_t u)
{
    if (!gate_on[hw_periph_gate[u]])
        sim_abort("%s used while its clock gate %s is off", hw_periph_name[u], hw_gate_name[hw_periph_gate[u]]);
}

void hw_uart_init(hw_periph_t u, uint32_t divisor)
{
    need_gate(u);
    if (divisor == 0) sim_abort("%s divisor 0", hw_periph_name[u]);
    per[u].init = true;
    per[u].div  = divisor;
    uint64_t f  = clk_hz(hw_periph_clk[u]);
    trace("%s init divisor=%u -> %llu baud", hw_periph_name[u], divisor,
          (unsigned long long)((f + divisor / 2) / divisor));
}

static void show_byte(char *buf, size_t n, uint8_t b)
{
    if (b >= 32 && b < 127)
        snprintf(buf, n, "0x%02x '%c'", b, b);
    else
        snprintf(buf, n, "0x%02x", b);
}

void hw_uart_write(hw_periph_t u, uint8_t b)
{
    if (!per[u].init) sim_abort("%s write before init", hw_periph_name[u]);
    char s[16];
    show_byte(s, sizeof s, b);
    trace("%s tx %s", hw_periph_name[u], s);
    /* blocking: 10 bit times (start + 8 data + stop) of virtual time */
    uint64_t baud = clk_hz(hw_periph_clk[u]) / per[u].div;
    now_ns += 10ull * 1000000000ull / baud;
}

void hw_spi_init(hw_periph_t s, uint32_t prescaler, hw_pin_t cs)
{
    need_gate(s);
    need_port(cs);
    per[s].init   = true;
    per[s].div    = prescaler;
    per[s].cs     = cs;
    pin_mode[cs]  = PIN_CS;
    pin_level[cs] = true;
    trace("%s init prescaler=%u -> SCK %llu Hz, CS %s", hw_periph_name[s], prescaler,
          (unsigned long long)(clk_hz(hw_periph_clk[s]) / prescaler), hw_pin_name[cs]);
}

uint8_t hw_spi_transfer(hw_periph_t s, uint8_t out)
{
    if (!per[s].init) sim_abort("%s transfer before init", hw_periph_name[s]);
    /* simulated device: an 8-bit shift register, so MISO returns the byte
     * sent in the previous transfer (write 'a', then read() gives 'a') */
    uint8_t in  = per[s].last;
    per[s].last = out;
    char a[16], b[16];
    show_byte(a, sizeof a, out);
    show_byte(b, sizeof b, in);
    trace("%s xfer out %s in %s (CS %s low)", hw_periph_name[s], a, b, hw_pin_name[per[s].cs]);
    now_ns += 8ull * 1000000000ull * per[s].div / clk_hz(hw_periph_clk[s]);
    return in;
}

void hw_timer_init(hw_periph_t t, uint32_t psc, uint32_t arr)
{
    need_gate(t);
    if ((uint64_t)psc >= (1ull << hw_timer_psc_bits[t]) || (uint64_t)arr >= (1ull << hw_timer_width[t]))
        sim_abort("%s psc=%u arr=%u do not fit the registers", hw_periph_name[t], psc, arr);
    uint64_t f       = timer_clk(t);
    per[t].init      = true;
    per[t].psc       = psc;
    per[t].arr       = arr;
    per[t].period_ns = (uint64_t)(((unsigned __int128)(psc + 1ull) * (arr + 1ull) * 1000000000ull) / f);
    per[t].due_ns    = now_ns + per[t].period_ns;
    trace("%s init psc=%u arr=%u clk=%llu Hz -> period %llu.%06llu s", hw_periph_name[t], psc, arr,
          (unsigned long long)f, (unsigned long long)(per[t].period_ns / 1000000000ull),
          (unsigned long long)(per[t].period_ns % 1000000000ull / 1000ull));
}

void hw_irq_enable(hw_irq_t i)
{
    int p = hw_irq_periph[i];
    if (p >= 0 && !per[p].init) sim_abort("IRQ %s enabled before %s is initialised", hw_irq_name[i], hw_periph_name[p]);
    irq_on[i] = true;
    trace("IRQ %s enabled", hw_irq_name[i]);
}

void hw_irq_global_enable(void)
{
    irq_global = true;
    trace("IRQ global enable");
}

/* ---------------------------------------------------------------- misc */
void hw_fault(const char *msg, uint32_t line)
{
    printf("[%llu.%06llu] FAULT line %u: %s\n", (unsigned long long)(now_ns / 1000000000ull),
           (unsigned long long)(now_ns % 1000000000ull / 1000ull), line, msg);
    fflush(stdout);
    exit(3);
}

uint32_t hw_bounds(int32_t i, uint32_t n, uint32_t line)
{
    if (i < 0 || (uint32_t)i >= n) {
        char m[64];
        snprintf(m, sizeof m, "buffer index %d out of bounds (size %u)", i, n);
        hw_fault(m, line);
    }
    return (uint32_t)i;
}

/* ---------------------------------------------------------------- stimulus */
#define MAX_STIM 1024
static struct stim
{
    uint64_t t;
    int      periph;
    int      pin;
    int      value;
} stim[MAX_STIM];
static int nstim, next_stim;

static uint64_t parse_time(const char *s)
{
    char  *end;
    double v = strtod(s, &end);
    if (!strcmp(end, "us")) return (uint64_t)(v * 1e3 + 0.5);
    if (!strcmp(end, "ms")) return (uint64_t)(v * 1e6 + 0.5);
    return (uint64_t)(v * 1e9 + 0.5); /* "s" or bare seconds */
}

static int find(const char *const *names, int n, const char *name)
{
    for (int i = 0; i < n; i++)
        if (!strcmp(names[i], name)) return i;
    return -1;
}

static void load_stimulus(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) sim_abort("cannot open HW_STIM file %s", path);
    char line[256];
    int  ln = 0;
    while (fgets(line, sizeof line, f)) {
        ln++;
        char *hash = strchr(line, '#');
        if (hash) *hash = 0;
        char ts[32], who[32], a1[32] = "", a2[32] = "";
        int  k = sscanf(line, "%31s %31s %31s %31s", ts, who, a1, a2);
        if (k <= 0) continue;
        if (nstim == MAX_STIM) sim_abort("too many stimulus events");
        struct stim *s = &stim[nstim];
        s->t           = parse_time(ts);
        s->periph      = find(hw_periph_name, HW_PERIPH_COUNT, who);
        s->pin         = find(hw_pin_name, HW_PIN_COUNT, who);
        if (s->periph >= 0 && k == 4 && !strcmp(a1, "rx")) {
            if (a2[0] == '\'')
                s->value = (unsigned char)a2[1];
            else
                s->value = (int)strtol(a2, NULL, 0);
        }
        else if (s->pin >= 0 && k == 3) {
            s->value = !strcmp(a1, "high");
        }
        else {
            sim_abort("%s:%d: cannot parse stimulus line", path, ln);
        }
        if (nstim && s->t < stim[nstim - 1].t) sim_abort("%s:%d: stimulus times must be ascending", path, ln);
        nstim++;
    }
    fclose(f);
}

/* ---------------------------------------------------------------- event loop */
static int started;

static void start(void)
{
    started       = 1;
    const char *u = getenv("HW_UNTIL");
    if (u) until_ns = parse_time(u);
    const char *s = getenv("HW_STIM");
    if (s) load_stimulus(s);
}

static bool timer_live(int t)
{
    return hw_periph_kind[t] == HW_PERIPH_KIND_TIMER && per[t].init && irq_global && irq_on[hw_periph_irq[t]];
}

void hw_wait_for_interrupt(void)
{
    if (!started) start();
    /* next event: stimulus first on ties, then timers in model order */
    uint64_t best  = UINT64_MAX;
    int      which = -2; /* -1 = stimulus, >= 0 = timer periph id */
    if (next_stim < nstim) {
        best  = stim[next_stim].t;
        which = -1;
    }
    for (int t = 0; t < HW_PERIPH_COUNT; t++)
        if (timer_live(t) && per[t].due_ns < best) {
            best  = per[t].due_ns;
            which = t;
        }
    if (which == -2 || best > until_ns) {
        if (now_ns < until_ns) now_ns = until_ns;
        trace("END");
        fflush(stdout);
        exit(0);
    }
    if (best > now_ns) now_ns = best; /* else: we are late (a handler ran long) */

    if (which == -1) {
        struct stim *s = &stim[next_stim++];
        if (s->periph >= 0) {
            int  irq = hw_periph_irq[s->periph];
            char b[16];
            show_byte(b, sizeof b, (uint8_t)s->value);
            if (per[s->periph].init && irq >= 0 && irq_on[irq] && irq_global) {
                trace("%s rx %s", hw_periph_name[s->periph], b);
                in_handler = 1;
                hw_receive_cb[s->periph]((uint8_t)s->value);
                in_handler = 0;
            }
            else {
                trace("%s rx %s dropped (receive interrupt not enabled)", hw_periph_name[s->periph], b);
            }
        }
        else {
            if (pin_mode[s->pin] == PIN_IN) pin_level[s->pin] = s->value;
            trace("PIN %s <- %s%s", hw_pin_name[s->pin], s->value ? "high" : "low",
                  pin_mode[s->pin] == PIN_IN ? "" : " (ignored: not an input)");
        }
        return;
    }
    int      t      = which;
    uint64_t late   = now_ns - per[t].due_ns;
    uint64_t missed = late / per[t].period_ns;
    if (missed) trace("%s OVERRUN: %llu period(s) missed", hw_periph_name[t], (unsigned long long)missed);
    per[t].due_ns += (missed + 1) * per[t].period_ns;
    trace("%s update", hw_periph_name[t]);
    in_handler = 1;
    hw_timer_cb[t]();
    in_handler = 0;
}

/* reset state before main() runs */
__attribute__((constructor)) static void sim_init(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);
    sim_reset();
}
