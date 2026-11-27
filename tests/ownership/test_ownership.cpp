#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "ownership/ownership_checker.hpp"
#include "parser/parser.hpp"
#include "semantic/semantic.hpp"
#include "source/source_manager.hpp"

#include <cassert>
#include <iostream>
#include <string>

namespace {

axiovar::DiagnosticEngine run_own(const std::string& src) {
    axiovar::SourceManager sm;
    uint32_t fid = sm.add_memory_file("<own_test>", src);
    axiovar::DiagnosticEngine diags;
    axiovar::Lexer lex(sm, fid, diags);
    axiovar::Parser parser(lex.tokenize(), diags);
    axiovar::Program prog = parser.parse_program();
    if (!diags.has_errors()) {
        axiovar::SemanticChecker sem(diags, 64);
        sem.check(prog);
    }
    if (!diags.has_errors()) {
        axiovar::OwnershipChecker own(diags);
        own.check(prog);
    }
    return diags;
}

bool has_code(const axiovar::DiagnosticEngine& d, const std::string& code) {
    for (const auto& item : d.diagnostics()) {
        if (item.code == code) return true;
    }
    return false;
}

} // namespace

int main() {
    // 1. Doble liberación O001
    {
        auto d = run_own(R"(
fn void:main() {
    ptr<i32>:p = alloc<i32>(4)
    free(p)
    free(p)
}
)");
        assert(d.has_errors() && has_code(d, "O001"));
    }

    // 2. Uso después de liberación O002
    {
        auto d = run_own(R"(
fn void:main() {
    ptr<i32>:p = alloc<i32>(4)
    free(p)
    p[0] = 5
}
)");
        assert(d.has_errors() && has_code(d, "O002"));
    }

    // 3. Reasignación válida tras free
    {
        auto d = run_own(R"(
fn void:main() {
    mut ptr<i32>:p = alloc<i32>(4)
    free(p)
    p = alloc<i32>(8)
    p[0] = 1
    free(p)
}
)");
        assert(!d.has_errors());
    }

    // 4. Exclusividad &mut en llamada O003
    {
        auto d = run_own(R"(
fn void:tomar(&mut i32:a, &mut i32:b) {}
fn void:main() {
    mut x := 10
    tomar(&mut x, &mut x)
}
)");
        assert(d.has_errors() && has_code(d, "O003"));
    }

    // 5. Conflicto &mut con & compartido O003
    {
        auto d = run_own(R"(
fn void:mezclar(&mut i32:a, &i32:b) {}
fn void:main() {
    mut x := 10
    mezclar(&mut x, &x)
}
)");
        assert(d.has_errors() && has_code(d, "O003"));
    }

    // 6. Múltiples préstamos compartidos & válidos
    {
        auto d = run_own(R"(
fn void:leer(&i32:a, &i32:b) {}
fn void:main() {
    x := 10
    leer(&x, &x)
}
)");
        assert(!d.has_errors());
    }

    // 7. Devolver referencia a variable local O005
    {
        auto d = run_own(R"(
fn &i32:colgante() {
    x := 42
    return &x
}
)");
        assert(d.has_errors() && has_code(d, "O005"));
    }

    // 8. Conflicto free explícito con defer free O006
    {
        auto d = run_own(R"(
fn void:main() {
    ptr<i32>:p = alloc<i32>(4)
    defer free(p)
    free(p)
}
)");
        assert(d.has_errors() && has_code(d, "O006"));
    }

    std::cout << "[PASS] ownership tests\n";
    return 0;
}
