#pragma once

#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"
#include "types/type.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace axiovar {

struct VarSymbol {
    std::string name;
    SemTypePtr type;
    Mutability mutability = Mutability::Immutable;
    SourceSpan span;
};

struct FnSignature {
    std::string name;
    SemTypePtr return_type;
    std::vector<std::string> generic_params;
    struct ParamSig {
        bool is_self = false;
        bool is_mut = false;
        bool has_default = false;
        SemTypePtr type;
        std::string name;
    };
    std::vector<ParamSig> params;
    bool is_pub = false;
};

struct StructInfo {
    std::string name;
    std::vector<std::string> generic_params;
    std::unordered_map<std::string, SemTypePtr> fields;
    std::unordered_map<std::string, FnSignature> methods;
};

struct EnumInfo {
    std::string name;
    std::vector<std::string> generic_params;
    std::unordered_map<std::string, std::vector<SemTypePtr>> variants;
    std::unordered_map<std::string, FnSignature> methods;
};

class SemanticChecker {
public:
    using ModuleAliasMap = std::unordered_map<std::string, std::unordered_map<std::string, std::string>>;

    explicit SemanticChecker(DiagnosticEngine& diags, uint16_t target_pointer_bits = 64);

    void set_module_aliases(ModuleAliasMap aliases) { module_aliases_ = std::move(aliases); }
    void check(const Program& prog);

private:
    DiagnosticEngine& diags_;
    uint16_t target_ptr_bits_;

    std::vector<std::unordered_map<std::string, VarSymbol>> scopes_;
    std::unordered_map<std::string, FnSignature> functions_;
    std::unordered_map<std::string, StructInfo> structs_;
    std::unordered_map<std::string, EnumInfo> enums_;
    std::unordered_set<std::string> traits_;
    std::unordered_set<std::string> active_generics_;
    ModuleAliasMap module_aliases_;

    SemTypePtr current_fn_return_;
    int loop_depth_ = 0;

    void push_scope();
    void pop_scope();
    bool declare_var(const VarSymbol& sym);
    const VarSymbol* lookup_var(const std::string& name) const;

    SemTypePtr resolve_type(const TypeNode& node);
    void collect_top_level(const Program& prog);
    void check_fn_decl(const FnDecl& fn, const SemTypePtr& self_type = nullptr);
    void check_block(const BlockStmt& blk);
    void check_stmt(const Stmt& stmt);

    struct ExprResult {
        SemTypePtr type;
        bool is_int_literal = false;
        bool is_float_literal = false;
        bool is_lvalue = false;
        bool is_mutable_lvalue = false;
    };

    ExprResult check_expr(const Expr& expr, const SemTypePtr& expected = nullptr);
    bool is_assignable(const SemTypePtr& target, const ExprResult& rhs) const;
    bool is_explicitly_castable(const SemTypePtr& from, const SemTypePtr& to) const;
    void check_console_interpolation(const std::string& raw_text, const SourceSpan& span);
    void check_non_console_string(const std::string& raw_text, const SourceSpan& span);
    bool is_console_call(const Expr& callee, std::string& method_out) const;
};

} // namespace axiovar
