#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace axiovar {

struct SourceLocation {
    uint32_t file_id = 0;
    uint32_t line = 1;
    uint32_t column = 1;
    uint32_t offset = 0;
};

struct SourceSpan {
    uint32_t file_id = 0;
    uint32_t start_offset = 0;
    uint32_t end_offset = 0;
    uint32_t line = 1;
    uint32_t column = 1;

    static SourceSpan merge(const SourceSpan& a, const SourceSpan& b) {
        if (a.file_id != b.file_id) return a;
        return SourceSpan{
            a.file_id,
            a.start_offset < b.start_offset ? a.start_offset : b.start_offset,
            a.end_offset > b.end_offset ? a.end_offset : b.end_offset,
            a.line,
            a.column
        };
    }
};

struct SourceFile {
    uint32_t id = 0;
    std::string path;
    std::string content;
    std::vector<uint32_t> line_starts;
};

class SourceManager {
public:
    uint32_t add_memory_file(std::string virtual_path, std::string content);
    std::optional<uint32_t> load_file(const std::string& path, std::string& out_error);

    const SourceFile* get_file(uint32_t file_id) const;
    SourceLocation location(uint32_t file_id, uint32_t offset) const;
    std::string_view get_line(uint32_t file_id, uint32_t line_number) const;

private:
    std::vector<SourceFile> files_;
    static std::vector<uint32_t> compute_line_starts(std::string_view content);
};

} // namespace axiovar
