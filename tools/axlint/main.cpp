#include "ast/ast.hpp"
#include "diagnostics/diagnostic.hpp"
#include "lexer/lexer.hpp"
#include "modules/module_resolver.hpp"
#include "ownership/ownership_checker.hpp"
#include "parser/parser.hpp"
#include "semantic/semantic.hpp"
#include "source/source_manager.hpp"

#include <iostream>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

struct VarTrack {
    std::string name;
    axiovar::SourceSpan span;
    bool is_mut = false;
    bool read = false;
    bool reassigned = false;
};

class LintPass {
public:
    explicit LintPass(axiovar::DiagnosticEngine& diags) : diags_(diags) {}

    void run(const axiovar::Program& prog) {
        for (const auto& item : prog.items) {
            if (const auto* fn = dynamic_cast<const axiovar::FnDecl*>(item.get())) {
                if (!fn->body) continue;
                vars_.clear();
                scopes_.emplace_back();
                scan_block(*fn->body);
                flush_scope();
            }
        }
    }

private:
    axiovar::DiagnosticEngine& diags_;
    std::vector<VarTrack> vars_;
    std::vector<std::vector<size_t>> scopes_;

    void flush_scope() {
        if (scopes_.empty()) return;
        for (size_t idx : scopes_.back()) {
            const auto& v = vars_[idx];
            if (!v.name.empty() && v.name[0] != '_') {
                if (!v.read) {
                    diags_.warning("L001", "Variable local no utilizada: '" + v.name + "'", v.span,
                                   "Use '_" + v.name + "' si desea silenciar este aviso");
                } else if (v.is_mut && !v.reassigned) {
                    diags_.warning("L002", "Variable declarada 'mut' nunca se reasigna: '" + v.name + "'", v.span,
                                   "Considere hacerla inmutable omitiendo 'mut'");
                }
            }
        }
        scopes_.pop_back();
    }

    void mark_read(const std::string& name) {
        for (auto it = vars_.rbegin(); it != vars_.rend(); ++it) {
            if (it->name == name) {
                it->read = true;
                return;
            }
        }
    }

    void mark_reassigned(const std::string& name) {
        for (auto it = vars_.rbegin(); it != vars_.rend(); ++it) {
            if (it->name == name) {
                it->reassigned = true;
                return;
            }
        }
    }

    void scan_expr(const axiovar::Expr* e) {
        if (!e) return;
        if (const auto* id = dynamic_cast<const axiovar::IdentExpr*>(e)) {
            mark_read(id->name);
        } else if (const auto* un = dynamic_cast<const axiovar::UnaryExpr*>(e)) {
            if (un->op == axiovar::UnaryOp::AddrOfMut) {
                if (const auto* tid = dynamic_cast<const axiovar::IdentExpr*>(un->operand.get())) {
                    mark_read(tid->name);
                    mark_reassigned(tid->name);
                }
            }
            scan_expr(un->operand.get());
        } else if (const auto* bi = dynamic_cast<const axiovar::BinaryExpr*>(e)) {
            scan_expr(bi->left.get());
            scan_expr(bi->right.get());
        } else if (const auto* gr = dynamic_cast<const axiovar::GroupingExpr*>(e)) {
            scan_expr(gr->inner.get());
        } else if (const auto* ca = dynamic_cast<const axiovar::CastExpr*>(e)) {
            scan_expr(ca->expr.get());
        } else if (const auto* te = dynamic_cast<const axiovar::TryExpr*>(e)) {
            scan_expr(te->operand.get());
        } else if (const auto* ce = dynamic_cast<const axiovar::CallExpr*>(e)) {
            if (const auto* fe = dynamic_cast<const axiovar::FieldExpr*>(ce->callee.get())) {
                if (const auto* obj_id = dynamic_cast<const axiovar::IdentExpr*>(fe->object.get())) {
                    mark_read(obj_id->name);
                    if (fe->field == "push" || fe->field == "pop") mark_reassigned(obj_id->name);
                    if (obj_id->name == "console" &&
                        (fe->field == "out" || fe->field == "raw" || fe->field == "err")) {
                        for (const auto& a : ce->args) {
                            if (const auto* sl = dynamic_cast<const axiovar::StringLitExpr*>(a.get())) {
                                const std::string& txt = sl->decoded;
                                for (size_t i = 0; i < txt.size(); ++i) {
                                    if (txt[i] == '{') {
                                        if (i + 1 < txt.size() && txt[i + 1] == '{') { ++i; continue; }
                                        size_t cl = txt.find('}', i + 1);
                                        if (cl == std::string::npos) break;
                                        std::string cur;
                                        for (size_t j = i + 1; j < cl; ++j) {
                                            unsigned char ch = static_cast<unsigned char>(txt[j]);
                                            if (std::isalnum(ch) || ch == '_') cur.push_back(static_cast<char>(ch));
                                            else {
                                                if (!cur.empty()) { mark_read(cur); cur.clear(); }
                                            }
                                        }
                                        if (!cur.empty()) mark_read(cur);
                                        i = cl;
                                    }
                                }
                            }
                        }
                    }
                }
            }
            scan_expr(ce->callee.get());
            for (const auto& a : ce->args) scan_expr(a.get());
        } else if (const auto* ie = dynamic_cast<const axiovar::IndexExpr*>(e)) {
            scan_expr(ie->object.get());
            scan_expr(ie->index.get());
        } else if (const auto* fe = dynamic_cast<const axiovar::FieldExpr*>(e)) {
            scan_expr(fe->object.get());
        } else if (const auto* al = dynamic_cast<const axiovar::ArrayLitExpr*>(e)) {
            for (const auto& el : al->elements) scan_expr(el.get());
        } else if (const auto* sl = dynamic_cast<const axiovar::StructLitExpr*>(e)) {
            for (const auto& [_, fv] : sl->fields) scan_expr(fv.get());
        } else if (const auto* ax = dynamic_cast<const axiovar::AllocExpr*>(e)) {
            scan_expr(ax->count.get());
        } else if (const auto* sp = dynamic_cast<const axiovar::SpawnExpr*>(e)) {
            scan_block(*sp->body);
        }
    }

