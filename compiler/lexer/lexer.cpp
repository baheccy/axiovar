#include "lexer/lexer.hpp"

#include <cctype>
#include <unordered_map>

namespace axiovar {

std::string_view token_kind_name(TokenKind kind) {
    switch (kind) {
        case TokenKind::Eof: return "EOF";
        case TokenKind::Invalid: return "INVALID";
        case TokenKind::Newline: return "NEWLINE";
        case TokenKind::Semicolon: return ";";
        case TokenKind::Ident: return "IDENT";
        case TokenKind::Underscore: return "_";
        case TokenKind::IntLit: return "INT_LIT";
        case TokenKind::FloatLit: return "FLOAT_LIT";
        case TokenKind::StringLit: return "STRING";
        case TokenKind::CharLit: return "CHAR_LIT";
        case TokenKind::KwImport: return "import";
        case TokenKind::KwPub: return "pub";
        case TokenKind::KwExtern: return "extern";
        case TokenKind::KwConst: return "const";
        case TokenKind::KwFn: return "fn";
        case TokenKind::KwStruct: return "struct";
        case TokenKind::KwEnum: return "enum";
        case TokenKind::KwTrait: return "trait";
        case TokenKind::KwImpl: return "impl";
        case TokenKind::KwMut: return "mut";
        case TokenKind::KwSelf: return "self";
        case TokenKind::KwSigned: return "signed";
        case TokenKind::KwUnsigned: return "unsigned";
        case TokenKind::KwIf: return "if";
        case TokenKind::KwElif: return "elif";
        case TokenKind::KwElse: return "else";
        case TokenKind::KwWhile: return "while";
        case TokenKind::KwFor: return "for";
        case TokenKind::KwIn: return "in";
        case TokenKind::KwLoop: return "loop";
        case TokenKind::KwSwitch: return "switch";
        case TokenKind::KwBreak: return "break";
        case TokenKind::KwContinue: return "continue";
        case TokenKind::KwReturn: return "return";
        case TokenKind::KwDefer: return "defer";
        case TokenKind::KwAlloc: return "alloc";
        case TokenKind::KwSpawn: return "spawn";
        case TokenKind::KwAs: return "as";
        case TokenKind::KwPtr: return "ptr";
        case TokenKind::KwDyn: return "dyn";
        case TokenKind::KwTrue: return "true";
        case TokenKind::KwFalse: return "false";
        case TokenKind::KwNull: return "null";
        case TokenKind::PrimitiveType: return "PRIMITIVE";
        case TokenKind::Bang: return "!";
        case TokenKind::KwNotUpper: return "NOT";
        case TokenKind::KwNotLower: return "not";
        case TokenKind::AmpAmp: return "&&";
        case TokenKind::KwAndUpper: return "AND";
        case TokenKind::KwAndLower: return "and";
        case TokenKind::PipePipe: return "||";
        case TokenKind::KwOrUpper: return "OR";
        case TokenKind::KwOrLower: return "or";
        case TokenKind::EqEq: return "==";
        case TokenKind::KwIsUpper: return "IS";
        case TokenKind::KwIsLower: return "is";
        case TokenKind::BangEq: return "!=";
        case TokenKind::KwDifferentUpper: return "DIFFERENT";
        case TokenKind::KwDifferentLower: return "different";
        case TokenKind::Plus: return "+";
        case TokenKind::Minus: return "-";
        case TokenKind::Star: return "*";
        case TokenKind::Slash: return "/";
        case TokenKind::Percent: return "%";
        case TokenKind::Amp: return "&";
        case TokenKind::Pipe: return "|";
        case TokenKind::Caret: return "^";
        case TokenKind::Tilde: return "~";
        case TokenKind::LtLt: return "<<";
        case TokenKind::GtGt: return ">>";
        case TokenKind::Lt: return "<";
        case TokenKind::LtEq: return "<=";
        case TokenKind::Gt: return ">";
        case TokenKind::GtEq: return ">=";
        case TokenKind::Eq: return "=";
        case TokenKind::ColonEq: return ":=";
        case TokenKind::PlusEq: return "+=";
        case TokenKind::MinusEq: return "-=";
        case TokenKind::StarEq: return "*=";
        case TokenKind::SlashEq: return "/=";
        case TokenKind::PercentEq: return "%=";
        case TokenKind::FatArrow: return "=>";
        case TokenKind::DotDot: return "..";
        case TokenKind::DotDotEq: return "..=";
        case TokenKind::Question: return "?";
        case TokenKind::Colon: return ":";
        case TokenKind::Comma: return ",";
        case TokenKind::Dot: return ".";
        case TokenKind::LParen: return "(";
        case TokenKind::RParen: return ")";
        case TokenKind::LBracket: return "[";
        case TokenKind::RBracket: return "]";
        case TokenKind::LBrace: return "{";
        case TokenKind::RBrace: return "}";
    }
    return "UNKNOWN";
}

namespace {

bool is_ident_start(char c) {
    unsigned char uc = static_cast<unsigned char>(c);
    return (uc >= 'A' && uc <= 'Z') || (uc >= 'a' && uc <= 'z') || uc == '_';
}

bool is_ident_continue(char c) {
    unsigned char uc = static_cast<unsigned char>(c);
    return is_ident_start(c) || (uc >= '0' && uc <= '9');
}

bool is_digit(char c) {
    return c >= '0' && c <= '9';
}

bool is_hex_digit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

bool is_bin_digit(char c) {
    return c == '0' || c == '1';
}

} // namespace

Lexer::Lexer(const SourceManager& sm, uint32_t file_id, DiagnosticEngine& diags)
    : sm_(sm), file_id_(file_id), diags_(diags) {
    const SourceFile* f = sm_.get_file(file_id_);
    if (f) {
        src_ = f->content;
    }
}

char Lexer::peek(uint32_t ahead) const {
    uint32_t idx = pos_ + ahead;
    if (idx >= src_.size()) return '\0';
    return src_[idx];
}

char Lexer::advance() {
    if (at_end()) return '\0';
    return src_[pos_++];
}

bool Lexer::match(char expected) {
    if (peek() == expected) {
        ++pos_;
        return true;
    }
    return false;
}

SourceSpan Lexer::make_span(uint32_t start, uint32_t end) const {
    SourceLocation loc = sm_.location(file_id_, start);
    return SourceSpan{file_id_, start, end, loc.line, loc.column};
}

bool Lexer::is_continuation_token(TokenKind kind) {
    switch (kind) {
        case TokenKind::Newline:
        case TokenKind::Bang:
        case TokenKind::KwNotUpper:
        case TokenKind::KwNotLower:
        case TokenKind::AmpAmp:
        case TokenKind::KwAndUpper:
        case TokenKind::KwAndLower:
        case TokenKind::PipePipe:
        case TokenKind::KwOrUpper:
        case TokenKind::KwOrLower:
        case TokenKind::EqEq:
        case TokenKind::KwIsUpper:
        case TokenKind::KwIsLower:
        case TokenKind::BangEq:
        case TokenKind::KwDifferentUpper:
        case TokenKind::KwDifferentLower:
        case TokenKind::Plus:
        case TokenKind::Minus:
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent:
        case TokenKind::Amp:
        case TokenKind::Pipe:
        case TokenKind::Caret:
        case TokenKind::Tilde:
        case TokenKind::LtLt:
        case TokenKind::GtGt:
        case TokenKind::Lt:
        case TokenKind::LtEq:
        case TokenKind::Gt:
        case TokenKind::GtEq:
        case TokenKind::KwAs:
        case TokenKind::DotDot:
        case TokenKind::DotDotEq:
        case TokenKind::Comma:
        case TokenKind::Eq:
        case TokenKind::ColonEq:
        case TokenKind::PlusEq:
        case TokenKind::MinusEq:
        case TokenKind::StarEq:
        case TokenKind::SlashEq:
        case TokenKind::PercentEq:
        case TokenKind::FatArrow:
        case TokenKind::LParen:
        case TokenKind::LBracket:
        case TokenKind::LBrace:
        case TokenKind::Dot:
        case TokenKind::Colon:
            return true;
        default:
            return false;
    }
}

void Lexer::emit_token(std::vector<Token>& out, TokenKind kind, uint32_t start, uint32_t end,
                       std::string decoded, uint32_t codepoint) {
    Token tok;
    tok.kind = kind;
    tok.lexeme = std::string(src_.substr(start, end - start));
    tok.decoded = std::move(decoded);
    tok.char_codepoint = codepoint;
    tok.span = make_span(start, end);

    if (kind == TokenKind::Newline) {
        if (!out.empty() && out.back().kind == TokenKind::Newline) {
            return;
        }
        suppress_next_newline_ = true;
    } else {
        suppress_next_newline_ = is_continuation_token(kind);
    }

    out.push_back(std::move(tok));
}

void Lexer::skip_horizontal_ws() {
    while (!at_end()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r') {
            advance();
        } else {
            break;
        }
    }
}

