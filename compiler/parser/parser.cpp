#include "parser/parser.hpp"

#include <cctype>

namespace axiovar {

Parser::Parser(std::vector<Token> tokens, DiagnosticEngine& diags)
    : tokens_(std::move(tokens)), diags_(diags) {
    if (tokens_.empty()) {
        tokens_.push_back(Token{TokenKind::Eof, "", "", 0, SourceSpan{}});
    }
}

const Token& Parser::peek(size_t ahead) const {
    size_t idx = pos_ + ahead;
    if (idx >= tokens_.size()) return tokens_.back();
    return tokens_[idx];
}

const Token& Parser::previous() const {
    if (pos_ == 0) return tokens_[0];
    return tokens_[pos_ - 1];
}

bool Parser::at_end() const {
    return peek().kind == TokenKind::Eof;
}

bool Parser::check(TokenKind kind) const {
    return peek().kind == kind;
}

bool Parser::match(TokenKind kind) {
    if (check(kind)) {
        advance();
        return true;
    }
    return false;
}

const Token& Parser::advance() {
    if (!at_end()) ++pos_;
    return previous();
}

bool Parser::expect(TokenKind kind, const std::string& message) {
    if (check(kind)) {
        advance();
        return true;
    }
    diags_.error("P001", message + " (se encontró '" + peek().lexeme + "')", peek().span);
    return false;
}

void Parser::skip_terms() {
    while (peek().is_term()) {
        advance();
    }
}

bool Parser::consume_term_or_block_end() {
    if (peek().is_term()) {
        skip_terms();
        return true;
    }
    if (check(TokenKind::RBrace) || at_end()) {
        return true;
    }
    diags_.error("P002",
                 "Se esperaba fin de sentencia (salto de línea o ';') después de '" + previous().lexeme + "'",
                 peek().span);
    return false;
}

void Parser::synchronize_item() {
    while (!at_end()) {
        if (previous().is_term() || previous().kind == TokenKind::RBrace) {
            switch (peek().kind) {
                case TokenKind::KwPub:
                case TokenKind::KwFn:
                case TokenKind::KwStruct:
                case TokenKind::KwEnum:
                case TokenKind::KwTrait:
                case TokenKind::KwImpl:
                case TokenKind::KwConst:
                case TokenKind::KwExtern:
                case TokenKind::KwImport:
                    return;
                default:
                    break;
            }
        }
        advance();
    }
}

void Parser::synchronize_stmt() {
    while (!at_end()) {
        if (previous().is_term()) return;
        if (check(TokenKind::RBrace)) return;
        switch (peek().kind) {
            case TokenKind::KwIf:
            case TokenKind::KwWhile:
            case TokenKind::KwFor:
            case TokenKind::KwLoop:
            case TokenKind::KwSwitch:
            case TokenKind::KwReturn:
            case TokenKind::KwDefer:
            case TokenKind::KwMut:
            case TokenKind::KwConst:
                return;
            default:
                break;
        }
        advance();
    }
}

bool Parser::looks_like_typed_decl() const {
    size_t idx = pos_;
    auto at = [&](size_t i) -> const Token& {
        if (i >= tokens_.size()) return tokens_.back();
        return tokens_[i];
    };

    if (at(idx).kind == TokenKind::KwSigned || at(idx).kind == TokenKind::KwUnsigned) {
        ++idx;
    }

    auto skip_base = [&](auto& self, size_t& i) -> bool {
        TokenKind k = at(i).kind;
        if (k == TokenKind::PrimitiveType) {
            ++i;
            return true;
        }
        if (k == TokenKind::Amp) {
            ++i;
            if (at(i).kind == TokenKind::KwMut) ++i;
            return self(self, i);
        }
        if (k == TokenKind::KwPtr) {
            ++i;
            if (at(i).kind != TokenKind::Lt) return false;
            int depth = 0;
            while (at(i).kind != TokenKind::Eof) {
                if (at(i).kind == TokenKind::Lt) ++depth;
                else if (at(i).kind == TokenKind::Gt) {
                    --depth;
                    if (depth == 0) { ++i; return true; }
                } else if (at(i).is_term() || at(i).kind == TokenKind::Semicolon) {
                    return false;
                }
                ++i;
            }
            return false;
        }
        if (k == TokenKind::Ident) {
            ++i;
            if (at(i).kind == TokenKind::Lt) {
                int depth = 0;
                while (at(i).kind != TokenKind::Eof) {
                    TokenKind tk = at(i).kind;
                    if (tk == TokenKind::Lt) ++depth;
                    else if (tk == TokenKind::Gt) {
                        --depth;
                        if (depth == 0) { ++i; break; }
                    } else if (tk != TokenKind::Ident && tk != TokenKind::PrimitiveType &&
                               tk != TokenKind::Comma && tk != TokenKind::Amp &&
                               tk != TokenKind::KwMut && tk != TokenKind::KwPtr &&
                               tk != TokenKind::KwSigned && tk != TokenKind::KwUnsigned &&
                               tk != TokenKind::LBracket && tk != TokenKind::RBracket &&
                               tk != TokenKind::IntLit) {
                        return false;
                    }
                    ++i;
                }
                if (depth != 0) return false;
            }
            return true;
        }
        return false;
    };

    if (!skip_base(skip_base, idx)) return false;

    while (at(idx).kind == TokenKind::LBracket) {
        int depth = 0;
        while (at(idx).kind != TokenKind::Eof) {
            if (at(idx).kind == TokenKind::LBracket) ++depth;
            else if (at(idx).kind == TokenKind::RBracket) {
                --depth;
                if (depth == 0) { ++idx; break; }
            }
            ++idx;
        }
        if (depth != 0) return false;
    }

    return at(idx).kind == TokenKind::Colon && at(idx + 1).kind == TokenKind::Ident;
}

bool Parser::looks_like_struct_lit() const {
    if (peek(0).kind != TokenKind::Ident || peek(1).kind != TokenKind::LBrace) {
        return false;
    }
    const std::string& name = peek(0).lexeme;
    if (name.empty() || !std::isupper(static_cast<unsigned char>(name[0]))) {
        return false;
    }
    // Saltar posible Newline dentro de '{'
    size_t k = 2;
    while (peek(k).kind == TokenKind::Newline) ++k;
    return peek(k).kind == TokenKind::Ident && peek(k + 1).kind == TokenKind::Eq;
}

Program Parser::parse_program() {
    Program prog;
    skip_terms();
    while (!at_end()) {
        size_t before = pos_;
        ItemPtr item = parse_item();
        if (item) {
            prog.items.push_back(std::move(item));
        } else {
            synchronize_item();
            if (pos_ == before && !at_end()) advance();
        }
        skip_terms();
    }
    return prog;
}

ItemPtr Parser::parse_item() {
    bool is_pub = match(TokenKind::KwPub);

    if (check(TokenKind::KwImport)) {
        if (is_pub) {
            diags_.error("P003", "'import' no admite el modificador 'pub'", previous().span);
        }
        return parse_import();
    }
    if (check(TokenKind::KwExtern)) {
        if (is_pub) {
            diags_.error("P004", "'extern' no admite el modificador 'pub' en la gramática v0.3", previous().span);
        }
        return parse_extern_fn();
    }
    if (check(TokenKind::KwConst)) {
        return parse_const(is_pub);
    }
    if (check(TokenKind::KwFn)) {
        return parse_fn_decl(is_pub, true);
    }
    if (check(TokenKind::KwStruct)) {
        return parse_struct(is_pub);
    }
    if (check(TokenKind::KwEnum)) {
        return parse_enum(is_pub);
    }
    if (check(TokenKind::KwTrait)) {
        return parse_trait(is_pub);
    }
    if (check(TokenKind::KwImpl)) {
        return parse_impl(is_pub);
    }

    diags_.error("P005", "Se esperaba declaración de nivel superior (fn, struct, enum, trait, impl, const, extern o import)", peek().span);
    return nullptr;
}

ItemPtr Parser::parse_import() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwImport, "Se esperaba 'import'");
    auto item = std::make_unique<ImportItem>();
    if (!check(TokenKind::Ident)) {
        diags_.error("P006", "Se esperaba nombre de módulo después de 'import'", peek().span);
        return nullptr;
    }
    item->path.push_back(advance().lexeme);
    while (match(TokenKind::Dot)) {
        if (!check(TokenKind::Ident)) {
            diags_.error("P007", "Se esperaba identificador de submódulo después de '.'", peek().span);
            return nullptr;
        }
        item->path.push_back(advance().lexeme);
    }
    item->span = SourceSpan::merge(start, previous().span);
    consume_term_or_block_end();
    return item;
}