    void scan_block(const axiovar::BlockStmt& b) {
        scopes_.emplace_back();
        for (const auto& s : b.stmts) {
            if (s) scan_stmt(*s);
        }
        flush_scope();
    }

    void scan_stmt(const axiovar::Stmt& s) {
        if (const auto* b = dynamic_cast<const axiovar::BlockStmt*>(&s)) {
            scan_block(*b);
        } else if (const auto* d = dynamic_cast<const axiovar::VarDeclStmt*>(&s)) {
            scan_expr(d->init.get());
            size_t idx = vars_.size();
            vars_.push_back(VarTrack{d->name, d->span, d->mutability == axiovar::Mutability::Mut, false, false});
            scopes_.back().push_back(idx);
        } else if (const auto* a = dynamic_cast<const axiovar::AssignStmt*>(&s)) {
            scan_expr(a->value.get());
            if (const auto* id = dynamic_cast<const axiovar::IdentExpr*>(a->target.get())) {
                mark_reassigned(id->name);
                if (a->op != axiovar::AssignOp::Assign) mark_read(id->name);
            } else {
                scan_expr(a->target.get());
            }
        } else if (const auto* r = dynamic_cast<const axiovar::ReturnStmt*>(&s)) {
            scan_expr(r->value.get());
        } else if (const auto* df = dynamic_cast<const axiovar::DeferStmt*>(&s)) {
            if (df->stmt) scan_stmt(*df->stmt);
        } else if (const auto* es = dynamic_cast<const axiovar::ExprStmt*>(&s)) {
            scan_expr(es->expr.get());
        } else if (const auto* ifs = dynamic_cast<const axiovar::IfStmt*>(&s)) {
            for (const auto& br : ifs->branches) {
                scan_expr(br.cond.get());
                if (const auto* bb = dynamic_cast<const axiovar::BlockStmt*>(br.body.get())) {
                    if (bb->stmts.empty()) diags_.warning("L003", "Bloque 'if'/'elif' vacío", br.body->span);
                }
                if (br.body) scan_stmt(*br.body);
            }
            if (ifs->else_body) scan_stmt(*ifs->else_body);
        } else if (const auto* wh = dynamic_cast<const axiovar::WhileStmt*>(&s)) {
            scan_expr(wh->cond.get());
            scan_block(*wh->body);
        } else if (const auto* fr = dynamic_cast<const axiovar::ForStmt*>(&s)) {
            scan_expr(fr->start.get());
            scan_expr(fr->end.get());
            scan_block(*fr->body);
        } else if (const auto* lp = dynamic_cast<const axiovar::LoopStmt*>(&s)) {
            scan_block(*lp->body);
        } else if (const auto* sw = dynamic_cast<const axiovar::SwitchStmt*>(&s)) {
            scan_expr(sw->subject.get());
            for (const auto& arm : sw->arms) {
                if (arm.body) scan_stmt(*arm.body);
            }
        }
    }
};

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Uso: axlint <archivo.axv>\n";
        return 1;
    }

    std::string path = argv[1];
    axiovar::SourceManager sm;
    std::string err;
    auto fid = sm.load_file(path, err);
    if (!fid) {
        std::cerr << "error: " << err << "\n";
        return 1;
    }

    axiovar::DiagnosticEngine diags;
    axiovar::Lexer lex(sm, *fid, diags);
    auto toks = lex.tokenize();
    axiovar::Parser parser(std::move(toks), diags);
    axiovar::Program prog = parser.parse_program();

    if (!diags.has_errors()) {
        LintPass linter(diags);
        linter.run(prog);
    }

    axiovar::ModuleResolver resolver(sm, diags, "");
    axiovar::ResolvedProgram res = resolver.resolve(std::move(prog), path);

    if (!diags.has_errors()) {
        axiovar::SemanticChecker sem(diags, 64);
        sem.set_module_aliases(res.module_aliases);
        sem.check(res.program);
    }
    if (!diags.has_errors()) {
        axiovar::OwnershipChecker own(diags);
        own.check(res.program);
    }

    if (!diags.diagnostics().empty()) {
        diags.render_all(sm, std::cerr);
    } else {
        std::cout << "axlint: sin problemas en '" << path << "'\n";
    }
    return diags.has_errors() ? 1 : 0;
}
