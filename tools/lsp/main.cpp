#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "ownership/ownership_checker.hpp"
#include "parser/parser.hpp"
#include "semantic/semantic.hpp"
#include "source/source_manager.hpp"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

std::string json_escape(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else out.push_back(static_cast<char>(c));
    }
    out += "\"";
    return out;
}

std::string extract_json_str(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    ++pos;
    std::string out;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            char n = json[++pos];
            if (n == 'n') out.push_back('\n');
            else if (n == 'r') out.push_back('\r');
            else if (n == 't') out.push_back('\t');
            else out.push_back(n);
        } else {
            out.push_back(json[pos]);
        }
        ++pos;
    }
    return out;
}

int extract_json_int(const std::string& json, const std::string& key, int fallback = -1) {
    std::string needle = "\"" + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) ++pos;
    if (pos >= json.size()) return fallback;
    if (json[pos] == '"') {
        return std::atoi(extract_json_str(json, key).c_str());
    }
    return std::atoi(json.c_str() + pos);
}

void send_lsp_message(const std::string& body) {
    std::cout << "Content-Length: " << body.size() << "\r\n\r\n" << body << std::flush;
}

bool read_lsp_message(std::string& out_body) {
    std::string line;
    size_t content_len = 0;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) break;
        if (line.rfind("Content-Length:", 0) == 0) {
            content_len = static_cast<size_t>(std::strtoull(line.c_str() + 15, nullptr, 10));
        }
    }
    if (!std::cin || content_len == 0) return false;
    out_body.resize(content_len);
    std::cin.read(out_body.data(), static_cast<std::streamsize>(content_len));
    return std::cin.gcount() == static_cast<std::streamsize>(content_len);
}

std::string word_at(const std::string& text, int line0, int col0) {
    std::istringstream ss(text);
    std::string line;
    for (int i = 0; i <= line0; ++i) {
        if (!std::getline(ss, line)) return "";
    }
    if (col0 < 0 || static_cast<size_t>(col0) >= line.size()) return "";
    auto is_word = [](unsigned char c) { return std::isalnum(c) || c == '_'; };
    size_t l = static_cast<size_t>(col0);
    size_t r = l;
    while (l > 0 && is_word(static_cast<unsigned char>(line[l - 1]))) --l;
    while (r < line.size() && is_word(static_cast<unsigned char>(line[r]))) ++r;
    return line.substr(l, r - l);
}

void publish_diagnostics(const std::string& uri, const std::string& content) {
    axiovar::SourceManager sm;
    uint32_t fid = sm.add_memory_file(uri, content);
    axiovar::DiagnosticEngine diags;
    axiovar::Lexer lex(sm, fid, diags);
    auto toks = lex.tokenize();
    axiovar::Parser parser(std::move(toks), diags);
    axiovar::Program prog = parser.parse_program();
    if (!diags.has_errors()) {
        axiovar::SemanticChecker sem(diags, 64);
        sem.check(prog);
    }
    if (!diags.has_errors()) {
        axiovar::OwnershipChecker own(diags);
        own.check(prog);
    }

    std::ostringstream arr;
    arr << "[";
    const auto& list = diags.diagnostics();
    for (size_t i = 0; i < list.size(); ++i) {
        if (i > 0) arr << ",";
        const auto& d = list[i];
        int l = static_cast<int>(d.span.line > 0 ? d.span.line - 1 : 0);
        int c = static_cast<int>(d.span.column > 0 ? d.span.column - 1 : 0);
        int sev = (d.severity == axiovar::DiagnosticSeverity::Error) ? 1 : 2;
        arr << "{\"range\":{\"start\":{\"line\":" << l << ",\"character\":" << c
            << "},\"end\":{\"line\":" << l << ",\"character\":" << (c + 1)
            << "}},\"severity\":" << sev << ",\"code\":" << json_escape(d.code)
            << ",\"source\":\"axiovar\",\"message\":" << json_escape(d.message) << "}";
    }
    arr << "]";

    std::string notif = "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/publishDiagnostics\",\"params\":{\"uri\":" +
                        json_escape(uri) + ",\"diagnostics\":" + arr.str() + "}}";
    send_lsp_message(notif);
}

} // namespace