ItemPtr Parser::parse_extern_fn() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwExtern, "Se esperaba 'extern'");
    if (!check(TokenKind::StringLit)) {
        diags_.error("P008", "Se esperaba cadena ABI (p. ej. \"C\") después de 'extern'", peek().span);
        return nullptr;
    }
    std::string abi = advance().decoded;
    auto fn = parse_fn_decl(false, false, true, std::move(abi));
    if (fn) {
        fn->span = SourceSpan::merge(start, fn->span);
    }
    return fn;
}

ItemPtr Parser::parse_const(bool is_pub) {
    SourceSpan start = peek().span;
    expect(TokenKind::KwConst, "Se esperaba 'const'");
    TypePtr type = parse_type();
    if (!type) return nullptr;
    if (!expect(TokenKind::Colon, "Se esperaba ':' en declaración de constante (tipo:NOMBRE)")) return nullptr;
    if (!check(TokenKind::Ident)) {
        diags_.error("P009", "Se esperaba nombre de constante después de ':'", peek().span);
        return nullptr;
    }
    std::string name = advance().lexeme;
    if (!expect(TokenKind::Eq, "Se esperaba '=' en declaración de constante")) return nullptr;
    ExprPtr val = parse_expr();
    if (!val) return nullptr;

    auto c = std::make_unique<ConstItem>();
    c->is_pub = is_pub;
    c->type = std::move(type);
    c->name = std::move(name);
    c->value = std::move(val);
    c->span = SourceSpan::merge(start, previous().span);
    consume_term_or_block_end();
    return c;
}

std::vector<GenericParam> Parser::parse_generics() {
    std::vector<GenericParam> result;
    if (!match(TokenKind::Lt)) return result;

    do {
        if (!check(TokenKind::Ident)) {
            diags_.error("P010", "Se esperaba parámetro genérico", peek().span);
            break;
        }
        GenericParam gp;
        gp.span = peek().span;
        gp.name = advance().lexeme;
        if (match(TokenKind::Colon)) {
            do {
                if (!check(TokenKind::Ident)) {
                    diags_.error("P011", "Se esperaba nombre de trait en restricción genérica", peek().span);
                    break;
                }
                gp.bounds.push_back(advance().lexeme);
            } while (match(TokenKind::Plus));
        }
        gp.span = SourceSpan::merge(gp.span, previous().span);
        result.push_back(std::move(gp));
    } while (match(TokenKind::Comma));

    expect(TokenKind::Gt, "Se esperaba '>' al cerrar parámetros genéricos");
    return result;
}

std::vector<Param> Parser::parse_params() {
    std::vector<Param> params;
    if (check(TokenKind::RParen)) return params;

    do {
        Param p;
        p.span = peek().span;
        if (match(TokenKind::Amp)) {
            p.is_mut = match(TokenKind::KwMut);
            if (match(TokenKind::KwSelf)) {
                p.is_self = true;
                p.name = "self";
                p.span = SourceSpan::merge(p.span, previous().span);
                params.push_back(std::move(p));
                continue;
            }
            // No era &self: retroceder 1 o 2 tokens para parsear tipo referencia normal
            --pos_;
            if (p.is_mut) {
                --pos_;
                p.is_mut = false;
            }
        }

        p.is_mut = match(TokenKind::KwMut);
        p.type = parse_type();
        if (!p.type) break;
        if (!expect(TokenKind::Colon, "Se esperaba ':' entre tipo y nombre del parámetro")) break;
        if (!check(TokenKind::Ident)) {
            diags_.error("P012", "Se esperaba nombre de parámetro", peek().span);
            break;
        }
        p.name = advance().lexeme;
        if (match(TokenKind::Eq)) {
            p.default_value = parse_expr();
        }
        p.span = SourceSpan::merge(p.span, previous().span);
        params.push_back(std::move(p));
    } while (match(TokenKind::Comma));

    return params;
}

