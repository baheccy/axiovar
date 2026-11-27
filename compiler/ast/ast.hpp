#pragma once

#include "source/source_manager.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace axiovar {

enum class OpForm {
    Symbolic, // !, &&, ||, ==, !=
    Upper,    // NOT, AND, OR, IS, DIFFERENT
    Lower     // not, and, or, is, different
};

enum class Mutability {
    Immutable,
    Mut,
    Const
};

enum class SignedModifier {
    None,
    Signed,
    Unsigned
};

struct TypeNode;
struct Expr;
struct Stmt;
struct BlockStmt;
struct Pattern;
struct Item;
struct FnDecl;

using TypePtr = std::unique_ptr<TypeNode>;
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;
using BlockStmtPtr = std::unique_ptr<BlockStmt>;
using PatternPtr = std::unique_ptr<Pattern>;
using ItemPtr = std::unique_ptr<Item>;
using FnDeclPtr = std::unique_ptr<FnDecl>;

struct TypeNode {
    enum class Kind {
        Primitive,
        Ref,
        Ptr,
        Named
    };

    Kind kind = Kind::Primitive;
    SignedModifier signed_mod = SignedModifier::None;
    std::string name;
    bool is_mut_ref = false;
    TypePtr inner;
    std::vector<TypePtr> type_args;
    // Para cada dimensión de arreglo: nullptr => [], expr => [expr]
    std::vector<ExprPtr> array_dims;
    SourceSpan span;
};

struct Expr {
    virtual ~Expr() = default;
    SourceSpan span;
};

struct IntLitExpr : Expr {
    std::string raw;
};

struct FloatLitExpr : Expr {
    std::string raw;
};

struct StringLitExpr : Expr {
    std::string raw;
    std::string decoded;
};

struct CharLitExpr : Expr {
    uint32_t codepoint = 0;
    std::string decoded;
};

struct BoolLitExpr : Expr {
    bool value = false;
};

struct NullLitExpr : Expr {};

struct IdentExpr : Expr {
    std::string name;
};

struct StructLitExpr : Expr {
    std::string type_name;
    std::vector<std::pair<std::string, ExprPtr>> fields;
};

struct ArrayLitExpr : Expr {
    std::vector<ExprPtr> elements;
};

struct GroupingExpr : Expr {
    ExprPtr inner;
};

struct AllocExpr : Expr {
    TypePtr alloc_type;
    ExprPtr count;
};

struct SpawnExpr : Expr {
    BlockStmtPtr body;
};

enum class UnaryOp {
    Not,
    Neg,
    BitNot,
    Deref,
    AddrOf,
    AddrOfMut
};

struct UnaryExpr : Expr {
    UnaryOp op = UnaryOp::Not;
    OpForm form = OpForm::Symbolic;
    ExprPtr operand;
};

enum class BinaryOp {
    Mul, Div, Mod,
    Add, Sub,
    Shl, Shr,
    BitAnd, BitXor, BitOr,
    Lt, Le, Gt, Ge,
    Eq, Ne,
    And, Or
};

struct BinaryExpr : Expr {
    BinaryOp op = BinaryOp::Add;
    OpForm form = OpForm::Symbolic;
    ExprPtr left;
    ExprPtr right;
};

struct CastExpr : Expr {
    ExprPtr expr;
    TypePtr target_type;
};

struct CallExpr : Expr {
    ExprPtr callee;
    std::vector<ExprPtr> args;
};

struct IndexExpr : Expr {
    ExprPtr object;
    ExprPtr index;
};

struct FieldExpr : Expr {
    ExprPtr object;
    std::string field;
};

struct TryExpr : Expr {
    ExprPtr operand;
};

struct Pattern {
    virtual ~Pattern() = default;
    SourceSpan span;
};

struct WildcardPattern : Pattern {};

struct LiteralPattern : Pattern {
    ExprPtr value;
    ExprPtr range_end; // opcional: literal .. literal
};

struct VariantPattern : Pattern {
    std::string name;
    std::vector<std::string> bindings;
};

struct Stmt {
    virtual ~Stmt() = default;
    SourceSpan span;
};

struct BlockStmt : Stmt {
    std::vector<StmtPtr> stmts;
};

struct VarDeclStmt : Stmt {
    Mutability mutability = Mutability::Immutable;
    TypePtr declared_type; // nullptr cuando se usa :=
    std::string name;
    ExprPtr init; // puede ser nullptr solo si mutability == Mut
};

enum class AssignOp {
    Assign,
    AddAssign,
    SubAssign,
    MulAssign,
    DivAssign,
    ModAssign
};

struct AssignStmt : Stmt {
    ExprPtr target;
    AssignOp op = AssignOp::Assign;
    ExprPtr value;
};

struct ReturnStmt : Stmt {
    ExprPtr value;
};

struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};

struct DeferStmt : Stmt {
    StmtPtr stmt;
};

struct ExprStmt : Stmt {
    ExprPtr expr;
};

struct IfStmt : Stmt {
    struct Branch {
        ExprPtr cond;
        StmtPtr body;
    };
    std::vector<Branch> branches;
    StmtPtr else_body;
};

struct WhileStmt : Stmt {
    ExprPtr cond;
    BlockStmtPtr body;
};

struct ForStmt : Stmt {
    TypePtr var_type;
    std::string var_name;
    ExprPtr start;
    ExprPtr end;
    bool inclusive = false;
    BlockStmtPtr body;
};

struct LoopStmt : Stmt {
    BlockStmtPtr body;
};

struct SwitchArm {
    std::vector<PatternPtr> patterns;
    StmtPtr body;
    SourceSpan span;
};

struct SwitchStmt : Stmt {
    ExprPtr subject;
    std::vector<SwitchArm> arms;
};

struct GenericParam {
    std::string name;
    std::vector<std::string> bounds;
    SourceSpan span;
};

struct Param {
    bool is_self = false;
    bool is_mut = false;
    TypePtr type;
    std::string name;
    ExprPtr default_value;
    SourceSpan span;
};

struct Item {
    virtual ~Item() = default;
    bool is_pub = false;
    SourceSpan span;
};

struct ImportItem : Item {
    std::vector<std::string> path;
};

struct ConstItem : Item {
    TypePtr type;
    std::string name;
    ExprPtr value;
};

struct FnDecl : Item {
    bool is_extern = false;
    std::string extern_abi;
    TypePtr return_type;
    std::string name;
    std::vector<GenericParam> generics;
    std::vector<Param> params;
    BlockStmtPtr body; // nullptr en trait o extern "C"
};

struct StructField {
    TypePtr type;
    std::string name;
    SourceSpan span;
};

struct StructItem : Item {
    std::string name;
    std::vector<GenericParam> generics;
    std::vector<StructField> fields;
};

struct EnumVariant {
    std::string name;
    std::vector<TypePtr> payload_types;
    SourceSpan span;
};

struct EnumItem : Item {
    std::string name;
    std::vector<GenericParam> generics;
    std::vector<EnumVariant> variants;
};

struct TraitItem : Item {
    std::string name;
    std::vector<FnDeclPtr> methods;
};

struct ImplItem : Item {
    std::string first_ident;
    std::optional<std::string> for_ident;
    std::vector<FnDeclPtr> methods;
};

struct Program {
    std::vector<ItemPtr> items;
};

} // namespace axiovar