void Lexer::skip_line_comment() {
    while (!at_end() && peek() != '\n') {
        advance();
    }
}

void Lexer::skip_block_comment(uint32_t comment_start) {
    while (!at_end()) {
        if (peek() == '*' && peek(1) == '/') {
            advance();
            advance();
            return;
        }
        advance();
    }
    diags_.error("L001", "Comentario de bloque sin cerrar", make_span(comment_start, pos_));
}

TokenKind Lexer::classify_keyword(std::string_view text) {
    static const std::unordered_map<std::string_view, TokenKind> kws = {
        {"import", TokenKind::KwImport},
        {"pub", TokenKind::KwPub},
        {"extern", TokenKind::KwExtern},
        {"const", TokenKind::KwConst},
        {"fn", TokenKind::KwFn},
        {"struct", TokenKind::KwStruct},
        {"enum", TokenKind::KwEnum},
        {"trait", TokenKind::KwTrait},
        {"impl", TokenKind::KwImpl},
        {"mut", TokenKind::KwMut},
        {"self", TokenKind::KwSelf},
        {"signed", TokenKind::KwSigned},
        {"unsigned", TokenKind::KwUnsigned},
        {"if", TokenKind::KwIf},
        {"elif", TokenKind::KwElif},
        {"else", TokenKind::KwElse},
        {"while", TokenKind::KwWhile},
        {"for", TokenKind::KwFor},
        {"in", TokenKind::KwIn},
        {"loop", TokenKind::KwLoop},
        {"switch", TokenKind::KwSwitch},
        {"break", TokenKind::KwBreak},
        {"continue", TokenKind::KwContinue},
        {"return", TokenKind::KwReturn},
        {"defer", TokenKind::KwDefer},
        {"alloc", TokenKind::KwAlloc},
        {"spawn", TokenKind::KwSpawn},
        {"as", TokenKind::KwAs},
        {"ptr", TokenKind::KwPtr},
        {"dyn", TokenKind::KwDyn},
        {"true", TokenKind::KwTrue},
        {"false", TokenKind::KwFalse},
        {"null", TokenKind::KwNull},

        // Operadores en mayúsculas y minúsculas (Sección 4.10)
        {"NOT", TokenKind::KwNotUpper},
        {"not", TokenKind::KwNotLower},
        {"AND", TokenKind::KwAndUpper},
        {"and", TokenKind::KwAndLower},
        {"OR", TokenKind::KwOrUpper},
        {"or", TokenKind::KwOrLower},
        {"IS", TokenKind::KwIsUpper},
        {"is", TokenKind::KwIsLower},
        {"DIFFERENT", TokenKind::KwDifferentUpper},
        {"different", TokenKind::KwDifferentLower},

        // Tipos primitivos obligatorios
        {"i4", TokenKind::PrimitiveType},
        {"i8", TokenKind::PrimitiveType},
        {"i16", TokenKind::PrimitiveType},
        {"i32", TokenKind::PrimitiveType},
        {"i64", TokenKind::PrimitiveType},
        {"i128", TokenKind::PrimitiveType},
        {"i256", TokenKind::PrimitiveType},
        {"i512", TokenKind::PrimitiveType},
        {"i1024", TokenKind::PrimitiveType},
        {"u4", TokenKind::PrimitiveType},
        {"u8", TokenKind::PrimitiveType},
        {"u16", TokenKind::PrimitiveType},
        {"u32", TokenKind::PrimitiveType},
        {"u64", TokenKind::PrimitiveType},
        {"u128", TokenKind::PrimitiveType},
        {"u256", TokenKind::PrimitiveType},
        {"u512", TokenKind::PrimitiveType},
        {"u1024", TokenKind::PrimitiveType},
        {"f4", TokenKind::PrimitiveType},
        {"f8", TokenKind::PrimitiveType},
        {"f16", TokenKind::PrimitiveType},
        {"f32", TokenKind::PrimitiveType},
        {"f64", TokenKind::PrimitiveType},
        {"f128", TokenKind::PrimitiveType},
        {"f256", TokenKind::PrimitiveType},
        {"f512", TokenKind::PrimitiveType},
        {"f1024", TokenKind::PrimitiveType},
        {"usize", TokenKind::PrimitiveType},
        {"isize", TokenKind::PrimitiveType},
        {"bool", TokenKind::PrimitiveType},
        {"char", TokenKind::PrimitiveType},
        {"str", TokenKind::PrimitiveType},
        {"void", TokenKind::PrimitiveType}
    };

    auto it = kws.find(text);
    if (it != kws.end()) return it->second;
    if (text == "_") return TokenKind::Underscore;
    return TokenKind::Ident;
}

