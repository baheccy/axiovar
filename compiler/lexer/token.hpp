#pragma once

#include "source/source_manager.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace axiovar {

enum class TokenKind {
    Eof = 0,
    Invalid,

    // Terminadores
    Newline,
    Semicolon, // ;

    // Identificadores y comodín
    Ident,
    Underscore, // _

    // Literales
    IntLit,
    FloatLit,
    StringLit,
    CharLit,

    // Palabras reservadas de lenguaje
    KwImport,
    KwPub,
    KwExtern,
    KwConst,
    KwFn,
    KwStruct,
    KwEnum,
    KwTrait,
    KwImpl,
    KwMut,
    KwSelf,
    KwSigned,
    KwUnsigned,
    KwIf,
    KwElif,
    KwElse,
    KwWhile,
    KwFor,
    KwIn,
    KwLoop,
    KwSwitch,
    KwBreak,
    KwContinue,
    KwReturn,
    KwDefer,
    KwAlloc,
    KwSpawn,
    KwAs,
    KwPtr,
    KwDyn,
    KwTrue,
    KwFalse,
    KwNull,

    // Tipos primitivos
    PrimitiveType,

    // Operadores con 3 formas obligatorias (preservando la escritura exacta)
    Bang,             // !
    KwNotUpper,       // NOT
    KwNotLower,       // not

    AmpAmp,           // &&
    KwAndUpper,       // AND
    KwAndLower,       // and

    PipePipe,         // ||
    KwOrUpper,        // OR
    KwOrLower,        // or

    EqEq,             // ==
    KwIsUpper,        // IS
    KwIsLower,        // is

    BangEq,           // !=
    KwDifferentUpper, // DIFFERENT
    KwDifferentLower, // different

    // Otros operadores
    Plus,      // +
    Minus,     // -
    Star,      // *
    Slash,     // /
    Percent,   // %
    Amp,       // &
    Pipe,      // |
    Caret,     // ^
    Tilde,     // ~
    LtLt,      // <<
    GtGt,      // >>
    Lt,        // <
    LtEq,      // <=
    Gt,        // >
    GtEq,      // >=

    // Asignación y flechas / rangos
    Eq,        // =
    ColonEq,   // :=
    PlusEq,    // +=
    MinusEq,   // -=
    StarEq,    // *=
    SlashEq,   // /=
    PercentEq, // %=
    FatArrow,  // =>
    DotDot,    // ..
    DotDotEq,  // ..=

    // Puntuación y delimitadores
    Question,  // ?
    Colon,     // :
    Comma,     // ,
    Dot,       // .
    LParen,    // (
    RParen,    // )
    LBracket,  // [
    RBracket,  // ]
    LBrace,    // {
    RBrace     // }
};

struct Token {
    TokenKind kind = TokenKind::Invalid;
    std::string lexeme;
    std::string decoded; // Para StringLit / CharLit sin comillas y con escapes resueltos
    uint32_t char_codepoint = 0;
    SourceSpan span;

    bool is_term() const {
        return kind == TokenKind::Newline || kind == TokenKind::Semicolon;
    }

    bool is_not_op() const {
        return kind == TokenKind::Bang || kind == TokenKind::KwNotUpper || kind == TokenKind::KwNotLower;
    }

    bool is_and_op() const {
        return kind == TokenKind::AmpAmp || kind == TokenKind::KwAndUpper || kind == TokenKind::KwAndLower;
    }

    bool is_or_op() const {
        return kind == TokenKind::PipePipe || kind == TokenKind::KwOrUpper || kind == TokenKind::KwOrLower;
    }

    bool is_is_op() const {
        return kind == TokenKind::EqEq || kind == TokenKind::KwIsUpper || kind == TokenKind::KwIsLower;
    }

    bool is_different_op() const {
        return kind == TokenKind::BangEq || kind == TokenKind::KwDifferentUpper || kind == TokenKind::KwDifferentLower;
    }
};

std::string_view token_kind_name(TokenKind kind);

} // namespace axiovar
