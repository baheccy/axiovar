#include "ir/ir_builder.hpp"

#include "lexer/lexer.hpp"
#include "parser/parser.hpp"
#include "source/source_manager.hpp"

#include <cstdlib>
#include <unordered_set>

namespace axiovar::ir {

IrBuilder::IrBuilder(DiagnosticEngine& diags, uint16_t target_ptr_bits)
    : diags_(diags), target_ptr_bits_(target_ptr_bits) {}

uint32_t IrBuilder::new_vreg(const IrTypePtr& t) {
    uint32_t id = cur_fn_->next_vreg++;
    vreg_types_[id] = t;
    return id;
}

IrTypePtr IrBuilder::vreg_type(uint32_t v) const {
    auto it = vreg_types_.find(v);
    if (it != vreg_types_.end()) return it->second;
    return IrType::make(IrType::Kind::Void);
}

uint32_t IrBuilder::new_block(const std::string& label) {
    uint32_t id = static_cast<uint32_t>(cur_fn_->blocks.size());
    cur_fn_->blocks.push_back(IrBasicBlock{id, label + "_" + std::to_string(id), {}});
    return id;
}

void IrBuilder::switch_block(uint32_t bb_id) {
    cur_bb_ = bb_id;
}

bool IrBuilder::block_terminated() const {
    if (!cur_fn_ || cur_bb_ >= cur_fn_->blocks.size()) return true;
    const auto& insts = cur_fn_->blocks[cur_bb_].insts;
    if (insts.empty()) return false;
    IrOp last = insts.back().op;
    return last == IrOp::BR || last == IrOp::COND_BR || last == IrOp::RET;
}

void IrBuilder::emit(IrInstruction inst) {
    if (block_terminated()) return;
    cur_fn_->blocks[cur_bb_].insts.push_back(std::move(inst));
}

void IrBuilder::push_scope() {
    scopes_.emplace_back();
}

void IrBuilder::emit_defers_down_to(size_t target_depth) {
    for (size_t i = scopes_.size(); i > target_depth; --i) {
        const auto& defers = scopes_[i - 1].defers;
        for (auto it = defers.rbegin(); it != defers.rend(); ++it) {
            lower_stmt(**it);
        }
    }
}

void IrBuilder::pop_scope_with_defers() {
    if (scopes_.empty()) return;
    if (!block_terminated()) {
        const auto& defers = scopes_.back().defers;
        for (auto it = defers.rbegin(); it != defers.rend(); ++it) {
            lower_stmt(**it);
        }
    }
    scopes_.pop_back();
}

IrBuilder::LocalVar* IrBuilder::lookup_local(const std::string& name) {
    for (auto it = scopes_.rbegin(); it != scopes_.rend(); ++it) {
        auto f = it->vars.find(name);
        if (f != it->vars.end()) return &f->second;
    }
    return nullptr;
}

IrTypePtr IrBuilder::lower_type(const TypeNode& t) {
    IrTypePtr base;
    switch (t.kind) {
        case TypeNode::Kind::Primitive: {
            const std::string& n = t.name;
            if (n == "void") base = IrType::make(IrType::Kind::Void);
            else if (n == "bool") base = IrType::make(IrType::Kind::Bool);
            else if (n == "char") base = IrType::make(IrType::Kind::Char);
            else if (n == "str") base = IrType::make(IrType::Kind::Str);
            else if (n == "usize") base = IrType::make_int(target_ptr_bits_, false);
            else if (n == "isize") base = IrType::make_int(target_ptr_bits_, true);
            else if (n.size() >= 2 && (n[0] == 'i' || n[0] == 'u')) {
                uint16_t b = static_cast<uint16_t>(std::atoi(n.c_str() + 1));
                bool is_s = (n[0] == 'i') && (t.signed_mod != SignedModifier::Unsigned);
                base = IrType::make_int(b, is_s);
            } else if (n.size() >= 2 && n[0] == 'f') {
                uint16_t b = static_cast<uint16_t>(std::atoi(n.c_str() + 1));
                base = IrType::make_float(b);
            }
            break;
        }
        case TypeNode::Kind::Ref:
        case TypeNode::Kind::Ptr:
            base = IrType::make_ptr(lower_type(*t.inner));
            break;
        case TypeNode::Kind::Named: {
            if (generic_subst_.contains(t.name) && t.type_args.empty()) {
                // Sustituir parámetro genérico en monomorfización
                std::string mapped = generic_subst_[t.name];
                if (mapped == "i32") base = IrType::make_int(32, true);
                else if (mapped == "i64") base = IrType::make_int(64, true);
                else if (mapped == "f64") base = IrType::make_float(64);
                else if (mapped == "f32") base = IrType::make_float(32);
                else if (mapped == "str") base = IrType::make(IrType::Kind::Str);
                else base = IrType::make_named(IrType::Kind::Struct, mapped);
            } else if (t.name == "Vec") {
                IrTypePtr elem = t.type_args.empty() ? IrType::make_int(32, true) : lower_type(*t.type_args[0]);
                base = IrType::make_named(IrType::Kind::Vec, "Vec", elem);
            } else if (t.name == "Result") {
                IrTypePtr ok_t = t.type_args.size() >= 1 ? lower_type(*t.type_args[0]) : IrType::make(IrType::Kind::Void);
                IrTypePtr err_t = t.type_args.size() >= 2 ? lower_type(*t.type_args[1]) : IrType::make(IrType::Kind::Str);
                base = IrType::make_named(IrType::Kind::Result, "Result", ok_t, err_t);
            } else if (t.name == "Option") {
                IrTypePtr in_t = t.type_args.empty() ? IrType::make_int(32, true) : lower_type(*t.type_args[0]);
                base = IrType::make_named(IrType::Kind::Option, "Option", in_t);
            } else if (t.name == "Task") {
                IrTypePtr in_t = t.type_args.empty() ? IrType::make(IrType::Kind::Void) : lower_type(*t.type_args[0]);
                base = IrType::make_named(IrType::Kind::Task, "Task", in_t);
            } else if (t.name == "Mutex") {
                IrTypePtr in_t = t.type_args.empty() ? IrType::make_int(32, true) : lower_type(*t.type_args[0]);
                base = IrType::make_named(IrType::Kind::Mutex, "Mutex", in_t);
            } else if (t.name == "Channel") {
                IrTypePtr in_t = t.type_args.empty() ? IrType::make_int(32, true) : lower_type(*t.type_args[0]);
                base = IrType::make_named(IrType::Kind::Channel, "Channel", in_t);
            } else if (enum_ast_map_.contains(t.name)) {
                base = IrType::make_named(IrType::Kind::Enum, t.name);
            } else {
                base = IrType::make_named(IrType::Kind::Struct, t.name);
            }
            break;
        }
    }

    if (!base) base = IrType::make(IrType::Kind::Void);
    for (const auto& dim : t.array_dims) {
        int64_t len = 0;
        if (const auto* il = dynamic_cast<const IntLitExpr*>(dim.get())) {
            len = std::strtoll(il->raw.c_str(), nullptr, 10);
        }
        base = IrType::make_array(base, len);
    }
    return base;
}

IrModule IrBuilder::build(const Program& prog) {
    module_ = IrModule{};
    fn_ast_map_.clear();
    struct_ast_map_.clear();
    enum_ast_map_.clear();
    method_ast_map_.clear();
    emitted_fns_.clear();
    global_types_.clear();

    for (const auto& item : prog.items) {
        if (const auto* st = dynamic_cast<const StructItem*>(item.get())) {
            struct_ast_map_[st->name] = st;
        } else if (const auto* en = dynamic_cast<const EnumItem*>(item.get())) {
            enum_ast_map_[en->name] = en;
        } else if (const auto* fn = dynamic_cast<const FnDecl*>(item.get())) {
            fn_ast_map_[fn->name] = fn;
        } else if (const auto* im = dynamic_cast<const ImplItem*>(item.get())) {
            const std::string& target = im->for_ident ? *im->for_ident : im->first_ident;
            for (const auto& m : im->methods) {
                method_ast_map_[target + "." + m->name] = m.get();
            }
        }
    }

    for (const auto& item : prog.items) {
        if (const auto* st = dynamic_cast<const StructItem*>(item.get())) {
            IrStructDef sd;
            sd.name = st->name;
            for (const auto& f : st->fields) {
                sd.fields.emplace_back(f.name, lower_type(*f.type));
            }
            module_.structs.push_back(std::move(sd));
        } else if (const auto* en = dynamic_cast<const EnumItem*>(item.get())) {
            IrEnumDef ed;
            ed.name = en->name;
            for (const auto& v : en->variants) {
                IrEnumDef::Variant ev;
                ev.name = v.name;
                for (const auto& pt : v.payload_types) ev.payload.push_back(lower_type(*pt));
                ed.variants.push_back(std::move(ev));
            }
            module_.enums.push_back(std::move(ed));
        } else if (const auto* c = dynamic_cast<const ConstItem*>(item.get())) {
            IrGlobalConst gc;
            gc.name = c->name;
            gc.is_pub = c->is_pub;
            gc.type = lower_type(*c->type);
            if (const auto* il = dynamic_cast<const IntLitExpr*>(c->value.get())) {
                gc.int_val = std::strtoll(il->raw.c_str(), nullptr, 0);
            } else if (const auto* fl = dynamic_cast<const FloatLitExpr*>(c->value.get())) {
                gc.is_float = true;
                gc.float_val = std::strtod(fl->raw.c_str(), nullptr);
            } else if (const auto* bl = dynamic_cast<const BoolLitExpr*>(c->value.get())) {
                gc.is_bool = true;
                gc.bool_val = bl->value;
            } else if (const auto* sl = dynamic_cast<const StringLitExpr*>(c->value.get())) {
                gc.is_str = true;
                gc.str_val = sl->decoded;
            }
            global_types_[gc.name] = gc.type;
            module_.globals.push_back(std::move(gc));
        }
    }

    for (const auto& item : prog.items) {
        if (const auto* fn = dynamic_cast<const FnDecl*>(item.get())) {
            if (fn->generics.empty()) {
                lower_fn(*fn);
            }
        } else if (const auto* im = dynamic_cast<const ImplItem*>(item.get())) {
            const std::string& target = im->for_ident ? *im->for_ident : im->first_ident;
            for (const auto& m : im->methods) {
                lower_fn(*m, target + "_" + m->name, target);
            }
        }
    }

    return std::move(module_);
}

void IrBuilder::lower_fn(const FnDecl& fn, const std::string& override_name, const std::string& self_struct) {
    std::string fname = override_name.empty() ? fn.name : override_name;
    if (emitted_fns_.contains(fname)) return;
    emitted_fns_[fname] = true;

    IrFunction ir_fn;
    ir_fn.name = fname;
    ir_fn.is_pub = fn.is_pub;
    ir_fn.is_extern = fn.is_extern;
    ir_fn.extern_abi = fn.extern_abi;
    ir_fn.return_type = lower_type(*fn.return_type);

    std::string prev_fn_name = cur_fn_ ? cur_fn_->name : "";
    size_t idx = module_.functions.size();
    module_.functions.push_back(std::move(ir_fn));
    uint32_t prev_bb = cur_bb_;
    auto prev_vtypes = std::move(vreg_types_);
    auto prev_scopes = std::move(scopes_);
    auto prev_loops = std::move(loop_stack_);

    cur_fn_ = &module_.functions[idx];
    vreg_types_.clear();
    scopes_.clear();
    loop_stack_.clear();

    for (const auto& p : fn.params) {
        IrTypePtr pt = p.is_self ? IrType::make_ptr(IrType::make_named(IrType::Kind::Struct, self_struct))
                                 : lower_type(*p.type);
        uint32_t pv = new_vreg(pt);
        cur_fn_->params.push_back(IrParam{p.is_self ? "self" : p.name, pt, pv});
    }

    if (!fn.is_extern && fn.body) {
        uint32_t entry = new_block("entry");
        switch_block(entry);
        push_scope();

        for (size_t i = 0; i < fn.params.size(); ++i) {
            const auto& param = cur_fn_->params[i];
            bool is_ref = fn.params[i].is_self ||
                          (fn.params[i].type && fn.params[i].type->kind == TypeNode::Kind::Ref);
            if (is_ref) {
                scopes_.back().vars[param.name] = LocalVar{param.vreg, param.type->inner, true};
            } else {
                uint32_t slot = new_vreg(IrType::make_ptr(param.type));
                emit(IrInstruction{slot, IrOp::STACK_ALLOC, param.type, {}, 0, "", 0.0, false, 0, param.name});
                emit(IrInstruction{0, IrOp::STORE, param.type, {slot, param.vreg}});
                scopes_.back().vars[param.name] = LocalVar{slot, param.type, false};
            }
        }

        lower_block(*fn.body);

        if (!block_terminated()) {
            pop_scope_with_defers();
            IrInstruction ret;
            ret.op = IrOp::RET;
            ret.type = cur_fn_->return_type;
            if (cur_fn_->return_type->kind != IrType::Kind::Void) {
                uint32_t z = new_vreg(cur_fn_->return_type);
                emit(IrInstruction{z, IrOp::ConstInt, cur_fn_->return_type, {}, 0});
                ret.args.push_back(z);
            }
            emit(std::move(ret));
        } else {
            scopes_.clear();
        }
    }

    cur_fn_ = nullptr;
    cur_bb_ = prev_bb;
    vreg_types_ = std::move(prev_vtypes);
    scopes_ = std::move(prev_scopes);
    loop_stack_ = std::move(prev_loops);
    if (!prev_fn_name.empty()) {
        for (auto& f : module_.functions) {
            if (f.name == prev_fn_name) { cur_fn_ = &f; break; }
        }
    }
}

void IrBuilder::lower_block(const BlockStmt& blk) {
    push_scope();
    for (const auto& s : blk.stmts) {
        if (block_terminated()) break;
        if (s) lower_stmt(*s);
    }
    pop_scope_with_defers();
}

void IrBuilder::lower_stmt(const Stmt& stmt) {
    if (const auto* b = dynamic_cast<const BlockStmt*>(&stmt)) {
        lower_block(*b);
        return;
    }

    if (const auto* d = dynamic_cast<const VarDeclStmt*>(&stmt)) {
        IrTypePtr vt;
        uint32_t init_v = 0;
        if (d->declared_type) {
            vt = lower_type(*d->declared_type);
            if (d->init) {
                init_v = coerce_value(lower_expr(*d->init, vt), vt);
            } else {
                init_v = new_vreg(vt);
                if (vt->kind == IrType::Kind::Bool) emit(IrInstruction{init_v, IrOp::ConstBool, vt, {}, 0, "", 0.0, false});
                else if (vt->kind == IrType::Kind::Float) emit(IrInstruction{init_v, IrOp::ConstFloat, vt, {}, 0, "", 0.0});
                else if (vt->kind == IrType::Kind::Str) emit(IrInstruction{init_v, IrOp::ConstStr, vt, {}, 0, "", 0.0, false, 0, ""});
                else if (vt->kind == IrType::Kind::Ptr) emit(IrInstruction{init_v, IrOp::ConstNull, vt});
                else emit(IrInstruction{init_v, IrOp::ConstInt, vt, {}, 0});
            }
        } else {
            init_v = lower_expr(*d->init);
            vt = vreg_type(init_v);
        }

        uint32_t slot = new_vreg(IrType::make_ptr(vt));
        emit(IrInstruction{slot, IrOp::STACK_ALLOC, vt, {}, 0, "", 0.0, false, 0, d->name});
        emit(IrInstruction{0, IrOp::STORE, vt, {slot, init_v}});
        scopes_.back().vars[d->name] = LocalVar{slot, vt, false};
        return;
    }

    if (const auto* a = dynamic_cast<const AssignStmt*>(&stmt)) {
        uint32_t addr = lower_lvalue_addr(*a->target);
        IrTypePtr target_t = vreg_type(addr)->inner;
        uint32_t rhs = coerce_value(lower_expr(*a->value, target_t), target_t);

        if (a->op == AssignOp::Assign) {
            emit(IrInstruction{0, IrOp::STORE, target_t, {addr, rhs}});
        } else {
            uint32_t cur = new_vreg(target_t);
            emit(IrInstruction{cur, IrOp::LOAD, target_t, {addr}});
            IrOp op = IrOp::INTEGER_ADD_WRAP;
            bool is_f = (target_t->kind == IrType::Kind::Float);
            switch (a->op) {
                case AssignOp::AddAssign: op = is_f ? IrOp::FLOAT_ADD_IEEE : IrOp::INTEGER_ADD_WRAP; break;
                case AssignOp::SubAssign: op = is_f ? IrOp::FLOAT_SUB_IEEE : IrOp::INTEGER_SUB_WRAP; break;
                case AssignOp::MulAssign: op = is_f ? IrOp::FLOAT_MUL_IEEE : IrOp::INTEGER_MUL_WRAP; break;
                case AssignOp::DivAssign: op = is_f ? IrOp::FLOAT_DIV_IEEE : IrOp::INTEGER_DIV_DEFINED; break;
                case AssignOp::ModAssign: op = IrOp::INTEGER_REM_DEFINED; break;
                default: break;
            }
            uint32_t res = new_vreg(target_t);
            emit(IrInstruction{res, op, target_t, {cur, rhs}});
            emit(IrInstruction{0, IrOp::STORE, target_t, {addr, res}});
        }
        return;
    }

    if (const auto* r = dynamic_cast<const ReturnStmt*>(&stmt)) {
        uint32_t rv = 0;
        if (r->value) {
            rv = coerce_value(lower_expr(*r->value, cur_fn_->return_type), cur_fn_->return_type);
        }
        emit_defers_down_to(0);
        IrInstruction ret;
        ret.op = IrOp::RET;
        ret.type = cur_fn_->return_type;
        if (r->value) ret.args.push_back(rv);
        emit(std::move(ret));
        return;
    }

    if (dynamic_cast<const BreakStmt*>(&stmt)) {
        if (!loop_stack_.empty()) {
            emit_defers_down_to(loop_stack_.back().scope_depth);
            emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, loop_stack_.back().break_bb});
        }
        return;
    }

    if (dynamic_cast<const ContinueStmt*>(&stmt)) {
        if (!loop_stack_.empty()) {
            emit_defers_down_to(loop_stack_.back().scope_depth);
            emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, loop_stack_.back().continue_bb});
        }
        return;
    }

    if (const auto* df = dynamic_cast<const DeferStmt*>(&stmt)) {
        if (!scopes_.empty()) scopes_.back().defers.push_back(df->stmt.get());
        return;
    }

    if (const auto* es = dynamic_cast<const ExprStmt*>(&stmt)) {
        lower_expr(*es->expr);
        return;
    }

    if (const auto* ifs = dynamic_cast<const IfStmt*>(&stmt)) {
        uint32_t merge_bb = new_block("if_end");
        for (size_t i = 0; i < ifs->branches.size(); ++i) {
            uint32_t cond_v = lower_expr(*ifs->branches[i].cond, IrType::make(IrType::Kind::Bool));
            uint32_t then_bb = new_block("if_then");
            uint32_t next_bb = (i + 1 < ifs->branches.size() || ifs->else_body) ? new_block("if_next") : merge_bb;
            emit(IrInstruction{0, IrOp::COND_BR, nullptr, {cond_v}, 0, "", 0.0, false, 0, "", CmpPred::Eq, then_bb, next_bb});

            switch_block(then_bb);
            push_scope();
            lower_stmt(*ifs->branches[i].body);
            pop_scope_with_defers();
            if (!block_terminated()) {
                emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, merge_bb});
            }
            if (next_bb != merge_bb) switch_block(next_bb);
        }

        if (ifs->else_body) {
            push_scope();
            lower_stmt(*ifs->else_body);
            pop_scope_with_defers();
            if (!block_terminated()) {
                emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, merge_bb});
            }
        }
        switch_block(merge_bb);
        return;
    }

    if (const auto* wh = dynamic_cast<const WhileStmt*>(&stmt)) {
        uint32_t cond_bb = new_block("while_cond");
        uint32_t body_bb = new_block("while_body");
        uint32_t end_bb = new_block("while_end");
        emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, cond_bb});

        switch_block(cond_bb);
        uint32_t cond_v = lower_expr(*wh->cond, IrType::make(IrType::Kind::Bool));
        emit(IrInstruction{0, IrOp::COND_BR, nullptr, {cond_v}, 0, "", 0.0, false, 0, "", CmpPred::Eq, body_bb, end_bb});

        switch_block(body_bb);
        loop_stack_.push_back(LoopTarget{end_bb, cond_bb, scopes_.size()});
        lower_block(*wh->body);
        loop_stack_.pop_back();
        if (!block_terminated()) {
            emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, cond_bb});
        }
        switch_block(end_bb);
        return;
    }

    if (const auto* fr = dynamic_cast<const ForStmt*>(&stmt)) {
        IrTypePtr vt = fr->var_type ? lower_type(*fr->var_type) : IrType::make_int(32, true);
        uint32_t start_v = coerce_value(lower_expr(*fr->start, vt), vt);
        uint32_t end_v = coerce_value(lower_expr(*fr->end, vt), vt);

        push_scope();
        uint32_t idx_slot = new_vreg(IrType::make_ptr(vt));
        emit(IrInstruction{idx_slot, IrOp::STACK_ALLOC, vt, {}, 0, "", 0.0, false, 0, fr->var_name});
        emit(IrInstruction{0, IrOp::STORE, vt, {idx_slot, start_v}});
        scopes_.back().vars[fr->var_name] = LocalVar{idx_slot, vt, false};

        uint32_t cond_bb = new_block("for_cond");
        uint32_t body_bb = new_block("for_body");
        uint32_t step_bb = new_block("for_step");
        uint32_t end_bb = new_block("for_end");
        emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, cond_bb});

        switch_block(cond_bb);
        uint32_t cur_v = new_vreg(vt);
        emit(IrInstruction{cur_v, IrOp::LOAD, vt, {idx_slot}});
        uint32_t cond_v = new_vreg(IrType::make(IrType::Kind::Bool));
        emit(IrInstruction{cond_v, IrOp::INTEGER_CMP, IrType::make(IrType::Kind::Bool), {cur_v, end_v},
                           0, "", 0.0, false, 0, "", fr->inclusive ? CmpPred::Le : CmpPred::Lt});
        emit(IrInstruction{0, IrOp::COND_BR, nullptr, {cond_v}, 0, "", 0.0, false, 0, "", CmpPred::Eq, body_bb, end_bb});

        switch_block(body_bb);
        loop_stack_.push_back(LoopTarget{end_bb, step_bb, scopes_.size()});
        lower_block(*fr->body);
        loop_stack_.pop_back();
        if (!block_terminated()) {
            emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, step_bb});
        }

        switch_block(step_bb);
        uint32_t cur2 = new_vreg(vt);
        emit(IrInstruction{cur2, IrOp::LOAD, vt, {idx_slot}});
        uint32_t one = new_vreg(vt);
        emit(IrInstruction{one, IrOp::ConstInt, vt, {}, 1});
        uint32_t next_v = new_vreg(vt);
        emit(IrInstruction{next_v, IrOp::INTEGER_ADD_WRAP, vt, {cur2, one}});
        emit(IrInstruction{0, IrOp::STORE, vt, {idx_slot, next_v}});
        emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, cond_bb});

        switch_block(end_bb);
        pop_scope_with_defers();
        return;
    }

    if (const auto* lp = dynamic_cast<const LoopStmt*>(&stmt)) {
        uint32_t body_bb = new_block("loop_body");
        uint32_t end_bb = new_block("loop_end");
        emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, body_bb});

        switch_block(body_bb);
        loop_stack_.push_back(LoopTarget{end_bb, body_bb, scopes_.size()});
        lower_block(*lp->body);
        loop_stack_.pop_back();
        if (!block_terminated()) {
            emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, body_bb});
        }
        switch_block(end_bb);
        return;
    }

    if (const auto* sw = dynamic_cast<const SwitchStmt*>(&stmt)) {
        uint32_t subj = lower_expr(*sw->subject);
        IrTypePtr subj_t = vreg_type(subj);
        uint32_t end_bb = new_block("switch_end");

        for (const auto& arm : sw->arms) {
            bool is_wildcard = false;
            for (const auto& pat : arm.patterns) {
                if (dynamic_cast<const WildcardPattern*>(pat.get())) is_wildcard = true;
            }
            if (is_wildcard) {
                push_scope();
                lower_stmt(*arm.body);
                pop_scope_with_defers();
                if (!block_terminated()) {
                    emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, end_bb});
                }
                switch_block(end_bb);
                return;
            }

            uint32_t cond_total = 0;
            for (const auto& pat : arm.patterns) {
                uint32_t pcond = 0;
                if (const auto* lp = dynamic_cast<const LiteralPattern*>(pat.get())) {
                    uint32_t pv = coerce_value(lower_expr(*lp->value, subj_t), subj_t);
                    pcond = new_vreg(IrType::make(IrType::Kind::Bool));
                    if (lp->range_end) {
                        uint32_t pe = coerce_value(lower_expr(*lp->range_end, subj_t), subj_t);
                        uint32_t c1 = new_vreg(IrType::make(IrType::Kind::Bool));
                        uint32_t c2 = new_vreg(IrType::make(IrType::Kind::Bool));
                        emit(IrInstruction{c1, IrOp::INTEGER_CMP, IrType::make(IrType::Kind::Bool), {subj, pv}, 0, "", 0.0, false, 0, "", CmpPred::Ge});
                        emit(IrInstruction{c2, IrOp::INTEGER_CMP, IrType::make(IrType::Kind::Bool), {subj, pe}, 0, "", 0.0, false, 0, "", CmpPred::Lt});
                        emit(IrInstruction{pcond, IrOp::BOOL_AND, IrType::make(IrType::Kind::Bool), {c1, c2}});
                    } else if (subj_t->kind == IrType::Kind::Str) {
                        emit(IrInstruction{pcond, IrOp::STR_EQ, IrType::make(IrType::Kind::Bool), {subj, pv}});
                    } else {
                        IrOp cmp_op = (subj_t->kind == IrType::Kind::Float) ? IrOp::FLOAT_CMP_IEEE
                                      : (subj_t->kind == IrType::Kind::Bool ? IrOp::BOOL_EQ : IrOp::INTEGER_CMP);
                        emit(IrInstruction{pcond, cmp_op, IrType::make(IrType::Kind::Bool), {subj, pv}, 0, "", 0.0, false, 0, "", CmpPred::Eq});
                    }
                } else if (const auto* vp = dynamic_cast<const VariantPattern*>(pat.get())) {
                    pcond = new_vreg(IrType::make(IrType::Kind::Bool));
                    uint32_t tag = new_vreg(IrType::make_int(32, true));
                    emit(IrInstruction{tag, IrOp::ENUM_TAG, IrType::make_int(32, true), {subj}});
                    int64_t expected_tag = 0;
                    if (subj_t->kind == IrType::Kind::Enum && enum_ast_map_.contains(subj_t->name)) {
                        const auto* ed = enum_ast_map_[subj_t->name];
                        for (size_t vi = 0; vi < ed->variants.size(); ++vi) {
                            if (ed->variants[vi].name == vp->name) { expected_tag = static_cast<int64_t>(vi); break; }
                        }
                    }
                    uint32_t tag_const = new_vreg(IrType::make_int(32, true));
                    emit(IrInstruction{tag_const, IrOp::ConstInt, IrType::make_int(32, true), {}, expected_tag});
                    emit(IrInstruction{pcond, IrOp::INTEGER_CMP, IrType::make(IrType::Kind::Bool), {tag, tag_const}, 0, "", 0.0, false, 0, "", CmpPred::Eq});
                }
                if (cond_total == 0) cond_total = pcond;
                else if (pcond != 0) {
                    uint32_t merged = new_vreg(IrType::make(IrType::Kind::Bool));
                    emit(IrInstruction{merged, IrOp::BOOL_OR, IrType::make(IrType::Kind::Bool), {cond_total, pcond}});
                    cond_total = merged;
                }
            }

            uint32_t arm_bb = new_block("arm");
            uint32_t next_bb = new_block("switch_next");
            emit(IrInstruction{0, IrOp::COND_BR, nullptr, {cond_total}, 0, "", 0.0, false, 0, "", CmpPred::Eq, arm_bb, next_bb});

            switch_block(arm_bb);
            push_scope();
            for (const auto& pat : arm.patterns) {
                if (const auto* vp = dynamic_cast<const VariantPattern*>(pat.get())) {
                    if (subj_t->kind == IrType::Kind::Enum && enum_ast_map_.contains(subj_t->name)) {
                        const auto* ed = enum_ast_map_[subj_t->name];
                        for (size_t vidx = 0; vidx < ed->variants.size(); ++vidx) {
                            const auto& v = ed->variants[vidx];
                            if (v.name == vp->name) {
                                for (size_t bi = 0; bi < vp->bindings.size() && bi < v.payload_types.size(); ++bi) {
                                    IrTypePtr bt = lower_type(*v.payload_types[bi]);
                                    uint32_t pval = new_vreg(bt);
                                    IrInstruction ep;
                                    ep.dest = pval;
                                    ep.op = IrOp::ENUM_PAYLOAD;
                                    ep.type = bt;
                                    ep.args = {subj};
                                    ep.int_val = static_cast<int64_t>(bi);
                                    ep.variant_idx = static_cast<uint32_t>(vidx);
                                    emit(std::move(ep));
                                    uint32_t slot = new_vreg(IrType::make_ptr(bt));
                                    emit(IrInstruction{slot, IrOp::STACK_ALLOC, bt, {}, 0, "", 0.0, false, 0, vp->bindings[bi]});
                                    emit(IrInstruction{0, IrOp::STORE, bt, {slot, pval}});
                                    scopes_.back().vars[vp->bindings[bi]] = LocalVar{slot, bt, false};
                                }
                                break;
                            }
                        }
                    }
                }
            }
            lower_stmt(*arm.body);
            pop_scope_with_defers();
            if (!block_terminated()) {
                emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, end_bb});
            }
            switch_block(next_bb);
        }

        if (!block_terminated()) {
            emit(IrInstruction{0, IrOp::BR, nullptr, {}, 0, "", 0.0, false, 0, "", CmpPred::Eq, end_bb});
        }
        switch_block(end_bb);
    }
}

