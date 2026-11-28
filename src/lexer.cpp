#include "hardaware/lexer.hpp"

#include <unordered_map>

#include <cctype>
#include <format>


namespace hw {

static const std::unordered_map<std::string_view, Keyword> KEYWORDS = {
    { "target", Keyword::Target }, { "clock", Keyword::Clock }, { "gpio", Keyword::Gpio },
    { "uart", Keyword::Uart },     { "spi", Keyword::Spi },     { "buffer", Keyword::Buffer },
    { "var", Keyword::Var },       { "in", Keyword::In },       { "every", Keyword::Every },
    { "using", Keyword::Using },   { "on", Keyword::On },       { "receive", Keyword::Receive },
    { "toggle", Keyword::Toggle }, { "set", Keyword::Set },     { "clear", Keyword::Clear },
    { "let", Keyword::Let },       { "if", Keyword::If },       { "else", Keyword::Else },
    { "true", Keyword::True },     { "false", Keyword::False }, { "auto", Keyword::Auto },
    { "read", Keyword::Read },     { "write", Keyword::Write }, { "byte", Keyword::Byte },
    { "int", Keyword::Int }
};

std::vector<Token> lex(FileId file, std::string_view src, Diags &diags)
{
    std::vector<Token> out;
    size_t             pos = 0;
    auto span = [&](size_t lo) { return Span{ file, static_cast<uint32_t>(lo), static_cast<uint32_t>(pos) }; };

    while (pos < src.size()) {
        size_t lo = pos;
        char   c  = src[pos];
        if (std::isspace(static_cast<unsigned char>(c))) {
            pos++;
        }
        else if (c == '/' && pos + 1 < src.size() && src[pos + 1] == '/') {
            while (pos < src.size() && src[pos] != '\n') {
                pos++;
            }
        }
        else if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            while (pos < src.size() && (std::isalnum(static_cast<unsigned char>(src[pos])) || src[pos] == '_')) {
                pos++;
            }
            auto text = src.substr(lo, pos - lo);
            if (auto it = KEYWORDS.find(text); it != KEYWORDS.end()) {
                out.push_back({ it->second, span(lo) });
            }
            else {
                out.push_back({ Ident{ std::string(text) }, span(lo) });
            }
        }
        else {
            pos++;
            diags.push(Diagnostic::error("E001", span(lo), std::format("unexpected character `{}`", c)));
            out.push_back({ ErrorTok{}, span(lo) });
        }
    }
    out.push_back({ Eof{}, Span{ file, static_cast<uint32_t>(src.size()), static_cast<uint32_t>(src.size()) } });
    return out;
}

std::string describe(const TokenKind &k)
{
    if (auto *i = std::get_if<Ident>(&k)) {
        return std::format("identifier `{}`", i->name);
    }
    if (std::holds_alternative<Eof>(k)) {
        return "end of file";
    }
    return "token";
}

}  // namespace hw
