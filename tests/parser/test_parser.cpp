#include "ast/ast_printer.hpp"
#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"
#include "source/source_manager.hpp"

#include <cassert>
#include <iostream>
#include <sstream>
#include <string>

using namespace axiovar;

static Program parse_str(const std::string& src, DiagnosticEngine& diags) {
    SourceManager sm;
    uint32_t fid = sm.add_memory_file("<test>", src);
    Lexer l(sm, fid, diags);
    auto toks = l.tokenize();
    Parser p(std::move(toks), diags);
    return p.parse_program();
}

int main() {
    // 1. Precedencia obligatoria: NOT true IS false => (NOT true) IS false
    {
        DiagnosticEngine diags;
        auto prog = parse_str("fn void:main() {\n  x := NOT true IS false\n}\n", diags);
        assert(!diags.has_errors());
        assert(prog.items.size() == 1);
        auto* fn = dynamic_cast<FnDecl*>(prog.items[0].get());
        assert(fn != nullptr && fn->body->stmts.size() == 1);
        auto* decl = dynamic_cast<VarDeclStmt*>(fn->body->stmts[0].get());
        assert(decl != nullptr);
        auto* eq = dynamic_cast<BinaryExpr*>(decl->init.get());
        assert(eq != nullptr && eq->op == BinaryOp::Eq && eq->form == OpForm::Upper);
        auto* un = dynamic_cast<UnaryExpr*>(eq->left.get());
        assert(un != nullptr && un->op == UnaryOp::Not && un->form == OpForm::Upper);
        auto* bl = dynamic_cast<BoolLitExpr*>(eq->right.get());
        assert(bl != nullptr && bl->value == false);
    }

    // 2. if / elif / else corto y en bloques multilínea
    {
        DiagnosticEngine diags;
        auto prog = parse_str(
            "fn void:main() {\n"
            "  mut x := 0\n"
            "  if a && b: x = 0\n"
            "  elif c OR d: x = z\n"
            "  else: x = 6\n"
            "  if NOT activo {\n"
            "    x = 1\n"
            "  }\n"
            "  elif a AND b {\n"
            "    x = 2\n"
            "  }\n"
            "  else {\n"
            "    x = 3\n"
            "  }\n"
            "}\n",
            diags);
        assert(!diags.has_errors());
        auto* fn = dynamic_cast<FnDecl*>(prog.items[0].get());
        assert(fn->body->stmts.size() == 3);
        auto* if1 = dynamic_cast<IfStmt*>(fn->body->stmts[1].get());
        auto* if2 = dynamic_cast<IfStmt*>(fn->body->stmts[2].get());
        assert(if1 && if1->branches.size() == 2 && if1->else_body != nullptr);
        assert(if2 && if2->branches.size() == 2 && if2->else_body != nullptr);
    }

    // 3. Struct vs bloque y arreglos/punteros/referencias
    {
        DiagnosticEngine diags;
        auto prog = parse_str(
            "struct Punto {\n"
            "  f32:x,\n"
            "  f32:y\n"
            "}\n"
            "fn void:f(&mut i32:n, str:msg = \"hi\") {\n"
            "  Punto:p = Punto{ x = 1.0, y = 2.0 }\n"
            "  i32[5]:arr = [1, 2, 3, 4, 5]\n"
            "  ptr<i32>:buf = alloc<i32>(10)\n"
            "  defer free(buf)\n"
            "  unsigned i16:z = 65535\n"
            "}\n",
            diags);
        assert(!diags.has_errors());
        assert(prog.items.size() == 2);
        auto* fn = dynamic_cast<FnDecl*>(prog.items[1].get());
        assert(fn->params.size() == 2);
        assert(fn->params[1].default_value != nullptr);
    }

    // 4. Switch con literales múltiples, rangos y variantes
    {
        DiagnosticEngine diags;
        auto prog = parse_str(
            "fn void:main() {\n"
            "  switch n {\n"
            "    1..5 => console.out(\"rango\")\n"
            "    6, 7 => {\n"
            "      console.out(\"lista\")\n"
            "    }\n"
            "    Circulo(r) => console.out(\"circ\")\n"
            "    _ => console.out(\"otro\")\n"
            "  }\n"
            "}\n",
            diags);
        assert(!diags.has_errors());
        auto* fn = dynamic_cast<FnDecl*>(prog.items[0].get());
        auto* sw = dynamic_cast<SwitchStmt*>(fn->body->stmts[0].get());
        assert(sw && sw->arms.size() == 4);
    }

    // 5. Genéricos, traits, impl, extern "C", import, const
    {
        DiagnosticEngine diags;
        auto prog = parse_str(
            "import std.math\n"
            "pub const i32:MAX = 100\n"
            "extern \"C\" fn i32:abs(i32:x)\n"
            "trait Imprimible {\n"
            "  fn str:texto(&self)\n"
            "}\n"
            "impl Imprimible for Punto {\n"
            "  fn str:texto(&self) {\n"
            "    return \"punto\"\n"
            "  }\n"
            "}\n"
            "fn T:maximo<T: Ord>(T:a, T:b) {\n"
            "  if a > b: return a\n"
            "  return b\n"
            "}\n",
            diags);
        assert(!diags.has_errors());
        assert(prog.items.size() == 6);
    }

    // 6. for..in y for..=
    {
        DiagnosticEngine diags;
        auto prog = parse_str(
            "fn void:main() {\n"
            "  for i in 0..10 { console.out(\"{i}\") }\n"
            "  for i32:j in 0..=10 { console.out(\"{j}\") }\n"
            "}\n",
            diags);
        assert(!diags.has_errors());
        auto* fn = dynamic_cast<FnDecl*>(prog.items[0].get());
        auto* f1 = dynamic_cast<ForStmt*>(fn->body->stmts[0].get());
        auto* f2 = dynamic_cast<ForStmt*>(fn->body->stmts[1].get());
        assert(f1 && !f1->inclusive && f1->var_type == nullptr);
        assert(f2 && f2->inclusive && f2->var_type != nullptr);
    }

    // 7. Rechazar sintaxis inválida (p. ej. for estilo C no autorizado en ODR-001)
    {
        DiagnosticEngine diags;
        parse_str("fn void:main() {\n  for (i16 x = 0; x <= 5; x++) { }\n}\n", diags);
        assert(diags.has_errors());
    }

    std::cout << "test_parser: todas las pruebas pasaron.\n";
    return 0;
}
