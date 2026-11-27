#include "ownership/ownership_checker.hpp"

#include <unordered_set>

namespace axiovar {

OwnershipChecker::OwnershipChecker(DiagnosticEngine& diags) : diags_(diags) {}

void OwnershipChecker::push_scope() { scopes_.emplace_back(); }
void OwnershipChecker::pop_scope() {
    if (!scopes_.empty()) scopes_.pop_back();
}

void OwnershipChecker::declare(const std::string& name, ResourceState state, SourceSpan span) {
    if (scopes_.empty()) push_scope();
    scopes_.back()[name] = OwnershipInfo{state, 0, false, span};
}

OwnershipInfo* OwnershipChecker::lookup(const std::string& name) {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto f = it->find(name);
        if (f != it->end()) return &f->second;
    }
    return nullptr;
}

void OwnershipChecker::check(const Program& prog) {
    push_scope();
    for (const auto& item : prog.items) {
        if (const auto* c = dynamic_cast<const ConstItem*>(item.get())) {
            declare(c->name, ResourceState::Static, c->span);
        }
    }
    for (const auto& item : prog.items) {
        if (const auto* fn = dynamic_cast<const FnDecl*>(item.get())) {
            check_fn(*fn);
        } else if (const auto* im = dynamic_cast<const ImplItem*>(item.get())) {
            for (const auto& m : im->methods) {
                check_fn(*m);
            }
        }
    }
    pop_scope();
}

void OwnershipChecker::check_fn(const FnDecl& fn) {
    if (!fn.body) return;
    push_scope();
    for (const auto& p : fn.params) {
        if (p.is_self) {
            declare("self", p.is_mut ? ResourceState::BorrowedMut : ResourceState::BorrowedShared, p.span);
        } else {
            ResourceState st = ResourceState::Owned;
            if (p.type && p.type->kind == TypeNode::Kind::Ref) {
                st = p.type->is_mut_ref ? ResourceState::BorrowedMut : ResourceState::BorrowedShared;
            }
            declare(p.name, st, p.span);
        }
    }
    check_block(*fn.body);
    pop_scope();
}

void OwnershipChecker::check_block(const BlockStmt& blk) {
    push_scope();
    for (const auto& s : blk.stmts) {
        if (s) check_stmt(*s);
    }
    pop_scope();
}

void OwnershipChecker::check_stmt(const Stmt& stmt) {
    if (const auto* b = dynamic_cast<const BlockStmt*>(&stmt)) {
        check_block(*b);
        return;
    }

    if (const auto* d = dynamic_cast<const VarDeclStmt*>(&stmt)) {
        if (d->init) check_expr(*d->init);
        declare(d->name, d->mutability == Mutability::Const ? ResourceState::Static : ResourceState::Owned, d->span);
        return;
    }

    if (const auto* a = dynamic_cast<const AssignStmt*>(&stmt)) {
        check_expr(*a->value);
        if (const auto* id = dynamic_cast<const IdentExpr*>(a->target.get())) {
            if (auto* info = lookup(id->name)) {
                if (info->state == ResourceState::Freed && a->op == AssignOp::Assign) {
                    info->state = ResourceState::Owned; // Reasignado con nuevo recurso
                    info->has_deferred_free = false;
                } else if (info->state == ResourceState::Freed) {
                    diags_.error("O002", "Uso después de liberación ('" + id->name + "')", a->target->span);
                }
            }
        } else {
            check_expr(*a->target);
        }
        return;
    }

    if (const auto* r = dynamic_cast<const ReturnStmt*>(&stmt)) {
        if (r->value) {
            check_expr(*r->value);
            // Evitar devolver referencia a variable local declarada en el ámbito actual de la función
            if (const auto* un = dynamic_cast<const UnaryExpr*>(r->value.get())) {
                if (un->op == UnaryOp::AddrOf || un->op == UnaryOp::AddrOfMut) {
                    if (const auto* id = dynamic_cast<const IdentExpr*>(un->operand.get())) {
                        // Si está en un scope > 0 (no global/static)
                        for (size_t si = 1; si < scopes_.size(); ++si) {
                            if (scopes_[si].contains(id->name)) {
                                diags_.error("O005",
                                             "No se puede devolver una referencia a la variable local '" + id->name + "'",
                                             r->span);
                                break;
                            }
                        }
                    }
                }
            }
        }
        return;
    }

    if (const auto* df = dynamic_cast<const DeferStmt*>(&stmt)) {
        if (const auto* es = dynamic_cast<const ExprStmt*>(df->stmt.get())) {
            if (const auto* ce = dynamic_cast<const CallExpr*>(es->expr.get())) {
                if (const auto* id = dynamic_cast<const IdentExpr*>(ce->callee.get())) {
                    if (id->name == "free" && !ce->args.empty()) {
                        if (const auto* arg_id = dynamic_cast<const IdentExpr*>(ce->args[0].get())) {
                            if (auto* info = lookup(arg_id->name)) {
                                if (info->state == ResourceState::Freed) {
                                    diags_.error("O001", "Doble liberación programada en 'defer free(" + arg_id->name + ")'", df->span);
                                } else {
                                    info->has_deferred_free = true;
                                }
                                return;
                            }
                        }
                    }
                }
            }
        }
        check_stmt(*df->stmt);
        return;
    }

    if (const auto* es = dynamic_cast<const ExprStmt*>(&stmt)) {
        check_expr(*es->expr);
        return;
    }

    if (const auto* ifs = dynamic_cast<const IfStmt*>(&stmt)) {
        for (const auto& br : ifs->branches) {
            check_expr(*br.cond);
            push_scope();
            check_stmt(*br.body);
            pop_scope();
        }
        if (ifs->else_body) {
            push_scope();
            check_stmt(*ifs->else_body);
            pop_scope();
        }
        return;
    }

    if (const auto* wh = dynamic_cast<const WhileStmt*>(&stmt)) {
        check_expr(*wh->cond);
        check_block(*wh->body);
        return;
    }

    if (const auto* fr = dynamic_cast<const ForStmt*>(&stmt)) {
        check_expr(*fr->start);
        check_expr(*fr->end);
        push_scope();
        declare(fr->var_name, ResourceState::Owned, fr->span);
        check_block(*fr->body);
        pop_scope();
        return;
    }

    if (const auto* lp = dynamic_cast<const LoopStmt*>(&stmt)) {
        check_block(*lp->body);
        return;
    }

    if (const auto* sw = dynamic_cast<const SwitchStmt*>(&stmt)) {
        check_expr(*sw->subject);
        for (const auto& arm : sw->arms) {
            push_scope();
            for (const auto& pat : arm.patterns) {
                if (const auto* vp = dynamic_cast<const VariantPattern*>(pat.get())) {
                    for (const auto& b : vp->bindings) declare(b, ResourceState::Owned, pat->span);
                }
            }
            check_stmt(*arm.body);
            pop_scope();
        }
    }
}

