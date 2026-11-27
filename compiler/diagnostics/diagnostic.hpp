#pragma once

#include "source/source_manager.hpp"

#include <ostream>
#include <string>
#include <vector>

namespace axiovar {

enum class DiagnosticSeverity {
    Error,
    Warning,
    Note
};

struct Diagnostic {
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    std::string code;
    std::string message;
    SourceSpan span;
    std::string hint;
};

class DiagnosticEngine {
public:
    void report(DiagnosticSeverity severity,
                std::string code,
                std::string message,
                SourceSpan span,
                std::string hint = {});

    void error(std::string code, std::string message, SourceSpan span, std::string hint = {});
    void warning(std::string code, std::string message, SourceSpan span, std::string hint = {});

    bool has_errors() const { return error_count_ > 0; }
    size_t error_count() const { return error_count_; }
    size_t warning_count() const { return warning_count_; }
    const std::vector<Diagnostic>& diagnostics() const { return diagnostics_; }

    void render_all(const SourceManager& sm, std::ostream& os) const;
    void clear();

private:
    std::vector<Diagnostic> diagnostics_;
    size_t error_count_ = 0;
    size_t warning_count_ = 0;
};

} // namespace axiovar