uint32_t IrBuilder::lower_lvalue_addr(const Expr& expr) {
    if (const auto* id = dynamic_cast<const IdentExpr*>(&expr)) {
        if (auto* lv = lookup_local(id->name)) return lv->addr_vreg;
    }
    if (const auto* un = dynamic_cast<const UnaryExpr*>(&expr)) {
        if (un->op == UnaryOp::Deref) return lower_expr(*un->operand);
    }
    if (const auto* ie = dynamic_cast<const IndexExpr*>(&expr)) {
        uint32_t obj_v = 0;
        IrTypePtr obj_t;
        if (const auto* id = dynamic_cast<const IdentExpr*>(ie->object.get())) {
            if (auto* lv = lookup_local(id->name)) {
                obj_t = lv->type;
                if (obj_t->kind == IrType::Kind::Array || obj_t->kind == IrType::Kind::Vec) {
                    obj_v = lv->addr_vreg;
                } else {
                    obj_v = new_vreg(obj_t);
                    emit(IrInstruction{obj_v, IrOp::LOAD, obj_t, {lv->addr_vreg}});
                }
            }
        }
        if (obj_v == 0) {
            obj_v = lower_expr(*ie->object);
            obj_t = vreg_type(obj_v);
        }
        uint32_t idx_v = lower_expr(*ie->index, IrType::make_int(64, true));
        IrTypePtr elem_t = obj_t->inner ? obj_t->inner : IrType::make_int(32, true);
        uint32_t res = new_vreg(IrType::make_ptr(elem_t));
        emit(IrInstruction{res, IrOp::INDEX_CHECKED_ADDR, IrType::make_ptr(elem_t), {obj_v, idx_v},
                           obj_t->kind == IrType::Kind::Array ? obj_t->array_len : -1});
        return res;
    }
    if (const auto* fe = dynamic_cast<const FieldExpr*>(&expr)) {
        uint32_t obj_addr = lower_lvalue_addr(*fe->object);
        IrTypePtr obj_t = vreg_type(obj_addr)->inner;
        IrTypePtr field_t = IrType::make_int(32, true);
        if (obj_t && obj_t->kind == IrType::Kind::Struct) {
            for (const auto& sd : module_.structs) {
                if (sd.name == obj_t->name) {
                    for (const auto& [fn, ft] : sd.fields) {
                        if (fn == fe->field) { field_t = ft; break; }
                    }
                    break;
                }
            }
        }
        uint32_t res = new_vreg(IrType::make_ptr(field_t));
        emit(IrInstruction{res, IrOp::FIELD_ADDR, IrType::make_ptr(field_t), {obj_addr}, 0, "", 0.0, false, 0, fe->field});
        return res;
    }
    return lower_expr(expr);
}

