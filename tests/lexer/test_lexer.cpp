#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "source/source_manager.hpp"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace axiovar;

static std::vector<Token> lex_str(const std::string& src, DiagnosticEngine& diags) {
    SourceManager sm;
    uint32_t fid = sm.add_memory_file("<test>", src);
    Lexer l(sm, fid, diags);
    return l.tokenize();
}

int main() {
    // 1. Las 3 formas de operadores deben preservar su TokenKind exacto
    {
        DiagnosticEngine diags;
        auto toks = lex_str("! NOT not && AND and || OR or == IS is != DIFFERENT different", diags);
        assert(!diags.has_errors());
        std::vector<TokenKind> expected = {
            TokenKind::Bang, TokenKind::KwNotUpper, TokenKind::KwNotLower,
            TokenKind::AmpAmp, TokenKind::KwAndUpper, TokenKind::KwAndLower,
            TokenKind::PipePipe, TokenKind::KwOrUpper, TokenKind::KwOrLower,
            TokenKind::EqEq, TokenKind::KwIsUpper, TokenKind::KwIsLower,
            TokenKind::BangEq, TokenKind::KwDifferentUpper, TokenKind::KwDifferentLower,
            TokenKind::Eof
        };
        assert(toks.size() == expected.size());
        for (size_t i = 0; i < expected.size(); ++i) {
            assert(toks[i].kind == expected[i]);
        }
    }

    // 2. Todos los tipos enteros y flotantes obligatorios
    {
        DiagnosticEngine diags;
        auto toks = lex_str(
            "i4 i8 i16 i32 i64 i128 i256 i512 i1024 "
            "u4 u8 u16 u32 u64 u128 u256 u512 u1024 "
            "f4 f8 f16 f32 f64 f128 f256 f512 f1024 "
            "usize isize bool char str void",
            diags);
        assert(!diags.has_errors());
        assert(toks.size() == 34); // 33 primitives + EOF
        for (size_t i = 0; i < 33; ++i) {
            assert(toks[i].kind == TokenKind::PrimitiveType);
        }
    }

    // 3. Literales numéricos y rangos (0..10 y 0..=10 NO deben colisionar con flotantes)
    {
        DiagnosticEngine diags;
        auto toks = lex_str("42 1_000 0xFF 0b1010 3.14159 0..10 0..=10", diags);
        assert(!diags.has_errors());
        assert(toks[0].kind == TokenKind::IntLit && toks[0].lexeme == "42");
        assert(toks[1].kind == TokenKind::IntLit && toks[1].lexeme == "1_000");
        assert(toks[2].kind == TokenKind::IntLit && toks[2].lexeme == "0xFF");
        assert(toks[3].kind == TokenKind::IntLit && toks[3].lexeme == "0b1010");
        assert(toks[4].kind == TokenKind::FloatLit && toks[4].lexeme == "3.14159");
        assert(toks[5].kind == TokenKind::IntLit && toks[5].lexeme == "0");
        assert(toks[6].kind == TokenKind::DotDot);
        assert(toks[7].kind == TokenKind::IntLit && toks[7].lexeme == "10");
        assert(toks[8].kind == TokenKind::IntLit && toks[8].lexeme == "0");
        assert(toks[9].kind == TokenKind::DotDotEq);
        assert(toks[10].kind == TokenKind::IntLit && toks[10].lexeme == "10");
    }

    // 4. Reglas de terminación y continuación de línea (Sección 4.3)
    {
        DiagnosticEngine diags;
        auto toks = lex_str(
            "total := 1 +\n"
            "    2 +\n"
            "    3\n"
            "a := 1; b := 2\n"
            "x := suma(\n"
            "    1,\n"
            "    2\n"
            ")\n",
            diags);
        assert(!diags.has_errors());
        // No debe haber Newline después de '+', ',', '(' ni antes de ')'
        int newlines = 0;
        int semis = 0;
        for (const auto& t : toks) {
            if (t.kind == TokenKind::Newline) ++newlines;
            if (t.kind == TokenKind::Semicolon) ++semis;
        }
        assert(newlines == 3); // después de '3', '2', ')'
        assert(semis == 1);
    }

    // 5. Escapes de cadena y carácter + comentarios
    {
        DiagnosticEngine diags;
        auto toks = lex_str(
            "// comentario\n"
            "/* bloque\n multilinea */\n"
            "\"a\\nb\\tc\\r\\0\\\\\\\"\\'\" '\\n' 'ñ'\n",
            diags);
        assert(!diags.has_errors());
        assert(toks[0].kind == TokenKind::StringLit);
        assert(toks[0].decoded.size() == 10);
        assert(toks[1].kind == TokenKind::CharLit && toks[1].char_codepoint == '\n');
        assert(toks[2].kind == TokenKind::CharLit && toks[2].char_codepoint == 0x00F1);
    }

    // 6. Error léxico en comentario sin cerrar
    {
        DiagnosticEngine diags;
        lex_str("/* sin cerrar", diags);
        assert(diags.has_errors());
    }

    std::cout << "test_lexer: todas las pruebas pasaron.\n";
    return 0;
}