void Lexer::lex_identifier_or_keyword(std::vector<Token>& out) {
    uint32_t start = pos_;
    advance();
    while (!at_end() && is_ident_continue(peek())) {
        advance();
    }
    std::string_view text = src_.substr(start, pos_ - start);
    TokenKind kind = classify_keyword(text);
    emit_token(out, kind, start, pos_);
}

void Lexer::lex_number(std::vector<Token>& out) {
    uint32_t start = pos_;

    if (peek() == '0' && (peek(1) == 'x' || peek(1) == 'X')) {
        advance();
        advance();
        uint32_t digits = 0;
        while (!at_end() && (is_hex_digit(peek()) || peek() == '_')) {
            if (is_hex_digit(peek())) ++digits;
            advance();
        }
        if (digits == 0) {
            diags_.error("L002", "Literal hexadecimal sin dígitos", make_span(start, pos_));
            emit_token(out, TokenKind::Invalid, start, pos_);
            return;
        }
        emit_token(out, TokenKind::IntLit, start, pos_);
        return;
    }

    if (peek() == '0' && (peek(1) == 'b' || peek(1) == 'B')) {
        advance();
        advance();
        uint32_t digits = 0;
        while (!at_end() && (is_bin_digit(peek()) || peek() == '_')) {
            if (is_bin_digit(peek())) ++digits;
            advance();
        }
        if (digits == 0) {
            diags_.error("L003", "Literal binario sin dígitos", make_span(start, pos_));
            emit_token(out, TokenKind::Invalid, start, pos_);
            return;
        }
        emit_token(out, TokenKind::IntLit, start, pos_);
        return;
    }

    while (!at_end() && (is_digit(peek()) || peek() == '_')) {
        advance();
    }

    bool is_float = false;
    // Importante: 0..10 o 0..=10 NO debe interpretarse como flotante.
    if (peek() == '.' && is_digit(peek(1))) {
        is_float = true;
        advance(); // '.'
        while (!at_end() && (is_digit(peek()) || peek() == '_')) {
            advance();
        }
    }

    if (peek() == 'e' || peek() == 'E') {
        char next = peek(1);
        if (is_digit(next) || ((next == '+' || next == '-') && is_digit(peek(2)))) {
            is_float = true;
            advance(); // 'e'/'E'
            if (peek() == '+' || peek() == '-') advance();
            while (!at_end() && (is_digit(peek()) || peek() == '_')) {
                advance();
            }
        }
    }

    emit_token(out, is_float ? TokenKind::FloatLit : TokenKind::IntLit, start, pos_);
}

