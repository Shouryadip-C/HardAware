#pragma once
#include "hardaware/source.hpp"

#include <optional>
#include <string>
#include <vector>


namespace hw {

enum class Severity { Error, Warning };

struct Label
{
    Span        span;
    std::string msg;
};

struct Diagnostic
{
    Severity                   severity = Severity::Error;
    std::string                code;  // "E201"; must exist in codes.def
    std::string                message;
    Label                      primary;
    std::vector<Label>         secondary;
    std::vector<std::string>   notes;
    std::optional<std::string> help;

    static Diagnostic error(std::string code, Span at, std::string msg);
    static Diagnostic warning(std::string code, Span at, std::string msg);
    Diagnostic       &label(std::string m)
    {
        primary.msg = std::move(m);
        return *this;
    }
    Diagnostic &with_secondary(Span s, std::string m)
    {
        secondary.push_back({ s, std::move(m) });
        return *this;
    }
    Diagnostic &note(std::string n)
    {
        notes.push_back(std::move(n));
        return *this;
    }
    Diagnostic &with_help(std::string h)
    {
        help = std::move(h);
        return *this;
    }
};

struct Diags
{
    std::vector<Diagnostic> list;
    void                    push(Diagnostic d) { list.push_back(std::move(d)); }
    bool                    has_errors() const;
    size_t                  error_count() const;
    void                    sort();  // by file, position, code
};

std::string render(const SourceMap &sm, const Diagnostic &d);

struct CodeInfo
{
    const char *code, *title, *explain;
};
const CodeInfo *lookup_code(std::string_view code);

}  // namespace hw