FnDeclPtr Parser::parse_fn_decl(bool is_pub, bool require_body, bool is_extern, std::string extern_abi) {
    SourceSpan start = peek().span;
    if (!expect(TokenKind::KwFn, "Se esperaba 'fn'")) return nullptr;

    TypePtr ret_type = parse_type();
    if (!ret_type) return nullptr;

    if (!expect(TokenKind::Colon, "Se esperaba ':' entre tipo de retorno y nombre de función")) return nullptr;
    if (!check(TokenKind::Ident)) {
        diags_.error("P013", "Se esperaba nombre de función después de ':'", peek().span);
        return nullptr;
    }
    std::string name = advance().lexeme;

    auto generics = parse_generics();
    if (!expect(TokenKind::LParen, "Se esperaba '(' después del nombre de función")) return nullptr;
    auto params = parse_params();
    if (!expect(TokenKind::RParen, "Se esperaba ')' después de los parámetros")) return nullptr;

    auto fn = std::make_unique<FnDecl>();
    fn->is_pub = is_pub;
    fn->is_extern = is_extern;
    fn->extern_abi = std::move(extern_abi);
    fn->return_type = std::move(ret_type);
    fn->name = std::move(name);
    fn->generics = std::move(generics);
    fn->params = std::move(params);

    if (require_body) {
        fn->body = parse_block();
        if (!fn->body) return nullptr;
    } else {
        consume_term_or_block_end();
    }

    fn->span = SourceSpan::merge(start, previous().span);
    return fn;
}

ItemPtr Parser::parse_struct(bool is_pub) {
    SourceSpan start = peek().span;
    expect(TokenKind::KwStruct, "Se esperaba 'struct'");
    if (!check(TokenKind::Ident)) {
        diags_.error("P014", "Se esperaba nombre de struct", peek().span);
        return nullptr;
    }
    auto st = std::make_unique<StructItem>();
    st->is_pub = is_pub;
    st->name = advance().lexeme;
    st->generics = parse_generics();

    if (!expect(TokenKind::LBrace, "Se esperaba '{' en declaración de struct")) return nullptr;
    skip_terms();

    do {
        skip_terms();
        StructField field;
        field.span = peek().span;
        field.type = parse_type();
        if (!field.type) return nullptr;
        if (!expect(TokenKind::Colon, "Se esperaba ':' en campo de struct (tipo:nombre)")) return nullptr;
        if (!check(TokenKind::Ident)) {
            diags_.error("P015", "Se esperaba nombre de campo en struct", peek().span);
            return nullptr;
        }
        field.name = advance().lexeme;
        field.span = SourceSpan::merge(field.span, previous().span);
        st->fields.push_back(std::move(field));
    } while (match(TokenKind::Comma));

    skip_terms();
    expect(TokenKind::RBrace, "Se esperaba '}' al finalizar struct");
    st->span = SourceSpan::merge(start, previous().span);
    return st;
}

ItemPtr Parser::parse_enum(bool is_pub) {
    SourceSpan start = peek().span;
    expect(TokenKind::KwEnum, "Se esperaba 'enum'");
    if (!check(TokenKind::Ident)) {
        diags_.error("P016", "Se esperaba nombre de enum", peek().span);
        return nullptr;
    }
    auto en = std::make_unique<EnumItem>();
    en->is_pub = is_pub;
    en->name = advance().lexeme;
    en->generics = parse_generics();

    if (!expect(TokenKind::LBrace, "Se esperaba '{' en declaración de enum")) return nullptr;
    skip_terms();

    do {
        skip_terms();
        if (!check(TokenKind::Ident)) {
            diags_.error("P017", "Se esperaba nombre de variante en enum", peek().span);
            return nullptr;
        }
        EnumVariant var;
        var.span = peek().span;
        var.name = advance().lexeme;
        if (match(TokenKind::LParen)) {
            do {
                TypePtr pt = parse_type();
                if (!pt) return nullptr;
                var.payload_types.push_back(std::move(pt));
            } while (match(TokenKind::Comma));
            expect(TokenKind::RParen, "Se esperaba ')' después de tipos de variante");
        }
        var.span = SourceSpan::merge(var.span, previous().span);
        en->variants.push_back(std::move(var));
    } while (match(TokenKind::Comma));

    skip_terms();
    expect(TokenKind::RBrace, "Se esperaba '}' al finalizar enum");
    en->span = SourceSpan::merge(start, previous().span);
    return en;
}

ItemPtr Parser::parse_trait(bool is_pub) {
    SourceSpan start = peek().span;
    expect(TokenKind::KwTrait, "Se esperaba 'trait'");
    if (!check(TokenKind::Ident)) {
        diags_.error("P018", "Se esperaba nombre de trait", peek().span);
        return nullptr;
    }
    auto tr = std::make_unique<TraitItem>();
    tr->is_pub = is_pub;
    tr->name = advance().lexeme;

    if (!expect(TokenKind::LBrace, "Se esperaba '{' en declaración de trait")) return nullptr;
    skip_terms();
    while (!check(TokenKind::RBrace) && !at_end()) {
        auto m = parse_fn_decl(false, false);
        if (!m) {
            synchronize_stmt();
            if (!check(TokenKind::RBrace) && !at_end()) advance();
        } else {
            tr->methods.push_back(std::move(m));
        }
        skip_terms();
    }
    expect(TokenKind::RBrace, "Se esperaba '}' al finalizar trait");
    tr->span = SourceSpan::merge(start, previous().span);
    return tr;
}

