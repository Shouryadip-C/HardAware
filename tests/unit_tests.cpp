// Minimal dependency-free unit tests. Swap for doctest/Catch2 later
#include "hardaware/diag.hpp"
#include "hardaware/lexer.hpp"

#include <iostream>

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::cerr << __FILE__ << ":" << __LINE__ << ": CHECK failed: " #cond "\n"; \
            failures++;                                                                \
        }                                                                              \
    } while (0)

static void line_col_counts_from_one()
{
    hw::SourceMap sm;
    auto          f = sm.add("t.hw", "ab\ncd\n\n\xC2\xB5x");
    CHECK((sm.line_col(f, 0) == std::pair<size_t, size_t>{ 1, 1 }));
    CHECK((sm.line_col(f, 4) == std::pair<size_t, size_t>{ 2, 2 }));
    CHECK((sm.line_col(f, 9) == std::pair<size_t, size_t>{ 4, 2 }));
    CHECK(sm.line_text(f, 2) == "cd");
}

static void renders_spec_example()
{
    hw::SourceMap sm;
    std::string   src = "uart UART0 {\n    tx = PC3;\n}\n";
    auto          f   = sm.add("uart.hw", src);
    uint32_t      lo  = static_cast<uint32_t>(src.find("PC3"));
    auto          d   = hw::Diagnostic::error("E201", { f, lo, lo + 3 }, "PC3 cannot be used as UART0.TX");
    d.label("PC3 supports: GPIO, SPI0.CS").with_help("valid pins for UART0.TX: PA0, PB0");
    CHECK(hw::render(sm, d) == "uart.hw:2:10: error[E201]: PC3 cannot be used as UART0.TX\n  |\n2 |     tx = PC3;\n"
                               "  |          ^^^ PC3 supports: GPIO, SPI0.CS\n  = help: valid pins for UART0.TX: PA0, PB0\n");
}

static void lexes_keywords_and_idents()
{
    hw::Diags d;
    auto      t = hw::lex({}, "gpio PA0 // c\nauto", d);
    CHECK(t.size() == 4);
    CHECK(std::holds_alternative<hw::Keyword>(t[0].kind));
    CHECK(std::get<hw::Ident>(t[1].kind).name == "PA0");
    CHECK(d.list.empty());
}

int main()
{
    line_col_counts_from_one();
    renders_spec_example();
    lexes_keywords_and_idents();
    if (failures) {
        std::cerr << failures << " failure(s)\n";
    }
    else {
        std::cout << "unit: ok\n";
    }
    return failures ? 1 : 0;
}
