#include "hardaware/diag.hpp"
#include "hardaware/lexer.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>


int main(int argc, char **argv)
{
    std::string cmd = argc > 1 ? argv[1] : "", file = argc > 2 ? argv[2] : "";
    bool        emit_tokens = false;

    for (int i = 3; i < argc; i++) {
        if (std::string(argv[i]) == "--emit" && i + 1 < argc && std::string(argv[i + 1]) == "tokens") {
            emit_tokens = true;
        }
    }
    if (cmd != "check" && cmd != "build") {
        std::cerr << "usage: hardaware check|build FILE [--emit tokens]\n";
        return 2;
    }

    std::ifstream in(file);
    if (!in) {
        std::cerr << "error: cannot read " << file << "\n";
        return 2;
    }

    std::stringstream ss;
    ss << in.rdbuf();
    hw::SourceMap sm;
    auto          fid = sm.add(file, ss.str());
    hw::Diags     diags;
    auto          toks = hw::lex(fid, sm.file(fid).text, diags);

    diags.sort();
    for (auto &d: diags.list) {
        std::cerr << hw::render(sm, d);
    }
    if (emit_tokens) {
        for (auto &t: toks) {
            auto [l, c] = sm.line_col(t.span.file, t.span.lo);
            std::cout << l << ":" << c << " " << hw::describe(t.kind) << "\n";
        }
    }
    if (diags.has_errors()) {
        std::cerr << diags.error_count() << " error(s); no C emitted\n";
        return 1;
    }
    return 0;
}
