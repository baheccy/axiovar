#pragma once

#include "diagnostics/diagnostic.hpp"
#include "lexer/token.hpp"
#include "source/source_manager.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace axiovar {

class Lexer {
public:
    Lexer(const SourceManager& sm, uint32_t file_id, DiagnosticEngine& diags);

    std::vector<Token> tokenize();

private:
    const SourceManager& sm_;
    uint32_t file_id_;
    DiagnosticEngine& diags_;
    std::string_view src_;
    uint32_t pos_ = 0;

    int paren_depth_ = 0;
    int bracket_depth_ = 0;
    bool suppress_next_newline_ = true; // Ignorar saltos de línea iniciales

    bool at_end() const { return pos_ >= src_.size(); }
    char peek(uint32_t ahead = 0) const;
    char advance();
    bool match(char expected);

    SourceSpan make_span(uint32_t start, uint32_t end) const;
    void emit_token(std::vector<Token>& out, TokenKind kind, uint32_t start, uint32_t end,
                    std::string decoded = {}, uint32_t codepoint = 0);

    void skip_horizontal_ws();
    void skip_line_comment();
    void skip_block_comment(uint32_t comment_start);

    void lex_number(std::vector<Token>& out);
    void lex_identifier_or_keyword(std::vector<Token>& out);
    void lex_string(std::vector<Token>& out);
    void lex_char(std::vector<Token>& out);

    static bool is_continuation_token(TokenKind kind);
    static TokenKind classify_keyword(std::string_view text);
};

} // namespace axiovar
