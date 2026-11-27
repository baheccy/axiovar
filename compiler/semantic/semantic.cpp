#include "semantic/semantic.hpp"

#include <cctype>
#include <cstdlib>

namespace axiovar {

SemanticChecker::SemanticChecker(DiagnosticEngine& diags, uint16_t target_pointer_bits)
    : diags_(diags), target_ptr_bits_(target_pointer_bits) {}

void SemanticChecker::push_scope() {
    scopes_.emplace_back();
}

void SemanticChecker::pop_scope() {
    if (!scopes_.empty()) scopes_.pop_back();
}

bool SemanticChecker::declare_var(const VarSymbol& sym) {
    if (scopes_.empty()) push_scope();
    auto& top = scopes_.back();
    if (top.find(sym.name) != top.end()) {
        diags_.error("S020", "Símbolo '" + sym.name + "' redeclarado en el mismo ámbito", sym.span);
        return false;
    }
    top[sym.name] = sym;
    return true;
}

const VarSymbol* SemanticChecker::lookup_var(const std::string& name) const {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto found = it->find(name);
        if (found != it->end()) return &found->second;
    }
    return nullptr;
}

SemTypePtr SemanticChecker::resolve_type(const TypeNode& node) {
    SemTypePtr result;
    switch (node.kind) {
        case TypeNode::Kind::Primitive: {
            const std::string& n = node.name;
            if (n == "void") result = SemType::make_primitive(SemType::Kind::Void);
            else if (n == "bool") result = SemType::make_primitive(SemType::Kind::Bool);
            else if (n == "char") result = SemType::make_primitive(SemType::Kind::Char);
            else if (n == "str") result = SemType::make_primitive(SemType::Kind::Str);
            else if (n == "usize") result = SemType::make_int(target_ptr_bits_, false, true);
            else if (n == "isize") result = SemType::make_int(target_ptr_bits_, true, true);
            else if (n.size() >= 2 && (n[0] == 'i' || n[0] == 'u')) {
                uint16_t bits = static_cast<uint16_t>(std::atoi(n.c_str() + 1));
                bool is_signed = (n[0] == 'i');
                if (node.signed_mod == SignedModifier::Unsigned) {
                    is_signed = false;
                }
                result = SemType::make_int(bits, is_signed, false);
            } else if (n.size() >= 2 && n[0] == 'f') {
                if (node.signed_mod == SignedModifier::Unsigned) {
                    diags_.error("S001", "El modificador 'unsigned' no está permitido en tipos flotantes (" + n + ")", node.span);
                    return SemType::make_primitive(SemType::Kind::Error);
                }
                if (node.signed_mod == SignedModifier::Signed) {
                    diags_.error("S002", "El modificador 'signed' no aplica a tipos flotantes (" + n + ")", node.span);
                    return SemType::make_primitive(SemType::Kind::Error);
                }
                uint16_t bits = static_cast<uint16_t>(std::atoi(n.c_str() + 1));
                result = SemType::make_float(bits);
            }

            if (node.signed_mod != SignedModifier::None && result && !result->is_integer() &&
                result->kind != SemType::Kind::Error) {
                diags_.error("S002", "Los modificadores 'signed'/'unsigned' solo aplican a tipos enteros", node.span);
                return SemType::make_primitive(SemType::Kind::Error);
            }
            break;
        }
        case TypeNode::Kind::Ref: {
            if (node.signed_mod != SignedModifier::None) {
                diags_.error("S002", "Modificador de signo inválido sobre referencia", node.span);
            }
            result = SemType::make_ref(node.is_mut_ref, resolve_type(*node.inner));
            break;
        }
        case TypeNode::Kind::Ptr: {
            if (node.signed_mod != SignedModifier::None) {
                diags_.error("S002", "Modificador de signo inválido sobre puntero", node.span);
            }
            result = SemType::make_ptr(resolve_type(*node.inner));
            break;
        }
        case TypeNode::Kind::Named: {
            if (node.signed_mod != SignedModifier::None) {
                diags_.error("S002", "Modificador de signo inválido sobre tipo '" + node.name + "'", node.span);
            }
            if (active_generics_.contains(node.name) && node.type_args.empty()) {
                result = SemType::make_generic(node.name);
            } else {
                std::vector<SemTypePtr> args;
                for (const auto& a : node.type_args) {
                    args.push_back(resolve_type(*a));
                }
                bool is_builtin_generic = (node.name == "Vec" || node.name == "Result" ||
                                           node.name == "Option" || node.name == "Task" ||
                                           node.name == "Mutex" || node.name == "Channel");
                if (!is_builtin_generic &&
                    structs_.find(node.name) == structs_.end() &&
                    enums_.find(node.name) == enums_.end() &&
                    traits_.find(node.name) == traits_.end()) {
                    diags_.error("S021", "Tipo desconocido: '" + node.name + "'", node.span);
                    return SemType::make_primitive(SemType::Kind::Error);
                }
                result = SemType::make_named(node.name, std::move(args));
            }
            break;
        }
    }

    if (!result) return SemType::make_primitive(SemType::Kind::Error);

    for (const auto& dim : node.array_dims) {
        int64_t len = -1;
        if (dim) {
            if (const auto* il = dynamic_cast<const IntLitExpr*>(dim.get())) {
                len = std::strtoll(il->raw.c_str(), nullptr, 10);
            } else {
                check_expr(*dim);
            }
        }
        result = SemType::make_array(std::move(result), len);
    }

    return result;
}

