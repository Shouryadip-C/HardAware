#pragma once
#include "hardaware/diag.hpp"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>


namespace hw {

enum class Keyword {
    Target,
    Clock,
    Gpio,
    Uart,
    Spi,
    Buffer,
    Var,
    In,
    Every,
    Using,
    On,
    Receive,
    Toggle,
    Set,
    Clear,
    Let,
    If,
    Else,
    True,
    False,
    Auto,
    Read,
    Write,
    Byte,
    Int
};

enum class Punct {
    LBrace,
    RBrace,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Semi,
    Eq,
    Dot,
    Comma,
    Plus,
    Minus,
    Bang,
    EqEq,
    NotEq,
    Lt,
    Gt,
    Le,
    Ge,
    AndAnd,
    OrOr
};

struct Ident
{
    std::string name;
};

struct IntLit
{
    uint64_t v;
};

struct FreqLit
{
    uint64_t hz;
};

struct DurationLit
{
    uint64_t us;
};

struct CharLit
{
    uint8_t c;
};

struct ErrorTok
{
};

struct Eof
{
};

using TokenKind = std::variant<Ident, IntLit, FreqLit, DurationLit, CharLit, Keyword, Punct, ErrorTok, Eof>;

struct Token
{
    TokenKind kind;
    Span      span;
};

// Never stops at an error: pushes a diagnostic, emits ErrorTok, continues.
std::vector<Token> lex(FileId file, std::string_view src, Diags &diags);
std::string        describe(const TokenKind &k);  // "identifier `x`", "`;`", ...

}  // namespace hw
