// A Span is a byte range in one file; line/column only when printing.
#pragma once
#include <string_view>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>


namespace hw {

struct FileId
{
    uint32_t v                                 = 0;
    auto     operator<=>(const FileId &) const = default;
};

struct Span
{
    FileId   file;
    uint32_t lo = 0, hi = 0;
    auto     operator<=>(const Span &) const = default;
    Span     to(Span o) const { return { file, std::min(lo, o.lo), std::max(hi, o.hi) }; }
};

struct SourceFile
{
    std::string         name, text;
    std::vector<size_t> line_starts;  // byte offset of each line start
};

class SourceMap
{
public:
    FileId            add(std::string name, std::string text);
    const SourceFile &file(FileId id) const { return files_.at(id.v); }

    // 1-based (line, column); column counts characters (UTF-8 aware).
    std::pair<size_t, size_t> line_col(FileId f, uint32_t offset) const;
    std::string_view          line_text(FileId f, size_t line) const;

private:
    std::vector<SourceFile> files_;
};

}  // namespace hw
