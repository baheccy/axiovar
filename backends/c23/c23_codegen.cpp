#include "c23/c23_codegen.hpp"

#include <sstream>
#include <unordered_set>

namespace axiovar::c23 {

std::string C23Codegen::escape_c_string(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;
            case '\0': out += "\\0"; break;
            case '\\': out += "\\\\"; break;
            case '"': out += "\\\""; break;
            default:
                if (c < 32 || c >= 127) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\x%02x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    out += "\"";
    return out;
}

std::string C23Codegen::mangle_type(const ir::IrTypePtr& t) {
    if (!t) return "void";
    switch (t->kind) {
        case ir::IrType::Kind::Void: return "void";
        case ir::IrType::Kind::Bool: return "bool";
        case ir::IrType::Kind::Char: return "char";
        case ir::IrType::Kind::Str: return "str";
        case ir::IrType::Kind::Int: return (t->is_signed ? "i" : "u") + std::to_string(t->bits);
        case ir::IrType::Kind::Float: return "f" + std::to_string(t->bits);
        case ir::IrType::Kind::Ptr: return "ptr_" + mangle_type(t->inner);
        case ir::IrType::Kind::Array: return "arr_" + mangle_type(t->inner) + "_" + std::to_string(t->array_len < 0 ? 0 : t->array_len);
        case ir::IrType::Kind::Struct: return "st_" + t->name;
        case ir::IrType::Kind::Enum: return "en_" + t->name;
        case ir::IrType::Kind::Result: return "res_" + mangle_type(t->inner) + "_" + mangle_type(t->err_type);
        case ir::IrType::Kind::Option: return "opt_" + mangle_type(t->inner);
        case ir::IrType::Kind::Vec: return "vec";
        case ir::IrType::Kind::Task: return "task";
        case ir::IrType::Kind::Mutex: return "mutex";
        case ir::IrType::Kind::Channel: return "chan";
    }
    return "void";
}

std::string C23Codegen::map_type(const ir::IrTypePtr& t) {
    if (!t) return "void";
    switch (t->kind) {
        case ir::IrType::Kind::Void: return "void";
        case ir::IrType::Kind::Bool: return "bool";
        case ir::IrType::Kind::Char: return "uint32_t";
        case ir::IrType::Kind::Str: return "axv_str";
        case ir::IrType::Kind::Int:
            if (t->bits > 64) return "axv_bigint";
            if (t->bits <= 8) return t->is_signed ? "int8_t" : "uint8_t";
            if (t->bits <= 16) return t->is_signed ? "int16_t" : "uint16_t";
            if (t->bits <= 32) return t->is_signed ? "int32_t" : "uint32_t";
            return t->is_signed ? "int64_t" : "uint64_t";
        case ir::IrType::Kind::Float:
            if (t->bits == 4) return "axv_f4";
            if (t->bits == 8) return "axv_f8";
            if (t->bits <= 32) return "float";
            return "double";
        case ir::IrType::Kind::Ptr: {
            std::string inner = map_type(t->inner);
            return inner + "*";
        }
        case ir::IrType::Kind::Array: {
            std::string td = "axv_" + mangle_type(t);
            if (!extra_typedefs_.contains(td)) {
                std::string elem = map_type(t->inner);
                int64_t len = t->array_len > 0 ? t->array_len : 1;
                extra_typedefs_[td] = "typedef struct { " + elem + " data[" + std::to_string(len) + "]; } " + td + ";\n";
                extra_defs_code_ += extra_typedefs_[td];
            }
            return td;
        }
        case ir::IrType::Kind::Struct:
            return "axv_struct_" + t->name;
        case ir::IrType::Kind::Enum:
            return "axv_enum_" + t->name;
        case ir::IrType::Kind::Result: {
            std::string td = "axv_" + mangle_type(t);
            if (!extra_typedefs_.contains(td)) {
                std::string ok_c = (t->inner && t->inner->kind != ir::IrType::Kind::Void) ? map_type(t->inner) : "int32_t";
                std::string err_c = (t->err_type && t->err_type->kind != ir::IrType::Kind::Void) ? map_type(t->err_type) : "axv_str";
                std::string def = "typedef struct { bool is_ok; union { " + ok_c + " ok_val; " + err_c + " err_val; } data; } " + td + ";\n";
                extra_typedefs_[td] = def;
                extra_defs_code_ += def;
            }
            return td;
        }
        case ir::IrType::Kind::Option: {
            std::string td = "axv_" + mangle_type(t);
            if (!extra_typedefs_.contains(td)) {
                std::string in_c = (t->inner && t->inner->kind != ir::IrType::Kind::Void) ? map_type(t->inner) : "int32_t";
                std::string def = "typedef struct { bool has_val; " + in_c + " val; } " + td + ";\n";
                extra_typedefs_[td] = def;
                extra_defs_code_ += def;
            }
            return td;
        }
        case ir::IrType::Kind::Vec: return "axv_vec";
        case ir::IrType::Kind::Task: return "axv_task*";
        case ir::IrType::Kind::Mutex: return "axv_mutex*";
        case ir::IrType::Kind::Channel: return "axv_channel*";
    }
    return "void";
}

void C23Codegen::collect_composite_typedefs(const ir::IrModule& mod) {
    extra_typedefs_.clear();
    extra_defs_code_.clear();
    for (const auto& s : mod.structs) {
        std::ostringstream oss;
        oss << "typedef struct axv_struct_" << s.name << " {\n";
        for (const auto& [fn, ft] : s.fields) {
            oss << "    " << map_type(ft) << " " << fn << ";\n";
        }
        if (s.fields.empty()) oss << "    int _empty;\n";
        oss << "} axv_struct_" << s.name << ";\n";
        extra_defs_code_ += oss.str();
    }
    for (const auto& e : mod.enums) {
        std::ostringstream oss;
        oss << "typedef struct axv_enum_" << e.name << " {\n"
            << "    int32_t tag;\n"
            << "    union {\n";
        bool has_payload = false;
        for (size_t vi = 0; vi < e.variants.size(); ++vi) {
            if (e.variants[vi].payload.empty()) continue;
            has_payload = true;
            oss << "        struct { ";
            for (size_t pi = 0; pi < e.variants[vi].payload.size(); ++pi) {
                oss << map_type(e.variants[vi].payload[pi]) << " f" << pi << "; ";
            }
            oss << "} v" << vi << ";\n";
        }
        if (!has_payload) oss << "        int _unused;\n";
        oss << "    } payload;\n} axv_enum_" << e.name << ";\n";
        extra_defs_code_ += oss.str();
    }
    for (const auto& fn : mod.functions) {
        map_type(fn.return_type);
        for (const auto& p : fn.params) map_type(p.type);
        for (const auto& bb : fn.blocks) {
            for (const auto& inst : bb.insts) {
                if (inst.type) map_type(inst.type);
            }
        }
    }
}

std::string C23Codegen::emit_header(const ir::IrModule& mod, const std::string& guard) {
    collect_composite_typedefs(mod);
    std::ostringstream os;
    os << "#ifndef " << guard << "\n"
       << "#define " << guard << "\n\n"
       << "#include \"axiovar_rt.h\"\n\n"
       << "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n";

    os << extra_defs_code_ << "\n";

    for (const auto& fn : mod.functions) {
        if (fn.is_extern || !fn.is_pub || fn.name == "main") continue;
        os << map_type(fn.return_type) << " " << fn.name << "(";
        if (fn.params.empty()) os << "void";
        else {
            for (size_t i = 0; i < fn.params.size(); ++i) {
                if (i > 0) os << ", ";
                os << map_type(fn.params[i].type) << " " << fn.params[i].name;
            }
        }
        os << ");\n";
    }

    os << "\n#ifdef __cplusplus\n}\n#endif\n\n#endif\n";
    return os.str();
}

std::string C23Codegen::emit_cpp_wrapper(const ir::IrModule& mod, const std::string& c_header_name) {
    collect_composite_typedefs(mod);
    std::ostringstream os;
    os << "#pragma once\n"
       << "#include \"" << c_header_name << "\"\n"
       << "#include <string>\n\n"
       << "namespace axiovar_ffi {\n\n";

    for (const auto& fn : mod.functions) {
        if (fn.is_extern || !fn.is_pub || fn.name == "main") continue;
        std::string ret_c = map_type(fn.return_type);
        bool ret_str = (fn.return_type && fn.return_type->kind == ir::IrType::Kind::Str);
        os << "inline " << (ret_str ? "std::string" : ret_c) << " " << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) os << ", ";
            if (fn.params[i].type && fn.params[i].type->kind == ir::IrType::Kind::Str) {
                os << "const std::string& " << fn.params[i].name;
            } else {
                os << map_type(fn.params[i].type) << " " << fn.params[i].name;
            }
        }
        os << ") {\n    ";
        if (ret_str) os << "axv_str r = ";
        else if (fn.return_type && fn.return_type->kind != ir::IrType::Kind::Void) os << "return ";
        os << "::" << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) os << ", ";
            if (fn.params[i].type && fn.params[i].type->kind == ir::IrType::Kind::Str) {
                os << "axv_str_from_cstr(" << fn.params[i].name << ".c_str())";
            } else {
                os << fn.params[i].name;
            }
        }
        os << ");\n";
        if (ret_str) os << "    return std::string(r.data, r.byte_len);\n";
        os << "}\n\n";
    }

    os << "} // namespace axiovar_ffi\n";
    return os.str();
}

