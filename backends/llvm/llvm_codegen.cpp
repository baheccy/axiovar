#include "llvm/llvm_codegen.hpp"

#include <sstream>
#include <unordered_map>

namespace axiovar::llvm {

std::string LlvmCodegen::llvm_escape(const std::string& s, size_t& out_len) {
    std::ostringstream os;
    for (unsigned char c : s) {
        if (c >= 32 && c < 127 && c != '"' && c != '\\') {
            os << static_cast<char>(c);
        } else {
            char buf[8];
            snprintf(buf, sizeof(buf), "\\%02X", c);
            os << buf;
        }
    }
    os << "\\00";
    out_len = s.size() + 1;
    return os.str();
}

std::string LlvmCodegen::map_type(const ir::IrTypePtr& t) {
    if (!t) return "void";
    switch (t->kind) {
        case ir::IrType::Kind::Void: return "void";
        case ir::IrType::Kind::Bool: return "i1";
        case ir::IrType::Kind::Char: return "i32";
        case ir::IrType::Kind::Str: return "%axv.str";
        case ir::IrType::Kind::Int: return "i" + std::to_string(t->bits);
        case ir::IrType::Kind::Float:
            if (t->bits == 4 || t->bits == 8) return "i8";
            if (t->bits == 16) return "half";
            if (t->bits == 32) return "float";
            if (t->bits == 64) return "double";
            return "fp128";
        case ir::IrType::Kind::Ptr: return "ptr";
        case ir::IrType::Kind::Array:
            return "[" + std::to_string(t->array_len > 0 ? t->array_len : 1) + " x " + map_type(t->inner) + "]";
        case ir::IrType::Kind::Struct: return "%struct." + t->name;
        case ir::IrType::Kind::Enum: return "%enum." + t->name;
        case ir::IrType::Kind::Result:
            return "{ i1, " + map_type(t->inner) + ", " + map_type(t->err_type) + " }";
        case ir::IrType::Kind::Option:
            return "{ i1, " + map_type(t->inner) + " }";
        case ir::IrType::Kind::Vec: return "%axv.vec";
        case ir::IrType::Kind::Task:
        case ir::IrType::Kind::Mutex:
        case ir::IrType::Kind::Channel:
            return "ptr";
    }
    return "void";
}

std::string LlvmCodegen::emit_module(const ir::IrModule& mod) {
    std::ostringstream hdr;
    hdr << "; Axiovar LLVM IR (.ll) generado desde IrModule (Fase 10)\n"
        << "target triple = \"x86_64-pc-linux-gnu\"\n\n"
        << "%axv.str = type { ptr, i64, i1 }\n"
        << "%axv.vec = type { ptr, i64, i64, i64 }\n\n";

    for (const auto& s : mod.structs) {
        hdr << "%struct." << s.name << " = type { ";
        if (s.fields.empty()) {
            hdr << "i32";
        } else {
            for (size_t i = 0; i < s.fields.size(); ++i) {
                if (i > 0) hdr << ", ";
                hdr << map_type(s.fields[i].second);
            }
        }
        hdr << " }\n";
    }

    for (const auto& e : mod.enums) {
        hdr << "%enum." << e.name << " = type { i32, i64 }\n";
    }
    hdr << "\n";

    // Declaraciones del runtime axiovar_rt
    hdr << "declare ptr @axv_alloc(i64, i64)\n"
        << "declare void @axv_free(ptr)\n"
        << "declare i64 @axv_bounds_check(i64, i64)\n"
        << "declare void @axv_console_out(%axv.str)\n"
        << "declare void @axv_console_raw(%axv.str)\n"
        << "declare void @axv_console_err(%axv.str)\n"
        << "declare %axv.str @axv_str_from_cstr(ptr)\n"
        << "declare %axv.str @axv_str_concat(%axv.str, %axv.str)\n"
        << "declare i1 @axv_str_eq(%axv.str, %axv.str)\n"
        << "declare %axv.str @axv_fmt_i64(i64)\n"
        << "declare %axv.str @axv_fmt_u64(i64)\n"
        << "declare %axv.str @axv_fmt_f64(double)\n"
        << "declare %axv.str @axv_fmt_bool(i1)\n\n";

    std::ostringstream str_globals;
    std::ostringstream body;
    int str_id = 0;
    int tmp_id = 0;

    for (const auto& fn : mod.functions) {
        if (fn.is_extern) {
            body << "declare " << map_type(fn.return_type) << " @" << fn.name << "(";
            for (size_t i = 0; i < fn.params.size(); ++i) {
                if (i > 0) body << ", ";
                body << map_type(fn.params[i].type);
            }
            body << ")\n";
            continue;
        }

        std::string fname = (fn.name == "main") ? "main" : fn.name;
        ir::IrTypePtr ret_t = fn.return_type;
        std::string ret_ll = (fn.name == "main" && (!ret_t || ret_t->kind == ir::IrType::Kind::Void))
                                 ? "i32"
                                 : map_type(ret_t);

        body << "define " << ret_ll << " @" << fname << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) body << ", ";
            body << map_type(fn.params[i].type) << " %v" << fn.params[i].vreg;
        }
        body << ") {\n";

