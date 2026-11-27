#include "ir/ir.hpp"

namespace axiovar::ir {

std::string IrType::to_string() const {
    switch (kind) {
        case Kind::Void: return "void";
        case Kind::Bool: return "bool";
        case Kind::Char: return "char";
        case Kind::Str: return "str";
        case Kind::Int: return (is_signed ? "i" : "u") + std::to_string(bits);
        case Kind::Float: return "f" + std::to_string(bits);
        case Kind::Ptr: return "ptr<" + (inner ? inner->to_string() : "void") + ">";
        case Kind::Array: return (inner ? inner->to_string() : "?") + "[" + std::to_string(array_len) + "]";
        case Kind::Struct: return "struct." + name;
        case Kind::Enum: return "enum." + name;
        case Kind::Result:
            return "Result<" + (inner ? inner->to_string() : "?") + ", " +
                   (err_type ? err_type->to_string() : "?") + ">";
        case Kind::Option: return "Option<" + (inner ? inner->to_string() : "?") + ">";
        case Kind::Vec: return "Vec<" + (inner ? inner->to_string() : "?") + ">";
        case Kind::Task: return "Task<" + (inner ? inner->to_string() : "?") + ">";
        case Kind::Mutex: return "Mutex<" + (inner ? inner->to_string() : "?") + ">";
        case Kind::Channel: return "Channel<" + (inner ? inner->to_string() : "?") + ">";
    }
    return "?";
}

const char* ir_op_name(IrOp op) {
    switch (op) {
        case IrOp::ConstInt: return "CONST_INT";
        case IrOp::ConstFloat: return "CONST_FLOAT";
        case IrOp::ConstBool: return "CONST_BOOL";
        case IrOp::ConstChar: return "CONST_CHAR";
        case IrOp::ConstStr: return "CONST_STR";
        case IrOp::ConstNull: return "CONST_NULL";
        case IrOp::INTEGER_ADD_WRAP: return "INTEGER_ADD_WRAP";
        case IrOp::INTEGER_SUB_WRAP: return "INTEGER_SUB_WRAP";
        case IrOp::INTEGER_MUL_WRAP: return "INTEGER_MUL_WRAP";
        case IrOp::INTEGER_NEG_WRAP: return "INTEGER_NEG_WRAP";
        case IrOp::INTEGER_DIV_DEFINED: return "INTEGER_DIV_DEFINED";
        case IrOp::INTEGER_REM_DEFINED: return "INTEGER_REM_DEFINED";
        case IrOp::INTEGER_CAST_WRAP: return "INTEGER_CAST_WRAP";
        case IrOp::INTEGER_SHL_WRAP: return "INTEGER_SHL_WRAP";
        case IrOp::INTEGER_SHR_DEFINED: return "INTEGER_SHR_DEFINED";
        case IrOp::INTEGER_BITAND: return "INTEGER_BITAND";
        case IrOp::INTEGER_BITOR: return "INTEGER_BITOR";
        case IrOp::INTEGER_BITXOR: return "INTEGER_BITXOR";
        case IrOp::INTEGER_BITNOT: return "INTEGER_BITNOT";
        case IrOp::INTEGER_CMP: return "INTEGER_CMP";
        case IrOp::FLOAT_ADD_IEEE: return "FLOAT_ADD_IEEE";
        case IrOp::FLOAT_SUB_IEEE: return "FLOAT_SUB_IEEE";
        case IrOp::FLOAT_MUL_IEEE: return "FLOAT_MUL_IEEE";
        case IrOp::FLOAT_DIV_IEEE: return "FLOAT_DIV_IEEE";
        case IrOp::FLOAT_NEG_IEEE: return "FLOAT_NEG_IEEE";
        case IrOp::FLOAT_CMP_IEEE: return "FLOAT_CMP_IEEE";
        case IrOp::FLOAT_TO_INT_SAT: return "FLOAT_TO_INT_SAT";
        case IrOp::INT_TO_FLOAT: return "INT_TO_FLOAT";
        case IrOp::FLOAT_TO_FLOAT: return "FLOAT_TO_FLOAT";
        case IrOp::BOOL_NOT: return "BOOL_NOT";
        case IrOp::BOOL_AND: return "BOOL_AND";
        case IrOp::BOOL_OR: return "BOOL_OR";
        case IrOp::BOOL_EQ: return "BOOL_EQ";
        case IrOp::BOOL_NE: return "BOOL_NE";
        case IrOp::STR_EQ: return "STR_EQ";
        case IrOp::STR_CONCAT: return "STR_CONCAT";
        case IrOp::FMT_TO_STR: return "FMT_TO_STR";
        case IrOp::STACK_ALLOC: return "STACK_ALLOC";
        case IrOp::LOAD: return "LOAD";
        case IrOp::STORE: return "STORE";
        case IrOp::FIELD_ADDR: return "FIELD_ADDR";
        case IrOp::INDEX_CHECKED_ADDR: return "INDEX_CHECKED_ADDR";
        case IrOp::MEMORY_ALLOC: return "MEMORY_ALLOC";
        case IrOp::MEMORY_FREE: return "MEMORY_FREE";
        case IrOp::BORROW_SHARED: return "BORROW_SHARED";
        case IrOp::BORROW_MUTABLE: return "BORROW_MUTABLE";
        case IrOp::CALL: return "CALL";
        case IrOp::EXTERN_CALL: return "EXTERN_CALL";
        case IrOp::CONSOLE_OUT: return "CONSOLE_OUT";
        case IrOp::CONSOLE_RAW: return "CONSOLE_RAW";
        case IrOp::CONSOLE_ERR: return "CONSOLE_ERR";
        case IrOp::CONSOLE_INPUT: return "CONSOLE_INPUT";
        case IrOp::CONSOLE_READKEY: return "CONSOLE_READKEY";
        case IrOp::MAKE_STRUCT: return "MAKE_STRUCT";
        case IrOp::MAKE_ENUM: return "MAKE_ENUM";
        case IrOp::ENUM_TAG: return "ENUM_TAG";
        case IrOp::ENUM_PAYLOAD: return "ENUM_PAYLOAD";
        case IrOp::MAKE_OK: return "MAKE_OK";
        case IrOp::MAKE_ERR: return "MAKE_ERR";
        case IrOp::IS_OK: return "IS_OK";
        case IrOp::UNWRAP_OK: return "UNWRAP_OK";
        case IrOp::UNWRAP_ERR: return "UNWRAP_ERR";
        case IrOp::VEC_NEW: return "VEC_NEW";
        case IrOp::VEC_PUSH: return "VEC_PUSH";
        case IrOp::VEC_GET: return "VEC_GET";
        case IrOp::VEC_LEN: return "VEC_LEN";
        case IrOp::VEC_FREE: return "VEC_FREE";
        case IrOp::SPAWN_TASK: return "SPAWN_TASK";
        case IrOp::TASK_JOIN: return "TASK_JOIN";
        case IrOp::MUTEX_NEW: return "MUTEX_NEW";
        case IrOp::MUTEX_LOCK: return "MUTEX_LOCK";
        case IrOp::MUTEX_UNLOCK: return "MUTEX_UNLOCK";
        case IrOp::MUTEX_FREE: return "MUTEX_FREE";
        case IrOp::CHANNEL_NEW: return "CHANNEL_NEW";
        case IrOp::CHANNEL_SEND: return "CHANNEL_SEND";
        case IrOp::CHANNEL_RECV: return "CHANNEL_RECV";
        case IrOp::CHANNEL_FREE: return "CHANNEL_FREE";
        case IrOp::SAFE_ADD: return "SAFE_ADD";
        case IrOp::SAFE_SUB: return "SAFE_SUB";
        case IrOp::SAFE_MUL: return "SAFE_MUL";
        case IrOp::SAFE_DIV: return "SAFE_DIV";
        case IrOp::SAFE_REM: return "SAFE_REM";
        case IrOp::SAFE_CAST: return "SAFE_CAST";
        case IrOp::BR: return "BR";
        case IrOp::COND_BR: return "COND_BR";
        case IrOp::RET: return "RET";
    }
    return "?";
}

void print_ir(const IrModule& mod, std::ostream& os) {
    for (const auto& s : mod.structs) {
        os << "struct " << s.name << " { ";
        for (size_t i = 0; i < s.fields.size(); ++i) {
            if (i > 0) os << ", ";
            os << s.fields[i].second->to_string() << ":" << s.fields[i].first;
        }
        os << " }\n";
    }
    for (const auto& e : mod.enums) {
        os << "enum " << e.name << " { ";
        for (size_t i = 0; i < e.variants.size(); ++i) {
            if (i > 0) os << ", ";
            os << e.variants[i].name;
        }
        os << " }\n";
    }
    for (const auto& g : mod.globals) {
        os << "const " << g.type->to_string() << ":" << g.name << "\n";
    }
    for (const auto& fn : mod.functions) {
        if (fn.is_extern) os << "extern \"" << fn.extern_abi << "\" ";
        os << "fn " << fn.return_type->to_string() << ":" << fn.name << "(";
        for (size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) os << ", ";
            os << "%" << fn.params[i].vreg << ":" << fn.params[i].type->to_string();
        }
        os << ")";
        if (fn.is_extern) {
            os << "\n";
            continue;
        }
        os << " {\n";
        for (const auto& bb : fn.blocks) {
            os << bb.label << ":\n";
            for (const auto& inst : bb.insts) {
                os << "  ";
                if (inst.dest != 0) {
                    os << "%" << inst.dest << " = ";
                }
                os << ir_op_name(inst.op);
                if (inst.type) os << " [" << inst.type->to_string() << "]";
                if (!inst.str_val.empty()) os << " \"" << inst.str_val << "\"";
                if (inst.op == IrOp::ConstInt) os << " " << inst.int_val;
                if (inst.op == IrOp::ConstFloat) os << " " << inst.float_val;
                if (inst.op == IrOp::ConstBool) os << " " << (inst.bool_val ? "true" : "false");
                for (uint32_t a : inst.args) os << " %" << a;
                if (inst.op == IrOp::BR) os << " -> bb" << inst.target_block;
                if (inst.op == IrOp::COND_BR) os << " ? bb" << inst.target_block << " : bb" << inst.false_block;
                os << "\n";
            }
        }
        os << "}\n";
    }
}

} // namespace axiovar::ir