uint32_t IrBuilder::coerce_value(uint32_t val, const IrTypePtr& target) {
    if (!target || val == 0) return val;
    IrTypePtr src = vreg_type(val);
    if (!src) return val;
    if (src->kind == IrType::Kind::Int && target->kind == IrType::Kind::Int &&
        (src->bits != target->bits || src->is_signed != target->is_signed)) {
        uint32_t out = new_vreg(target);
        emit(IrInstruction{out, IrOp::INTEGER_CAST_WRAP, target, {val}});
        return out;
    }
    if (src->kind == IrType::Kind::Int && target->kind == IrType::Kind::Float) {
        uint32_t out = new_vreg(target);
        emit(IrInstruction{out, IrOp::INT_TO_FLOAT, target, {val}});
        return out;
    }
    if (src->kind == IrType::Kind::Float && target->kind == IrType::Kind::Float && src->bits != target->bits) {
        uint32_t out = new_vreg(target);
        emit(IrInstruction{out, IrOp::FLOAT_TO_FLOAT, target, {val}});
        return out;
    }
    return val;
}

uint32_t IrBuilder::lower_console_interp(const std::string& raw_text, const SourceSpan&) {
    uint32_t acc = new_vreg(IrType::make(IrType::Kind::Str));
    emit(IrInstruction{acc, IrOp::ConstStr, IrType::make(IrType::Kind::Str), {}, 0, "", 0.0, false, 0, ""});

    auto append_str = [&](uint32_t part) {
        uint32_t joined = new_vreg(IrType::make(IrType::Kind::Str));
        emit(IrInstruction{joined, IrOp::STR_CONCAT, IrType::make(IrType::Kind::Str), {acc, part}});
        acc = joined;
    };

    std::string lit_buf;
    auto flush_lit = [&]() {
        if (lit_buf.empty()) return;
        uint32_t s = new_vreg(IrType::make(IrType::Kind::Str));
        emit(IrInstruction{s, IrOp::ConstStr, IrType::make(IrType::Kind::Str), {}, 0, "", 0.0, false, 0, lit_buf});
        append_str(s);
        lit_buf.clear();
    };

    size_t i = 0;
    while (i < raw_text.size()) {
        if (raw_text[i] == '{') {
            if (i + 1 < raw_text.size() && raw_text[i + 1] == '{') {
                lit_buf.push_back('{');
                i += 2;
                continue;
            }
            size_t close = raw_text.find('}', i + 1);
            if (close == std::string::npos) {
                lit_buf.push_back(raw_text[i++]);
                continue;
            }
            flush_lit();
            std::string expr_src = raw_text.substr(i + 1, close - (i + 1));
            SourceManager tmp_sm2;
            uint32_t fid2 = tmp_sm2.add_memory_file("<interp>", "fn void:__i() {\n return " + expr_src + "\n}\n");
            DiagnosticEngine tmp_diags2;
            Lexer l2(tmp_sm2, fid2, tmp_diags2);
            Parser p2(l2.tokenize(), tmp_diags2);
            Program prog2 = p2.parse_program();
            if (!tmp_diags2.has_errors() && !prog2.items.empty()) {
                if (auto* fn2 = dynamic_cast<FnDecl*>(prog2.items[0].get())) {
                    if (fn2->body && !fn2->body->stmts.empty()) {
                        if (auto* ret2 = dynamic_cast<ReturnStmt*>(fn2->body->stmts[0].get())) {
                            if (ret2->value) {
                                uint32_t val = lower_expr(*ret2->value);
                                IrTypePtr vt = vreg_type(val);
                                if (vt->kind == IrType::Kind::Str) {
                                    append_str(val);
                                } else {
                                    uint32_t fstr = new_vreg(IrType::make(IrType::Kind::Str));
                                    emit(IrInstruction{fstr, IrOp::FMT_TO_STR, IrType::make(IrType::Kind::Str), {val}});
                                    append_str(fstr);
                                }
                            }
                        }
                    }
                }
            }
            i = close + 1;
        } else if (raw_text[i] == '}' && i + 1 < raw_text.size() && raw_text[i + 1] == '}') {
            lit_buf.push_back('}');
            i += 2;
        } else {
            lit_buf.push_back(raw_text[i++]);
        }
    }
    flush_lit();
    return acc;
}

