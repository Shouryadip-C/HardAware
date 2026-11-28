#include "hardaware/diag.hpp"

#include <algorithm>
#include <cassert>
#include <format>


namespace hw {

static const CodeInfo CODES[] = {
#define HW_CODE(c, t, e) { #c, t, e },
#include "hardaware/codes.def"
#undef HW_CODE
};

const CodeInfo *lookup_code(std::string_view code)
{
    for (const auto &c: CODES) {
        if (code == c.code) {
            return &c;
        }
    }
    return nullptr;
}

Diagnostic Diagnostic::error(std::string code, Span at, std::string msg)
{
    assert(lookup_code(code) && "unregistered diagnostic code");
    Diagnostic d;
    d.code         = std::move(code);
    d.primary.span = at;
    d.message      = std::move(msg);
    return d;
}

Diagnostic Diagnostic::warning(std::string code, Span at, std::string msg)
{
    auto d     = error(std::move(code), at, std::move(msg));
    d.severity = Severity::Warning;
    return d;
}

bool Diags::has_errors() const
{
    return error_count() > 0;
}

size_t Diags::error_count() const
{
    return static_cast<size_t>(
        std::count_if(list.begin(), list.end(), [](auto &d) { return d.severity == Severity::Error; }));
}

void Diags::sort()
{
    std::stable_sort(list.begin(), list.end(),
                     [](auto &a, auto &b)
                     {
                         return std::tie(a.primary.span.file, a.primary.span.lo, a.code)
                                < std::tie(b.primary.span.file, b.primary.span.lo, b.code);
                     });
}


std::string render(const SourceMap &sm, const Diagnostic &d)
{
    auto [line, col] = sm.line_col(d.primary.span.file, d.primary.span.lo);
    std::string out  = std::format("{}:{}:{}: {}[{}]: {}\n", sm.file(d.primary.span.file).name, line, col,
                                   d.severity == Severity::Error ? "error" : "warning", d.code, d.message);
    std::vector<std::pair<const Label *, char>> labels{ { &d.primary, '^' } };

    for (auto &l: d.secondary) {
        labels.push_back({ &l, '-' });
    }

    size_t width = 1;
    for (auto [l, _]: labels) {
        width = std::max(width, std::to_string(sm.line_col(l->span.file, l->span.lo).first).size());
    }

    std::string pad(width, ' ');
    out += pad + " |\n";
    for (auto [l, mark]: labels) {
        auto [ln, c]       = sm.line_col(l->span.file, l->span.lo);
        auto text          = sm.line_text(l->span.file, ln);
        auto [ln_hi, c_hi] = sm.line_col(l->span.file, l->span.hi);
        size_t end_col     = ln_hi == ln ? c_hi : text.size() + 1;
        size_t n           = std::max<size_t>(end_col > c ? end_col - c : 0, 1);

        out += std::format("{:>{}} | {}\n", ln, width, text);
        std::string under = std::string(c - 1, ' ') + std::string(n, mark);
        out += l->msg.empty() ? std::format("{} | {}\n", pad, under) : std::format("{} | {} {}\n", pad, under, l->msg);
    }
    for (auto &n: d.notes) {
        out += std::format("{} = note: {}\n", pad, n);
    }
    if (d.help) {
        out += std::format("{} = help: {}\n", pad, *d.help);
    }
    return out;
}

}  // namespace hw