void OwnershipChecker::check_expr(const Expr& expr) {
    if (const auto* id = dynamic_cast<const IdentExpr*>(&expr)) {
        if (const auto* info = lookup(id->name)) {
            if (info->state == ResourceState::Freed) {
                diags_.error("O002", "Uso de recurso ya liberado: '" + id->name + "'", id->span);
            }
        }
        return;
    }

    if (const auto* ie = dynamic_cast<const IndexExpr*>(&expr)) {
        check_expr(*ie->object);
        check_expr(*ie->index);
        return;
    }

    if (const auto* fe = dynamic_cast<const FieldExpr*>(&expr)) {
        check_expr(*fe->object);
        return;
    }

    if (const auto* un = dynamic_cast<const UnaryExpr*>(&expr)) {
        check_expr(*un->operand);
        return;
    }

    if (const auto* bi = dynamic_cast<const BinaryExpr*>(&expr)) {
        check_expr(*bi->left);
        check_expr(*bi->right);
        return;
    }

    if (const auto* gr = dynamic_cast<const GroupingExpr*>(&expr)) {
        check_expr(*gr->inner);
        return;
    }

    if (const auto* ca = dynamic_cast<const CastExpr*>(&expr)) {
        check_expr(*ca->expr);
        return;
    }

    if (const auto* te = dynamic_cast<const TryExpr*>(&expr)) {
        check_expr(*te->operand);
        return;
    }

    if (const auto* al = dynamic_cast<const ArrayLitExpr*>(&expr)) {
        for (const auto& el : al->elements) check_expr(*el);
        return;
    }

    if (const auto* sl = dynamic_cast<const StructLitExpr*>(&expr)) {
        for (const auto& [_, fv] : sl->fields) check_expr(*fv);
        return;
    }

    if (const auto* ax = dynamic_cast<const AllocExpr*>(&expr)) {
        check_expr(*ax->count);
        return;
    }

    if (const auto* sp = dynamic_cast<const SpawnExpr*>(&expr)) {
        check_block(*sp->body);
        return;
    }

    if (const auto* ce = dynamic_cast<const CallExpr*>(&expr)) {
        // Detectar free(p) explícito
        if (const auto* id = dynamic_cast<const IdentExpr*>(ce->callee.get())) {
            if (id->name == "free" && ce->args.size() == 1) {
                if (const auto* arg_id = dynamic_cast<const IdentExpr*>(ce->args[0].get())) {
                    if (auto* info = lookup(arg_id->name)) {
                        if (info->state == ResourceState::Freed) {
                            diags_.error("O001", "Doble liberación detectada para '" + arg_id->name + "'", ce->span);
                            return;
                        }
                        if (info->has_deferred_free) {
                            diags_.error("O006",
                                         "Liberación explícita de '" + arg_id->name + "' que ya tiene 'defer free(...)'",
                                         ce->span);
                            return;
                        }
                        info->state = ResourceState::Freed;
                        info->last_action = ce->span;
                        return;
                    }
                }
            }
        }

        // Comprobar exclusividad de préstamos (&mut y &) en los argumentos de una misma llamada
        std::unordered_set<std::string> mut_borrowed;
        std::unordered_set<std::string> shared_borrowed;
        for (const auto& arg : ce->args) {
            if (const auto* un = dynamic_cast<const UnaryExpr*>(arg.get())) {
                if (const auto* target_id = dynamic_cast<const IdentExpr*>(un->operand.get())) {
                    if (un->op == UnaryOp::AddrOfMut) {
                        if (mut_borrowed.contains(target_id->name) || shared_borrowed.contains(target_id->name)) {
                            diags_.error("O003",
                                         "Violación de exclusividad: '" + target_id->name +
                                             "' ya tiene un préstamo activo en esta llamada",
                                         arg->span);
                        }
                        mut_borrowed.insert(target_id->name);
                    } else if (un->op == UnaryOp::AddrOf) {
                        if (mut_borrowed.contains(target_id->name)) {
                            diags_.error("O003",
                                         "No se puede prestar '&" + target_id->name +
                                             "' mientras existe un préstamo mutable activo",
                                         arg->span);
                        }
                        shared_borrowed.insert(target_id->name);
                    }
                }
            }
            check_expr(*arg);
        }
    }
}

} // namespace axiovar
