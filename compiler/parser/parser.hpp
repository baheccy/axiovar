#pragma once

#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"
#include "lexer/token.hpp"

#include <vector>

namespace axiovar {

class Parser {
public:
    Parser(std::vector<Token> tokens, DiagnosticEngine& diags);

    Program parse_program();

private:
    std::vector<Token> tokens_;
    DiagnosticEngine& diags_;
    size_t pos_ = 0;

    const Token& peek(size_t ahead = 0) const;
    const Token& previous() const;
    bool at_end() const;
    bool check(TokenKind kind) const;
    bool match(TokenKind kind);
    const Token& advance();
    bool expect(TokenKind kind, const std::string& message);

    void skip_terms();
    bool consume_term_or_block_end();
    void synchronize_item();
    void synchronize_stmt();

    // Lookahead helpers
    bool looks_like_typed_decl() const;
    bool looks_like_struct_lit() const;

    // Top-level items
    ItemPtr parse_item();
    ItemPtr parse_import();
    ItemPtr parse_extern_fn();
    ItemPtr parse_const(bool is_pub);
    FnDeclPtr parse_fn_decl(bool is_pub, bool require_body, bool is_extern = false, std::string extern_abi = {});
    ItemPtr parse_struct(bool is_pub);
    ItemPtr parse_enum(bool is_pub);
    ItemPtr parse_trait(bool is_pub);
    ItemPtr parse_impl(bool is_pub);

    std::vector<GenericParam> parse_generics();
    std::vector<Param> parse_params();

    // Types
    TypePtr parse_type();
    TypePtr parse_base_type();

    // Statements
    BlockStmtPtr parse_block();
    StmtPtr parse_stmt();
    StmtPtr parse_simple_stmt();
    StmtPtr parse_decl();
    StmtPtr parse_cuerpo();
    StmtPtr parse_if();
    StmtPtr parse_while();
    StmtPtr parse_for();
    StmtPtr parse_loop();
    StmtPtr parse_switch();
    PatternPtr parse_pattern();

    // Expressions (Pratt parsing)
    ExprPtr parse_expr(bool allow_struct_lit = true);
    ExprPtr parse_binary(int min_prec, bool allow_struct_lit);
    ExprPtr parse_unary(bool allow_struct_lit);
    ExprPtr parse_postfix(bool allow_struct_lit);
    ExprPtr parse_primary(bool allow_struct_lit);
    ExprPtr parse_literal();

    static int binary_precedence(TokenKind kind);
    static bool is_literal_start(TokenKind kind);
};

} // namespace axiovar
