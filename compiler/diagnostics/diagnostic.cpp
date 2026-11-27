#include "diagnostics/diagnostic.hpp"

#include <algorithm>

namespace axiovar {

void DiagnosticEngine::report(DiagnosticSeverity severity,
                              std::string code,
                              std::string message,
                              SourceSpan span,
                              std::string hint) {
    if (severity == DiagnosticSeverity::Error) {
        ++error_count_;
    } else if (severity == DiagnosticSeverity::Warning) {
        ++warning_count_;
    }
    diagnostics_.push_back(Diagnostic{
        severity,
        std::move(code),
        std::move(message),
        span,
        std::move(hint)
    });
}

void DiagnosticEngine::error(std::string code, std::string message, SourceSpan span, std::string hint) {
    report(DiagnosticSeverity::Error, std::move(code), std::move(message), span, std::move(hint));
}

void DiagnosticEngine::warning(std::string code, std::string message, SourceSpan span, std::string hint) {
    report(DiagnosticSeverity::Warning, std::move(code), std::move(message), span, std::move(hint));
}

void DiagnosticEngine::render_all(const SourceManager& sm, std::ostream& os) const {
    for (const auto& d : diagnostics_) {
        const char* sev = "error";
        if (d.severity == DiagnosticSeverity::Warning) sev = "advertencia";
        else if (d.severity == DiagnosticSeverity::Note) sev = "nota";

        const SourceFile* file = sm.get_file(d.span.file_id);
        std::string path = file ? file->path : "<desconocido>";

        os << path << ":" << d.span.line << ":" << d.span.column << ": "
           << sev << " [" << d.code << "]: " << d.message << "\n";

        if (file) {
            std::string_view line_text = sm.get_line(d.span.file_id, d.span.line);
            if (!line_text.empty()) {
                os << "  " << d.span.line << " | " << line_text << "\n";
                std::string line_num_str = std::to_string(d.span.line);
                os << "  " << std::string(line_num_str.size(), ' ') << " | ";
                uint32_t col = d.span.column > 0 ? d.span.column - 1 : 0;
                uint32_t len = (d.span.end_offset > d.span.start_offset)
                                   ? (d.span.end_offset - d.span.start_offset)
                                   : 1;
                len = std::min<uint32_t>(len, static_cast<uint32_t>(line_text.size() > col ? line_text.size() - col : 1));
                os << std::string(col, ' ') << "^" << std::string(len > 1 ? len - 1 : 0, '~') << "\n";
            }
        }
        if (!d.hint.empty()) {
            os << "  ayuda: " << d.hint << "\n";
        }
    }
}

void DiagnosticEngine::clear() {
    diagnostics_.clear();
    error_count_ = 0;
    warning_count_ = 0;
}

} // namespace axiovar
