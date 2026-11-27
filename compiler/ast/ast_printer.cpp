#include "ast/ast_printer.hpp"

#include <sstream>

namespace axiovar {

namespace {

const char* unary_op_str(UnaryOp op, OpForm form) {
    switch (op) {
        case UnaryOp::Not:
            if (form == OpForm::Upper) return "NOT";
            if (form == OpForm::Lower) return "not";
            return "!";
        case UnaryOp::Neg: return "-";
        case UnaryOp::BitNot: return "~";
        case UnaryOp::Deref: return "*";
        case UnaryOp::AddrOf: return "&";
        case UnaryOp::AddrOfMut: return "&mut";
    }
    return "?";
}

const char* binary_op_str(BinaryOp op, OpForm form) {
    switch (op) {
        case BinaryOp::Mul: return "*";
        case BinaryOp::Div: return "/";
        case BinaryOp::Mod: return "%";
        case BinaryOp::Add: return "+";
        case BinaryOp::Sub: return "-";
        case BinaryOp::Shl: return "<<";
        case BinaryOp::Shr: return ">>";
        case BinaryOp::BitAnd: return "&";
        case BinaryOp::BitXor: return "^";
        case BinaryOp::BitOr: return "|";
        case BinaryOp::Lt: return "<";
        case BinaryOp::Le: return "<=";
        case BinaryOp::Gt: return ">";
        case BinaryOp::Ge: return ">=";
        case BinaryOp::Eq:
            if (form == OpForm::Upper) return "IS";
            if (form == OpForm::Lower) return "is";
            return "==";
        case BinaryOp::Ne:
            if (form == OpForm::Upper) return "DIFFERENT";
            if (form == OpForm::Lower) return "different";
            return "!=";
        case BinaryOp::And:
            if (form == OpForm::Upper) return "AND";
            if (form == OpForm::Lower) return "and";
            return "&&";
        case BinaryOp::Or:
            if (form == OpForm::Upper) return "OR";
            if (form == OpForm::Lower) return "or";
            return "||";
    }
    return "?";
}

} // namespace

AstPrinter::AstPrinter(std::ostream& os) : os_(os) {}

void AstPrinter::write_indent() const {
    for (int i = 0; i < indent_; ++i) os_ << "  ";
}

std::string AstPrinter::type_to_string(const TypeNode& t) const {
    std::ostringstream oss;
    if (t.signed_mod == SignedModifier::Signed) oss << "signed ";
    else if (t.signed_mod == SignedModifier::Unsigned) oss << "unsigned ";

    switch (t.kind) {
        case TypeNode::Kind::Primitive:
            oss << t.name;
            break;
        case TypeNode::Kind::Ref:
            oss << "&" << (t.is_mut_ref ? "mut " : "");
            if (t.inner) oss << type_to_string(*t.inner);
            break;
        case TypeNode::Kind::Ptr:
            oss << "ptr<";
            if (t.inner) oss << type_to_string(*t.inner);
            oss << ">";
            break;
        case TypeNode::Kind::Named:
            oss << t.name;
            if (!t.type_args.empty()) {
                oss << "<";
                for (size_t i = 0; i < t.type_args.size(); ++i) {
                    if (i > 0) oss << ", ";
                    oss << type_to_string(*t.type_args[i]);
                }
                oss << ">";
            }
            break;
    }

    for (const auto& dim : t.array_dims) {
        oss << "[";
        if (dim) {
            if (auto* il = dynamic_cast<const IntLitExpr*>(dim.get())) {
                oss << il->raw;
            } else {
                oss << "<expr>";
            }
        }
        oss << "]";
    }
    return oss.str();
}

void AstPrinter::print(const Program& prog) {
    os_ << "Program {\n";
    ++indent_;
    for (const auto& item : prog.items) {
        if (item) print_item(*item);
    }
    --indent_;
    os_ << "}\n";
}

void AstPrinter::print_item(const Item& item) {
    write_indent();
    if (const auto* imp = dynamic_cast<const ImportItem*>(&item)) {
        os_ << "Import ";
        for (size_t i = 0; i < imp->path.size(); ++i) {
            if (i > 0) os_ << ".";
            os_ << imp->path[i];
        }
        os_ << "\n";
        return;
    }
    if (const auto* c = dynamic_cast<const ConstItem*>(&item)) {
        os_ << (c->is_pub ? "pub " : "") << "Const " << type_to_string(*c->type)
            << ":" << c->name << " = ";
        print_expr(*c->value);
        os_ << "\n";
        return;
    }
    if (const auto* fn = dynamic_cast<const FnDecl*>(&item)) {
        print_fn(*fn);
        return;
    }
    if (const auto* st = dynamic_cast<const StructItem*>(&item)) {
        os_ << (st->is_pub ? "pub " : "") << "Struct " << st->name << " {\n";
        ++indent_;
        for (const auto& f : st->fields) {
            write_indent();
            os_ << type_to_string(*f.type) << ":" << f.name << "\n";
        }
        --indent_;
        write_indent();
        os_ << "}\n";
        return;
    }
    if (const auto* en = dynamic_cast<const EnumItem*>(&item)) {
        os_ << (en->is_pub ? "pub " : "") << "Enum " << en->name << " {\n";
        ++indent_;
        for (const auto& v : en->variants) {
            write_indent();
            os_ << v.name;
            if (!v.payload_types.empty()) {
                os_ << "(";
                for (size_t i = 0; i < v.payload_types.size(); ++i) {
                    if (i > 0) os_ << ", ";
                    os_ << type_to_string(*v.payload_types[i]);
                }
                os_ << ")";
            }
            os_ << "\n";
        }
        --indent_;
        write_indent();
        os_ << "}\n";
        return;
    }
    if (const auto* tr = dynamic_cast<const TraitItem*>(&item)) {
        os_ << (tr->is_pub ? "pub " : "") << "Trait " << tr->name << " {\n";
        ++indent_;
        for (const auto& m : tr->methods) {
            write_indent();
            print_fn(*m);
        }
        --indent_;
        write_indent();
        os_ << "}\n";
        return;
    }
    if (const auto* im = dynamic_cast<const ImplItem*>(&item)) {
        os_ << (im->is_pub ? "pub " : "") << "Impl " << im->first_ident;
        if (im->for_ident) os_ << " for " << *im->for_ident;
        os_ << " {\n";
        ++indent_;
        for (const auto& m : im->methods) {
            write_indent();
            print_fn(*m);
        }
        --indent_;
        write_indent();
        os_ << "}\n";
    }
}

void AstPrinter::print_fn(const FnDecl& fn) {
    if (fn.is_pub) os_ << "pub ";
    if (fn.is_extern) os_ << "extern \"" << fn.extern_abi << "\" ";
    os_ << "fn " << type_to_string(*fn.return_type) << ":" << fn.name;
    if (!fn.generics.empty()) {
        os_ << "<";
        for (size_t i = 0; i < fn.generics.size(); ++i) {
            if (i > 0) os_ << ", ";
            os_ << fn.generics[i].name;
        }
        os_ << ">";
    }
    os_ << "(";
    for (size_t i = 0; i < fn.params.size(); ++i) {
        if (i > 0) os_ << ", ";
        if (fn.params[i].is_self) {
            os_ << "&" << (fn.params[i].is_mut ? "mut " : "") << "self";
        } else {
            if (fn.params[i].is_mut) os_ << "mut ";
            os_ << type_to_string(*fn.params[i].type) << ":" << fn.params[i].name;
            if (fn.params[i].default_value) {
                os_ << " = ";
                print_expr(*fn.params[i].default_value);
            }
        }
    }
    os_ << ")";
    if (fn.body) {
        os_ << " ";
        print_stmt(*fn.body);
    }
    os_ << "\n";
}

void AstPrinter::print_stmt(const Stmt& stmt) {
    if (const auto* b = dynamic_cast<const BlockStmt*>(&stmt)) {
        os_ << "{\n";
        ++indent_;
        for (const auto& s : b->stmts) {
            write_indent();
            print_stmt(*s);
            os_ << "\n";
        }
        --indent_;
        write_indent();
        os_ << "}";
        return;
    }
    if (const auto* d = dynamic_cast<const VarDeclStmt*>(&stmt)) {
        if (d->mutability == Mutability::Mut) os_ << "mut ";
        else if (d->mutability == Mutability::Const) os_ << "const ";
        if (d->declared_type) {
            os_ << type_to_string(*d->declared_type) << ":" << d->name;
            if (d->init) {
                os_ << " = ";
                print_expr(*d->init);
            }
        } else {
            os_ << d->name << " := ";
            print_expr(*d->init);
        }
        return;
    }
    if (const auto* a = dynamic_cast<const AssignStmt*>(&stmt)) {
        print_expr(*a->target);
        switch (a->op) {
            case AssignOp::Assign: os_ << " = "; break;
            case AssignOp::AddAssign: os_ << " += "; break;
            case AssignOp::SubAssign: os_ << " -= "; break;
            case AssignOp::MulAssign: os_ << " *= "; break;
            case AssignOp::DivAssign: os_ << " /= "; break;
            case AssignOp::ModAssign: os_ << " %= "; break;
        }
        print_expr(*a->value);
        return;
    }
    if (const auto* r = dynamic_cast<const ReturnStmt*>(&stmt)) {
        os_ << "return";
        if (r->value) {
            os_ << " ";
            print_expr(*r->value);
        }
        return;
    }
    if (dynamic_cast<const BreakStmt*>(&stmt)) { os_ << "break"; return; }
    if (dynamic_cast<const ContinueStmt*>(&stmt)) { os_ << "continue"; return; }
    if (const auto* df = dynamic_cast<const DeferStmt*>(&stmt)) {
        os_ << "defer ";
        print_stmt(*df->stmt);
        return;
    }
    if (const auto* es = dynamic_cast<const ExprStmt*>(&stmt)) {
        print_expr(*es->expr);
        return;
    }
    if (const auto* ifs = dynamic_cast<const IfStmt*>(&stmt)) {
        for (size_t i = 0; i < ifs->branches.size(); ++i) {
            if (i == 0) os_ << "if ";
            else os_ << " elif ";
            print_expr(*ifs->branches[i].cond);
            os_ << " ";
            print_stmt(*ifs->branches[i].body);
        }
        if (ifs->else_body) {
            os_ << " else ";
            print_stmt(*ifs->else_body);
        }
        return;
    }
    if (const auto* wh = dynamic_cast<const WhileStmt*>(&stmt)) {
        os_ << "while ";
        print_expr(*wh->cond);
        os_ << " ";
        print_stmt(*wh->body);
        return;
    }
    if (const auto* fr = dynamic_cast<const ForStmt*>(&stmt)) {
        os_ << "for ";
        if (fr->var_type) os_ << type_to_string(*fr->var_type) << ":";
        os_ << fr->var_name << " in ";
        print_expr(*fr->start);
        os_ << (fr->inclusive ? "..=" : "..");
        print_expr(*fr->end);
        os_ << " ";
        print_stmt(*fr->body);
        return;
    }
    if (const auto* lp = dynamic_cast<const LoopStmt*>(&stmt)) {
        os_ << "loop ";
        print_stmt(*lp->body);
        return;
    }
    if (const auto* sw = dynamic_cast<const SwitchStmt*>(&stmt)) {
        os_ << "switch ";
        print_expr(*sw->subject);
        os_ << " {\n";
        ++indent_;
        for (const auto& arm : sw->arms) {
            write_indent();
            for (size_t i = 0; i < arm.patterns.size(); ++i) {
                if (i > 0) os_ << ", ";
                print_pattern(*arm.patterns[i]);
            }
            os_ << " => ";
            print_stmt(*arm.body);
            os_ << "\n";
        }
        --indent_;
        write_indent();
        os_ << "}";
    }
}

void AstPrinter::print_pattern(const Pattern& pat) {
    if (dynamic_cast<const WildcardPattern*>(&pat)) {
        os_ << "_";
    } else if (const auto* lp = dynamic_cast<const LiteralPattern*>(&pat)) {
        print_expr(*lp->value);
        if (lp->range_end) {
            os_ << "..";
            print_expr(*lp->range_end);
        }
    } else if (const auto* vp = dynamic_cast<const VariantPattern*>(&pat)) {
        os_ << vp->name;
        if (!vp->bindings.empty()) {
            os_ << "(";
            for (size_t i = 0; i < vp->bindings.size(); ++i) {
                if (i > 0) os_ << ", ";
                os_ << vp->bindings[i];
            }
            os_ << ")";
        }
    }
}

void AstPrinter::print_expr(const Expr& expr) {
    if (const auto* il = dynamic_cast<const IntLitExpr*>(&expr)) { os_ << il->raw; return; }
    if (const auto* fl = dynamic_cast<const FloatLitExpr*>(&expr)) { os_ << fl->raw; return; }
    if (const auto* sl = dynamic_cast<const StringLitExpr*>(&expr)) { os_ << sl->raw; return; }
    if (const auto* cl = dynamic_cast<const CharLitExpr*>(&expr)) { os_ << "'" << cl->decoded << "'"; return; }
    if (const auto* bl = dynamic_cast<const BoolLitExpr*>(&expr)) { os_ << (bl->value ? "true" : "false"); return; }
    if (dynamic_cast<const NullLitExpr*>(&expr)) { os_ << "null"; return; }
    if (const auto* id = dynamic_cast<const IdentExpr*>(&expr)) { os_ << id->name; return; }
    if (const auto* sl = dynamic_cast<const StructLitExpr*>(&expr)) {
        os_ << sl->type_name << "{ ";
        for (size_t i = 0; i < sl->fields.size(); ++i) {
            if (i > 0) os_ << ", ";
            os_ << sl->fields[i].first << " = ";
            print_expr(*sl->fields[i].second);
        }
        os_ << " }";
        return;
    }
    if (const auto* al = dynamic_cast<const ArrayLitExpr*>(&expr)) {
        os_ << "[";
        for (size_t i = 0; i < al->elements.size(); ++i) {
            if (i > 0) os_ << ", ";
            print_expr(*al->elements[i]);
        }
        os_ << "]";
        return;
    }
    if (const auto* gr = dynamic_cast<const GroupingExpr*>(&expr)) {
        os_ << "(";
        print_expr(*gr->inner);
        os_ << ")";
        return;
    }
    if (const auto* ax = dynamic_cast<const AllocExpr*>(&expr)) {
        os_ << "alloc<" << type_to_string(*ax->alloc_type) << ">(";
        print_expr(*ax->count);
        os_ << ")";
        return;
    }
    if (const auto* sp = dynamic_cast<const SpawnExpr*>(&expr)) {
        os_ << "spawn ";
        print_stmt(*sp->body);
        return;
    }
    if (const auto* un = dynamic_cast<const UnaryExpr*>(&expr)) {
        os_ << "(" << unary_op_str(un->op, un->form);
        if (un->op == UnaryOp::Not && un->form != OpForm::Symbolic) os_ << " ";
        else if (un->op == UnaryOp::AddrOfMut) os_ << " ";
        print_expr(*un->operand);
        os_ << ")";
        return;
    }
    if (const auto* bi = dynamic_cast<const BinaryExpr*>(&expr)) {
        os_ << "(";
        print_expr(*bi->left);
        os_ << " " << binary_op_str(bi->op, bi->form) << " ";
        print_expr(*bi->right);
        os_ << ")";
        return;
    }
    if (const auto* ca = dynamic_cast<const CastExpr*>(&expr)) {
        os_ << "(";
        print_expr(*ca->expr);
        os_ << " as " << type_to_string(*ca->target_type) << ")";
        return;
    }
    if (const auto* ce = dynamic_cast<const CallExpr*>(&expr)) {
        print_expr(*ce->callee);
        os_ << "(";
        for (size_t i = 0; i < ce->args.size(); ++i) {
            if (i > 0) os_ << ", ";
            print_expr(*ce->args[i]);
        }
        os_ << ")";
        return;
    }
    if (const auto* ie = dynamic_cast<const IndexExpr*>(&expr)) {
        print_expr(*ie->object);
        os_ << "[";
        print_expr(*ie->index);
        os_ << "]";
        return;
    }
    if (const auto* fe = dynamic_cast<const FieldExpr*>(&expr)) {
        print_expr(*fe->object);
        os_ << "." << fe->field;
        return;
    }
    if (const auto* te = dynamic_cast<const TryExpr*>(&expr)) {
        print_expr(*te->operand);
        os_ << "?";
    }
}

} // namespace axiovar
