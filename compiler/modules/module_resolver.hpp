#pragma once

#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"
#include "source/source_manager.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace axiovar {

struct ResolvedProgram {
    Program program;
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> module_aliases;
    std::vector<std::string> link_libs;
};

class ModuleResolver {
public:
    ModuleResolver(SourceManager& sm, DiagnosticEngine& diags, std::string exe_dir = {});

    ResolvedProgram resolve(Program root_prog, const std::string& root_file_path);

    std::string locate_std_dir() const;

private:
    SourceManager& sm_;
    DiagnosticEngine& diags_;
    std::string exe_dir_;
    std::unordered_set<std::string> loaded_paths_;
    std::unordered_set<std::string> active_stack_;

    std::string resolve_import_path(const std::vector<std::string>& mod_path,
                                    const std::string& from_dir,
                                    const SourceSpan& span);

    void load_module(const std::vector<std::string>& mod_path,
                     const std::string& from_dir,
                     const SourceSpan& span,
                     ResolvedProgram& out);
};

} // namespace axiovar
