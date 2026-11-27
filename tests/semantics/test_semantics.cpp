#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "parser/parser.hpp"
#include "semantic/semantic.hpp"
#include "source/source_manager.hpp"

#include <cassert>
#include <iostream>
#include <string>

using namespace axiovar;

static bool check_ok(const std::string& src, DiagnosticEngine& diags) {
    SourceManager sm;
    uint32_t fid = sm.add_memory_file("<test>", src);
    Lexer l(sm, fid, diags);
    auto toks = l.tokenize();
    Parser p(std::move(toks), diags);
    auto prog = p.parse_program();
    if (!diags.has_errors()) {
        SemanticChecker sem(diags, 64);
        sem.check(prog);
    }
    return !diags.has_errors();
}

int main() {
    // 1. Inmutabilidad por defecto rechaza reasignación
    {
        DiagnosticEngine diags;
        bool ok = check_ok("fn void:main() {\n  x := 10\n  x = 20\n}\n", diags);
        assert(!ok && diags.has_errors());
    }

    // 2. Variable inmutable sin inicializador rechazada; mut sin inicializador permitida
    {
        DiagnosticEngine diags1;
        assert(!check_ok("fn void:main() {\n  i32:x\n}\n", diags1));

        DiagnosticEngine diags2;
        assert(check_ok("fn void:main() {\n  mut i32:x\n  x = 5\n}\n", diags2));
    }

    // 3. Prohibido unsigned sobre flotantes (Sección 4.6)
    {
        DiagnosticEngine diags;
        assert(!check_ok("fn void:main() {\n  unsigned f32:x = 1.0\n}\n", diags));
    }

    // 4. Prohibido mezclar signed y unsigned en operación (Sección 4.17)
    {
        DiagnosticEngine diags;
        assert(!check_ok("fn void:main() {\n  i32:a = 1\n  u32:b = 2\n  c := a + b\n}\n", diags));
    }

    // 5. Prohibido convertir bool ni siquiera con 'as' (Sección 4.17)
    {
        DiagnosticEngine diags1;
        assert(!check_ok("fn void:main() {\n  x := true as i32\n}\n", diags1));

        DiagnosticEngine diags2;
        assert(!check_ok("fn void:main() {\n  x := 1 as bool\n}\n", diags2));
    }

    // 6. Interpolación exclusiva en console.out / raw / err (Sección 4.18)
    {
        DiagnosticEngine diags_ok;
        assert(check_ok(
            "fn void:main() {\n"
            "  x := 42\n"
            "  console.out(\"x = {x}\")\n"
            "  console.raw(\"llaves {{ok}}\")\n"
            "  console.err(\"err = {x}\")\n"
            "  s := \"solo llaves literales {{x}}\"\n"
            "}\n",
            diags_ok));

        DiagnosticEngine diags_bad;
        assert(!check_ok(
            "fn void:main() {\n"
            "  x := 42\n"
            "  s := \"interpolacion prohibida {x}\"\n"
            "}\n",
            diags_bad));
    }

    // 7. Switch no exhaustivo debe reportar error
    {
        DiagnosticEngine diags;
        assert(!check_ok(
            "fn void:main() {\n"
            "  x := 1\n"
            "  switch x {\n"
            "    1 => console.out(\"uno\")\n"
            "  }\n"
            "}\n",
            diags));
    }

    // 8. &mut sobre variable inmutable debe fallar; mutar dentro de &mut T debe funcionar y dentro de &T debe fallar
    {
        DiagnosticEngine diags;
        assert(!check_ok(
            "fn void:inc(&mut i32:n) { n += 1 }\n"
            "fn void:main() {\n"
            "  x := 1\n"
            "  inc(&mut x)\n"
            "}\n",
            diags));

        DiagnosticEngine diags_mut_ok;
        assert(check_ok(
            "fn void:inc(&mut i32:n) { n += 1 }\n"
            "fn void:main() {\n"
            "  mut x := 1\n"
            "  inc(&mut x)\n"
            "}\n",
            diags_mut_ok));

        DiagnosticEngine diags_imm_ref;
        assert(!check_ok(
            "fn void:bad(&i32:n) { n += 1 }\n",
            diags_imm_ref));
    }

    std::cout << "test_semantics: todas las pruebas pasaron.\n";
    return 0;
}