void SemanticChecker::collect_top_level(const Program& prog) {
    // 1. Declarar nombres de structs, enums y traits primero
    for (const auto& item : prog.items) {
        if (const auto* st = dynamic_cast<const StructItem*>(item.get())) {
            StructInfo info;
            info.name = st->name;
            for (const auto& gp : st->generics) info.generic_params.push_back(gp.name);
            structs_[st->name] = std::move(info);
        } else if (const auto* en = dynamic_cast<const EnumItem*>(item.get())) {
            EnumInfo info;
            info.name = en->name;
            for (const auto& gp : en->generics) info.generic_params.push_back(gp.name);
            enums_[en->name] = std::move(info);
        } else if (const auto* tr = dynamic_cast<const TraitItem*>(item.get())) {
            traits_.insert(tr->name);
        }
    }

    // 2. Resolver campos de structs y variantes de enums
    for (const auto& item : prog.items) {
        if (const auto* st = dynamic_cast<const StructItem*>(item.get())) {
            auto prev = active_generics_;
            for (const auto& gp : st->generics) active_generics_.insert(gp.name);
            auto& info = structs_[st->name];
            for (const auto& f : st->fields) {
                info.fields[f.name] = resolve_type(*f.type);
            }
            active_generics_ = std::move(prev);
        } else if (const auto* en = dynamic_cast<const EnumItem*>(item.get())) {
            auto prev = active_generics_;
            for (const auto& gp : en->generics) active_generics_.insert(gp.name);
            auto& info = enums_[en->name];
            for (const auto& v : en->variants) {
                std::vector<SemTypePtr> pts;
                for (const auto& pt : v.payload_types) pts.push_back(resolve_type(*pt));
                info.variants[v.name] = std::move(pts);
            }
            active_generics_ = std::move(prev);
        }
    }

    // 3. Registrar funciones, const y métodos impl
    for (const auto& item : prog.items) {
        if (const auto* fn = dynamic_cast<const FnDecl*>(item.get())) {
            auto prev = active_generics_;
            FnSignature sig;
            sig.name = fn->name;
            sig.is_pub = fn->is_pub;
            for (const auto& gp : fn->generics) {
                sig.generic_params.push_back(gp.name);
                active_generics_.insert(gp.name);
            }
            sig.return_type = resolve_type(*fn->return_type);
            for (const auto& p : fn->params) {
                FnSignature::ParamSig ps;
                ps.is_self = p.is_self;
                ps.is_mut = p.is_mut;
                ps.has_default = (p.default_value != nullptr);
                ps.name = p.name;
                ps.type = p.is_self ? nullptr : resolve_type(*p.type);
                sig.params.push_back(std::move(ps));
            }
            functions_[fn->name] = std::move(sig);
            active_generics_ = std::move(prev);
        } else if (const auto* c = dynamic_cast<const ConstItem*>(item.get())) {
            SemTypePtr ct = resolve_type(*c->type);
            declare_var(VarSymbol{c->name, ct, Mutability::Const, c->span});
        } else if (const auto* im = dynamic_cast<const ImplItem*>(item.get())) {
            const std::string& target = im->for_ident ? *im->for_ident : im->first_ident;
            auto it_st = structs_.find(target);
            if (it_st != structs_.end()) {
                for (const auto& m : im->methods) {
                    FnSignature sig;
                    sig.name = m->name;
                    sig.return_type = resolve_type(*m->return_type);
                    for (const auto& p : m->params) {
                        FnSignature::ParamSig ps;
                        ps.is_self = p.is_self;
                        ps.is_mut = p.is_mut;
                        ps.name = p.name;
                        ps.type = p.is_self ? SemType::make_named(target) : resolve_type(*p.type);
                        sig.params.push_back(std::move(ps));
                    }
                    it_st->second.methods[m->name] = std::move(sig);
                }
            }
        }
    }
}

void SemanticChecker::check(const Program& prog) {
    push_scope(); // ámbito global de módulo
    collect_top_level(prog);

    for (const auto& item : prog.items) {
        if (const auto* c = dynamic_cast<const ConstItem*>(item.get())) {
            SemTypePtr ct = resolve_type(*c->type);
            ExprResult rhs = check_expr(*c->value, ct);
            if (!is_assignable(ct, rhs)) {
                diags_.error("S022",
                             "Tipo incompatible en constante '" + c->name + "': se esperaba " +
                                 ct->to_string() + ", se obtuvo " + rhs.type->to_string(),
                             c->value->span);
            }
        } else if (const auto* fn = dynamic_cast<const FnDecl*>(item.get())) {
            check_fn_decl(*fn);
        } else if (const auto* im = dynamic_cast<const ImplItem*>(item.get())) {
            const std::string& target = im->for_ident ? *im->for_ident : im->first_ident;
            SemTypePtr self_t = SemType::make_named(target);
            for (const auto& m : im->methods) {
                check_fn_decl(*m, self_t);
            }
        }
    }

    pop_scope();
}

void SemanticChecker::check_fn_decl(const FnDecl& fn, const SemTypePtr& self_type) {
    auto prev_gens = active_generics_;
    for (const auto& gp : fn.generics) active_generics_.insert(gp.name);

    SemTypePtr prev_ret = current_fn_return_;
    current_fn_return_ = resolve_type(*fn.return_type);

    push_scope();
    for (const auto& p : fn.params) {
        if (p.is_self) {
            SemTypePtr st = self_type ? SemType::make_ref(p.is_mut, self_type)
                                      : SemType::make_primitive(SemType::Kind::Error);
            declare_var(VarSymbol{"self", st, Mutability::Immutable, p.span});
        } else {
            SemTypePtr pt = resolve_type(*p.type);
            if (p.default_value) {
                ExprResult def_res = check_expr(*p.default_value, pt);
                if (!is_assignable(pt, def_res)) {
                    diags_.error("S023",
                                 "Valor predeterminado incompatible para parámetro '" + p.name + "'",
                                 p.default_value->span);
                }
            }
            declare_var(VarSymbol{p.name, pt, p.is_mut ? Mutability::Mut : Mutability::Immutable, p.span});
        }
    }

    if (fn.body) {
        check_block(*fn.body);
    }

    pop_scope();
    current_fn_return_ = prev_ret;
    active_generics_ = std::move(prev_gens);
}

void SemanticChecker::check_block(const BlockStmt& blk) {
    push_scope();
    for (const auto& s : blk.stmts) {
        if (s) check_stmt(*s);
    }
    pop_scope();
}

