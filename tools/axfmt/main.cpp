#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "source/source_manager.hpp"

#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string rtrim(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) {
        s.pop_back();
    }
    return s;
}

std::string ltrim(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

// Formatea preservando exactamente las tres formas de operadores (!/NOT/not, &&/AND/and, ||/OR/or, ==/IS/is, !=/DIFFERENT/different)
// sin normalizarlas ni alterar comentarios ni literales de cadena.
std::string format_axiovar_source(const std::string& src) {
    std::istringstream in(src);
    std::ostringstream out;
    std::string raw_line;
    int indent = 0;
    bool prev_blank = false;

    while (std::getline(in, raw_line)) {
        std::string trimmed = rtrim(ltrim(raw_line));
        if (trimmed.empty()) {
            if (!prev_blank && out.tellp() > 0) {
                out << "\n";
                prev_blank = true;
            }
            continue;
        }
        prev_blank = false;

        // Contar llaves fuera de cadenas y comentarios para ajustar indentación
        int leading_close = 0;
        for (char c : trimmed) {
            if (c == '}') ++leading_close;
            else break;
        }
        int line_indent = indent - leading_close;
        if (line_indent < 0) line_indent = 0;

        for (int i = 0; i < line_indent; ++i) out << "    ";
        out << trimmed << "\n";

        // Actualizar nivel de indentación ignorando contenido dentro de "..." o comentarios //
        int open_braces = 0;
        int close_braces = 0;
        bool in_str = false;
        bool in_chr = false;
        for (size_t i = 0; i < trimmed.size(); ++i) {
            char c = trimmed[i];
            if (!in_str && !in_chr && c == '/' && i + 1 < trimmed.size() && trimmed[i + 1] == '/') {
                break;
            }
            if (c == '\\' && (in_str || in_chr)) {
                ++i;
                continue;
            }
            if (c == '"' && !in_chr) {
                in_str = !in_str;
                continue;
            }
            if (c == '\'' && !in_str) {
                in_chr = !in_chr;
                continue;
            }
            if (in_str || in_chr) continue;
            if (c == '{') ++open_braces;
            else if (c == '}') ++close_braces;
        }
        indent += open_braces - close_braces;
        if (indent < 0) indent = 0;
    }

    return out.str();
}

} // namespace

int main(int argc, char** argv) {
    bool check_only = false;
    bool write_inplace = false;
    std::string path;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--check") check_only = true;
        else if (a == "--write" || a == "-w") write_inplace = true;
        else if (a == "--help" || a == "-h") {
            std::cout << "Uso: axfmt [--check | -w] <archivo.axv>\n";
            return 0;
        } else {
            path = a;
        }
    }

    if (path.empty()) {
        std::cerr << "Uso: axfmt [--check | -w] <archivo.axv>\n";
        return 1;
    }

    axiovar::SourceManager sm;
    std::string err;
    auto fid = sm.load_file(path, err);
    if (!fid) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }

    // Verificar primero tokenización válida
    axiovar::DiagnosticEngine diags;
    axiovar::Lexer lex(sm, *fid, diags);
    auto toks = lex.tokenize();
    (void)toks;
    if (diags.has_errors()) {
        diags.render_all(sm, std::cerr);
        return 1;
    }

    const std::string& orig = sm.get_file(*fid)->content;
    std::string formatted = format_axiovar_source(orig);

    if (check_only) {
        return (orig == formatted) ? 0 : 1;
    }
    if (write_inplace) {
        std::ofstream out(path, std::ios::binary);
        if (!out) {
            std::cerr << "error: no se pudo escribir '" << path << "'\n";
            return 1;
        }
        out << formatted;
        return 0;
    }

    std::cout << formatted;
    return 0;
}
