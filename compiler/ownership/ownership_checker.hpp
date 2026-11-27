#pragma once

#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"

#include <string>
#include <unordered_map>
#include <vector>

namespace axiovar {

enum class ResourceState {
    Owned,
    Freed,
    BorrowedShared,
    BorrowedMut,
    Static
};

struct OwnershipInfo {
    ResourceState state = ResourceState::Owned;
    int shared_borrows = 0;
    bool has_deferred_free = false;
    SourceSpan last_action;
};

class OwnershipChecker {
public:
    explicit OwnershipChecker(DiagnosticEngine& diags);

    void check(const Program& prog);

private:
    DiagnosticEngine& diags_;
    std::vector<std::unordered_map<std::string, OwnershipInfo>> scopes_;

    void push_scope();
    void pop_scope();
    void declare(const std::string& name, ResourceState state, SourceSpan span);
    OwnershipInfo* lookup(const std::string& name);

    void check_fn(const FnDecl& fn);
    void check_block(const BlockStmt& blk);
    void check_stmt(const Stmt& stmt);
    void check_expr(const Expr& expr);
};

} // namespace axiovar