std::string IrBuilder::ensure_monomorphized(const std::string& base_name, const std::vector<IrTypePtr>& arg_types) {
    auto it = fn_ast_map_.find(base_name);
    if (it == fn_ast_map_.end() || it->second->generics.empty()) return base_name;

    std::string suffix;
    auto prev_subst = generic_subst_;
    for (size_t i = 0; i < it->second->generics.size(); ++i) {
        std::string tname = (i < arg_types.size() && arg_types[i]) ? arg_types[i]->to_string() : "i32";
        generic_subst_[it->second->generics[i].name] = tname;
        suffix += "__" + tname;
    }
    std::string spec_name = base_name + suffix;
    lower_fn(*it->second, spec_name);
    generic_subst_ = std::move(prev_subst);
    return spec_name;
}

uint32_t IrBuilder::lower_expr(const Expr& expr, const IrTypePtr& expected) {
    if (const auto* il = dynamic_cast<const IntLitExpr*>(&expr)) {
        IrTypePtr t = (expected && expected->kind == IrType::Kind::Int) ? expected : IrType::make_int(32, true);
        uint32_t v = new_vreg(t);
        IrInstruction inst;
        inst.dest = v;
        inst.op = IrOp::ConstInt;
        inst.type = t;
        inst.raw_num = il->raw;
        std::string clean;
        for (char c : il->raw) if (c != '_') clean.push_back(c);
        inst.int_val = std::strtoll(clean.c_str(), nullptr, 0);
        emit(std::move(inst));
        return v;
    }
    if (const auto* fl = dynamic_cast<const FloatLitExpr*>(&expr)) {
        IrTypePtr t = (expected && expected->kind == IrType::Kind::Float) ? expected : IrType::make_float(64);
        uint32_t v = new_vreg(t);
        std::string clean;
        for (char c : fl->raw) if (c != '_') clean.push_back(c);
        emit(IrInstruction{v, IrOp::ConstFloat, t, {}, 0, "", std::strtod(clean.c_str(), nullptr)});
        return v;
    }
    if (const auto* sl = dynamic_cast<const StringLitExpr*>(&expr)) {
        std::string unescaped;
        unescaped.reserve(sl->decoded.size());
        for (size_t i = 0; i < sl->decoded.size(); ++i) {
            if ((sl->decoded[i] == '{' || sl->decoded[i] == '}') &&
                i + 1 < sl->decoded.size() && sl->decoded[i + 1] == sl->decoded[i]) {
                unescaped.push_back(sl->decoded[i]);
                ++i;
            } else {
                unescaped.push_back(sl->decoded[i]);
            }
        }
        uint32_t v = new_vreg(IrType::make(IrType::Kind::Str));
        emit(IrInstruction{v, IrOp::ConstStr, IrType::make(IrType::Kind::Str), {}, 0, "", 0.0, false, 0, std::move(unescaped)});
        return v;
    }
    if (const auto* cl = dynamic_cast<const CharLitExpr*>(&expr)) {
        uint32_t v = new_vreg(IrType::make(IrType::Kind::Char));
        emit(IrInstruction{v, IrOp::ConstChar, IrType::make(IrType::Kind::Char), {}, 0, "", 0.0, false, cl->codepoint});
        return v;
    }
    if (const auto* bl = dynamic_cast<const BoolLitExpr*>(&expr)) {
        uint32_t v = new_vreg(IrType::make(IrType::Kind::Bool));
        emit(IrInstruction{v, IrOp::ConstBool, IrType::make(IrType::Kind::Bool), {}, 0, "", 0.0, bl->value});
        return v;
    }
    if (dynamic_cast<const NullLitExpr*>(&expr)) {
        IrTypePtr t = (expected && expected->kind == IrType::Kind::Ptr) ? expected : IrType::make_ptr(IrType::make(IrType::Kind::Void));
        uint32_t v = new_vreg(t);
        emit(IrInstruction{v, IrOp::ConstNull, t});
        return v;
    }
    if (const auto* gr = dynamic_cast<const GroupingExpr*>(&expr)) {
        return lower_expr(*gr->inner, expected);
    }

    if (const auto* id = dynamic_cast<const IdentExpr*>(&expr)) {
        if (auto* lv = lookup_local(id->name)) {
            uint32_t v = new_vreg(lv->type);
            emit(IrInstruction{v, IrOp::LOAD, lv->type, {lv->addr_vreg}});
            return v;
        }
        if (global_types_.contains(id->name)) {
            IrTypePtr gt = global_types_[id->name];
            for (const auto& g : module_.globals) {
                if (g.name == id->name) {
                    uint32_t v = new_vreg(gt);
                    if (g.is_float) emit(IrInstruction{v, IrOp::ConstFloat, gt, {}, 0, "", g.float_val});
                    else if (g.is_bool) emit(IrInstruction{v, IrOp::ConstBool, gt, {}, 0, "", 0.0, g.bool_val});
                    else if (g.is_str) emit(IrInstruction{v, IrOp::ConstStr, gt, {}, 0, "", 0.0, false, 0, g.str_val});
                    else emit(IrInstruction{v, IrOp::ConstInt, gt, {}, g.int_val});
                    return v;
                }
            }
        }
        for (const auto& [ename, ed] : enum_ast_map_) {
            for (size_t vi = 0; vi < ed->variants.size(); ++vi) {
                if (ed->variants[vi].name == id->name) {
                    IrTypePtr et = IrType::make_named(IrType::Kind::Enum, ename);
                    uint32_t v = new_vreg(et);
                    emit(IrInstruction{v, IrOp::MAKE_ENUM, et, {}, static_cast<int64_t>(vi), "", 0.0, false, 0, ename});
                    return v;
                }
            }
        }
        return 0;
    }

    if (const auto* sl = dynamic_cast<const StructLitExpr*>(&expr)) {
        IrTypePtr st = IrType::make_named(IrType::Kind::Struct, sl->type_name);
        std::vector<uint32_t> fvals;
        if (struct_ast_map_.contains(sl->type_name)) {
            const auto* sd = struct_ast_map_[sl->type_name];
            for (const auto& f : sd->fields) {
                IrTypePtr ft = lower_type(*f.type);
                uint32_t fv = 0;
                for (const auto& [init_name, init_expr] : sl->fields) {
                    if (init_name == f.name) {
                        fv = coerce_value(lower_expr(*init_expr, ft), ft);
                        break;
                    }
                }
                if (fv == 0) {
                    fv = new_vreg(ft);
                    emit(IrInstruction{fv, IrOp::ConstInt, ft, {}, 0});
                }
                fvals.push_back(fv);
            }
        }
        uint32_t v = new_vreg(st);
        emit(IrInstruction{v, IrOp::MAKE_STRUCT, st, std::move(fvals), 0, "", 0.0, false, 0, sl->type_name});
        return v;
    }

    if (const auto* al = dynamic_cast<const ArrayLitExpr*>(&expr)) {
        IrTypePtr elem_t = (expected && expected->kind == IrType::Kind::Array) ? expected->inner : IrType::make_int(32, true);
        IrTypePtr arr_t = IrType::make_array(elem_t, static_cast<int64_t>(al->elements.size()));
        uint32_t slot = new_vreg(IrType::make_ptr(arr_t));
        emit(IrInstruction{slot, IrOp::STACK_ALLOC, arr_t});
        for (size_t i = 0; i < al->elements.size(); ++i) {
            uint32_t ev = coerce_value(lower_expr(*al->elements[i], elem_t), elem_t);
            uint32_t iv = new_vreg(IrType::make_int(64, true));
            emit(IrInstruction{iv, IrOp::ConstInt, IrType::make_int(64, true), {}, static_cast<int64_t>(i)});
            uint32_t eaddr = new_vreg(IrType::make_ptr(elem_t));
            emit(IrInstruction{eaddr, IrOp::INDEX_CHECKED_ADDR, IrType::make_ptr(elem_t), {slot, iv}, static_cast<int64_t>(al->elements.size())});
            emit(IrInstruction{0, IrOp::STORE, elem_t, {eaddr, ev}});
        }
        uint32_t arr_v = new_vreg(arr_t);
        emit(IrInstruction{arr_v, IrOp::LOAD, arr_t, {slot}});
        return arr_v;
    }

    if (const auto* ax = dynamic_cast<const AllocExpr*>(&expr)) {
        IrTypePtr elem_t = lower_type(*ax->alloc_type);
        IrTypePtr ptr_t = IrType::make_ptr(elem_t);
        uint32_t cnt = lower_expr(*ax->count, IrType::make_int(64, false));
        uint32_t v = new_vreg(ptr_t);
        emit(IrInstruction{v, IrOp::MEMORY_ALLOC, ptr_t, {cnt}});
        return v;
    }

    if (const auto* sp = dynamic_cast<const SpawnExpr*>(&expr)) {
        IrTypePtr ret_t = (expected && expected->kind == IrType::Kind::Task && expected->inner)
                              ? expected->inner
                              : IrType::make(IrType::Kind::Void);
        std::string task_fn_name = "__axv_task_" + std::to_string(spawn_counter_++);
        // Capturar variables locales actuales (sin duplicados por shadowing) en una estructura de contexto
        std::vector<std::pair<std::string, LocalVar>> captured;
        std::unordered_set<std::string> seen_cap;
        for (auto sit = scopes_.rbegin(); sit != scopes_.rend(); ++sit) {
            for (const auto& [nm, lv] : sit->vars) {
                if (seen_cap.insert(nm).second) {
                    captured.emplace_back(nm, lv);
                }
            }
        }

        std::string cap_struct = task_fn_name + "_ctx";
        IrStructDef csd;
        csd.name = cap_struct;
        std::vector<uint32_t> cap_vals;
        for (const auto& [nm, lv] : captured) {
            IrTypePtr stored_t = lv.is_ref_param ? IrType::make_ptr(lv.type) : lv.type;
            csd.fields.emplace_back(nm, stored_t);
            if (lv.is_ref_param) {
                cap_vals.push_back(lv.addr_vreg);
            } else if (lv.type->kind == IrType::Kind::Channel || lv.type->kind == IrType::Kind::Mutex) {
                uint32_t ld = new_vreg(lv.type);
                emit(IrInstruction{ld, IrOp::LOAD, lv.type, {lv.addr_vreg}});
                cap_vals.push_back(ld);
            } else {
                uint32_t ld = new_vreg(lv.type);
                emit(IrInstruction{ld, IrOp::LOAD, lv.type, {lv.addr_vreg}});
                cap_vals.push_back(ld);
            }
        }
        module_.structs.push_back(std::move(csd));
        uint32_t ctx_val = new_vreg(IrType::make_named(IrType::Kind::Struct, cap_struct));
        emit(IrInstruction{ctx_val, IrOp::MAKE_STRUCT, IrType::make_named(IrType::Kind::Struct, cap_struct),
                           std::move(cap_vals), 0, "", 0.0, false, 0, cap_struct});

        // Construir función de tarea en IrModule
        IrFunction tfn;
        tfn.name = task_fn_name;
        tfn.return_type = ret_t;
        std::string saved_fn_name = cur_fn_ ? cur_fn_->name : "";
        size_t tfn_idx = module_.functions.size();
        module_.functions.push_back(std::move(tfn));

        uint32_t saved_bb = cur_bb_;
        auto saved_vt = std::move(vreg_types_);
        auto saved_sc = std::move(scopes_);
        auto saved_lp = std::move(loop_stack_);

        cur_fn_ = &module_.functions[tfn_idx];
        vreg_types_.clear();
        scopes_.clear();
        loop_stack_.clear();

        IrTypePtr ctx_ptr_t = IrType::make_ptr(IrType::make_named(IrType::Kind::Struct, cap_struct));
        uint32_t ctx_param = new_vreg(ctx_ptr_t);
        cur_fn_->params.push_back(IrParam{"__ctx", ctx_ptr_t, ctx_param});

        uint32_t entry = new_block("entry");
        switch_block(entry);
        push_scope();

        for (const auto& [nm, lv] : captured) {
            IrTypePtr ft = lv.is_ref_param ? IrType::make_ptr(lv.type) : lv.type;
            uint32_t fa = new_vreg(IrType::make_ptr(ft));
            emit(IrInstruction{fa, IrOp::FIELD_ADDR, IrType::make_ptr(ft), {ctx_param}, 0, "", 0.0, false, 0, nm});
            if (lv.is_ref_param) {
                uint32_t ld = new_vreg(ft);
                emit(IrInstruction{ld, IrOp::LOAD, ft, {fa}});
                scopes_.back().vars[nm] = LocalVar{ld, lv.type, true};
            } else {
                scopes_.back().vars[nm] = LocalVar{fa, lv.type, false};
            }
        }

        lower_block(*sp->body);
        if (!block_terminated()) {
            pop_scope_with_defers();
            IrInstruction r;
            r.op = IrOp::RET;
            r.type = ret_t;
            emit(std::move(r));
        } else {
            scopes_.clear();
        }

        cur_fn_ = nullptr;
        cur_bb_ = saved_bb;
        vreg_types_ = std::move(saved_vt);
        scopes_ = std::move(saved_sc);
        loop_stack_ = std::move(saved_lp);
        if (!saved_fn_name.empty()) {
            for (auto& f : module_.functions) {
                if (f.name == saved_fn_name) { cur_fn_ = &f; break; }
            }
        }

        IrTypePtr task_t = IrType::make_named(IrType::Kind::Task, "Task", ret_t);
        uint32_t task_v = new_vreg(task_t);
        emit(IrInstruction{task_v, IrOp::SPAWN_TASK, task_t, {ctx_val}, 0, "", 0.0, false, 0, task_fn_name});
        return task_v;
    }

    if (const auto* un = dynamic_cast<const UnaryExpr*>(&expr)) {
        if (un->op == UnaryOp::AddrOf || un->op == UnaryOp::AddrOfMut) {
            uint32_t addr = lower_lvalue_addr(*un->operand);
            uint32_t v = new_vreg(vreg_type(addr));
            IrOp op = (un->op == UnaryOp::AddrOfMut) ? IrOp::BORROW_MUTABLE : IrOp::BORROW_SHARED;
            emit(IrInstruction{v, op, vreg_type(addr), {addr}});
            return v;
        }
        uint32_t opv = lower_expr(*un->operand, expected);
        IrTypePtr ot = vreg_type(opv);
        if (un->op == UnaryOp::Deref) {
            IrTypePtr inner = ot->inner ? ot->inner : IrType::make_int(32, true);
            uint32_t v = new_vreg(inner);
            emit(IrInstruction{v, IrOp::LOAD, inner, {opv}});
            return v;
        }
        IrOp op = IrOp::INTEGER_NEG_WRAP;
        if (un->op == UnaryOp::Not) op = IrOp::BOOL_NOT;
        else if (un->op == UnaryOp::BitNot) op = IrOp::INTEGER_BITNOT;
        else if (un->op == UnaryOp::Neg && ot->kind == IrType::Kind::Float) op = IrOp::FLOAT_NEG_IEEE;
        uint32_t v = new_vreg(ot);
        emit(IrInstruction{v, op, ot, {opv}});
        return v;
    }

    if (const auto* bi = dynamic_cast<const BinaryExpr*>(&expr)) {
        bool is_cmp = (bi->op == BinaryOp::Lt || bi->op == BinaryOp::Le ||
                       bi->op == BinaryOp::Gt || bi->op == BinaryOp::Ge ||
                       bi->op == BinaryOp::Eq || bi->op == BinaryOp::Ne);
        bool is_logic = (bi->op == BinaryOp::And || bi->op == BinaryOp::Or);
        IrTypePtr op_exp = (!is_cmp && !is_logic) ? expected : IrTypePtr{};
        uint32_t lv = lower_expr(*bi->left, op_exp);
        IrTypePtr lt = vreg_type(lv);
        uint32_t rv = lower_expr(*bi->right, lt);
        IrTypePtr rt = vreg_type(rv);
        if (lt->kind == IrType::Kind::Int && rt->kind == IrType::Kind::Int && lt->bits != rt->bits) {
            if (lt->bits > rt->bits) rv = coerce_value(rv, lt);
            else { lv = coerce_value(lv, rt); lt = rt; }
        }
        if (is_cmp) {
            uint32_t v = new_vreg(IrType::make(IrType::Kind::Bool));
            CmpPred pred = CmpPred::Eq;
            switch (bi->op) {
                case BinaryOp::Eq: pred = CmpPred::Eq; break;
                case BinaryOp::Ne: pred = CmpPred::Ne; break;
                case BinaryOp::Lt: pred = CmpPred::Lt; break;
                case BinaryOp::Le: pred = CmpPred::Le; break;
                case BinaryOp::Gt: pred = CmpPred::Gt; break;
                case BinaryOp::Ge: pred = CmpPred::Ge; break;
                default: break;
            }
            if (lt->kind == IrType::Kind::Str) {
                uint32_t eqv = new_vreg(IrType::make(IrType::Kind::Bool));
                emit(IrInstruction{eqv, IrOp::STR_EQ, IrType::make(IrType::Kind::Bool), {lv, rv}});
                if (bi->op == BinaryOp::Ne) {
                    emit(IrInstruction{v, IrOp::BOOL_NOT, IrType::make(IrType::Kind::Bool), {eqv}});
                } else {
                    v = eqv;
                }
            } else if (lt->kind == IrType::Kind::Bool) {
                emit(IrInstruction{v, bi->op == BinaryOp::Ne ? IrOp::BOOL_NE : IrOp::BOOL_EQ,
                                   IrType::make(IrType::Kind::Bool), {lv, rv}});
            } else if (lt->kind == IrType::Kind::Float) {
                emit(IrInstruction{v, IrOp::FLOAT_CMP_IEEE, IrType::make(IrType::Kind::Bool), {lv, rv},
                                   0, "", 0.0, false, 0, "", pred});
            } else {
                emit(IrInstruction{v, IrOp::INTEGER_CMP, IrType::make(IrType::Kind::Bool), {lv, rv},
                                   0, "", 0.0, false, 0, "", pred});
            }
            return v;
        }

        if (bi->op == BinaryOp::And || bi->op == BinaryOp::Or) {
            uint32_t v = new_vreg(IrType::make(IrType::Kind::Bool));
            emit(IrInstruction{v, bi->op == BinaryOp::And ? IrOp::BOOL_AND : IrOp::BOOL_OR,
                               IrType::make(IrType::Kind::Bool), {lv, rv}});
            return v;
        }

        IrOp op = IrOp::INTEGER_ADD_WRAP;
        bool is_f = (lt->kind == IrType::Kind::Float);
        switch (bi->op) {
            case BinaryOp::Add: op = is_f ? IrOp::FLOAT_ADD_IEEE : IrOp::INTEGER_ADD_WRAP; break;
            case BinaryOp::Sub: op = is_f ? IrOp::FLOAT_SUB_IEEE : IrOp::INTEGER_SUB_WRAP; break;
            case BinaryOp::Mul: op = is_f ? IrOp::FLOAT_MUL_IEEE : IrOp::INTEGER_MUL_WRAP; break;
            case BinaryOp::Div: op = is_f ? IrOp::FLOAT_DIV_IEEE : IrOp::INTEGER_DIV_DEFINED; break;
            case BinaryOp::Mod: op = IrOp::INTEGER_REM_DEFINED; break;
            case BinaryOp::Shl: op = IrOp::INTEGER_SHL_WRAP; break;
            case BinaryOp::Shr: op = IrOp::INTEGER_SHR_DEFINED; break;
            case BinaryOp::BitAnd: op = IrOp::INTEGER_BITAND; break;
            case BinaryOp::BitOr: op = IrOp::INTEGER_BITOR; break;
            case BinaryOp::BitXor: op = IrOp::INTEGER_BITXOR; break;
            default: break;
        }
        uint32_t v = new_vreg(lt);
        emit(IrInstruction{v, op, lt, {lv, rv}});
        return v;
    }

    if (const auto* ca = dynamic_cast<const CastExpr*>(&expr)) {
        uint32_t src = lower_expr(*ca->expr);
        IrTypePtr st = vreg_type(src);
        IrTypePtr dt = lower_type(*ca->target_type);
        uint32_t v = new_vreg(dt);
        if (st->kind == IrType::Kind::Float && dt->kind == IrType::Kind::Int) {
            emit(IrInstruction{v, IrOp::FLOAT_TO_INT_SAT, dt, {src}});
        } else if (st->kind == IrType::Kind::Int && dt->kind == IrType::Kind::Float) {
            emit(IrInstruction{v, IrOp::INT_TO_FLOAT, dt, {src}});
        } else if (st->kind == IrType::Kind::Float && dt->kind == IrType::Kind::Float) {
            emit(IrInstruction{v, IrOp::FLOAT_TO_FLOAT, dt, {src}});
        } else {
            emit(IrInstruction{v, IrOp::INTEGER_CAST_WRAP, dt, {src}});
        }
        return v;
    }

    if (const auto* ce = dynamic_cast<const CallExpr*>(&expr)) {
        if (const auto* fe = dynamic_cast<const FieldExpr*>(ce->callee.get())) {
            if (const auto* obj_id = dynamic_cast<const IdentExpr*>(fe->object.get())) {
                if (obj_id->name == "console") {
                    if (fe->field == "out" || fe->field == "raw" || fe->field == "err") {
                        uint32_t str_arg = 0;
                        if (!ce->args.empty()) {
                            if (const auto* sl = dynamic_cast<const StringLitExpr*>(ce->args[0].get())) {
                                str_arg = lower_console_interp(sl->decoded, sl->span);
                            } else {
                                str_arg = lower_expr(*ce->args[0]);
                            }
                        } else {
                            str_arg = new_vreg(IrType::make(IrType::Kind::Str));
                            emit(IrInstruction{str_arg, IrOp::ConstStr, IrType::make(IrType::Kind::Str)});
                        }
                        IrOp cop = (fe->field == "out") ? IrOp::CONSOLE_OUT
                                   : (fe->field == "raw" ? IrOp::CONSOLE_RAW : IrOp::CONSOLE_ERR);
                        emit(IrInstruction{0, cop, IrType::make(IrType::Kind::Void), {str_arg}});
                        return 0;
                    }
                    if (fe->field == "input") {
                        uint32_t v = new_vreg(IrType::make(IrType::Kind::Str));
                        emit(IrInstruction{v, IrOp::CONSOLE_INPUT, IrType::make(IrType::Kind::Str)});
                        return v;
                    }
                    if (fe->field == "readkey") {
                        uint32_t v = new_vreg(IrType::make(IrType::Kind::Char));
                        emit(IrInstruction{v, IrOp::CONSOLE_READKEY, IrType::make(IrType::Kind::Char)});
                        return v;
                    }
                }
                if (obj_id->name == "safe") {
                    IrTypePtr hint_t = (expected && expected->kind == IrType::Kind::Result && expected->inner)
                                           ? expected->inner
                                           : nullptr;
                    if (fe->field == "add" || fe->field == "sub" || fe->field == "mul" ||
                        fe->field == "div" || fe->field == "rem") {
                        uint32_t a0 = ce->args.size() > 0 ? lower_expr(*ce->args[0], hint_t) : 0;
                        IrTypePtr at = hint_t ? hint_t : vreg_type(a0);
                        uint32_t a1 = ce->args.size() > 1 ? coerce_value(lower_expr(*ce->args[1], at), at) : 0;
                        a0 = coerce_value(a0, at);
                        IrTypePtr rt = IrType::make_named(IrType::Kind::Result, "Result", at, IrType::make(IrType::Kind::Str));
                        uint32_t v = new_vreg(rt);
                        IrOp sop = (fe->field == "add") ? IrOp::SAFE_ADD
                                   : (fe->field == "sub" ? IrOp::SAFE_SUB
                                   : (fe->field == "mul" ? IrOp::SAFE_MUL
                                   : (fe->field == "div" ? IrOp::SAFE_DIV : IrOp::SAFE_REM)));
                        emit(IrInstruction{v, sop, rt, {a0, a1}});
                        return v;
                    }
                    if (fe->field == "cast" || fe->field.rfind("cast_", 0) == 0) {
                        uint32_t a0 = !ce->args.empty() ? lower_expr(*ce->args[0]) : 0;
                        IrTypePtr dst_t = hint_t;
                        if (fe->field.rfind("cast_", 0) == 0) {
                            std::string tn = fe->field.substr(5);
                            if (tn.size() >= 2 && (tn[0] == 'i' || tn[0] == 'u')) {
                                dst_t = IrType::make_int(static_cast<uint16_t>(std::atoi(tn.c_str() + 1)), tn[0] == 'i');
                            }
                        }
                        if (!dst_t) dst_t = IrType::make_int(32, true);
                        IrTypePtr rt = IrType::make_named(IrType::Kind::Result, "Result", dst_t, IrType::make(IrType::Kind::Str));
                        uint32_t v = new_vreg(rt);
                        emit(IrInstruction{v, IrOp::SAFE_CAST, rt, {a0}});
                        return v;
                    }
                }
                if (auto mit = module_aliases_.find(obj_id->name); mit != module_aliases_.end()) {
                    auto sym_it = mit->second.find(fe->field);
                    if (sym_it != mit->second.end() && fn_ast_map_.contains(sym_it->second)) {
                        const FnDecl* target_fn = fn_ast_map_[sym_it->second];
                        std::vector<uint32_t> arg_vregs;
                        for (size_t ai = 0; ai < ce->args.size(); ++ai) {
                            IrTypePtr pt = (ai < target_fn->params.size() && target_fn->params[ai].type)
                                               ? lower_type(*target_fn->params[ai].type)
                                               : nullptr;
                            arg_vregs.push_back(coerce_value(lower_expr(*ce->args[ai], pt), pt));
                        }
                        for (size_t ai = ce->args.size(); ai < target_fn->params.size(); ++ai) {
                            if (target_fn->params[ai].default_value) {
                                IrTypePtr pt = target_fn->params[ai].type ? lower_type(*target_fn->params[ai].type) : nullptr;
                                arg_vregs.push_back(coerce_value(lower_expr(*target_fn->params[ai].default_value, pt), pt));
                            }
                        }
                        IrTypePtr rt = lower_type(*target_fn->return_type);
                        uint32_t v = (rt->kind == IrType::Kind::Void) ? 0 : new_vreg(rt);
                        IrOp cop = target_fn->is_extern ? IrOp::EXTERN_CALL : IrOp::CALL;
                        emit(IrInstruction{v, cop, rt, std::move(arg_vregs), 0, "", 0.0, false, 0, target_fn->name});
                        return v;
                    }
                }
                if (obj_id->name == "Vec" && fe->field == "new") {
                    IrTypePtr vt = (expected && expected->kind == IrType::Kind::Vec)
                                       ? expected
                                       : IrType::make_named(IrType::Kind::Vec, "Vec", IrType::make_int(32, true));
                    uint32_t v = new_vreg(vt);
                    emit(IrInstruction{v, IrOp::VEC_NEW, vt});
                    return v;
                }
                if (obj_id->name == "Mutex" && fe->field == "new") {
                    uint32_t iv = ce->args.empty() ? 0 : lower_expr(*ce->args[0]);
                    IrTypePtr inner = iv ? vreg_type(iv) : IrType::make_int(32, true);
                    IrTypePtr mt = IrType::make_named(IrType::Kind::Mutex, "Mutex", inner);
                    uint32_t v = new_vreg(mt);
                    emit(IrInstruction{v, IrOp::MUTEX_NEW, mt, iv ? std::vector<uint32_t>{iv} : std::vector<uint32_t>{}});
                    return v;
                }
                if (obj_id->name == "Channel" && fe->field == "new") {
                    IrTypePtr ct = (expected && expected->kind == IrType::Kind::Channel)
                                       ? expected
                                       : IrType::make_named(IrType::Kind::Channel, "Channel", IrType::make_int(32, true));
                    uint32_t v = new_vreg(ct);
                    emit(IrInstruction{v, IrOp::CHANNEL_NEW, ct});
                    return v;
                }
            }

            // Métodos sobre instancias (Vec.push, Task.join, Mutex.lock/unlock/free, Channel.send/recv/free, Struct.method)
            uint32_t obj_addr = lower_lvalue_addr(*fe->object);
            IrTypePtr obj_t = vreg_type(obj_addr)->inner;
            if (!obj_t) {
                uint32_t ov = lower_expr(*fe->object);
                obj_t = vreg_type(ov);
                obj_addr = ov;
            }

            if (obj_t->kind == IrType::Kind::Task && fe->field == "join") {
                uint32_t ov = lower_expr(*fe->object);
                IrTypePtr rt = obj_t->inner ? obj_t->inner : IrType::make(IrType::Kind::Void);
                uint32_t v = rt->kind == IrType::Kind::Void ? 0 : new_vreg(rt);
                emit(IrInstruction{v, IrOp::TASK_JOIN, rt, {ov}});
                return v;
            }
            if (obj_t->kind == IrType::Kind::Mutex) {
                uint32_t ov = lower_expr(*fe->object);
                IrOp mop = IrOp::MUTEX_LOCK;
                if (fe->field == "unlock") mop = IrOp::MUTEX_UNLOCK;
                else if (fe->field == "free") mop = IrOp::MUTEX_FREE;
                emit(IrInstruction{0, mop, IrType::make(IrType::Kind::Void), {ov}});
                return 0;
            }
            if (obj_t->kind == IrType::Kind::Channel) {
                uint32_t ov = lower_expr(*fe->object);
                if (fe->field == "send" && !ce->args.empty()) {
                    uint32_t av = lower_expr(*ce->args[0], obj_t->inner);
                    emit(IrInstruction{0, IrOp::CHANNEL_SEND, IrType::make(IrType::Kind::Void), {ov, av}});
                    return 0;
                }
                if (fe->field == "recv") {
                    IrTypePtr et = obj_t->inner ? obj_t->inner : IrType::make_int(32, true);
                    uint32_t v = new_vreg(et);
                    emit(IrInstruction{v, IrOp::CHANNEL_RECV, et, {ov}});
                    return v;
                }
                if (fe->field == "free") {
                    emit(IrInstruction{0, IrOp::CHANNEL_FREE, IrType::make(IrType::Kind::Void), {ov}});
                    return 0;
                }
            }
            if (obj_t->kind == IrType::Kind::Vec) {
                if (fe->field == "push" && !ce->args.empty()) {
                    uint32_t av = lower_expr(*ce->args[0], obj_t->inner);
                    emit(IrInstruction{0, IrOp::VEC_PUSH, IrType::make(IrType::Kind::Void), {obj_addr, av}});
                    return 0;
                }
                if (fe->field == "len") {
                    uint32_t v = new_vreg(IrType::make_int(target_ptr_bits_, false));
                    emit(IrInstruction{v, IrOp::VEC_LEN, IrType::make_int(target_ptr_bits_, false), {obj_addr}});
                    return v;
                }
                if (fe->field == "free") {
                    emit(IrInstruction{0, IrOp::VEC_FREE, IrType::make(IrType::Kind::Void), {obj_addr}});
                    return 0;
                }
            }
            if (obj_t->kind == IrType::Kind::Struct) {
                std::string mkey = obj_t->name + "." + fe->field;
                if (method_ast_map_.contains(mkey)) {
                    const FnDecl* md = method_ast_map_[mkey];
                    IrTypePtr rt = lower_type(*md->return_type);
                    std::vector<uint32_t> args = {obj_addr};
                    for (const auto& a : ce->args) args.push_back(lower_expr(*a));
                    uint32_t v = rt->kind == IrType::Kind::Void ? 0 : new_vreg(rt);
                    emit(IrInstruction{v, IrOp::CALL, rt, std::move(args), 0, "", 0.0, false, 0, obj_t->name + "_" + fe->field});
                    return v;
                }
            }
        }

        if (const auto* id = dynamic_cast<const IdentExpr*>(ce->callee.get())) {
            if (id->name == "free" && !ce->args.empty()) {
                uint32_t pv = lower_expr(*ce->args[0]);
                emit(IrInstruction{0, IrOp::MEMORY_FREE, IrType::make(IrType::Kind::Void), {pv}});
                return 0;
            }
            if (id->name == "ok") {
                IrTypePtr rt = (expected && expected->kind == IrType::Kind::Result)
                                   ? expected
                                   : IrType::make_named(IrType::Kind::Result, "Result",
                                                        IrType::make_int(32, true), IrType::make(IrType::Kind::Str));
                std::vector<uint32_t> ok_args;
                if (!ce->args.empty()) {
                    ok_args.push_back(coerce_value(lower_expr(*ce->args[0], rt->inner), rt->inner));
                } else {
                    uint32_t z = new_vreg(IrType::make_int(32, true));
                    emit(IrInstruction{z, IrOp::ConstInt, IrType::make_int(32, true), {}, 0});
                    ok_args.push_back(z);
                }
                uint32_t v = new_vreg(rt);
                emit(IrInstruction{v, IrOp::MAKE_OK, rt, std::move(ok_args)});
                return v;
            }
            if (id->name == "err" && !ce->args.empty()) {
                IrTypePtr rt = (expected && expected->kind == IrType::Kind::Result)
                                   ? expected
                                   : IrType::make_named(IrType::Kind::Result, "Result",
                                                        IrType::make_int(32, true), IrType::make(IrType::Kind::Str));
                uint32_t val = coerce_value(lower_expr(*ce->args[0], rt->err_type), rt->err_type);
                uint32_t v = new_vreg(rt);
                emit(IrInstruction{v, IrOp::MAKE_ERR, rt, {val}});
                return v;
            }

            // Variantes de enum con payload
            for (const auto& [ename, ed] : enum_ast_map_) {
                for (size_t vi = 0; vi < ed->variants.size(); ++vi) {
                    if (ed->variants[vi].name == id->name) {
                        IrTypePtr et = IrType::make_named(IrType::Kind::Enum, ename);
                        std::vector<uint32_t> pvals;
                        for (size_t ai = 0; ai < ce->args.size(); ++ai) {
                            IrTypePtr pt = ai < ed->variants[vi].payload_types.size()
                                               ? lower_type(*ed->variants[vi].payload_types[ai])
                                               : nullptr;
                            pvals.push_back(coerce_value(lower_expr(*ce->args[ai], pt), pt));
                        }
                        uint32_t v = new_vreg(et);
                        emit(IrInstruction{v, IrOp::MAKE_ENUM, et, std::move(pvals), static_cast<int64_t>(vi), "", 0.0, false, 0, ename});
                        return v;
                    }
                }
            }

            if (fn_ast_map_.contains(id->name)) {
                const FnDecl* target_fn = fn_ast_map_[id->name];
                std::vector<uint32_t> arg_vregs;
                std::vector<IrTypePtr> arg_types;
                for (size_t ai = 0; ai < ce->args.size(); ++ai) {
                    IrTypePtr pt = (ai < target_fn->params.size() && target_fn->generics.empty() && target_fn->params[ai].type)
                                       ? lower_type(*target_fn->params[ai].type)
                                       : nullptr;
                    uint32_t av = coerce_value(lower_expr(*ce->args[ai], pt), pt);
                    arg_vregs.push_back(av);
                    arg_types.push_back(vreg_type(av));
                }
                // Rellenar parámetros predeterminados omitidos
                for (size_t ai = ce->args.size(); ai < target_fn->params.size(); ++ai) {
                    if (target_fn->params[ai].default_value) {
                        IrTypePtr pt = target_fn->params[ai].type ? lower_type(*target_fn->params[ai].type) : nullptr;
                        uint32_t dv = coerce_value(lower_expr(*target_fn->params[ai].default_value, pt), pt);
                        arg_vregs.push_back(dv);
                        arg_types.push_back(vreg_type(dv));
                    }
                }
                std::string call_name = target_fn->generics.empty() ? id->name
                                                                    : ensure_monomorphized(id->name, arg_types);
                IrTypePtr rt = lower_type(*target_fn->return_type);
                if (!target_fn->generics.empty() && rt->kind == IrType::Kind::Struct && !arg_types.empty()) {
                    // Resolver tipo de retorno genérico
                    rt = arg_types[0];
                }
                uint32_t v = (rt->kind == IrType::Kind::Void) ? 0 : new_vreg(rt);
                IrOp cop = target_fn->is_extern ? IrOp::EXTERN_CALL : IrOp::CALL;
                emit(IrInstruction{v, cop, rt, std::move(arg_vregs), 0, "", 0.0, false, 0, call_name});
                return v;
            }
        }
    }

    if (const auto* ie = dynamic_cast<const IndexExpr*>(&expr)) {
        uint32_t addr = lower_lvalue_addr(*ie);
        IrTypePtr et = vreg_type(addr)->inner;
        uint32_t v = new_vreg(et);
        emit(IrInstruction{v, IrOp::LOAD, et, {addr}});
        return v;
    }

    if (const auto* fe = dynamic_cast<const FieldExpr*>(&expr)) {
        if (const auto* obj_id = dynamic_cast<const IdentExpr*>(fe->object.get())) {
            if (auto mit = module_aliases_.find(obj_id->name); mit != module_aliases_.end()) {
                auto sym_it = mit->second.find(fe->field);
                if (sym_it != mit->second.end() && global_types_.contains(sym_it->second)) {
                    IrTypePtr gt = global_types_[sym_it->second];
                    for (const auto& g : module_.globals) {
                        if (g.name == sym_it->second) {
                            uint32_t v = new_vreg(gt);
                            if (g.is_float) emit(IrInstruction{v, IrOp::ConstFloat, gt, {}, 0, "", g.float_val});
                            else if (g.is_bool) emit(IrInstruction{v, IrOp::ConstBool, gt, {}, 0, "", 0.0, g.bool_val});
                            else if (g.is_str) emit(IrInstruction{v, IrOp::ConstStr, gt, {}, 0, "", 0.0, false, 0, g.str_val});
                            else emit(IrInstruction{v, IrOp::ConstInt, gt, {}, g.int_val});
                            return v;
                        }
                    }
                }
            }
        }
        uint32_t addr = lower_lvalue_addr(*fe);
        IrTypePtr ft = vreg_type(addr)->inner;
        uint32_t v = new_vreg(ft);
        emit(IrInstruction{v, IrOp::LOAD, ft, {addr}});
        return v;
    }

    if (const auto* te = dynamic_cast<const TryExpr*>(&expr)) {
        uint32_t res_v = lower_expr(*te->operand);
        IrTypePtr res_t = vreg_type(res_v);
        IrTypePtr ok_t = (res_t->inner) ? res_t->inner : IrType::make_int(32, true);
        IrTypePtr err_t = (res_t->err_type) ? res_t->err_type : IrType::make(IrType::Kind::Str);

        uint32_t is_ok_v = new_vreg(IrType::make(IrType::Kind::Bool));
        emit(IrInstruction{is_ok_v, IrOp::IS_OK, IrType::make(IrType::Kind::Bool), {res_v}});

        uint32_t ok_bb = new_block("try_ok");
        uint32_t err_bb = new_block("try_err");
        emit(IrInstruction{0, IrOp::COND_BR, nullptr, {is_ok_v}, 0, "", 0.0, false, 0, "", CmpPred::Eq, ok_bb, err_bb});

        switch_block(err_bb);
        uint32_t err_val = new_vreg(err_t);
        emit(IrInstruction{err_val, IrOp::UNWRAP_ERR, err_t, {res_v}});
        uint32_t wrapped_err = new_vreg(cur_fn_->return_type);
        emit(IrInstruction{wrapped_err, IrOp::MAKE_ERR, cur_fn_->return_type, {err_val}});
        emit_defers_down_to(0);
        emit(IrInstruction{0, IrOp::RET, cur_fn_->return_type, {wrapped_err}});

        switch_block(ok_bb);
        uint32_t ok_val = new_vreg(ok_t);
        emit(IrInstruction{ok_val, IrOp::UNWRAP_OK, ok_t, {res_v}});
        return ok_val;
    }

    return 0;
}

} // namespace axiovar::ir