void Lexer::lex_string(std::vector<Token>& out) {
    uint32_t start = pos_;
    advance(); // '"'
    std::string decoded;
    while (!at_end()) {
        char c = peek();
        if (c == '"') {
            advance();
            emit_token(out, TokenKind::StringLit, start, pos_, std::move(decoded));
            return;
        }
        if (c == '\n') {
            diags_.error("L004", "Literal de cadena sin cerrar antes de fin de línea", make_span(start, pos_));
            emit_token(out, TokenKind::Invalid, start, pos_);
            return;
        }
        if (c == '\\') {
            uint32_t esc_pos = pos_;
            advance();
            if (at_end()) break;
            char esc = advance();
            switch (esc) {
                case 'n': decoded.push_back('\n'); break;
                case 't': decoded.push_back('\t'); break;
                case 'r': decoded.push_back('\r'); break;
                case '0': decoded.push_back('\0'); break;
                case '\\': decoded.push_back('\\'); break;
                case '"': decoded.push_back('"'); break;
                case '\'': decoded.push_back('\''); break;
                default:
                    diags_.error("L005",
                                 std::string("Secuencia de escape no válida: \\") + esc,
                                 make_span(esc_pos, pos_),
                                 "Escapes válidos: \\n, \\t, \\r, \\0, \\\\, \\\", \\'");
                    decoded.push_back(esc);
                    break;
            }
        } else {
            decoded.push_back(advance());
        }
    }
    diags_.error("L006", "Literal de cadena sin cerrar antes de fin de archivo", make_span(start, pos_));
    emit_token(out, TokenKind::Invalid, start, pos_);
}

