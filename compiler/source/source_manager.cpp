#include "source/source_manager.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace axiovar {

std::vector<uint32_t> SourceManager::compute_line_starts(std::string_view content) {
    std::vector<uint32_t> starts;
    starts.push_back(0);
    for (uint32_t i = 0; i < static_cast<uint32_t>(content.size()); ++i) {
        if (content[i] == '\n') {
            starts.push_back(i + 1);
        }
    }
    return starts;
}

uint32_t SourceManager::add_memory_file(std::string virtual_path, std::string content) {
    uint32_t id = static_cast<uint32_t>(files_.size());
    auto starts = compute_line_starts(content);
    files_.push_back(SourceFile{
        id,
        std::move(virtual_path),
        std::move(content),
        std::move(starts)
    });
    return id;
}

std::optional<uint32_t> SourceManager::load_file(const std::string& path, std::string& out_error) {
    std::ifstream ifs(path, std::ios::in | std::ios::binary);
    if (!ifs.is_open()) {
        out_error = "No se pudo abrir el archivo: " + path;
        return std::nullopt;
    }
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return add_memory_file(path, oss.str());
}

const SourceFile* SourceManager::get_file(uint32_t file_id) const {
    if (file_id >= files_.size()) return nullptr;
    return &files_[file_id];
}

SourceLocation SourceManager::location(uint32_t file_id, uint32_t offset) const {
    const SourceFile* file = get_file(file_id);
    if (!file) return SourceLocation{};

    const auto& starts = file->line_starts;
    auto it = std::upper_bound(starts.begin(), starts.end(), offset);
    uint32_t line_idx = static_cast<uint32_t>(std::distance(starts.begin(), it)) - 1;
    uint32_t line_start = starts[line_idx];
    return SourceLocation{
        file_id,
        line_idx + 1,
        (offset - line_start) + 1,
        offset
    };
}

std::string_view SourceManager::get_line(uint32_t file_id, uint32_t line_number) const {
    const SourceFile* file = get_file(file_id);
    if (!file || line_number == 0 || line_number > file->line_starts.size()) {
        return {};
    }
    uint32_t start = file->line_starts[line_number - 1];
    uint32_t end = static_cast<uint32_t>(file->content.size());
    if (line_number < file->line_starts.size()) {
        end = file->line_starts[line_number];
        if (end > start && file->content[end - 1] == '\n') {
            --end;
        }
        if (end > start && file->content[end - 1] == '\r') {
            --end;
        }
    }
    return std::string_view(file->content).substr(start, end - start);
}

} // namespace axiovar