        std::unordered_map<uint32_t, ir::IrTypePtr> vtypes;
        for (const auto& p : fn.params) vtypes[p.vreg] = p.type;
        for (const auto& bb : fn.blocks) {
            for (const auto& inst : bb.insts) {
                if (inst.dest != 0 && inst.type) {
                    vtypes[inst.dest] = (inst.op == ir::IrOp::STACK_ALLOC)
                                            ? ir::IrType::make_ptr(inst.type)
                                            : inst.type;
                }
            }
        }

        for (const auto& bb : fn.blocks) {
            body << bb.label << ":\n";
            for (const auto& inst : bb.insts) {
                std::string dt = map_type(inst.type);
                switch (inst.op) {
                    case ir::IrOp::STACK_ALLOC:
                        body << "  %v" << inst.dest << " = alloca " << dt << "\n";
                        break;
                    case ir::IrOp::LOAD:
                        body << "  %v" << inst.dest << " = load " << dt << ", ptr %v" << inst.args[0] << "\n";
                        break;
                    case ir::IrOp::STORE:
                        body << "  store " << dt << " %v" << inst.args[1] << ", ptr %v" << inst.args[0] << "\n";
                        break;
                    case ir::IrOp::ConstInt:
                        body << "  %v" << inst.dest << " = add " << dt << " 0, " << inst.int_val << "\n";
                        break;
                    case ir::IrOp::ConstFloat:
                        if (inst.type && (inst.type->bits == 32 || inst.type->bits == 64)) {
                            body << "  %v" << inst.dest << " = fadd " << dt << " 0.0, " << std::scientific << inst.float_val << "\n";
                        } else {
                            body << "  %v" << inst.dest << " = add " << dt << " 0, 0\n";
                        }
                        break;
                    case ir::IrOp::ConstBool:
                        body << "  %v" << inst.dest << " = add i1 0, " << (inst.bool_val ? 1 : 0) << "\n";
                        break;
                    case ir::IrOp::ConstChar:
                        body << "  %v" << inst.dest << " = add i32 0, " << inst.char_val << "\n";
                        break;
                    case ir::IrOp::ConstNull:
                        body << "  %v" << inst.dest << " = inttoptr i64 0 to ptr\n";
                        break;
                    case ir::IrOp::ConstStr: {
                        size_t slen = 0;
                        std::string esc = llvm_escape(inst.str_val, slen);
                        std::string gname = "@.str." + std::to_string(str_id++);
                        str_globals << gname << " = private unnamed_addr constant [" << slen << " x i8] c\"" << esc << "\"\n";
                        body << "  %v" << inst.dest << " = call %axv.str @axv_str_from_cstr(ptr " << gname << ")\n";
                        break;
                    }
                    case ir::IrOp::INTEGER_ADD_WRAP:
                        body << "  %v" << inst.dest << " = add " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_SUB_WRAP:
                        body << "  %v" << inst.dest << " = sub " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_MUL_WRAP:
                        body << "  %v" << inst.dest << " = mul " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_NEG_WRAP:
                        body << "  %v" << inst.dest << " = sub " << dt << " 0, %v" << inst.args[0] << "\n";
                        break;
                    case ir::IrOp::INTEGER_DIV_DEFINED:
                    case ir::IrOp::INTEGER_REM_DEFINED: {
                        int tid = tmp_id++;
                        std::string zero_cmp = "%tz_" + std::to_string(tid);
                        std::string nz = "div_nz_" + std::to_string(tid);
                        std::string dz = "div_z_" + std::to_string(tid);
                        std::string dm = "div_end_" + std::to_string(tid);
                        std::string dval = "%dv_" + std::to_string(tid);
                        body << "  " << zero_cmp << " = icmp eq " << dt << " %v" << inst.args[1] << ", 0\n"
                             << "  br i1 " << zero_cmp << ", label %" << dz << ", label %" << nz << "\n"
                             << dz << ":\n"
                             << "  br label %" << dm << "\n"
                             << nz << ":\n";
                        const char* opname = (inst.op == ir::IrOp::INTEGER_DIV_DEFINED)
                                                 ? (inst.type->is_signed ? "sdiv" : "udiv")
                                                 : (inst.type->is_signed ? "srem" : "urem");
                        body << "  " << dval << " = " << opname << " " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n"
                             << "  br label %" << dm << "\n"
                             << dm << ":\n"
                             << "  %v" << inst.dest << " = phi " << dt << " [ "
                             << (inst.op == ir::IrOp::INTEGER_DIV_DEFINED ? "0" : "%v" + std::to_string(inst.args[0]))
                             << ", %" << dz << " ], [ " << dval << ", %" << nz << " ]\n";
                        break;
                    }
                    case ir::IrOp::INTEGER_SHL_WRAP:
                        body << "  %v" << inst.dest << " = shl " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_SHR_DEFINED:
                        body << "  %v" << inst.dest << " = " << (inst.type->is_signed ? "ashr " : "lshr ")
                             << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_BITAND:
                        body << "  %v" << inst.dest << " = and " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_BITOR:
                        body << "  %v" << inst.dest << " = or " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_BITXOR:
                        body << "  %v" << inst.dest << " = xor " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::INTEGER_BITNOT:
                        body << "  %v" << inst.dest << " = xor " << dt << " %v" << inst.args[0] << ", -1\n";
                        break;
                    case ir::IrOp::INTEGER_CAST_WRAP: {
                        ir::IrTypePtr st = vtypes[inst.args[0]];
                        std::string s_ll = map_type(st);
                        if (!st || st->bits == inst.type->bits) {
                            body << "  %v" << inst.dest << " = add " << dt << " 0, %v" << inst.args[0] << "\n";
                        } else if (st->bits > inst.type->bits) {
                            body << "  %v" << inst.dest << " = trunc " << s_ll << " %v" << inst.args[0] << " to " << dt << "\n";
                        } else {
                            body << "  %v" << inst.dest << " = " << (st->is_signed ? "sext " : "zext ")
                                 << s_ll << " %v" << inst.args[0] << " to " << dt << "\n";
                        }
                        break;
                    }
                    case ir::IrOp::INTEGER_CMP: {
                        ir::IrTypePtr lt = vtypes[inst.args[0]];
                        const char* p = "eq";
                        bool is_s = lt && lt->is_signed;
                        switch (inst.cmp_pred) {
                            case ir::CmpPred::Eq: p = "eq"; break;
                            case ir::CmpPred::Ne: p = "ne"; break;
                            case ir::CmpPred::Lt: p = is_s ? "slt" : "ult"; break;
                            case ir::CmpPred::Le: p = is_s ? "sle" : "ule"; break;
                            case ir::CmpPred::Gt: p = is_s ? "sgt" : "ugt"; break;
                            case ir::CmpPred::Ge: p = is_s ? "sge" : "uge"; break;
                        }
                        body << "  %v" << inst.dest << " = icmp " << p << " " << map_type(lt)
                             << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    }
                    case ir::IrOp::FLOAT_ADD_IEEE:
                        body << "  %v" << inst.dest << " = fadd " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::FLOAT_SUB_IEEE:
                        body << "  %v" << inst.dest << " = fsub " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::FLOAT_MUL_IEEE:
                        body << "  %v" << inst.dest << " = fmul " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::FLOAT_DIV_IEEE:
                        body << "  %v" << inst.dest << " = fdiv " << dt << " %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::FLOAT_NEG_IEEE:
                        body << "  %v" << inst.dest << " = fneg " << dt << " %v" << inst.args[0] << "\n";
                        break;
                    case ir::IrOp::BOOL_NOT:
                        body << "  %v" << inst.dest << " = xor i1 %v" << inst.args[0] << ", 1\n";
                        break;
                    case ir::IrOp::BOOL_AND:
                        body << "  %v" << inst.dest << " = and i1 %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::BOOL_OR:
                        body << "  %v" << inst.dest << " = or i1 %v" << inst.args[0] << ", %v" << inst.args[1] << "\n";
                        break;
                    case ir::IrOp::CONSOLE_OUT:
                        body << "  call void @axv_console_out(%axv.str %v" << inst.args[0] << ")\n";
                        break;
                    case ir::IrOp::CONSOLE_RAW:
                        body << "  call void @axv_console_raw(%axv.str %v" << inst.args[0] << ")\n";
                        break;
                    case ir::IrOp::CONSOLE_ERR:
                        body << "  call void @axv_console_err(%axv.str %v" << inst.args[0] << ")\n";
                        break;
                    case ir::IrOp::STR_CONCAT:
                        body << "  %v" << inst.dest << " = call %axv.str @axv_str_concat(%axv.str %v"
                             << inst.args[0] << ", %axv.str %v" << inst.args[1] << ")\n";
                        break;
                    case ir::IrOp::CALL:
                    case ir::IrOp::EXTERN_CALL:
                        body << "  ";
                        if (inst.dest != 0) body << "%v" << inst.dest << " = ";
                        body << "call " << dt << " @" << inst.str_val << "(";
                        for (size_t i = 0; i < inst.args.size(); ++i) {
                            if (i > 0) body << ", ";
                            body << map_type(vtypes[inst.args[i]]) << " %v" << inst.args[i];
                        }
                        body << ")\n";
                        break;
                    case ir::IrOp::BR:
                        body << "  br label %" << fn.blocks[inst.target_block].label << "\n";
                        break;
                    case ir::IrOp::COND_BR:
                        body << "  br i1 %v" << inst.args[0] << ", label %" << fn.blocks[inst.target_block].label
                             << ", label %" << fn.blocks[inst.false_block].label << "\n";
                        break;
                    case ir::IrOp::RET:
                        if (fn.name == "main" && (!ret_t || ret_t->kind == ir::IrType::Kind::Void)) {
                            body << "  ret i32 0\n";
                        } else if (inst.args.empty()) {
                            body << "  ret void\n";
                        } else {
                            body << "  ret " << ret_ll << " %v" << inst.args[0] << "\n";
                        }
                        break;
                    default:
                        body << "  ; op " << ir::ir_op_name(inst.op) << "\n";
                        break;
                }
            }
        }
        body << "}\n\n";
    }

    return hdr.str() + str_globals.str() + "\n" + body.str();
}

} // namespace axiovar::llvm