ItemPtr Parser::parse_impl(bool is_pub) {
    SourceSpan start = peek().span;
    expect(TokenKind::KwImpl, "Se esperaba 'impl'");
    if (!check(TokenKind::Ident)) {
        diags_.error("P019", "Se esperaba identificador después de 'impl'", peek().span);
        return nullptr;
    }
    auto im = std::make_unique<ImplItem>();
    im->is_pub = is_pub;
    im->first_ident = advance().lexeme;
    if (match(TokenKind::KwFor)) {
        if (!check(TokenKind::Ident)) {
            diags_.error("P020", "Se esperaba nombre de tipo después de 'for' en impl", peek().span);
            return nullptr;
        }
        im->for_ident = advance().lexeme;
    }

    if (!expect(TokenKind::LBrace, "Se esperaba '{' en bloque impl")) return nullptr;
    skip_terms();
    while (!check(TokenKind::RBrace) && !at_end()) {
        bool m_pub = match(TokenKind::KwPub);
        auto m = parse_fn_decl(m_pub, true);
        if (!m) {
            synchronize_stmt();
            if (!check(TokenKind::RBrace) && !at_end()) advance();
        } else {
            im->methods.push_back(std::move(m));
        }
        skip_terms();
    }
    expect(TokenKind::RBrace, "Se esperaba '}' al finalizar impl");
    im->span = SourceSpan::merge(start, previous().span);
    return im;
}

TypePtr Parser::parse_type() {
    SourceSpan start = peek().span;
    SignedModifier sm = SignedModifier::None;
    if (match(TokenKind::KwSigned)) sm = SignedModifier::Signed;
    else if (match(TokenKind::KwUnsigned)) sm = SignedModifier::Unsigned;

    TypePtr base = parse_base_type();
    if (!base) return nullptr;
    base->signed_mod = sm;

    while (match(TokenKind::LBracket)) {
        if (check(TokenKind::RBracket)) {
            advance();
            base->array_dims.push_back(nullptr);
        } else {
            ExprPtr dim = parse_expr();
            expect(TokenKind::RBracket, "Se esperaba ']' en dimensión de arreglo");
            base->array_dims.push_back(std::move(dim));
        }
    }

    base->span = SourceSpan::merge(start, previous().span);
    return base;
}

TypePtr Parser::parse_base_type() {
    SourceSpan start = peek().span;

    if (check(TokenKind::PrimitiveType)) {
        auto t = std::make_unique<TypeNode>();
        t->kind = TypeNode::Kind::Primitive;
        t->name = advance().lexeme;
        t->span = start;
        return t;
    }

    if (match(TokenKind::Amp)) {
        auto t = std::make_unique<TypeNode>();
        t->kind = TypeNode::Kind::Ref;
        t->is_mut_ref = match(TokenKind::KwMut);
        t->inner = parse_base_type();
        if (!t->inner) return nullptr;
        t->span = SourceSpan::merge(start, previous().span);
        return t;
    }

    if (match(TokenKind::KwPtr)) {
        if (!expect(TokenKind::Lt, "Se esperaba '<' después de 'ptr'")) return nullptr;
        auto t = std::make_unique<TypeNode>();
        t->kind = TypeNode::Kind::Ptr;
        t->inner = parse_type();
        if (!t->inner) return nullptr;
        expect(TokenKind::Gt, "Se esperaba '>' después de tipo de puntero");
        t->span = SourceSpan::merge(start, previous().span);
        return t;
    }

    if (check(TokenKind::Ident)) {
        auto t = std::make_unique<TypeNode>();
        t->kind = TypeNode::Kind::Named;
        t->name = advance().lexeme;
        if (match(TokenKind::Lt)) {
            do {
                TypePtr arg = parse_type();
                if (!arg) return nullptr;
                t->type_args.push_back(std::move(arg));
            } while (match(TokenKind::Comma));
            expect(TokenKind::Gt, "Se esperaba '>' al cerrar argumentos de tipo");
        }
        t->span = SourceSpan::merge(start, previous().span);
        return t;
    }

    diags_.error("P021", "Se esperaba un tipo válido (se encontró '" + peek().lexeme + "')", peek().span);
    return nullptr;
}

BlockStmtPtr Parser::parse_block() {
    SourceSpan start = peek().span;
    if (!expect(TokenKind::LBrace, "Se esperaba '{' al iniciar bloque")) return nullptr;

    auto blk = std::make_unique<BlockStmt>();
    skip_terms();
    while (!check(TokenKind::RBrace) && !at_end()) {
        size_t before = pos_;
        StmtPtr s = parse_stmt();
        if (s) {
            blk->stmts.push_back(std::move(s));
        } else {
            synchronize_stmt();
            if (pos_ == before && !check(TokenKind::RBrace) && !at_end()) advance();
        }
        skip_terms();
    }
    expect(TokenKind::RBrace, "Se esperaba '}' al cerrar bloque");
    blk->span = SourceSpan::merge(start, previous().span);
    return blk;
}

StmtPtr Parser::parse_stmt() {
    if (check(TokenKind::LBrace)) return parse_block();
    if (check(TokenKind::KwIf)) return parse_if();
    if (check(TokenKind::KwWhile)) return parse_while();
    if (check(TokenKind::KwFor)) return parse_for();
    if (check(TokenKind::KwLoop)) return parse_loop();
    if (check(TokenKind::KwSwitch)) return parse_switch();

    StmtPtr s = parse_simple_stmt();
    if (!s) return nullptr;
    consume_term_or_block_end();
    return s;
}

