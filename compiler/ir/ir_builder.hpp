#pragma once

#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"
#include "ir/ir.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace axiovar::ir {

class IrBuilder {
public:
    using ModuleAliasMap = std::unordered_map<std::string, std::unordered_map<std::string, std::string>>;

    IrBuilder(DiagnosticEngine& diags, uint16_t target_ptr_bits = 64);

    void set_module_aliases(ModuleAliasMap aliases) { module_aliases_ = std::move(aliases); }
    IrModule build(const Program& prog);

private:
    DiagnosticEngine& diags_;
    uint16_t target_ptr_bits_;
    IrModule module_;

    std::unordered_map<std::string, const FnDecl*> fn_ast_map_;
    std::unordered_map<std::string, const StructItem*> struct_ast_map_;
    std::unordered_map<std::string, const EnumItem*> enum_ast_map_;
    std::unordered_map<std::string, const FnDecl*> method_ast_map_; // "Type.method" -> FnDecl*
    std::unordered_map<std::string, bool> emitted_fns_;
    std::unordered_map<std::string, IrTypePtr> global_types_;
    std::unordered_map<std::string, std::string> generic_subst_;
    ModuleAliasMap module_aliases_;

    // Estado de la función actual en construcción
    IrFunction* cur_fn_ = nullptr;
    uint32_t cur_bb_ = 0;

    struct LocalVar {
        uint32_t addr_vreg = 0;
        IrTypePtr type;
        bool is_ref_param = false;
    };
    struct ScopeFrame {
        std::unordered_map<std::string, LocalVar> vars;
        std::vector<const Stmt*> defers;
    };
    std::vector<ScopeFrame> scopes_;

    struct LoopTarget {
        uint32_t break_bb = 0;
        uint32_t continue_bb = 0;
        size_t scope_depth = 0;
    };
    std::vector<LoopTarget> loop_stack_;

    std::unordered_map<uint32_t, IrTypePtr> vreg_types_;
    uint32_t spawn_counter_ = 0;

    IrTypePtr lower_type(const TypeNode& t);
    IrTypePtr vreg_type(uint32_t v) const;
    uint32_t new_vreg(const IrTypePtr& t);
    uint32_t new_block(const std::string& label);
    void switch_block(uint32_t bb_id);
    bool block_terminated() const;
    void emit(IrInstruction inst);

    void push_scope();
    void pop_scope_with_defers();
    void emit_defers_down_to(size_t target_depth);
    LocalVar* lookup_local(const std::string& name);

    void lower_fn(const FnDecl& fn, const std::string& override_name = {},
                  const std::string& self_struct = {});
    void lower_block(const BlockStmt& blk);
    void lower_stmt(const Stmt& stmt);
    void lower_simple_stmt(const Stmt& stmt);
    uint32_t lower_expr(const Expr& expr, const IrTypePtr& expected = nullptr);
    uint32_t lower_lvalue_addr(const Expr& expr);
    uint32_t lower_console_interp(const std::string& raw_text, const SourceSpan& span);
    uint32_t coerce_value(uint32_t val, const IrTypePtr& target);

    std::string ensure_monomorphized(const std::string& base_name, const std::vector<IrTypePtr>& arg_types);
};

} // namespace axiovar::ir