int main() {
    std::unordered_map<std::string, std::string> docs;
    std::string msg;
    bool shutdown_requested = false;

    while (read_lsp_message(msg)) {
        std::string method = extract_json_str(msg, "method");
        int id = extract_json_int(msg, "id", -1);

        if (method == "initialize") {
            std::string resp =
                "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) +
                ",\"result\":{\"capabilities\":{\"textDocumentSync\":1,"
                "\"hoverProvider\":true,"
                "\"completionProvider\":{\"triggerCharacters\":[\".\"]},"
                "\"definitionProvider\":true},"
                "\"serverInfo\":{\"name\":\"axiovar-lsp\",\"version\":\"0.3.0\"}}}";
            send_lsp_message(resp);
        } else if (method == "textDocument/didOpen" || method == "textDocument/didChange") {
            std::string uri = extract_json_str(msg, "uri");
            std::string text = extract_json_str(msg, "text");
            if (!uri.empty()) {
                docs[uri] = text;
                publish_diagnostics(uri, text);
            }
        } else if (method == "textDocument/didClose") {
            std::string uri = extract_json_str(msg, "uri");
            docs.erase(uri);
        } else if (method == "textDocument/hover") {
            std::string uri = extract_json_str(msg, "uri");
            int line = extract_json_int(msg, "line", 0);
            int ch = extract_json_int(msg, "character", 0);
            std::string w = word_at(docs[uri], line, ch);
            std::string doc_str = "Axiovar v0.3 símbolo: `" + w + "`";
            if (w == "IS" || w == "is") doc_str = "Operador de igualdad Axiovar equivalente a `==`.";
            else if (w == "DIFFERENT" || w == "different") doc_str = "Operador de desigualdad Axiovar equivalente a `!=`.";
            else if (w == "NOT" || w == "not") doc_str = "Negación lógica Axiovar equivalente a `!`.";
            else if (w == "AND" || w == "and") doc_str = "Conjunción lógica Axiovar equivalente a `&&`.";
            else if (w == "OR" || w == "or") doc_str = "Disyunción lógica Axiovar equivalente a `||`.";
            else if (w == "console") doc_str = "Espacio de nombres de consola (`console.out`, `raw`, `err`, `input`, `readkey`) con interpolación `{expr}`.";
            std::string resp = "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) +
                               ",\"result\":{\"contents\":{\"kind\":\"markdown\",\"value\":" +
                               json_escape(doc_str) + "}}}";
            send_lsp_message(resp);
        } else if (method == "textDocument/completion") {
            std::string resp =
                "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) +
                ",\"result\":{\"isIncomplete\":false,\"items\":["
                "{\"label\":\"console.out\",\"kind\":3},"
                "{\"label\":\"console.raw\",\"kind\":3},"
                "{\"label\":\"console.err\",\"kind\":3},"
                "{\"label\":\"safe.add\",\"kind\":3},"
                "{\"label\":\"safe.div\",\"kind\":3},"
                "{\"label\":\"alloc\",\"kind\":14},"
                "{\"label\":\"spawn\",\"kind\":14},"
                "{\"label\":\"defer\",\"kind\":14},"
                "{\"label\":\"switch\",\"kind\":14}"
                "]}}";
            send_lsp_message(resp);
        } else if (method == "textDocument/definition") {
            std::string uri = extract_json_str(msg, "uri");
            int line = extract_json_int(msg, "line", 0);
            int ch = extract_json_int(msg, "character", 0);
            std::string w = word_at(docs[uri], line, ch);
            axiovar::SourceManager sm;
            uint32_t fid = sm.add_memory_file(uri, docs[uri]);
            axiovar::DiagnosticEngine diags;
            axiovar::Lexer lex(sm, fid, diags);
            axiovar::Parser parser(lex.tokenize(), diags);
            axiovar::Program prog = parser.parse_program();
            axiovar::SourceSpan found = {fid, 0, 0, 1, 1};
            for (const auto& item : prog.items) {
                if (const auto* fn = dynamic_cast<const axiovar::FnDecl*>(item.get())) {
                    if (fn->name == w) { found = fn->span; break; }
                } else if (const auto* st = dynamic_cast<const axiovar::StructItem*>(item.get())) {
                    if (st->name == w) { found = st->span; break; }
                } else if (const auto* en = dynamic_cast<const axiovar::EnumItem*>(item.get())) {
                    if (en->name == w) { found = en->span; break; }
                }
            }
            int dl = static_cast<int>(found.line > 0 ? found.line - 1 : 0);
            int dc = static_cast<int>(found.column > 0 ? found.column - 1 : 0);
            std::string resp = "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) +
                               ",\"result\":{\"uri\":" + json_escape(uri) +
                               ",\"range\":{\"start\":{\"line\":" + std::to_string(dl) +
                               ",\"character\":" + std::to_string(dc) +
                               "},\"end\":{\"line\":" + std::to_string(dl) +
                               ",\"character\":" + std::to_string(dc + 1) + "}}}}";
            send_lsp_message(resp);
        } else if (method == "shutdown") {
            shutdown_requested = true;
            std::string resp = "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) + ",\"result\":null}";
            send_lsp_message(resp);
        } else if (method == "exit") {
            return shutdown_requested ? 0 : 1;
        } else if (id >= 0) {
            std::string resp = "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) + ",\"result\":null}";
            send_lsp_message(resp);
        }
    }
    return 0;
}