StmtPtr Parser::parse_simple_stmt() {
    SourceSpan start = peek().span;

    if (check(TokenKind::KwMut) || check(TokenKind::KwConst) ||
        (check(TokenKind::Ident) && peek(1).kind == TokenKind::ColonEq) ||
        looks_like_typed_decl()) {
        return parse_decl();
    }

    if (match(TokenKind::KwReturn)) {
        auto r = std::make_unique<ReturnStmt>();
        if (!peek().is_term() && !check(TokenKind::RBrace) && !at_end()) {
            r->value = parse_expr();
        }
        r->span = SourceSpan::merge(start, previous().span);
        return r;
    }

    if (match(TokenKind::KwBreak)) {
        auto b = std::make_unique<BreakStmt>();
        b->span = start;
        return b;
    }

    if (match(TokenKind::KwContinue)) {
        auto c = std::make_unique<ContinueStmt>();
        c->span = start;
        return c;
    }

    if (match(TokenKind::KwDefer)) {
        auto d = std::make_unique<DeferStmt>();
        d->stmt = parse_simple_stmt();
        if (!d->stmt) return nullptr;
        d->span = SourceSpan::merge(start, previous().span);
        return d;
    }

    ExprPtr lhs = parse_expr();
    if (!lhs) return nullptr;

    AssignOp aop;
    bool is_assign = true;
    if (match(TokenKind::Eq)) aop = AssignOp::Assign;
    else if (match(TokenKind::PlusEq)) aop = AssignOp::AddAssign;
    else if (match(TokenKind::MinusEq)) aop = AssignOp::SubAssign;
    else if (match(TokenKind::StarEq)) aop = AssignOp::MulAssign;
    else if (match(TokenKind::SlashEq)) aop = AssignOp::DivAssign;
    else if (match(TokenKind::PercentEq)) aop = AssignOp::ModAssign;
    else is_assign = false;

    if (is_assign) {
        ExprPtr rhs = parse_expr();
        if (!rhs) return nullptr;
        auto as = std::make_unique<AssignStmt>();
        as->target = std::move(lhs);
        as->op = aop;
        as->value = std::move(rhs);
        as->span = SourceSpan::merge(start, previous().span);
        return as;
    }

    auto es = std::make_unique<ExprStmt>();
    es->expr = std::move(lhs);
    es->span = es->expr->span;
    return es;
}

StmtPtr Parser::parse_decl() {
    SourceSpan start = peek().span;
    Mutability mut = Mutability::Immutable;
    if (match(TokenKind::KwMut)) mut = Mutability::Mut;
    else if (match(TokenKind::KwConst)) mut = Mutability::Const;

    auto decl = std::make_unique<VarDeclStmt>();
    decl->mutability = mut;

    if (check(TokenKind::Ident) && peek(1).kind == TokenKind::ColonEq) {
        if (mut == Mutability::Const) {
            diags_.error("P022", "'const' requiere anotación de tipo explícita (const tipo:NOMBRE = expr)", peek().span);
        }
        decl->name = advance().lexeme;
        advance(); // ':='
        decl->init = parse_expr();
        if (!decl->init) return nullptr;
        decl->span = SourceSpan::merge(start, previous().span);
        return decl;
    }

    decl->declared_type = parse_type();
    if (!decl->declared_type) return nullptr;
    if (!expect(TokenKind::Colon, "Se esperaba ':' entre tipo y nombre de variable")) return nullptr;
    if (!check(TokenKind::Ident)) {
        diags_.error("P023", "Se esperaba nombre de variable después de ':'", peek().span);
        return nullptr;
    }
    decl->name = advance().lexeme;

    if (match(TokenKind::Eq)) {
        decl->init = parse_expr();
        if (!decl->init) return nullptr;
    }

    decl->span = SourceSpan::merge(start, previous().span);
    return decl;
}

StmtPtr Parser::parse_cuerpo() {
    if (check(TokenKind::LBrace)) {
        return parse_block();
    }
    if (match(TokenKind::Colon)) {
        return parse_simple_stmt();
    }
    diags_.error("P024", "Se esperaba '{' o ':' seguido de sentencia en rama condicional", peek().span);
    return nullptr;
}

StmtPtr Parser::parse_if() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwIf, "Se esperaba 'if'");
    auto ifs = std::make_unique<IfStmt>();

    ExprPtr cond = parse_expr(false);
    if (!cond) return nullptr;
    StmtPtr body = parse_cuerpo();
    if (!body) return nullptr;
    ifs->branches.push_back(IfStmt::Branch{std::move(cond), std::move(body)});

    auto peek_past_newlines = [&]() -> TokenKind {
        size_t i = 0;
        while (peek(i).kind == TokenKind::Newline) ++i;
        return peek(i).kind;
    };

    while (true) {
        TokenKind next_k = peek_past_newlines();
        if (next_k == TokenKind::KwElif) {
            while (match(TokenKind::Newline)) {}
            advance(); // 'elif'
            ExprPtr econd = parse_expr(false);
            if (!econd) return nullptr;
            StmtPtr ebody = parse_cuerpo();
            if (!ebody) return nullptr;
            ifs->branches.push_back(IfStmt::Branch{std::move(econd), std::move(ebody)});
        } else if (next_k == TokenKind::KwElse) {
            while (match(TokenKind::Newline)) {}
            advance(); // 'else'
            ifs->else_body = parse_cuerpo();
            if (!ifs->else_body) return nullptr;
            break;
        } else {
            break;
        }
    }

    ifs->span = SourceSpan::merge(start, previous().span);
    return ifs;
}

StmtPtr Parser::parse_while() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwWhile, "Se esperaba 'while'");
    ExprPtr cond = parse_expr(false);
    if (!cond) return nullptr;
    BlockStmtPtr body = parse_block();
    if (!body) return nullptr;

    auto w = std::make_unique<WhileStmt>();
    w->cond = std::move(cond);
    w->body = std::move(body);
    w->span = SourceSpan::merge(start, previous().span);
    return w;
}

StmtPtr Parser::parse_for() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwFor, "Se esperaba 'for'");

    auto f = std::make_unique<ForStmt>();
    if (!(check(TokenKind::Ident) && peek(1).kind == TokenKind::KwIn)) {
        f->var_type = parse_type();
        if (!f->var_type) return nullptr;
        if (!expect(TokenKind::Colon, "Se esperaba ':' después del tipo de variable en 'for'")) return nullptr;
    }

    if (!check(TokenKind::Ident)) {
        diags_.error("P025", "Se esperaba variable de iteración en 'for'", peek().span);
        return nullptr;
    }
    f->var_name = advance().lexeme;

    if (!expect(TokenKind::KwIn, "Se esperaba 'in' en bucle 'for'")) return nullptr;

    f->start = parse_expr(false);
    if (!f->start) return nullptr;

    if (match(TokenKind::DotDotEq)) f->inclusive = true;
    else if (match(TokenKind::DotDot)) f->inclusive = false;
    else {
        diags_.error("P026", "Se esperaba operador de rango '..' o '..=' en 'for'", peek().span);
        return nullptr;
    }

    f->end = parse_expr(false);
    if (!f->end) return nullptr;

    f->body = parse_block();
    if (!f->body) return nullptr;
    f->span = SourceSpan::merge(start, previous().span);
    return f;
}

