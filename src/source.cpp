#include "hardaware/source.hpp"

#include <algorithm>


namespace hw {

FileId SourceMap::add(std::string name, std::string text)
{
    SourceFile f{ std::move(name), std::move(text), { 0 } };
    for (size_t i = 0; i < f.text.size(); i++) {
        if (f.text[i] == '\n') {
            f.line_starts.push_back(i + 1);
        }
    }
    files_.push_back(std::move(f));
    return FileId{ static_cast<uint32_t>(files_.size() - 1) };
}

std::pair<size_t, size_t> SourceMap::line_col(FileId id, uint32_t offset) const
{
    const auto &f    = file(id);
    size_t      off  = std::min<size_t>(offset, f.text.size());
    auto        it   = std::upper_bound(f.line_starts.begin(), f.line_starts.end(), off);
    size_t      line = static_cast<size_t>(it - f.line_starts.begin()) - 1;
    size_t      col  = 1;
    // skip UTF-8 continuation bytes
    for (size_t i = f.line_starts[line]; i < off; i++) {
        if ((static_cast<unsigned char>(f.text[i]) & 0xC0) != 0x80) {
            col++;
        }
    }
    return { line + 1, col };
}

std::string_view SourceMap::line_text(FileId id, size_t line) const
{
    const auto      &f     = file(id);
    size_t           start = f.line_starts[line - 1];
    size_t           end   = line < f.line_starts.size() ? f.line_starts[line] : f.text.size();
    std::string_view s(f.text.data() + start, end - start);
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) {
        s.remove_suffix(1);
    }
    return s;
}

}  // namespace hw