void SemanticChecker::check_stmt(const Stmt& stmt) {
    if (const auto* b = dynamic_cast<const BlockStmt*>(&stmt)) {
        check_block(*b);
        return;
    }

    if (const auto* d = dynamic_cast<const VarDeclStmt*>(&stmt)) {
        SemTypePtr var_type;
        if (d->declared_type) {
            var_type = resolve_type(*d->declared_type);
            if (!d->init) {
                if (d->mutability != Mutability::Mut) {
                    diags_.error("S003",
                                 "La variable inmutable '" + d->name + "' requiere un valor inicial",
                                 d->span,
                                 "Agregue '= <valor>' o declárela con 'mut'");
                }
            } else {
                ExprResult rhs = check_expr(*d->init, var_type);
                if (!is_assignable(var_type, rhs)) {
                    diags_.error("S024",
                                 "No se puede inicializar '" + d->name + "' de tipo " +
                                     var_type->to_string() + " con valor de tipo " + rhs.type->to_string(),
                                 d->init->span);
                }
            }
        } else {
            ExprResult rhs = check_expr(*d->init);
            var_type = rhs.type;
            if (var_type->kind == SemType::Kind::Void || var_type->kind == SemType::Kind::Null) {
                diags_.error("S025", "No se puede inferir tipo válido para '" + d->name + "'", d->span);
                var_type = SemType::make_primitive(SemType::Kind::Error);
            }
        }
        declare_var(VarSymbol{d->name, var_type, d->mutability, d->span});
        return;
    }

    if (const auto* a = dynamic_cast<const AssignStmt*>(&stmt)) {
        ExprResult lhs = check_expr(*a->target);
        if (lhs.type && lhs.type->kind == SemType::Kind::Ref) {
            lhs.is_lvalue = true;
            lhs.is_mutable_lvalue = lhs.type->is_mut_ref;
            lhs.type = lhs.type->inner;
        }
        ExprResult rhs = check_expr(*a->value, lhs.type);

        if (!lhs.is_lvalue) {
            diags_.error("S026", "El lado izquierdo de la asignación no es modificable", a->target->span);
        } else if (!lhs.is_mutable_lvalue) {
            diags_.error("S004", "No se puede reasignar una variable o parámetro inmutable", a->target->span,
                         "Declare la variable con 'mut' si necesita modificarla");
        }

        if (a->op != AssignOp::Assign) {
            if (lhs.type->is_integer() && rhs.type->is_integer() &&
                lhs.type->is_signed != rhs.type->is_signed && !rhs.is_int_literal) {
                diags_.error("S006", "No se pueden mezclar enteros signed y unsigned en operación compuesta", a->span);
            } else if (!lhs.type->is_numeric() && lhs.type->kind != SemType::Kind::Error) {
                diags_.error("S008", "Operador compuesto requiere operandos numéricos", a->span);
            }
        } else if (!is_assignable(lhs.type, rhs)) {
            diags_.error("S027",
                         "Tipo incompatible en asignación: se esperaba " + lhs.type->to_string() +
                             ", se obtuvo " + rhs.type->to_string(),
                         a->value->span);
        }
        return;
    }

    if (const auto* r = dynamic_cast<const ReturnStmt*>(&stmt)) {
        if (!r->value) {
            if (current_fn_return_ && current_fn_return_->kind != SemType::Kind::Void) {
                diags_.error("S028",
                             "La función debe devolver un valor de tipo " + current_fn_return_->to_string(),
                             r->span);
            }
        } else {
            ExprResult val = check_expr(*r->value, current_fn_return_);
            if (current_fn_return_ && current_fn_return_->kind == SemType::Kind::Void) {
                diags_.error("S029", "Una función 'void' no puede devolver un valor", r->span);
            } else if (current_fn_return_ && !is_assignable(current_fn_return_, val)) {
                diags_.error("S030",
                             "Tipo de retorno incompatible: se esperaba " + current_fn_return_->to_string() +
                                 ", se obtuvo " + val.type->to_string(),
                             r->value->span);
            }
        }
        return;
    }

    if (dynamic_cast<const BreakStmt*>(&stmt) || dynamic_cast<const ContinueStmt*>(&stmt)) {
        if (loop_depth_ <= 0) {
            diags_.error("S014", "'break' o 'continue' solo pueden usarse dentro de un bucle", stmt.span);
        }
        return;
    }

    if (const auto* df = dynamic_cast<const DeferStmt*>(&stmt)) {
        check_stmt(*df->stmt);
        return;
    }

    if (const auto* es = dynamic_cast<const ExprStmt*>(&stmt)) {
        check_expr(*es->expr);
        return;
    }

    if (const auto* ifs = dynamic_cast<const IfStmt*>(&stmt)) {
        for (const auto& br : ifs->branches) {
            ExprResult c = check_expr(*br.cond);
            if (c.type->kind != SemType::Kind::Bool && c.type->kind != SemType::Kind::Error) {
                diags_.error("S010",
                             "La condición de 'if'/'elif' debe ser de tipo 'bool', se obtuvo " + c.type->to_string(),
                             br.cond->span);
            }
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
        ExprResult c = check_expr(*wh->cond);
        if (c.type->kind != SemType::Kind::Bool && c.type->kind != SemType::Kind::Error) {
            diags_.error("S010",
                         "La condición de 'while' debe ser de tipo 'bool', se obtuvo " + c.type->to_string(),
                         wh->cond->span);
        }
        ++loop_depth_;
        check_block(*wh->body);
        --loop_depth_;
        return;
    }

    if (const auto* fr = dynamic_cast<const ForStmt*>(&stmt)) {
        SemTypePtr iter_type = fr->var_type ? resolve_type(*fr->var_type) : SemType::make_int(32, true);
        ExprResult s = check_expr(*fr->start, iter_type);
        ExprResult e = check_expr(*fr->end, iter_type);
        if (!s.type->is_integer() && s.type->kind != SemType::Kind::Error) {
            diags_.error("S031", "El inicio del rango en 'for' debe ser entero", fr->start->span);
        }
        if (!e.type->is_integer() && e.type->kind != SemType::Kind::Error) {
            diags_.error("S031", "El fin del rango en 'for' debe ser entero", fr->end->span);
        }
        push_scope();
        declare_var(VarSymbol{fr->var_name, iter_type, Mutability::Immutable, fr->span});
        ++loop_depth_;
        check_block(*fr->body);
        --loop_depth_;
        pop_scope();
        return;
    }

    if (const auto* lp = dynamic_cast<const LoopStmt*>(&stmt)) {
        ++loop_depth_;
        check_block(*lp->body);
        --loop_depth_;
        return;
    }

    if (const auto* sw = dynamic_cast<const SwitchStmt*>(&stmt)) {
        ExprResult subj = check_expr(*sw->subject);
        bool has_wildcard = false;
        std::unordered_set<std::string> covered_variants;
        bool seen_true = false, seen_false = false;

        for (const auto& arm : sw->arms) {
            push_scope();
            for (const auto& pat : arm.patterns) {
                if (dynamic_cast<const WildcardPattern*>(pat.get())) {
                    has_wildcard = true;
                } else if (const auto* lp = dynamic_cast<const LiteralPattern*>(pat.get())) {
                    ExprResult pv = check_expr(*lp->value, subj.type);
                    if (const auto* bl = dynamic_cast<const BoolLitExpr*>(lp->value.get())) {
                        if (bl->value) seen_true = true;
                        else seen_false = true;
                    }
                    if (!is_assignable(subj.type, pv) && subj.type->kind != SemType::Kind::Error) {
                        diags_.error("S032", "Patrón de tipo incompatible en 'switch'", pat->span);
                    }
                    if (lp->range_end) {
                        ExprResult pe = check_expr(*lp->range_end, subj.type);
                        if (!pe.type->is_integer() && pe.type->kind != SemType::Kind::Error) {
                            diags_.error("S033", "El rango en patrón de 'switch' requiere literales enteros", pat->span);
                        }
                    }
                } else if (const auto* vp = dynamic_cast<const VariantPattern*>(pat.get())) {
                    covered_variants.insert(vp->name);
                    if (subj.type->kind == SemType::Kind::Named) {
                        auto eit = enums_.find(subj.type->name);
                        if (eit != enums_.end()) {
                            auto vit = eit->second.variants.find(vp->name);
                            if (vit == eit->second.variants.end()) {
                                diags_.error("S034",
                                             "Variante desconocida '" + vp->name + "' para enum '" + subj.type->name + "'",
                                             pat->span);
                            } else {
                                if (vp->bindings.size() != vit->second.size()) {
                                    diags_.error("S035",
                                                 "Número incorrecto de enlaces en variante '" + vp->name + "'",
                                                 pat->span);
                                } else {
                                    for (size_t i = 0; i < vp->bindings.size(); ++i) {
                                        declare_var(VarSymbol{vp->bindings[i], vit->second[i], Mutability::Immutable, pat->span});
                                    }
                                }
                            }
                        }
                    }
                }
            }
            check_stmt(*arm.body);
            pop_scope();
        }

        bool exhaustive = has_wildcard;
        if (!exhaustive && subj.type->kind == SemType::Kind::Bool && seen_true && seen_false) {
            exhaustive = true;
        }
        if (!exhaustive && subj.type->kind == SemType::Kind::Named) {
            auto eit = enums_.find(subj.type->name);
            if (eit != enums_.end()) {
                exhaustive = true;
                for (const auto& [vname, _] : eit->second.variants) {
                    if (!covered_variants.contains(vname)) {
                        exhaustive = false;
                        break;
                    }
                }
            }
        }
        if (!exhaustive) {
            diags_.error("S013",
                         "'switch' no exhaustivo: agregue '_' o cubra todos los casos posibles",
                         sw->span);
        }
    }
}

bool SemanticChecker::is_console_call(const Expr& callee, std::string& method_out) const {
    if (const auto* fe = dynamic_cast<const FieldExpr*>(&callee)) {
        if (const auto* id = dynamic_cast<const IdentExpr*>(fe->object.get())) {
            if (id->name == "console" &&
                (fe->field == "out" || fe->field == "raw" || fe->field == "err")) {
                method_out = fe->field;
                return true;
            }
        }
    }
    return false;
}

void SemanticChecker::check_console_interpolation(const std::string& raw_text, const SourceSpan& span) {
    size_t i = 0;
    while (i < raw_text.size()) {
        if (raw_text[i] == '{') {
            if (i + 1 < raw_text.size() && raw_text[i + 1] == '{') {
                i += 2;
                continue;
            }
            size_t close = raw_text.find('}', i + 1);
            if (close == std::string::npos) {
                diags_.error("S011", "Llave '{' sin cerrar en interpolación de consola (use '{{' para llave literal)", span);
                return;
            }
            std::string inner = raw_text.substr(i + 1, close - (i + 1));
            if (inner.empty()) {
                diags_.error("S011", "Expresión vacía '{}' en interpolación de consola", span);
            }
            i = close + 1;
        } else if (raw_text[i] == '}') {
            if (i + 1 < raw_text.size() && raw_text[i + 1] == '}') {
                i += 2;
                continue;
            }
            diags_.error("S011", "Llave '}' sin abrir en interpolación de consola (use '}}' para llave literal)", span);
            return;
        } else {
            ++i;
        }
    }
}

void SemanticChecker::check_non_console_string(const std::string& raw_text, const SourceSpan& span) {
    for (size_t i = 0; i < raw_text.size(); ++i) {
        if (raw_text[i] == '{') {
            if (i + 1 < raw_text.size() && raw_text[i + 1] == '{') {
                ++i;
                continue;
            }
            size_t close = raw_text.find('}', i + 1);
            if (close != std::string::npos) {
                diags_.error("S012",
                             "La interpolación '{expr}' solo existe en console.out, console.raw y console.err",
                             span,
                             "Use '{{' y '}}' si desea llaves literales en una cadena común");
                return;
            }
        }
    }
}

bool SemanticChecker::is_assignable(const SemTypePtr& target, const ExprResult& rhs) const {
    if (!target || !rhs.type) return false;
    if (target->kind == SemType::Kind::Error || rhs.type->kind == SemType::Kind::Error) return true;
    if (same_type(target, rhs.type)) return true;

    // null compatible con ptr<T> y Option<T>
    if (rhs.type->kind == SemType::Kind::Null) {
        if (target->kind == SemType::Kind::Ptr) return true;
        if (target->kind == SemType::Kind::Named && target->name == "Option") return true;
        return false;
    }

    // bool nunca se convierte
    if (target->kind == SemType::Kind::Bool || rhs.type->kind == SemType::Kind::Bool) {
        return false;
    }

    // Literales enteros sin sufijo se adaptan a cualquier tipo entero o flotante
    if (rhs.is_int_literal && (target->is_integer() || target->is_float())) {
        return true;
    }
    if (rhs.is_float_literal && target->is_float()) {
        return true;
    }

    // Enteros del mismo signo: ensanchamiento implícito o estrechamiento wrap-around tipado
    if (target->is_integer() && rhs.type->is_integer()) {
        return target->is_signed == rhs.type->is_signed;
    }

    // Auto-desreferencia de &T / &mut T hacia T cuando el destino no es referencia
    if (target->kind != SemType::Kind::Ref && rhs.type->kind == SemType::Kind::Ref) {
        ExprResult deref_rhs = rhs;
        deref_rhs.type = rhs.type->inner;
        return is_assignable(target, deref_rhs);
    }

    // Entero -> Float (Sección 4.17: f64:d = entero)
    if (target->is_float() && rhs.type->is_integer()) {
        return true;
    }

    // Float -> Float ensanchamiento
    if (target->is_float() && rhs.type->is_float() && target->bit_width >= rhs.type->bit_width) {
        return true;
    }

    // Genéricos / placeholder Result<T, E> con ok(...) / err(...)
    if (target->kind == SemType::Kind::Named && rhs.type->kind == SemType::Kind::Named &&
        target->name == rhs.type->name) {
        return true;
    }

    // Parámetro genérico abierto en fase de chequeo previo a monomorfización
    if (target->kind == SemType::Kind::GenericParam || rhs.type->kind == SemType::Kind::GenericParam) {
        return true;
    }

    return false;
}

bool SemanticChecker::is_explicitly_castable(const SemTypePtr& from, const SemTypePtr& to) const {
    if (!from || !to) return false;
    if (from->kind == SemType::Kind::Error || to->kind == SemType::Kind::Error) return true;
    // Regla 4.17: bool no se convierte nunca, ni siquiera mediante 'as'
    if (from->kind == SemType::Kind::Bool || to->kind == SemType::Kind::Bool) return false;
    if (same_type(from, to)) return true;
    if (from->is_numeric() && to->is_numeric()) return true;
    if (from->kind == SemType::Kind::Char && to->is_integer()) return true;
    if (from->is_integer() && to->kind == SemType::Kind::Char) return true;
    if (from->kind == SemType::Kind::Ptr && to->kind == SemType::Kind::Ptr) return true;
    return false;
}

SemanticChecker::ExprResult SemanticChecker::check_expr(const Expr& expr, const SemTypePtr& expected) {
    if (dynamic_cast<const IntLitExpr*>(&expr)) {
        SemTypePtr t = (expected && expected->is_integer()) ? expected : SemType::make_int(32, true);
        return ExprResult{t, true, false, false, false};
    }
    if (dynamic_cast<const FloatLitExpr*>(&expr)) {
        SemTypePtr t = (expected && expected->is_float()) ? expected : SemType::make_float(64);
        return ExprResult{t, false, true, false, false};
    }
    if (const auto* sl = dynamic_cast<const StringLitExpr*>(&expr)) {
        check_non_console_string(sl->decoded, sl->span);
        return ExprResult{SemType::make_primitive(SemType::Kind::Str), false, false, false, false};
    }
    if (dynamic_cast<const CharLitExpr*>(&expr)) {
        return ExprResult{SemType::make_primitive(SemType::Kind::Char), false, false, false, false};
    }
    if (dynamic_cast<const BoolLitExpr*>(&expr)) {
        return ExprResult{SemType::make_primitive(SemType::Kind::Bool), false, false, false, false};
    }
    if (dynamic_cast<const NullLitExpr*>(&expr)) {
        return ExprResult{SemType::make_primitive(SemType::Kind::Null), false, false, false, false};
    }

    if (const auto* id = dynamic_cast<const IdentExpr*>(&expr)) {
        if (const VarSymbol* vs = lookup_var(id->name)) {
            return ExprResult{vs->type, false, false, true, vs->mutability == Mutability::Mut};
        }
        if (functions_.contains(id->name)) {
            return ExprResult{SemType::make_named("<fn:" + id->name + ">"), false, false, false, false};
        }
        if (id->name == "console" || id->name == "Vec" || id->name == "Mutex" ||
            id->name == "Channel" || id->name == "safe" || id->name == "ok" ||
            id->name == "err" || id->name == "free" || module_aliases_.contains(id->name)) {
            return ExprResult{SemType::make_named(id->name), false, false, false, false};
        }
        // Variantes de enum sin calificación
        for (const auto& [ename, einfo] : enums_) {
            if (einfo.variants.contains(id->name)) {
                return ExprResult{SemType::make_named(ename), false, false, false, false};
            }
        }
        diags_.error("S036", "Identificador no declarado: '" + id->name + "'", id->span);
        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
    }

    if (const auto* sl = dynamic_cast<const StructLitExpr*>(&expr)) {
        auto it = structs_.find(sl->type_name);
        if (it == structs_.end()) {
            diags_.error("S037", "Struct no definido: '" + sl->type_name + "'", sl->span);
            return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
        }
        for (const auto& [fname, fval] : sl->fields) {
            auto fit = it->second.fields.find(fname);
            if (fit == it->second.fields.end()) {
                diags_.error("S038", "El struct '" + sl->type_name + "' no tiene campo '" + fname + "'", fval->span);
                check_expr(*fval);
            } else {
                ExprResult fr = check_expr(*fval, fit->second);
                if (!is_assignable(fit->second, fr)) {
                    diags_.error("S039", "Tipo incompatible para campo '" + fname + "'", fval->span);
                }
            }
        }
        return ExprResult{SemType::make_named(sl->type_name), false, false, false, false};
    }

    if (const auto* al = dynamic_cast<const ArrayLitExpr*>(&expr)) {
        SemTypePtr elem_t;
        if (expected && expected->kind == SemType::Kind::Array) {
            elem_t = expected->inner;
        }
        for (const auto& el : al->elements) {
            ExprResult er = check_expr(*el, elem_t);
            if (!elem_t) elem_t = er.type;
        }
        if (!elem_t) elem_t = SemType::make_primitive(SemType::Kind::Error);
        return ExprResult{SemType::make_array(elem_t, static_cast<int64_t>(al->elements.size())), false, false, false, false};
    }

    if (const auto* gr = dynamic_cast<const GroupingExpr*>(&expr)) {
        return check_expr(*gr->inner, expected);
    }

    if (const auto* ax = dynamic_cast<const AllocExpr*>(&expr)) {
        SemTypePtr t = resolve_type(*ax->alloc_type);
        ExprResult cnt = check_expr(*ax->count);
        if (!cnt.type->is_integer() && cnt.type->kind != SemType::Kind::Error) {
            diags_.error("S040", "El tamaño en 'alloc<T>(n)' debe ser entero", ax->count->span);
        }
        return ExprResult{SemType::make_ptr(t), false, false, false, false};
    }

    if (const auto* sp = dynamic_cast<const SpawnExpr*>(&expr)) {
        SemTypePtr prev_ret = current_fn_return_;
        SemTypePtr inferred_ret = SemType::make_primitive(SemType::Kind::Void);
        if (expected && expected->kind == SemType::Kind::Named && expected->name == "Task" &&
            !expected->type_args.empty()) {
            inferred_ret = expected->type_args[0];
        }
        current_fn_return_ = inferred_ret;
        check_block(*sp->body);
        current_fn_return_ = prev_ret;
        return ExprResult{SemType::make_named("Task", {inferred_ret}), false, false, false, false};
    }

    if (const auto* un = dynamic_cast<const UnaryExpr*>(&expr)) {
        ExprResult op = check_expr(*un->operand);
        auto deref_if_ref = [](ExprResult& r) {
            if (r.type && r.type->kind == SemType::Kind::Ref) {
                r.type = r.type->inner;
            }
        };
        switch (un->op) {
            case UnaryOp::Not:
                deref_if_ref(op);
                if (op.type->kind != SemType::Kind::Bool && op.type->kind != SemType::Kind::Error) {
                    diags_.error("S009", "La negación lógica ('!', 'NOT', 'not') requiere tipo 'bool'", un->span);
                }
                return ExprResult{SemType::make_primitive(SemType::Kind::Bool), false, false, false, false};
            case UnaryOp::Neg:
                deref_if_ref(op);
                if (!op.type->is_numeric() && op.type->kind != SemType::Kind::Error) {
                    diags_.error("S008", "La negación aritmética '-' requiere tipo numérico", un->span);
                }
                return ExprResult{op.type, op.is_int_literal, op.is_float_literal, false, false};
            case UnaryOp::BitNot:
                deref_if_ref(op);
                if (!op.type->is_integer() && op.type->kind != SemType::Kind::Error) {
                    diags_.error("S008", "El operador '~' requiere tipo entero", un->span);
                }
                return ExprResult{op.type, op.is_int_literal, false, false, false};
            case UnaryOp::Deref:
                if (op.type->kind == SemType::Kind::Ptr || op.type->kind == SemType::Kind::Ref) {
                    bool mut = (op.type->kind == SemType::Kind::Ptr) || op.type->is_mut_ref;
                    return ExprResult{op.type->inner, false, false, true, mut};
                }
                diags_.error("S041", "No se puede desreferenciar tipo no puntero/referencia", un->span);
                return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
            case UnaryOp::AddrOf:
                if (!op.is_lvalue) {
                    diags_.error("S042", "No se puede tomar referencia '&' de una expresión temporal", un->span);
                }
                return ExprResult{SemType::make_ref(false, op.type), false, false, false, false};
            case UnaryOp::AddrOfMut:
                if (!op.is_lvalue || !op.is_mutable_lvalue) {
                    diags_.error("S005", "No se puede tomar referencia '&mut' de un valor inmutable", un->span);
                }
                return ExprResult{SemType::make_ref(true, op.type), false, false, false, false};
        }
    }

    if (const auto* bi = dynamic_cast<const BinaryExpr*>(&expr)) {
        ExprResult lhs = check_expr(*bi->left);
        ExprResult rhs = check_expr(*bi->right);
        if (lhs.type && lhs.type->kind == SemType::Kind::Ref) lhs.type = lhs.type->inner;
        if (rhs.type && rhs.type->kind == SemType::Kind::Ref) rhs.type = rhs.type->inner;

        if (lhs.type->kind == SemType::Kind::Error || rhs.type->kind == SemType::Kind::Error) {
            return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
        }

        if (bi->op == BinaryOp::And || bi->op == BinaryOp::Or) {
            if (lhs.type->kind != SemType::Kind::Bool || rhs.type->kind != SemType::Kind::Bool) {
                diags_.error("S009", "Los operadores lógicos AND/OR requieren operandos 'bool'", bi->span);
            }
            return ExprResult{SemType::make_primitive(SemType::Kind::Bool), false, false, false, false};
        }

        if (bi->op == BinaryOp::Eq || bi->op == BinaryOp::Ne) {
            if (lhs.type->is_integer() && rhs.type->is_integer() &&
                lhs.type->is_signed != rhs.type->is_signed &&
                !lhs.is_int_literal && !rhs.is_int_literal) {
                diags_.error("S006", "No se pueden comparar enteros signed y unsigned directamente", bi->span);
            }
            return ExprResult{SemType::make_primitive(SemType::Kind::Bool), false, false, false, false};
        }

        if (bi->op == BinaryOp::Lt || bi->op == BinaryOp::Le || bi->op == BinaryOp::Gt || bi->op == BinaryOp::Ge) {
            if (lhs.type->is_integer() && rhs.type->is_integer() &&
                lhs.type->is_signed != rhs.type->is_signed &&
                !lhs.is_int_literal && !rhs.is_int_literal) {
                diags_.error("S006", "No se pueden comparar enteros signed y unsigned directamente", bi->span);
            } else if ((!lhs.type->is_numeric() && lhs.type->kind != SemType::Kind::GenericParam) ||
                       (!rhs.type->is_numeric() && rhs.type->kind != SemType::Kind::GenericParam)) {
                diags_.error("S008", "Los operadores de orden requieren operandos numéricos", bi->span);
            }
            return ExprResult{SemType::make_primitive(SemType::Kind::Bool), false, false, false, false};
        }

        // Aritméticos / Bitwise
        if (lhs.type->is_integer() && rhs.type->is_integer()) {
            if (lhs.type->is_signed != rhs.type->is_signed && !lhs.is_int_literal && !rhs.is_int_literal) {
                diags_.error("S006",
                             "Error de tipos: no se pueden mezclar enteros con signo (" + lhs.type->to_string() +
                                 ") y sin signo (" + rhs.type->to_string() + ")",
                             bi->span);
                return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
            }
            if (!lhs.is_int_literal) return ExprResult{lhs.type, false, false, false, false};
            return ExprResult{rhs.type, lhs.is_int_literal && rhs.is_int_literal, false, false, false};
        }

        if ((lhs.type->is_float() || lhs.type->is_integer()) && (rhs.type->is_float() || rhs.type->is_integer())) {
            if (bi->op == BinaryOp::BitAnd || bi->op == BinaryOp::BitOr || bi->op == BinaryOp::BitXor ||
                bi->op == BinaryOp::Shl || bi->op == BinaryOp::Shr) {
                diags_.error("S008", "Los operadores de bits solo aplican a enteros", bi->span);
            }
            SemTypePtr res_t = lhs.type->is_float() ? lhs.type : rhs.type;
            return ExprResult{res_t, false, false, false, false};
        }

        if (lhs.type->kind == SemType::Kind::GenericParam || rhs.type->kind == SemType::Kind::GenericParam) {
            return ExprResult{lhs.type, false, false, false, false};
        }

        diags_.error("S008",
                     "Operación binaria inválida entre '" + lhs.type->to_string() + "' y '" + rhs.type->to_string() + "'",
                     bi->span);
        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
    }

    if (const auto* ca = dynamic_cast<const CastExpr*>(&expr)) {
        ExprResult src = check_expr(*ca->expr);
        SemTypePtr dst = resolve_type(*ca->target_type);
        if (!is_explicitly_castable(src.type, dst)) {
            diags_.error("S007",
                         "Conversión inválida mediante 'as' de '" + src.type->to_string() + "' a '" + dst->to_string() + "'",
                         ca->span);
        }
        return ExprResult{dst, false, false, false, false};
    }

    if (const auto* ce = dynamic_cast<const CallExpr*>(&expr)) {
        std::string console_method;
        if (is_console_call(*ce->callee, console_method)) {
            for (const auto& arg : ce->args) {
                if (const auto* sl = dynamic_cast<const StringLitExpr*>(arg.get())) {
                    check_console_interpolation(sl->decoded, sl->span);
                } else {
                    check_expr(*arg);
                }
            }
            return ExprResult{SemType::make_primitive(SemType::Kind::Void), false, false, false, false};
        }

        if (const auto* id = dynamic_cast<const IdentExpr*>(ce->callee.get())) {
            if (id->name == "ok" || id->name == "err") {
                for (const auto& arg : ce->args) check_expr(*arg);
                if (expected && expected->kind == SemType::Kind::Named && expected->name == "Result") {
                    return ExprResult{expected, false, false, false, false};
                }
                return ExprResult{SemType::make_named("Result"), false, false, false, false};
            }
            if (id->name == "free") {
                for (const auto& arg : ce->args) check_expr(*arg);
                return ExprResult{SemType::make_primitive(SemType::Kind::Void), false, false, false, false};
            }
            auto fit = functions_.find(id->name);
            if (fit != functions_.end()) {
                size_t min_args = 0;
                for (const auto& p : fit->second.params) {
                    if (!p.has_default) ++min_args;
                }
                if (ce->args.size() < min_args || ce->args.size() > fit->second.params.size()) {
                    diags_.error("S043",
                                 "Cantidad incorrecta de argumentos para '" + id->name + "'",
                                 ce->span);
                }
                for (size_t i = 0; i < ce->args.size(); ++i) {
                    SemTypePtr pt = (i < fit->second.params.size()) ? fit->second.params[i].type : nullptr;
                    ExprResult ar = check_expr(*ce->args[i], pt);
                    if (pt && !is_assignable(pt, ar)) {
                        diags_.error("S044",
                                     "Argumento incompatible en llamada a '" + id->name + "'",
                                     ce->args[i]->span);
                    }
                }
                return ExprResult{fit->second.return_type, false, false, false, false};
            }
            // Variantes de enum con payload: Circulo(2.5), Rect(1.0, 2.0)
            for (const auto& [ename, einfo] : enums_) {
                auto vit = einfo.variants.find(id->name);
                if (vit != einfo.variants.end()) {
                    if (ce->args.size() != vit->second.size()) {
                        diags_.error("S043",
                                     "Cantidad incorrecta de argumentos para variante '" + id->name + "'",
                                     ce->span);
                    }
                    for (size_t i = 0; i < ce->args.size(); ++i) {
                        SemTypePtr pt = (i < vit->second.size()) ? vit->second[i] : nullptr;
                        ExprResult ar = check_expr(*ce->args[i], pt);
                        if (pt && !is_assignable(pt, ar)) {
                            diags_.error("S044",
                                         "Argumento incompatible en variante '" + id->name + "'",
                                         ce->args[i]->span);
                        }
                    }
                    return ExprResult{SemType::make_named(ename), false, false, false, false};
                }
            }
        }

        if (const auto* fe = dynamic_cast<const FieldExpr*>(ce->callee.get())) {
            if (const auto* obj_id = dynamic_cast<const IdentExpr*>(fe->object.get())) {
                if (obj_id->name == "safe") {
                    if (fe->field == "add" || fe->field == "sub" || fe->field == "mul" ||
                        fe->field == "div" || fe->field == "rem") {
                        if (ce->args.size() != 2) {
                            diags_.error("S043", "'safe." + fe->field + "' requiere 2 argumentos enteros", ce->span);
                            return ExprResult{SemType::make_named("Result"), false, false, false, false};
                        }
                        SemTypePtr hint = (expected && expected->kind == SemType::Kind::Named &&
                                           expected->name == "Result" && !expected->type_args.empty())
                                              ? expected->type_args[0]
                                              : nullptr;
                        ExprResult a0 = check_expr(*ce->args[0], hint);
                        ExprResult a1 = check_expr(*ce->args[1], hint ? hint : a0.type);
                        if ((!a0.type->is_integer() || !a1.type->is_integer()) &&
                            a0.type->kind != SemType::Kind::Error && a1.type->kind != SemType::Kind::Error) {
                            diags_.error("S008", "'safe." + fe->field + "' requiere operandos enteros", ce->span);
                        } else if (a0.type->is_signed != a1.type->is_signed &&
                                   !a0.is_int_literal && !a1.is_int_literal) {
                            diags_.error("S006", "'safe." + fe->field + "' no permite mezclar signed y unsigned", ce->span);
                        }
                        SemTypePtr val_t = !a0.is_int_literal ? a0.type : (hint ? hint : a1.type);
                        return ExprResult{SemType::make_named("Result", {val_t, SemType::make_primitive(SemType::Kind::Str)}),
                                          false, false, false, false};
                    }
                    if (fe->field == "cast" || fe->field.rfind("cast_", 0) == 0) {
                        if (ce->args.size() != 1) {
                            diags_.error("S043", "'safe." + fe->field + "' requiere 1 argumento", ce->span);
                        } else {
                            check_expr(*ce->args[0]);
                        }
                        SemTypePtr dst_t;
                        if (fe->field.rfind("cast_", 0) == 0) {
                            std::string tname = fe->field.substr(5);
                            if (tname.size() >= 2 && (tname[0] == 'i' || tname[0] == 'u')) {
                                dst_t = SemType::make_int(static_cast<uint16_t>(std::atoi(tname.c_str() + 1)), tname[0] == 'i');
                            }
                        }
                        if (!dst_t && expected && expected->kind == SemType::Kind::Named &&
                            expected->name == "Result" && !expected->type_args.empty()) {
                            dst_t = expected->type_args[0];
                        }
                        if (!dst_t) dst_t = SemType::make_int(32, true);
                        return ExprResult{SemType::make_named("Result", {dst_t, SemType::make_primitive(SemType::Kind::Str)}),
                                          false, false, false, false};
                    }
                }
                if (obj_id->name == "console" && fe->field == "input") {
                    for (const auto& arg : ce->args) check_expr(*arg);
                    return ExprResult{SemType::make_primitive(SemType::Kind::Str), false, false, false, false};
                }
                if (obj_id->name == "console" && fe->field == "readkey") {
                    for (const auto& arg : ce->args) check_expr(*arg);
                    return ExprResult{SemType::make_primitive(SemType::Kind::Char), false, false, false, false};
                }
                if (auto mit = module_aliases_.find(obj_id->name); mit != module_aliases_.end()) {
                    auto sym_it = mit->second.find(fe->field);
                    if (sym_it == mit->second.end()) {
                        diags_.error("S036", "El módulo '" + obj_id->name + "' no exporta '" + fe->field + "'", ce->span);
                        for (const auto& arg : ce->args) check_expr(*arg);
                        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
                    }
                    auto fit = functions_.find(sym_it->second);
                    if (fit != functions_.end()) {
                        size_t min_args = 0;
                        for (const auto& p : fit->second.params) if (!p.has_default) ++min_args;
                        if (ce->args.size() < min_args || ce->args.size() > fit->second.params.size()) {
                            diags_.error("S043", "Cantidad incorrecta de argumentos para '" + obj_id->name + "." + fe->field + "'", ce->span);
                        }
                        for (size_t i = 0; i < ce->args.size(); ++i) {
                            SemTypePtr pt = (i < fit->second.params.size()) ? fit->second.params[i].type : nullptr;
                            ExprResult ar = check_expr(*ce->args[i], pt);
                            if (pt && !is_assignable(pt, ar)) {
                                diags_.error("S044", "Argumento incompatible en llamada a '" + obj_id->name + "." + fe->field + "'", ce->args[i]->span);
                            }
                        }
                        return ExprResult{fit->second.return_type, false, false, false, false};
                    }
                }
            }
            for (const auto& arg : ce->args) check_expr(*arg);
            if (const auto* obj_id = dynamic_cast<const IdentExpr*>(fe->object.get())) {
                if (obj_id->name == "Vec" && fe->field == "new") {
                    if (expected && expected->kind == SemType::Kind::Named && expected->name == "Vec") {
                        return ExprResult{expected, false, false, false, false};
                    }
                    return ExprResult{SemType::make_named("Vec"), false, false, false, false};
                }
                if (obj_id->name == "Mutex" && fe->field == "new") {
                    return ExprResult{SemType::make_named("Mutex", {SemType::make_int(32, true)}), false, false, false, false};
                }
                if (obj_id->name == "Channel" && fe->field == "new") {
                    return ExprResult{SemType::make_named("Channel", {SemType::make_int(32, true)}), false, false, false, false};
                }
            }
            ExprResult obj = check_expr(*fe->object);
            if (obj.type->kind == SemType::Kind::Ref) {
                obj.type = obj.type->inner;
            }
            if (obj.type->kind == SemType::Kind::Named && obj.type->name == "Task" && fe->field == "join") {
                SemTypePtr ret = obj.type->type_args.empty() ? SemType::make_primitive(SemType::Kind::Void)
                                                             : obj.type->type_args[0];
                return ExprResult{ret, false, false, false, false};
            }
            if (obj.type->kind == SemType::Kind::Named && obj.type->name == "Channel" && fe->field == "recv") {
                SemTypePtr ret = obj.type->type_args.empty() ? SemType::make_int(32, true)
                                                             : obj.type->type_args[0];
                return ExprResult{ret, false, false, false, false};
            }
            if (obj.type->kind == SemType::Kind::Named) {
                auto sit = structs_.find(obj.type->name);
                if (sit != structs_.end()) {
                    auto mit = sit->second.methods.find(fe->field);
                    if (mit != sit->second.methods.end()) {
                        return ExprResult{mit->second.return_type, false, false, false, false};
                    }
                }
            }
            return ExprResult{SemType::make_primitive(SemType::Kind::Void), false, false, false, false};
        }

        check_expr(*ce->callee);
        for (const auto& arg : ce->args) check_expr(*arg);
        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
    }

    if (const auto* ie = dynamic_cast<const IndexExpr*>(&expr)) {
        ExprResult obj = check_expr(*ie->object);
        bool idx_mut = obj.is_mutable_lvalue;
        if (obj.type && obj.type->kind == SemType::Kind::Ref) {
            idx_mut = idx_mut || obj.type->is_mut_ref;
            obj.type = obj.type->inner;
        }
        ExprResult idx = check_expr(*ie->index);
        if (!idx.type->is_integer() && idx.type->kind != SemType::Kind::Error) {
            diags_.error("S045", "El índice de arreglo/puntero debe ser entero", ie->index->span);
        }
        if (obj.type->kind == SemType::Kind::Array || obj.type->kind == SemType::Kind::Ptr) {
            return ExprResult{obj.type->inner, false, false, true, idx_mut || obj.type->kind == SemType::Kind::Ptr};
        }
        if (obj.type->kind == SemType::Kind::Named && obj.type->name == "Vec" && !obj.type->type_args.empty()) {
            return ExprResult{obj.type->type_args[0], false, false, true, idx_mut};
        }
        if (obj.type->kind != SemType::Kind::Error) {
            diags_.error("S046", "El tipo '" + obj.type->to_string() + "' no soporta indexación", ie->span);
        }
        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
    }

    if (const auto* fe = dynamic_cast<const FieldExpr*>(&expr)) {
        if (const auto* obj_id = dynamic_cast<const IdentExpr*>(fe->object.get())) {
            if (auto mit = module_aliases_.find(obj_id->name); mit != module_aliases_.end()) {
                auto sym_it = mit->second.find(fe->field);
                if (sym_it != mit->second.end()) {
                    if (const VarSymbol* vs = lookup_var(sym_it->second)) {
                        return ExprResult{vs->type, false, false, true, vs->mutability == Mutability::Mut};
                    }
                }
            }
        }
        ExprResult obj = check_expr(*fe->object);
        bool field_mut = obj.is_mutable_lvalue;
        if (obj.type->kind == SemType::Kind::Ref) {
            field_mut = field_mut || obj.type->is_mut_ref;
            obj.type = obj.type->inner;
        }
        if (obj.type->kind == SemType::Kind::Named) {
            auto sit = structs_.find(obj.type->name);
            if (sit != structs_.end()) {
                auto fit = sit->second.fields.find(fe->field);
                if (fit != sit->second.fields.end()) {
                    return ExprResult{fit->second, false, false, true, field_mut};
                }
            }
        }
        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
    }

    if (const auto* te = dynamic_cast<const TryExpr*>(&expr)) {
        ExprResult inner = check_expr(*te->operand);
        if (inner.type->kind == SemType::Kind::Named &&
            (inner.type->name == "Result" || inner.type->name == "Option")) {
            if (!inner.type->type_args.empty()) {
                return ExprResult{inner.type->type_args[0], false, false, false, false};
            }
            return ExprResult{SemType::make_primitive(SemType::Kind::Void), false, false, false, false};
        }
        if (inner.type->kind != SemType::Kind::Error) {
            diags_.error("S047", "El operador '?' requiere 'Result<T, E>' u 'Option<T>'", te->span);
        }
        return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
    }

    return ExprResult{SemType::make_primitive(SemType::Kind::Error), false, false, false, false};
}

} // namespace axiovar