StmtPtr Parser::parse_loop() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwLoop, "Se esperaba 'loop'");
    BlockStmtPtr body = parse_block();
    if (!body) return nullptr;
    auto l = std::make_unique<LoopStmt>();
    l->body = std::move(body);
    l->span = SourceSpan::merge(start, previous().span);
    return l;
}

StmtPtr Parser::parse_switch() {
    SourceSpan start = peek().span;
    expect(TokenKind::KwSwitch, "Se esperaba 'switch'");
    ExprPtr subject = parse_expr(false);
    if (!subject) return nullptr;

    if (!expect(TokenKind::LBrace, "Se esperaba '{' en 'switch'")) return nullptr;

    auto sw = std::make_unique<SwitchStmt>();
    sw->subject = std::move(subject);

    skip_terms();
    while (!check(TokenKind::RBrace) && !at_end()) {
        SwitchArm arm;
        arm.span = peek().span;
        do {
            PatternPtr pat = parse_pattern();
            if (!pat) return nullptr;
            arm.patterns.push_back(std::move(pat));
        } while (match(TokenKind::Comma));

        if (!expect(TokenKind::FatArrow, "Se esperaba '=>' después de patrón en 'switch'")) return nullptr;

        if (check(TokenKind::LBrace)) {
            arm.body = parse_block();
        } else {
            arm.body = parse_simple_stmt();
        }
        if (!arm.body) return nullptr;

        consume_term_or_block_end();
        arm.span = SourceSpan::merge(arm.span, previous().span);
        sw->arms.push_back(std::move(arm));
        skip_terms();
    }

    expect(TokenKind::RBrace, "Se esperaba '}' al finalizar 'switch'");
    sw->span = SourceSpan::merge(start, previous().span);
    return sw;
}

bool Parser::is_literal_start(TokenKind kind) {
    return kind == TokenKind::IntLit || kind == TokenKind::FloatLit ||
           kind == TokenKind::StringLit || kind == TokenKind::CharLit ||
           kind == TokenKind::KwTrue || kind == TokenKind::KwFalse ||
           kind == TokenKind::KwNull;
}

PatternPtr Parser::parse_pattern() {
    SourceSpan start = peek().span;
    if (match(TokenKind::Underscore)) {
        auto p = std::make_unique<WildcardPattern>();
        p->span = start;
        return p;
    }

    if (is_literal_start(peek().kind)) {
        auto p = std::make_unique<LiteralPattern>();
        p->value = parse_literal();
        if (match(TokenKind::DotDot)) {
            if (!is_literal_start(peek().kind)) {
                diags_.error("P027", "Se esperaba literal después de '..' en patrón de rango", peek().span);
                return nullptr;
            }
            p->range_end = parse_literal();
        }
        p->span = SourceSpan::merge(start, previous().span);
        return p;
    }

    if (check(TokenKind::Ident)) {
        auto p = std::make_unique<VariantPattern>();
        p->name = advance().lexeme;
        if (match(TokenKind::LParen)) {
            if (!check(TokenKind::RParen)) {
                do {
                    if (!check(TokenKind::Ident)) {
                        diags_.error("P028", "Se esperaba identificador de enlace en patrón de variante", peek().span);
                        return nullptr;
                    }
                    p->bindings.push_back(advance().lexeme);
                } while (match(TokenKind::Comma));
            }
            expect(TokenKind::RParen, "Se esperaba ')' en patrón de variante");
        }
        p->span = SourceSpan::merge(start, previous().span);
        return p;
    }

    diags_.error("P029", "Patrón inválido en 'switch'", peek().span);
    return nullptr;
}

int Parser::binary_precedence(TokenKind kind) {
    // Tabla obligatoria Sección 4.10 (mayor número = mayor precedencia interna en Pratt)
    switch (kind) {
        case TokenKind::PipePipe:
        case TokenKind::KwOrUpper:
        case TokenKind::KwOrLower:
            return 1; // Nivel 13
        case TokenKind::AmpAmp:
        case TokenKind::KwAndUpper:
        case TokenKind::KwAndLower:
            return 2; // Nivel 12
        case TokenKind::EqEq:
        case TokenKind::KwIsUpper:
        case TokenKind::KwIsLower:
        case TokenKind::BangEq:
        case TokenKind::KwDifferentUpper:
        case TokenKind::KwDifferentLower:
            return 3; // Nivel 11
        case TokenKind::Lt:
        case TokenKind::LtEq:
        case TokenKind::Gt:
        case TokenKind::GtEq:
            return 4; // Nivel 10
        case TokenKind::Pipe:
            return 5; // Nivel 9
        case TokenKind::Caret:
            return 6; // Nivel 8
        case TokenKind::Amp:
            return 7; // Nivel 7
        case TokenKind::LtLt:
        case TokenKind::GtGt:
            return 8; // Nivel 6
        case TokenKind::Plus:
        case TokenKind::Minus:
            return 9; // Nivel 5
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent:
            return 10; // Nivel 4
        case TokenKind::KwAs:
            return 11; // Nivel 3
        default:
            return 0;
    }
}

ExprPtr Parser::parse_expr(bool allow_struct_lit) {
    return parse_binary(1, allow_struct_lit);
}