void Lexer::lex_char(std::vector<Token>& out) {
    uint32_t start = pos_;
    advance(); // '\''
    if (at_end() || peek() == '\n') {
        diags_.error("L007", "Literal de carácter vacío o sin cerrar", make_span(start, pos_));
        emit_token(out, TokenKind::Invalid, start, pos_);
        return;
    }

    uint32_t cp = 0;
    std::string decoded;
    if (peek() == '\\') {
        uint32_t esc_pos = pos_;
        advance();
        if (at_end()) {
            diags_.error("L007", "Literal de carácter sin cerrar", make_span(start, pos_));
            emit_token(out, TokenKind::Invalid, start, pos_);
            return;
        }
        char esc = advance();
        switch (esc) {
            case 'n': cp = '\n'; decoded.push_back('\n'); break;
            case 't': cp = '\t'; decoded.push_back('\t'); break;
            case 'r': cp = '\r'; decoded.push_back('\r'); break;
            case '0': cp = '\0'; decoded.push_back('\0'); break;
            case '\\': cp = '\\'; decoded.push_back('\\'); break;
            case '"': cp = '"'; decoded.push_back('"'); break;
            case '\'': cp = '\''; decoded.push_back('\''); break;
            default:
                diags_.error("L008",
                             std::string("Escape de carácter no válido: \\") + esc,
                             make_span(esc_pos, pos_));
                cp = static_cast<unsigned char>(esc);
                decoded.push_back(esc);
                break;
        }
    } else {
        unsigned char lead = static_cast<unsigned char>(advance());
        decoded.push_back(static_cast<char>(lead));
        if ((lead & 0x80) == 0) {
            cp = lead;
        } else if ((lead & 0xE0) == 0xC0 && !at_end()) {
            unsigned char b1 = static_cast<unsigned char>(advance());
            decoded.push_back(static_cast<char>(b1));
            cp = ((lead & 0x1F) << 6) | (b1 & 0x3F);
        } else if ((lead & 0xF0) == 0xE0 && pos_ + 1 < src_.size()) {
            unsigned char b1 = static_cast<unsigned char>(advance());
            unsigned char b2 = static_cast<unsigned char>(advance());
            decoded.push_back(static_cast<char>(b1));
            decoded.push_back(static_cast<char>(b2));
            cp = ((lead & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
        } else if ((lead & 0xF8) == 0xF0 && pos_ + 2 < src_.size()) {
            unsigned char b1 = static_cast<unsigned char>(advance());
            unsigned char b2 = static_cast<unsigned char>(advance());
            unsigned char b3 = static_cast<unsigned char>(advance());
            decoded.push_back(static_cast<char>(b1));
            decoded.push_back(static_cast<char>(b2));
            decoded.push_back(static_cast<char>(b3));
            cp = ((lead & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
        } else {
            diags_.error("L009", "Secuencia UTF-8 inválida en literal de carácter", make_span(start, pos_));
        }
    }

    if (!match('\'')) {
        while (!at_end() && peek() != '\'' && peek() != '\n') advance();
        match('\'');
        diags_.error("L010", "Literal de carácter debe contener un solo punto de código y cerrar con '", make_span(start, pos_));
        emit_token(out, TokenKind::Invalid, start, pos_);
        return;
    }

    emit_token(out, TokenKind::CharLit, start, pos_, std::move(decoded), cp);
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;

    while (!at_end()) {
        skip_horizontal_ws();
        if (at_end()) break;

        uint32_t start = pos_;
        char c = peek();

        if (c == '\n') {
            advance();
            if (paren_depth_ == 0 && bracket_depth_ == 0 && !suppress_next_newline_) {
                emit_token(tokens, TokenKind::Newline, start, pos_);
            }
            continue;
        }

        if (c == '/' && peek(1) == '/') {
            advance();
            advance();
            skip_line_comment();
            continue;
        }

        if (c == '/' && peek(1) == '*') {
            advance();
            advance();
            skip_block_comment(start);
            continue;
        }

        if (is_ident_start(c)) {
            lex_identifier_or_keyword(tokens);
            continue;
        }

        if (is_digit(c)) {
            lex_number(tokens);
            continue;
        }

        if (c == '"') {
            lex_string(tokens);
            continue;
        }

        if (c == '\'') {
            lex_char(tokens);
            continue;
        }

        advance();
        switch (c) {
            case ';':
                emit_token(tokens, TokenKind::Semicolon, start, pos_);
                break;
            case ',':
                emit_token(tokens, TokenKind::Comma, start, pos_);
                break;
            case '?':
                emit_token(tokens, TokenKind::Question, start, pos_);
                break;
            case '~':
                emit_token(tokens, TokenKind::Tilde, start, pos_);
                break;
            case '^':
                emit_token(tokens, TokenKind::Caret, start, pos_);
                break;
            case '(':
                ++paren_depth_;
                emit_token(tokens, TokenKind::LParen, start, pos_);
                break;
            case ')':
                if (paren_depth_ > 0) --paren_depth_;
                emit_token(tokens, TokenKind::RParen, start, pos_);
                break;
            case '[':
                ++bracket_depth_;
                emit_token(tokens, TokenKind::LBracket, start, pos_);
                break;
            case ']':
                if (bracket_depth_ > 0) --bracket_depth_;
                emit_token(tokens, TokenKind::RBracket, start, pos_);
                break;
            case '{':
                emit_token(tokens, TokenKind::LBrace, start, pos_);
                break;
            case '}':
                emit_token(tokens, TokenKind::RBrace, start, pos_);
                break;
            case ':':
                if (match('=')) emit_token(tokens, TokenKind::ColonEq, start, pos_);
                else emit_token(tokens, TokenKind::Colon, start, pos_);
                break;
            case '=':
                if (match('=')) emit_token(tokens, TokenKind::EqEq, start, pos_);
                else if (match('>')) emit_token(tokens, TokenKind::FatArrow, start, pos_);
                else emit_token(tokens, TokenKind::Eq, start, pos_);
                break;
            case '!':
                if (match('=')) emit_token(tokens, TokenKind::BangEq, start, pos_);
                else emit_token(tokens, TokenKind::Bang, start, pos_);
                break;
            case '&':
                if (match('&')) emit_token(tokens, TokenKind::AmpAmp, start, pos_);
                else emit_token(tokens, TokenKind::Amp, start, pos_);
                break;
            case '|':
                if (match('|')) emit_token(tokens, TokenKind::PipePipe, start, pos_);
                else emit_token(tokens, TokenKind::Pipe, start, pos_);
                break;
            case '+':
                if (match('=')) emit_token(tokens, TokenKind::PlusEq, start, pos_);
                else emit_token(tokens, TokenKind::Plus, start, pos_);
                break;
            case '-':
                if (match('=')) emit_token(tokens, TokenKind::MinusEq, start, pos_);
                else emit_token(tokens, TokenKind::Minus, start, pos_);
                break;
            case '*':
                if (match('=')) emit_token(tokens, TokenKind::StarEq, start, pos_);
                else emit_token(tokens, TokenKind::Star, start, pos_);
                break;
            case '/':
                if (match('=')) emit_token(tokens, TokenKind::SlashEq, start, pos_);
                else emit_token(tokens, TokenKind::Slash, start, pos_);
                break;
            case '%':
                if (match('=')) emit_token(tokens, TokenKind::PercentEq, start, pos_);
                else emit_token(tokens, TokenKind::Percent, start, pos_);
                break;
            case '<':
                if (match('<')) emit_token(tokens, TokenKind::LtLt, start, pos_);
                else if (match('=')) emit_token(tokens, TokenKind::LtEq, start, pos_);
                else emit_token(tokens, TokenKind::Lt, start, pos_);
                break;
            case '>':
                if (match('>')) emit_token(tokens, TokenKind::GtGt, start, pos_);
                else if (match('=')) emit_token(tokens, TokenKind::GtEq, start, pos_);
                else emit_token(tokens, TokenKind::Gt, start, pos_);
                break;
            case '.':
                if (match('.')) {
                    if (match('=')) emit_token(tokens, TokenKind::DotDotEq, start, pos_);
                    else emit_token(tokens, TokenKind::DotDot, start, pos_);
                } else {
                    emit_token(tokens, TokenKind::Dot, start, pos_);
                }
                break;
            default:
                diags_.error("L011",
                             std::string("Carácter inesperado: '") + c + "'",
                             make_span(start, pos_));
                emit_token(tokens, TokenKind::Invalid, start, pos_);
                break;
        }
    }

    Token eof;
    eof.kind = TokenKind::Eof;
    eof.span = make_span(pos_, pos_);
    tokens.push_back(std::move(eof));
    return tokens;
}

} // namespace axiovar