std::string C23Codegen::emit_source(const ir::IrModule& mod, const std::string& c_header_name) {
    collect_composite_typedefs(mod);
    std::ostringstream os;
    os << "/* Código C23 generado por el compilador Axiovar */\n";
    if (!c_header_name.empty()) {
        os << "#include \"" << c_header_name << "\"\n";
    } else {
        os << "#include \"axiovar_rt.h\"\n";
    }
    os << "#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\n#include <string.h>\n#include <stdlib.h>\n\n";

    if (c_header_name.empty()) {
        os << extra_defs_code_ << "\n";
    }

    // Declaraciones forward de funciones extern "C" y funciones internas
    for (const auto& fn : mod.functions) {
        if (fn.name == "main") continue;
        if (fn.is_extern && fn.name.rfind("axv_", 0) == 0) continue;
        std::string ret_c = map_type(fn.return_type);
        if (!fn.is_pub && !fn.is_extern) os << "static ";
        os << ret_c << " " << fn.name << "(";
        if (fn.params.empty()) os << "void";
        else {
            for (size_t i = 0; i < fn.params.size(); ++i) {
                if (i > 0) os << ", ";
                os << map_type(fn.params[i].type) << " p_" << fn.params[i].vreg;
            }
        }
        os << ");\n";
    }
    os << "\n";

    // Thunks para spawn
    std::unordered_set<std::string> emitted_thunks;
    for (const auto& fn : mod.functions) {
        for (const auto& bb : fn.blocks) {
            for (const auto& inst : bb.insts) {
                if (inst.op == ir::IrOp::SPAWN_TASK && !emitted_thunks.contains(inst.str_val)) {
                    emitted_thunks.insert(inst.str_val);
                    std::string ctx_t = "axv_struct_" + inst.str_val + "_ctx";
                    ir::IrTypePtr ret_t = (inst.type && inst.type->inner) ? inst.type->inner : ir::IrType::make(ir::IrType::Kind::Void);
                    os << "static void* __thunk_" << inst.str_val << "(void* raw_ctx) {\n"
                       << "    " << ctx_t << " ctx = *(" << ctx_t << "*)raw_ctx;\n"
                       << "    free(raw_ctx);\n";
                    if (ret_t->kind == ir::IrType::Kind::Void) {
                        os << "    " << inst.str_val << "(&ctx);\n"
                           << "    return NULL;\n";
                    } else {
                        std::string rc = map_type(ret_t);
                        os << "    " << rc << "* box = (" << rc << "*)malloc(sizeof(" << rc << "));\n"
                           << "    *box = " << inst.str_val << "(&ctx);\n"
                           << "    return (void*)box;\n";
                    }
                    os << "}\n\n";
                }
            }
        }
    }

    // Definiciones de funciones
    bool has_user_main = false;
    bool main_returns_int = false;
    for (const auto& fn : mod.functions) {
        if (fn.is_extern) continue;
        bool is_main = (fn.name == "main");
        if (is_main) {
            has_user_main = true;
            main_returns_int = (fn.return_type && fn.return_type->kind == ir::IrType::Kind::Int);
        }

        std::string cname = is_main ? "axv_user_main" : fn.name;
        std::string ret_c = map_type(fn.return_type);
        if (!fn.is_pub || is_main) os << "static ";
        os << ret_c << " " << cname << "(";
        if (fn.params.empty()) os << "void";
        else {
            for (size_t i = 0; i < fn.params.size(); ++i) {
                if (i > 0) os << ", ";
                os << map_type(fn.params[i].type) << " v_" << fn.params[i].vreg;
            }
        }
        os << ") {\n";

        // Tabla rápida de tipos por vreg en la función
        std::unordered_map<uint32_t, ir::IrTypePtr> vtypes;
        for (const auto& p : fn.params) vtypes[p.vreg] = p.type;
        for (const auto& bb : fn.blocks) {
            for (const auto& inst : bb.insts) {
                if (inst.dest != 0 && inst.type) {
                    if (inst.op == ir::IrOp::STACK_ALLOC) {
                        vtypes[inst.dest] = ir::IrType::make_ptr(inst.type);
                    } else {
                        vtypes[inst.dest] = inst.type;
                    }
                }
            }
        }

        // Predeclarar todos los registros virtuales al inicio de la función para evitar saltos sobre inicializaciones
        std::unordered_set<uint32_t> declared;
        for (const auto& p : fn.params) declared.insert(p.vreg);
        for (const auto& bb : fn.blocks) {
            for (const auto& inst : bb.insts) {
                if (inst.dest == 0 || declared.contains(inst.dest)) continue;
                declared.insert(inst.dest);
                if (inst.op == ir::IrOp::STACK_ALLOC) {
                    std::string elem_c = map_type(inst.type);
                    os << "    " << elem_c << " s_" << inst.dest << " = {0};\n";
                    os << "    " << elem_c << "* v_" << inst.dest << " = &s_" << inst.dest << ";\n";
                } else {
                    os << "    " << map_type(inst.type) << " v_" << inst.dest << " = {0};\n";
                }
            }
        }

        for (const auto& bb : fn.blocks) {
            os << bb.label << ":;\n";
            for (const auto& inst : bb.insts) {
                switch (inst.op) {
                    case ir::IrOp::STACK_ALLOC:
                        break;
                    case ir::IrOp::ConstInt:
                        if (inst.type && inst.type->bits > 64) {
                            os << "    v_" << inst.dest << " = axv_big_from_dec(" << escape_c_string(inst.raw_num.empty() ? std::to_string(inst.int_val) : inst.raw_num)
                               << ", " << inst.type->bits << ", " << (inst.type->is_signed ? "true" : "false") << ");\n";
                        } else if (inst.type && !inst.type->is_signed) {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")axv_wrap_unsigned((uint64_t)" << inst.int_val << "LL, " << inst.type->bits << ");\n";
                        } else if (inst.type) {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")axv_wrap_signed((uint64_t)" << inst.int_val << "LL, " << inst.type->bits << ");\n";
                        }
                        break;
                    case ir::IrOp::ConstFloat:
                        if (inst.type && inst.type->bits == 4) {
                            os << "    v_" << inst.dest << " = axv_f32_to_f4((float)" << inst.float_val << ");\n";
                        } else if (inst.type && inst.type->bits == 8) {
                            os << "    v_" << inst.dest << " = axv_f32_to_f8((float)" << inst.float_val << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")" << inst.float_val << ";\n";
                        }
                        break;
                    case ir::IrOp::ConstBool:
                        os << "    v_" << inst.dest << " = " << (inst.bool_val ? "true" : "false") << ";\n";
                        break;
                    case ir::IrOp::ConstChar:
                        os << "    v_" << inst.dest << " = " << inst.char_val << "U;\n";
                        break;
                    case ir::IrOp::ConstStr:
                        os << "    v_" << inst.dest << " = axv_str_from_cstr(" << escape_c_string(inst.str_val) << ");\n";
                        break;
                    case ir::IrOp::ConstNull:
                        os << "    v_" << inst.dest << " = NULL;\n";
                        break;
                    case ir::IrOp::LOAD:
                        os << "    v_" << inst.dest << " = *v_" << inst.args[0] << ";\n";
                        break;
                    case ir::IrOp::STORE:
                        os << "    *v_" << inst.args[0] << " = v_" << inst.args[1] << ";\n";
                        break;
                    case ir::IrOp::BORROW_SHARED:
                    case ir::IrOp::BORROW_MUTABLE:
                        os << "    v_" << inst.dest << " = v_" << inst.args[0] << ";\n";
                        break;
                    case ir::IrOp::FIELD_ADDR:
                        os << "    v_" << inst.dest << " = &v_" << inst.args[0] << "->" << inst.str_val << ";\n";
                        break;
                    case ir::IrOp::INDEX_CHECKED_ADDR: {
                        ir::IrTypePtr obj_t = vtypes[inst.args[0]];
                        if (obj_t && obj_t->kind == ir::IrType::Kind::Ptr && obj_t->inner && obj_t->inner->kind == ir::IrType::Kind::Array) {
                            os << "    v_" << inst.dest << " = &v_" << inst.args[0] << "->data[axv_bounds_check((int64_t)v_"
                               << inst.args[1] << ", " << (inst.int_val > 0 ? inst.int_val : 1) << ")];\n";
                        } else if (obj_t && obj_t->kind == ir::IrType::Kind::Ptr && obj_t->inner && obj_t->inner->kind == ir::IrType::Kind::Vec) {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")axv_vec_get_ptr(v_"
                               << inst.args[0] << ", (int64_t)v_" << inst.args[1] << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = &v_" << inst.args[0] << "[v_" << inst.args[1] << "];\n";
                        }
                        break;
                    }
                    case ir::IrOp::MEMORY_ALLOC:
                        os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")axv_alloc(sizeof("
                           << map_type(inst.type->inner) << "), (size_t)v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::MEMORY_FREE:
                        os << "    axv_free((void*)v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::INTEGER_ADD_WRAP:
                    case ir::IrOp::INTEGER_SUB_WRAP:
                    case ir::IrOp::INTEGER_MUL_WRAP:
                    case ir::IrOp::INTEGER_DIV_DEFINED:
                    case ir::IrOp::INTEGER_REM_DEFINED:
                    case ir::IrOp::INTEGER_SHL_WRAP:
                    case ir::IrOp::INTEGER_SHR_DEFINED: {
                        uint16_t w = inst.type->bits;
                        bool s = inst.type->is_signed;
                        std::string tc = map_type(inst.type);
                        if (w > 64) {
                            const char* fn_nm = (inst.op == ir::IrOp::INTEGER_ADD_WRAP) ? "axv_big_add"
                                                : (inst.op == ir::IrOp::INTEGER_SUB_WRAP ? "axv_big_sub"
                                                : (inst.op == ir::IrOp::INTEGER_MUL_WRAP ? "axv_big_mul"
                                                : (inst.op == ir::IrOp::INTEGER_DIV_DEFINED ? "axv_big_div"
                                                : (inst.op == ir::IrOp::INTEGER_REM_DEFINED ? "axv_big_rem"
                                                : (inst.op == ir::IrOp::INTEGER_SHL_WRAP ? "axv_big_shl" : "axv_big_shr")))));
                            if (inst.op == ir::IrOp::INTEGER_SHL_WRAP || inst.op == ir::IrOp::INTEGER_SHR_DEFINED) {
                                os << "    v_" << inst.dest << " = " << fn_nm << "(v_" << inst.args[0]
                                   << ", (uint32_t)axv_big_to_u64(v_" << inst.args[1] << "), " << w << ", " << (s ? "true" : "false") << ");\n";
                            } else {
                                os << "    v_" << inst.dest << " = " << fn_nm << "(v_" << inst.args[0] << ", v_" << inst.args[1]
                                   << ", " << w << ", " << (s ? "true" : "false") << ");\n";
                            }
                        } else {
                            std::string suffix = s ? "_i" : "_u";
                            const char* base = (inst.op == ir::IrOp::INTEGER_ADD_WRAP) ? "axv_add"
                                               : (inst.op == ir::IrOp::INTEGER_SUB_WRAP ? "axv_sub"
                                               : (inst.op == ir::IrOp::INTEGER_MUL_WRAP ? "axv_mul"
                                               : (inst.op == ir::IrOp::INTEGER_DIV_DEFINED ? "axv_div"
                                               : (inst.op == ir::IrOp::INTEGER_REM_DEFINED ? "axv_rem"
                                               : (inst.op == ir::IrOp::INTEGER_SHL_WRAP ? "axv_shl" : "axv_shr")))));
                            std::string cast_arg = s ? "(int64_t)" : "(uint64_t)";
                            os << "    v_" << inst.dest << " = (" << tc << ")" << base << suffix << "("
                               << cast_arg << "v_" << inst.args[0] << ", " << cast_arg << "v_" << inst.args[1] << ", " << w << ");\n";
                        }
                        break;
                    }
                    case ir::IrOp::INTEGER_NEG_WRAP:
                        if (inst.type->bits > 64) {
                            os << "    v_" << inst.dest << " = axv_big_neg(v_" << inst.args[0] << ", " << inst.type->bits << ", " << (inst.type->is_signed ? "true" : "false") << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")"
                               << (inst.type->is_signed ? "axv_neg_i((int64_t)" : "axv_neg_u((uint64_t)")
                               << "v_" << inst.args[0] << ", " << inst.type->bits << ");\n";
                        }
                        break;
                    case ir::IrOp::INTEGER_BITAND:
                    case ir::IrOp::INTEGER_BITOR:
                    case ir::IrOp::INTEGER_BITXOR: {
                        const char* op_s = (inst.op == ir::IrOp::INTEGER_BITAND) ? "&" : (inst.op == ir::IrOp::INTEGER_BITOR ? "|" : "^");
                        if (inst.type->bits > 64) {
                            const char* fn_nm = (inst.op == ir::IrOp::INTEGER_BITAND) ? "axv_big_and" : (inst.op == ir::IrOp::INTEGER_BITOR ? "axv_big_or" : "axv_big_xor");
                            os << "    v_" << inst.dest << " = " << fn_nm << "(v_" << inst.args[0] << ", v_" << inst.args[1]
                               << ", " << inst.type->bits << ", " << (inst.type->is_signed ? "true" : "false") << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")(v_" << inst.args[0] << " " << op_s << " v_" << inst.args[1] << ");\n";
                        }
                        break;
                    }
                    case ir::IrOp::INTEGER_BITNOT:
                        if (inst.type->bits > 64) {
                            os << "    v_" << inst.dest << " = axv_big_not(v_" << inst.args[0] << ", " << inst.type->bits << ", " << (inst.type->is_signed ? "true" : "false") << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")(~v_" << inst.args[0] << ");\n";
                        }
                        break;
                    case ir::IrOp::INTEGER_CAST_WRAP: {
                        ir::IrTypePtr st = vtypes[inst.args[0]];
                        if (inst.type->bits > 64 && st && st->bits <= 64) {
                            os << "    v_" << inst.dest << " = "
                               << (st->is_signed ? "axv_big_from_i64((int64_t)" : "axv_big_from_u64((uint64_t)")
                               << "v_" << inst.args[0] << (st->is_signed ? ", " + std::to_string(inst.type->bits) : "") << ");\n";
                        } else if (inst.type->bits <= 64 && st && st->bits > 64) {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")"
                               << (inst.type->is_signed ? "axv_wrap_signed((uint64_t)axv_big_to_i64(v_" : "axv_wrap_unsigned(axv_big_to_u64(v_")
                               << inst.args[0] << "), " << inst.type->bits << ");\n";
                        } else if (inst.type->bits > 64) {
                            os << "    v_" << inst.dest << " = axv_big_mask(v_" << inst.args[0] << ", " << inst.type->bits << ", " << (inst.type->is_signed ? "true" : "false") << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")"
                               << (inst.type->is_signed ? "axv_wrap_signed((uint64_t)" : "axv_wrap_unsigned((uint64_t)")
                               << "v_" << inst.args[0] << ", " << inst.type->bits << ");\n";
                        }
                        break;
                    }
                    case ir::IrOp::INTEGER_CMP: {
                        ir::IrTypePtr lt = vtypes[inst.args[0]];
                        const char* cop = "==";
                        switch (inst.cmp_pred) {
                            case ir::CmpPred::Eq: cop = "=="; break;
                            case ir::CmpPred::Ne: cop = "!="; break;
                            case ir::CmpPred::Lt: cop = "<"; break;
                            case ir::CmpPred::Le: cop = "<="; break;
                            case ir::CmpPred::Gt: cop = ">"; break;
                            case ir::CmpPred::Ge: cop = ">="; break;
                        }
                        if (lt && lt->bits > 64) {
                            os << "    v_" << inst.dest << " = (axv_big_cmp(v_" << inst.args[0] << ", v_" << inst.args[1]
                               << ", " << lt->bits << ", " << (lt->is_signed ? "true" : "false") << ") " << cop << " 0);\n";
                        } else {
                            os << "    v_" << inst.dest << " = (v_" << inst.args[0] << " " << cop << " v_" << inst.args[1] << ");\n";
                        }
                        break;
                    }
                    case ir::IrOp::FLOAT_ADD_IEEE:
                    case ir::IrOp::FLOAT_SUB_IEEE:
                    case ir::IrOp::FLOAT_MUL_IEEE:
                    case ir::IrOp::FLOAT_DIV_IEEE: {
                        if (inst.type->bits == 4) {
                            const char* f = (inst.op == ir::IrOp::FLOAT_ADD_IEEE) ? "axv_f4_add" : (inst.op == ir::IrOp::FLOAT_SUB_IEEE ? "axv_f4_sub" : (inst.op == ir::IrOp::FLOAT_MUL_IEEE ? "axv_f4_mul" : "axv_f4_div"));
                            os << "    v_" << inst.dest << " = " << f << "(v_" << inst.args[0] << ", v_" << inst.args[1] << ");\n";
                        } else if (inst.type->bits == 8) {
                            const char* f = (inst.op == ir::IrOp::FLOAT_ADD_IEEE) ? "axv_f8_add" : (inst.op == ir::IrOp::FLOAT_SUB_IEEE ? "axv_f8_sub" : (inst.op == ir::IrOp::FLOAT_MUL_IEEE ? "axv_f8_mul" : "axv_f8_div"));
                            os << "    v_" << inst.dest << " = " << f << "(v_" << inst.args[0] << ", v_" << inst.args[1] << ");\n";
                        } else {
                            const char* op_s = (inst.op == ir::IrOp::FLOAT_ADD_IEEE) ? "+" : (inst.op == ir::IrOp::FLOAT_SUB_IEEE ? "-" : (inst.op == ir::IrOp::FLOAT_MUL_IEEE ? "*" : "/"));
                            os << "    v_" << inst.dest << " = v_" << inst.args[0] << " " << op_s << " v_" << inst.args[1] << ";\n";
                        }
                        break;
                    }
                    case ir::IrOp::FLOAT_NEG_IEEE:
                        if (inst.type && inst.type->bits == 4) {
                            os << "    v_" << inst.dest << " = axv_f32_to_f4(-axv_f4_to_f32(v_" << inst.args[0] << "));\n";
                        } else if (inst.type && inst.type->bits == 8) {
                            os << "    v_" << inst.dest << " = axv_f32_to_f8(-axv_f8_to_f32(v_" << inst.args[0] << "));\n";
                        } else {
                            os << "    v_" << inst.dest << " = -v_" << inst.args[0] << ";\n";
                        }
                        break;
                    case ir::IrOp::FLOAT_CMP_IEEE: {
                        ir::IrTypePtr ft = vtypes[inst.args[0]];
                        auto to_f64 = [&](uint32_t vreg) -> std::string {
                            if (ft && ft->bits == 4) return "(double)axv_f4_to_f32(v_" + std::to_string(vreg) + ")";
                            if (ft && ft->bits == 8) return "(double)axv_f8_to_f32(v_" + std::to_string(vreg) + ")";
                            return "v_" + std::to_string(vreg);
                        };
                        const char* cop = "==";
                        switch (inst.cmp_pred) {
                            case ir::CmpPred::Eq: cop = "=="; break;
                            case ir::CmpPred::Ne: cop = "!="; break;
                            case ir::CmpPred::Lt: cop = "<"; break;
                            case ir::CmpPred::Le: cop = "<="; break;
                            case ir::CmpPred::Gt: cop = ">"; break;
                            case ir::CmpPred::Ge: cop = ">="; break;
                        }
                        os << "    v_" << inst.dest << " = (" << to_f64(inst.args[0]) << " " << cop << " " << to_f64(inst.args[1]) << ");\n";
                        break;
                    }
                    case ir::IrOp::FLOAT_TO_INT_SAT: {
                        ir::IrTypePtr st = vtypes[inst.args[0]];
                        std::string as_dbl = (st && st->bits == 4) ? "(double)axv_f4_to_f32(v_" + std::to_string(inst.args[0]) + ")"
                                             : ((st && st->bits == 8) ? "(double)axv_f8_to_f32(v_" + std::to_string(inst.args[0]) + ")"
                                                                      : "(double)v_" + std::to_string(inst.args[0]));
                        os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")"
                           << (inst.type->is_signed ? "axv_f64_to_i_sat(" : "axv_f64_to_u_sat(")
                           << as_dbl << ", " << inst.type->bits << ");\n";
                        break;
                    }
                    case ir::IrOp::INT_TO_FLOAT:
                        if (inst.type->bits == 4) os << "    v_" << inst.dest << " = axv_f32_to_f4((float)v_" << inst.args[0] << ");\n";
                        else if (inst.type->bits == 8) os << "    v_" << inst.dest << " = axv_f32_to_f8((float)v_" << inst.args[0] << ");\n";
                        else os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")v_" << inst.args[0] << ";\n";
                        break;
                    case ir::IrOp::FLOAT_TO_FLOAT: {
                        ir::IrTypePtr st = vtypes[inst.args[0]];
                        std::string as_f32 = (st && st->bits == 4) ? "axv_f4_to_f32(v_" + std::to_string(inst.args[0]) + ")"
                                             : ((st && st->bits == 8) ? "axv_f8_to_f32(v_" + std::to_string(inst.args[0]) + ")"
                                                                      : "(float)v_" + std::to_string(inst.args[0]));
                        if (inst.type->bits == 4) os << "    v_" << inst.dest << " = axv_f32_to_f4(" << as_f32 << ");\n";
                        else if (inst.type->bits == 8) os << "    v_" << inst.dest << " = axv_f32_to_f8(" << as_f32 << ");\n";
                        else os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")"
                                << ((st && (st->bits == 4 || st->bits == 8)) ? as_f32 : ("v_" + std::to_string(inst.args[0]))) << ";\n";
                        break;
                    }
                    case ir::IrOp::BOOL_NOT:
                        os << "    v_" << inst.dest << " = !v_" << inst.args[0] << ";\n";
                        break;
                    case ir::IrOp::BOOL_AND:
                        os << "    v_" << inst.dest << " = (v_" << inst.args[0] << " && v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::BOOL_OR:
                        os << "    v_" << inst.dest << " = (v_" << inst.args[0] << " || v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::BOOL_EQ:
                        os << "    v_" << inst.dest << " = (v_" << inst.args[0] << " == v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::BOOL_NE:
                        os << "    v_" << inst.dest << " = (v_" << inst.args[0] << " != v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::STR_EQ:
                        os << "    v_" << inst.dest << " = axv_str_eq(v_" << inst.args[0] << ", v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::STR_CONCAT:
                        os << "    v_" << inst.dest << " = axv_str_concat(v_" << inst.args[0] << ", v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::FMT_TO_STR: {
                        ir::IrTypePtr vt = (!inst.args.empty() && vtypes.contains(inst.args[0])) ? vtypes[inst.args[0]] : inst.type;
                        if (vt->kind == ir::IrType::Kind::Bool) os << "    v_" << inst.dest << " = axv_fmt_bool(v_" << inst.args[0] << ");\n";
                        else if (vt->kind == ir::IrType::Kind::Char) os << "    v_" << inst.dest << " = axv_fmt_char(v_" << inst.args[0] << ");\n";
                        else if (vt->kind == ir::IrType::Kind::Float) {
                            if (vt->bits == 4) os << "    v_" << inst.dest << " = axv_fmt_f64((double)axv_f4_to_f32(v_" << inst.args[0] << "));\n";
                            else if (vt->bits == 8) os << "    v_" << inst.dest << " = axv_fmt_f64((double)axv_f8_to_f32(v_" << inst.args[0] << "));\n";
                            else os << "    v_" << inst.dest << " = axv_fmt_f64((double)v_" << inst.args[0] << ");\n";
                        } else if (vt->kind == ir::IrType::Kind::Int) {
                            if (vt->bits > 64) os << "    v_" << inst.dest << " = axv_fmt_bigint(v_" << inst.args[0] << ", " << vt->bits << ", " << (vt->is_signed ? "true" : "false") << ");\n";
                            else if (vt->is_signed) os << "    v_" << inst.dest << " = axv_fmt_i64((int64_t)v_" << inst.args[0] << ");\n";
                            else os << "    v_" << inst.dest << " = axv_fmt_u64((uint64_t)v_" << inst.args[0] << ");\n";
                        } else {
                            os << "    v_" << inst.dest << " = axv_str_from_cstr(\"<valor>\");\n";
                        }
                        break;
                    }
                    case ir::IrOp::CONSOLE_OUT:
                        os << "    axv_console_out(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::CONSOLE_RAW:
                        os << "    axv_console_raw(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::CONSOLE_ERR:
                        os << "    axv_console_err(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::CONSOLE_INPUT:
                        os << "    v_" << inst.dest << " = axv_console_input();\n";
                        break;
                    case ir::IrOp::CONSOLE_READKEY:
                        os << "    v_" << inst.dest << " = axv_console_readkey();\n";
                        break;
                    case ir::IrOp::CALL:
                    case ir::IrOp::EXTERN_CALL:
                        os << "    ";
                        if (inst.dest != 0) os << "v_" << inst.dest << " = ";
                        os << inst.str_val << "(";
                        for (size_t i = 0; i < inst.args.size(); ++i) {
                            if (i > 0) os << ", ";
                            os << "v_" << inst.args[i];
                        }
                        os << ");\n";
                        break;
                    case ir::IrOp::MAKE_STRUCT: {
                        os << "    v_" << inst.dest << " = (" << map_type(inst.type) << "){";
                        for (size_t i = 0; i < inst.args.size(); ++i) {
                            if (i > 0) os << ", ";
                            os << "v_" << inst.args[i];
                        }
                        if (inst.args.empty()) os << "0";
                        os << "};\n";
                        break;
                    }
                    case ir::IrOp::MAKE_ENUM:
                        os << "    v_" << inst.dest << ".tag = " << inst.int_val << ";\n";
                        for (size_t i = 0; i < inst.args.size(); ++i) {
                            os << "    v_" << inst.dest << ".payload.v" << inst.int_val << ".f" << i << " = v_" << inst.args[i] << ";\n";
                        }
                        break;
                    case ir::IrOp::ENUM_TAG:
                        os << "    v_" << inst.dest << " = v_" << inst.args[0] << ".tag;\n";
                        break;
                    case ir::IrOp::ENUM_PAYLOAD: {
                        os << "    v_" << inst.dest << " = v_" << inst.args[0] << ".payload.v" << inst.variant_idx
                           << ".f" << inst.int_val << ";\n";
                        break;
                    }
                    case ir::IrOp::MAKE_OK:
                        os << "    v_" << inst.dest << ".is_ok = true;\n"
                           << "    v_" << inst.dest << ".data.ok_val = v_" << inst.args[0] << ";\n";
                        break;
                    case ir::IrOp::MAKE_ERR:
                        os << "    v_" << inst.dest << ".is_ok = false;\n"
                           << "    v_" << inst.dest << ".data.err_val = v_" << inst.args[0] << ";\n";
                        break;
                    case ir::IrOp::IS_OK:
                        os << "    v_" << inst.dest << " = v_" << inst.args[0] << ".is_ok;\n";
                        break;
                    case ir::IrOp::UNWRAP_OK:
                        os << "    v_" << inst.dest << " = v_" << inst.args[0] << ".data.ok_val;\n";
                        break;
                    case ir::IrOp::UNWRAP_ERR:
                        os << "    v_" << inst.dest << " = v_" << inst.args[0] << ".data.err_val;\n";
                        break;
                    case ir::IrOp::VEC_NEW:
                        os << "    v_" << inst.dest << " = axv_vec_new(sizeof("
                           << map_type(inst.type->inner ? inst.type->inner : ir::IrType::make_int(32, true)) << "));\n";
                        break;
                    case ir::IrOp::VEC_PUSH:
                        os << "    axv_vec_push(v_" << inst.args[0] << ", &v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::VEC_GET:
                        os << "    v_" << inst.dest << " = *(" << map_type(inst.type) << "*)axv_vec_get_ptr(v_"
                           << inst.args[0] << ", (int64_t)v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::VEC_LEN:
                        os << "    v_" << inst.dest << " = (" << map_type(inst.type) << ")axv_vec_len(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::VEC_FREE:
                        os << "    axv_vec_free(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::SPAWN_TASK: {
                        std::string ctx_t = "axv_struct_" + inst.str_val + "_ctx";
                        os << "    {\n        " << ctx_t << "* heap_ctx = (" << ctx_t << "*)malloc(sizeof(" << ctx_t << "));\n"
                           << "        *heap_ctx = v_" << inst.args[0] << ";\n"
                           << "        v_" << inst.dest << " = axv_task_spawn(__thunk_" << inst.str_val << ", (void*)heap_ctx);\n    }\n";
                        break;
                    }
                    case ir::IrOp::TASK_JOIN:
                        if (inst.dest == 0) {
                            os << "    axv_task_join(v_" << inst.args[0] << ");\n";
                        } else {
                            std::string rc = map_type(inst.type);
                            os << "    {\n        " << rc << "* boxed = (" << rc << "*)axv_task_join(v_" << inst.args[0] << ");\n"
                               << "        v_" << inst.dest << " = *boxed;\n        free(boxed);\n    }\n";
                        }
                        break;
                    case ir::IrOp::MUTEX_NEW:
                        if (inst.args.empty()) {
                            os << "    v_" << inst.dest << " = axv_mutex_new(4, NULL);\n";
                        } else {
                            os << "    v_" << inst.dest << " = axv_mutex_new(sizeof(v_" << inst.args[0] << "), &v_" << inst.args[0] << ");\n";
                        }
                        break;
                    case ir::IrOp::MUTEX_LOCK:
                        os << "    axv_mutex_lock(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::MUTEX_UNLOCK:
                        os << "    axv_mutex_unlock(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::MUTEX_FREE:
                        os << "    axv_mutex_free(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::CHANNEL_NEW:
                        os << "    v_" << inst.dest << " = axv_channel_new(sizeof("
                           << map_type(inst.type->inner ? inst.type->inner : ir::IrType::make_int(32, true)) << "));\n";
                        break;
                    case ir::IrOp::CHANNEL_SEND:
                        os << "    axv_channel_send(v_" << inst.args[0] << ", &v_" << inst.args[1] << ");\n";
                        break;
                    case ir::IrOp::CHANNEL_RECV:
                        os << "    axv_channel_recv(v_" << inst.args[0] << ", &v_" << inst.dest << ");\n";
                        break;
                    case ir::IrOp::CHANNEL_FREE:
                        os << "    axv_channel_free(v_" << inst.args[0] << ");\n";
                        break;
                    case ir::IrOp::SAFE_ADD:
                    case ir::IrOp::SAFE_SUB:
                    case ir::IrOp::SAFE_MUL:
                    case ir::IrOp::SAFE_DIV:
                    case ir::IrOp::SAFE_REM: {
                        ir::IrTypePtr val_t = (inst.type && inst.type->inner) ? inst.type->inner : ir::IrType::make_int(32, true);
                        bool is_s = val_t->is_signed;
                        const char* base = (inst.op == ir::IrOp::SAFE_ADD) ? "axv_safe_add"
                                           : (inst.op == ir::IrOp::SAFE_SUB ? "axv_safe_sub"
                                           : (inst.op == ir::IrOp::SAFE_MUL ? "axv_safe_mul"
                                           : (inst.op == ir::IrOp::SAFE_DIV ? "axv_safe_div" : "axv_safe_rem")));
                        std::string rt_struct = is_s ? "axv_safe_i64_result" : "axv_safe_u64_result";
                        std::string rt_fn = std::string(base) + (is_s ? "_i" : "_u");
                        std::string ccast = is_s ? "(int64_t)" : "(uint64_t)";
                        os << "    {\n        " << rt_struct << " _sr = " << rt_fn << "(" << ccast << "v_" << inst.args[0]
                           << ", " << ccast << "v_" << inst.args[1] << ", " << val_t->bits << ");\n"
                           << "        v_" << inst.dest << ".is_ok = _sr.is_ok;\n"
                           << "        if (_sr.is_ok) v_" << inst.dest << ".data.ok_val = (" << map_type(val_t) << ")_sr.value;\n"
                           << "        else v_" << inst.dest << ".data.err_val = axv_str_from_cstr(_sr.err_msg);\n    }\n";
                        break;
                    }
                    case ir::IrOp::SAFE_CAST: {
                        ir::IrTypePtr val_t = (inst.type && inst.type->inner) ? inst.type->inner : ir::IrType::make_int(32, true);
                        ir::IrTypePtr src_t = vtypes[inst.args[0]];
                        bool is_s = val_t->is_signed;
                        if (!is_s && src_t && src_t->is_signed) {
                            os << "    {\n        if ((int64_t)v_" << inst.args[0] << " < 0) {\n"
                               << "            v_" << inst.dest << ".is_ok = false;\n"
                               << "            v_" << inst.dest << ".data.err_val = axv_str_from_cstr(\"valor negativo hacia unsigned\");\n"
                               << "        } else {\n"
                               << "            axv_safe_u64_result _sr = axv_safe_cast_u((uint64_t)v_" << inst.args[0] << ", " << val_t->bits << ");\n"
                               << "            v_" << inst.dest << ".is_ok = _sr.is_ok;\n"
                               << "            if (_sr.is_ok) v_" << inst.dest << ".data.ok_val = (" << map_type(val_t) << ")_sr.value;\n"
                               << "            else v_" << inst.dest << ".data.err_val = axv_str_from_cstr(_sr.err_msg);\n"
                               << "        }\n    }\n";
                        } else {
                            std::string rt_struct = is_s ? "axv_safe_i64_result" : "axv_safe_u64_result";
                            std::string rt_fn = is_s ? "axv_safe_cast_i" : "axv_safe_cast_u";
                            std::string ccast = is_s ? "(int64_t)" : "(uint64_t)";
                            os << "    {\n        " << rt_struct << " _sr = " << rt_fn << "(" << ccast << "v_" << inst.args[0]
                               << ", " << val_t->bits << ");\n"
                               << "        v_" << inst.dest << ".is_ok = _sr.is_ok;\n"
                               << "        if (_sr.is_ok) v_" << inst.dest << ".data.ok_val = (" << map_type(val_t) << ")_sr.value;\n"
                               << "        else v_" << inst.dest << ".data.err_val = axv_str_from_cstr(_sr.err_msg);\n    }\n";
                        }
                        break;
                    }
                    case ir::IrOp::BR:
                        os << "    goto " << fn.blocks[inst.target_block].label << ";\n";
                        break;
                    case ir::IrOp::COND_BR:
                        os << "    if (v_" << inst.args[0] << ") goto " << fn.blocks[inst.target_block].label
                           << "; else goto " << fn.blocks[inst.false_block].label << ";\n";
                        break;
                    case ir::IrOp::RET:
                        if (inst.args.empty()) os << "    return;\n";
                        else os << "    return v_" << inst.args[0] << ";\n";
                        break;
                }
            }
        }
        os << "}\n\n";
    }

    if (has_user_main) {
        os << "int main(void) {\n";
        if (main_returns_int) os << "    return (int)axv_user_main();\n";
        else os << "    axv_user_main();\n    return 0;\n";
        os << "}\n";
    }

    return os.str();
}

} // namespace axiovar::c23