ExprPtr Parser::parse_binary(int min_prec, bool allow_struct_lit) {
    ExprPtr left = parse_unary(allow_struct_lit);
    if (!left) return nullptr;

    while (true) {
        TokenKind op_tok = peek().kind;
        int prec = binary_precedence(op_tok);
        if (prec < min_prec || prec == 0) break;

        advance(); // consumir operador

        if (op_tok == TokenKind::KwAs) {
            TypePtr target = parse_type();
            if (!target) return nullptr;
            auto cast = std::make_unique<CastExpr>();
            cast->span = SourceSpan::merge(left->span, target->span);
            cast->expr = std::move(left);
            cast->target_type = std::move(target);
            left = std::move(cast);
            continue;
        }

        ExprPtr right = parse_binary(prec + 1, allow_struct_lit);
        if (!right) return nullptr;

        auto bin = std::make_unique<BinaryExpr>();
        bin->span = SourceSpan::merge(left->span, right->span);
        bin->left = std::move(left);
        bin->right = std::move(right);

        switch (op_tok) {
            case TokenKind::Star: bin->op = BinaryOp::Mul; break;
            case TokenKind::Slash: bin->op = BinaryOp::Div; break;
            case TokenKind::Percent: bin->op = BinaryOp::Mod; break;
            case TokenKind::Plus: bin->op = BinaryOp::Add; break;
            case TokenKind::Minus: bin->op = BinaryOp::Sub; break;
            case TokenKind::LtLt: bin->op = BinaryOp::Shl; break;
            case TokenKind::GtGt: bin->op = BinaryOp::Shr; break;
            case TokenKind::Amp: bin->op = BinaryOp::BitAnd; break;
            case TokenKind::Caret: bin->op = BinaryOp::BitXor; break;
            case TokenKind::Pipe: bin->op = BinaryOp::BitOr; break;
            case TokenKind::Lt: bin->op = BinaryOp::Lt; break;
            case TokenKind::LtEq: bin->op = BinaryOp::Le; break;
            case TokenKind::Gt: bin->op = BinaryOp::Gt; break;
            case TokenKind::GtEq: bin->op = BinaryOp::Ge; break;
            case TokenKind::EqEq: bin->op = BinaryOp::Eq; bin->form = OpForm::Symbolic; break;
            case TokenKind::KwIsUpper: bin->op = BinaryOp::Eq; bin->form = OpForm::Upper; break;
            case TokenKind::KwIsLower: bin->op = BinaryOp::Eq; bin->form = OpForm::Lower; break;
            case TokenKind::BangEq: bin->op = BinaryOp::Ne; bin->form = OpForm::Symbolic; break;
            case TokenKind::KwDifferentUpper: bin->op = BinaryOp::Ne; bin->form = OpForm::Upper; break;
            case TokenKind::KwDifferentLower: bin->op = BinaryOp::Ne; bin->form = OpForm::Lower; break;
            case TokenKind::AmpAmp: bin->op = BinaryOp::And; bin->form = OpForm::Symbolic; break;
            case TokenKind::KwAndUpper: bin->op = BinaryOp::And; bin->form = OpForm::Upper; break;
            case TokenKind::KwAndLower: bin->op = BinaryOp::And; bin->form = OpForm::Lower; break;
            case TokenKind::PipePipe: bin->op = BinaryOp::Or; bin->form = OpForm::Symbolic; break;
            case TokenKind::KwOrUpper: bin->op = BinaryOp::Or; bin->form = OpForm::Upper; break;
            case TokenKind::KwOrLower: bin->op = BinaryOp::Or; bin->form = OpForm::Lower; break;
            default: break;
        }

        left = std::move(bin);
    }

    return left;
}

ExprPtr Parser::parse_unary(bool allow_struct_lit) {
    SourceSpan start = peek().span;
    if (match(TokenKind::Bang) || match(TokenKind::KwNotUpper) || match(TokenKind::KwNotLower)) {
        TokenKind k = previous().kind;
        auto un = std::make_unique<UnaryExpr>();
        un->op = UnaryOp::Not;
        un->form = (k == TokenKind::KwNotUpper) ? OpForm::Upper
                   : (k == TokenKind::KwNotLower ? OpForm::Lower : OpForm::Symbolic);
        un->operand = parse_unary(allow_struct_lit);
        if (!un->operand) return nullptr;
        un->span = SourceSpan::merge(start, un->operand->span);
        return un;
    }
    if (match(TokenKind::Minus)) {
        auto un = std::make_unique<UnaryExpr>();
        un->op = UnaryOp::Neg;
        un->operand = parse_unary(allow_struct_lit);
        if (!un->operand) return nullptr;
        un->span = SourceSpan::merge(start, un->operand->span);
        return un;
    }
    if (match(TokenKind::Tilde)) {
        auto un = std::make_unique<UnaryExpr>();
        un->op = UnaryOp::BitNot;
        un->operand = parse_unary(allow_struct_lit);
        if (!un->operand) return nullptr;
        un->span = SourceSpan::merge(start, un->operand->span);
        return un;
    }
    if (match(TokenKind::Star)) {
        auto un = std::make_unique<UnaryExpr>();
        un->op = UnaryOp::Deref;
        un->operand = parse_unary(allow_struct_lit);
        if (!un->operand) return nullptr;
        un->span = SourceSpan::merge(start, un->operand->span);
        return un;
    }
    if (match(TokenKind::Amp)) {
        auto un = std::make_unique<UnaryExpr>();
        un->op = match(TokenKind::KwMut) ? UnaryOp::AddrOfMut : UnaryOp::AddrOf;
        un->operand = parse_unary(allow_struct_lit);
        if (!un->operand) return nullptr;
        un->span = SourceSpan::merge(start, un->operand->span);
        return un;
    }

    return parse_postfix(allow_struct_lit);
}

