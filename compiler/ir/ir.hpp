#pragma once

#include <cstdint>
#include <memory>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace axiovar::ir {

struct IrType {
    enum class Kind {
        Void,
        Bool,
        Char,
        Str,
        Int,
        Float,
        Ptr,
        Array,
        Struct,
        Enum,
        Result,
        Option,
        Vec,
        Task,
        Mutex,
        Channel
    };

    Kind kind = Kind::Void;
    uint16_t bits = 0;
    bool is_signed = false;
    std::string name;
    std::shared_ptr<IrType> inner;
    std::shared_ptr<IrType> err_type; // Para Result<T, E>
    int64_t array_len = -1;

    std::string to_string() const;

    static std::shared_ptr<IrType> make(Kind k) {
        auto t = std::make_shared<IrType>();
        t->kind = k;
        return t;
    }
    static std::shared_ptr<IrType> make_int(uint16_t b, bool s) {
        auto t = std::make_shared<IrType>();
        t->kind = Kind::Int;
        t->bits = b;
        t->is_signed = s;
        return t;
    }
    static std::shared_ptr<IrType> make_float(uint16_t b) {
        auto t = std::make_shared<IrType>();
        t->kind = Kind::Float;
        t->bits = b;
        return t;
    }
    static std::shared_ptr<IrType> make_ptr(std::shared_ptr<IrType> elem) {
        auto t = std::make_shared<IrType>();
        t->kind = Kind::Ptr;
        t->inner = std::move(elem);
        return t;
    }
    static std::shared_ptr<IrType> make_array(std::shared_ptr<IrType> elem, int64_t len) {
        auto t = std::make_shared<IrType>();
        t->kind = Kind::Array;
        t->inner = std::move(elem);
        t->array_len = len;
        return t;
    }
    static std::shared_ptr<IrType> make_named(Kind k, std::string n,
                                              std::shared_ptr<IrType> a = nullptr,
                                              std::shared_ptr<IrType> b = nullptr) {
        auto t = std::make_shared<IrType>();
        t->kind = k;
        t->name = std::move(n);
        t->inner = std::move(a);
        t->err_type = std::move(b);
        return t;
    }
};

using IrTypePtr = std::shared_ptr<IrType>;

enum class IrOp {
    // Constantes
    ConstInt,
    ConstFloat,
    ConstBool,
    ConstChar,
    ConstStr,
    ConstNull,

    // Semántica entera modular y definida (Sec. 12.6)
    INTEGER_ADD_WRAP,
    INTEGER_SUB_WRAP,
    INTEGER_MUL_WRAP,
    INTEGER_NEG_WRAP,
    INTEGER_DIV_DEFINED,
    INTEGER_REM_DEFINED,
    INTEGER_CAST_WRAP,
    INTEGER_SHL_WRAP,
    INTEGER_SHR_DEFINED,
    INTEGER_BITAND,
    INTEGER_BITOR,
    INTEGER_BITXOR,
    INTEGER_BITNOT,
    INTEGER_CMP,

    // Flotantes IEEE 754 / minifloats
    FLOAT_ADD_IEEE,
    FLOAT_SUB_IEEE,
    FLOAT_MUL_IEEE,
    FLOAT_DIV_IEEE,
    FLOAT_NEG_IEEE,
    FLOAT_CMP_IEEE,
    FLOAT_TO_INT_SAT,
    INT_TO_FLOAT,
    FLOAT_TO_FLOAT,

    // Booleanos y cadenas
    BOOL_NOT,
    BOOL_AND,
    BOOL_OR,
    BOOL_EQ,
    BOOL_NE,
    STR_EQ,
    STR_CONCAT,
    FMT_TO_STR,

    // Memoria y borrowing explícito
    STACK_ALLOC,
    LOAD,
    STORE,
    FIELD_ADDR,
    INDEX_CHECKED_ADDR,
    MEMORY_ALLOC,
    MEMORY_FREE,
    BORROW_SHARED,
    BORROW_MUTABLE,

    // Llamadas y consola
    CALL,
    EXTERN_CALL,
    CONSOLE_OUT,
    CONSOLE_RAW,
    CONSOLE_ERR,
    CONSOLE_INPUT,
    CONSOLE_READKEY,

    // Estructuras, enums, Result, Vec
    MAKE_STRUCT,
    MAKE_ENUM,
    ENUM_TAG,
    ENUM_PAYLOAD,
    MAKE_OK,
    MAKE_ERR,
    IS_OK,
    UNWRAP_OK,
    UNWRAP_ERR,
    VEC_NEW,
    VEC_PUSH,
    VEC_GET,
    VEC_LEN,
    VEC_FREE,

    // Concurrencia
    SPAWN_TASK,
    TASK_JOIN,
    MUTEX_NEW,
    MUTEX_LOCK,
    MUTEX_UNLOCK,
    MUTEX_FREE,
    CHANNEL_NEW,
    CHANNEL_SEND,
    CHANNEL_RECV,
    CHANNEL_FREE,

    // Operaciones aritméticas seguras (safe.*)
    SAFE_ADD,
    SAFE_SUB,
    SAFE_MUL,
    SAFE_DIV,
    SAFE_REM,
    SAFE_CAST,

    // Control de flujo
    BR,
    COND_BR,
    RET
};

enum class CmpPred { Eq, Ne, Lt, Le, Gt, Ge };

struct IrInstruction {
    uint32_t dest = 0; // 0 = sin destino (void)
    IrOp op = IrOp::RET;
    IrTypePtr type{};
    std::vector<uint32_t> args{};

    int64_t int_val = 0;
    std::string raw_num{}; // Para enteros grandes >64 bits
    double float_val = 0.0;
    bool bool_val = false;
    uint32_t char_val = 0;
    std::string str_val{};
    CmpPred cmp_pred = CmpPred::Eq;

    uint32_t target_block = 0;
    uint32_t false_block = 0;
    uint32_t variant_idx = 0;
};

struct IrBasicBlock {
    uint32_t id = 0;
    std::string label;
    std::vector<IrInstruction> insts;
};

struct IrParam {
    std::string name;
    IrTypePtr type;
    uint32_t vreg = 0;
};

struct IrFunction {
    std::string name;
    bool is_pub = false;
    bool is_extern = false;
    std::string extern_abi;
    IrTypePtr return_type;
    std::vector<IrParam> params;
    std::vector<IrBasicBlock> blocks;
    uint32_t next_vreg = 1;
};

struct IrStructDef {
    std::string name;
    std::vector<std::pair<std::string, IrTypePtr>> fields;
};

struct IrEnumDef {
    std::string name;
    struct Variant {
        std::string name;
        std::vector<IrTypePtr> payload;
    };
    std::vector<Variant> variants;
};

struct IrGlobalConst {
    std::string name;
    bool is_pub = false;
    IrTypePtr type;
    int64_t int_val = 0;
    double float_val = 0.0;
    bool bool_val = false;
    std::string str_val;
    bool is_float = false;
    bool is_bool = false;
    bool is_str = false;
};

struct IrModule {
    std::vector<IrStructDef> structs;
    std::vector<IrEnumDef> enums;
    std::vector<IrGlobalConst> globals;
    std::vector<IrFunction> functions;
};

const char* ir_op_name(IrOp op);
void print_ir(const IrModule& mod, std::ostream& os);

} // namespace axiovar::ir