ExprPtr Parser::parse_postfix(bool allow_struct_lit) {
    ExprPtr expr = parse_primary(allow_struct_lit);
    if (!expr) return nullptr;

    while (true) {
        if (match(TokenKind::LParen)) {
            auto call = std::make_unique<CallExpr>();
            call->callee = std::move(expr);
            if (!check(TokenKind::RParen)) {
                do {
                    ExprPtr arg = parse_expr(true);
                    if (!arg) return nullptr;
                    call->args.push_back(std::move(arg));
                } while (match(TokenKind::Comma));
            }
            expect(TokenKind::RParen, "Se esperaba ')' después de argumentos de llamada");
            call->span = SourceSpan::merge(call->callee->span, previous().span);
            expr = std::move(call);
        } else if (match(TokenKind::LBracket)) {
            ExprPtr idx = parse_expr(true);
            if (!idx) return nullptr;
            expect(TokenKind::RBracket, "Se esperaba ']' después de índice");
            auto ix = std::make_unique<IndexExpr>();
            ix->span = SourceSpan::merge(expr->span, previous().span);
            ix->object = std::move(expr);
            ix->index = std::move(idx);
            expr = std::move(ix);
        } else if (match(TokenKind::Dot)) {
            if (!check(TokenKind::Ident)) {
                diags_.error("P030", "Se esperaba nombre de campo o método después de '.'", peek().span);
                return nullptr;
            }
            std::string field = advance().lexeme;
            auto fe = std::make_unique<FieldExpr>();
            fe->span = SourceSpan::merge(expr->span, previous().span);
            fe->object = std::move(expr);
            fe->field = std::move(field);
            expr = std::move(fe);
        } else if (match(TokenKind::Question)) {
            auto te = std::make_unique<TryExpr>();
            te->span = SourceSpan::merge(expr->span, previous().span);
            te->operand = std::move(expr);
            expr = std::move(te);
        } else {
            break;
        }
    }

    return expr;
}

ExprPtr Parser::parse_literal() {
    SourceSpan sp = peek().span;
    if (match(TokenKind::IntLit)) {
        auto e = std::make_unique<IntLitExpr>();
        e->raw = previous().lexeme;
        e->span = sp;
        return e;
    }
    if (match(TokenKind::FloatLit)) {
        auto e = std::make_unique<FloatLitExpr>();
        e->raw = previous().lexeme;
        e->span = sp;
        return e;
    }
    if (match(TokenKind::StringLit)) {
        auto e = std::make_unique<StringLitExpr>();
        e->raw = previous().lexeme;
        e->decoded = previous().decoded;
        e->span = sp;
        return e;
    }
    if (match(TokenKind::CharLit)) {
        auto e = std::make_unique<CharLitExpr>();
        e->codepoint = previous().char_codepoint;
        e->decoded = previous().decoded;
        e->span = sp;
        return e;
    }
    if (match(TokenKind::KwTrue)) {
        auto e = std::make_unique<BoolLitExpr>();
        e->value = true;
        e->span = sp;
        return e;
    }
    if (match(TokenKind::KwFalse)) {
        auto e = std::make_unique<BoolLitExpr>();
        e->value = false;
        e->span = sp;
        return e;
    }
    if (match(TokenKind::KwNull)) {
        auto e = std::make_unique<NullLitExpr>();
        e->span = sp;
        return e;
    }
    return nullptr;
}

ExprPtr Parser::parse_primary(bool allow_struct_lit) {
    SourceSpan start = peek().span;

    if (is_literal_start(peek().kind)) {
        return parse_literal();
    }

    if (allow_struct_lit && looks_like_struct_lit()) {
        auto sl = std::make_unique<StructLitExpr>();
        sl->type_name = advance().lexeme;
        advance(); // '{'
        skip_terms();
        do {
            skip_terms();
            if (!check(TokenKind::Ident)) {
                diags_.error("P031", "Se esperaba nombre de campo en inicializador de struct", peek().span);
                return nullptr;
            }
            std::string fname = advance().lexeme;
            if (!expect(TokenKind::Eq, "Se esperaba '=' en inicializador de campo")) return nullptr;
            ExprPtr fval = parse_expr(true);
            if (!fval) return nullptr;
            sl->fields.emplace_back(std::move(fname), std::move(fval));
        } while (match(TokenKind::Comma));
        skip_terms();
        expect(TokenKind::RBrace, "Se esperaba '}' al finalizar literal de struct");
        sl->span = SourceSpan::merge(start, previous().span);
        return sl;
    }

    if (match(TokenKind::Ident) || match(TokenKind::KwSelf)) {
        auto id = std::make_unique<IdentExpr>();
        id->name = previous().lexeme;
        id->span = start;
        return id;
    }

    if (match(TokenKind::LParen)) {
        ExprPtr inner = parse_expr(true);
        if (!inner) return nullptr;
        expect(TokenKind::RParen, "Se esperaba ')' después de expresión agrupada");
        auto gr = std::make_unique<GroupingExpr>();
        gr->inner = std::move(inner);
        gr->span = SourceSpan::merge(start, previous().span);
        return gr;
    }

    if (match(TokenKind::LBracket)) {
        auto arr = std::make_unique<ArrayLitExpr>();
        if (!check(TokenKind::RBracket)) {
            do {
                ExprPtr elem = parse_expr(true);
                if (!elem) return nullptr;
                arr->elements.push_back(std::move(elem));
            } while (match(TokenKind::Comma));
        }
        expect(TokenKind::RBracket, "Se esperaba ']' al finalizar arreglo literal");
        arr->span = SourceSpan::merge(start, previous().span);
        return arr;
    }

    if (match(TokenKind::KwAlloc)) {
        if (!expect(TokenKind::Lt, "Se esperaba '<' después de 'alloc'")) return nullptr;
        TypePtr t = parse_type();
        if (!t) return nullptr;
        if (!expect(TokenKind::Gt, "Se esperaba '>' después de tipo en 'alloc'")) return nullptr;
        if (!expect(TokenKind::LParen, "Se esperaba '(' para cantidad en 'alloc'")) return nullptr;
        ExprPtr count = parse_expr(true);
        if (!count) return nullptr;
        expect(TokenKind::RParen, "Se esperaba ')' al finalizar 'alloc'");
        auto ax = std::make_unique<AllocExpr>();
        ax->alloc_type = std::move(t);
        ax->count = std::move(count);
        ax->span = SourceSpan::merge(start, previous().span);
        return ax;
    }

    if (match(TokenKind::KwSpawn)) {
        BlockStmtPtr body = parse_block();
        if (!body) return nullptr;
        auto sp = std::make_unique<SpawnExpr>();
        sp->body = std::move(body);
        sp->span = SourceSpan::merge(start, previous().span);
        return sp;
    }

    diags_.error("P032", "Se esperaba una expresión (se encontró '" + peek().lexeme + "')", peek().span);
    return nullptr;
}

} // namespace axiovar
