#include "modules/module_resolver.hpp"

#include "lexer/lexer.hpp"
#include "packages/manifest.hpp"
#include "parser/parser.hpp"

#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

namespace axiovar {

namespace {

std::string mangle_prefix(const std::vector<std::string>& path) {
    std::string out = "__axvmod";
    for (const auto& s : path) out += "_" + s;
    out += "__";
    return out;
}

void rewrite_idents_in_expr(Expr* e, const std::unordered_map<std::string, std::string>& rename_map);
void rewrite_idents_in_stmt(Stmt* s, const std::unordered_map<std::string, std::string>& rename_map);

void rewrite_idents_in_expr(Expr* e, const std::unordered_map<std::string, std::string>& rename_map) {
    if (!e) return;
    if (auto* id = dynamic_cast<IdentExpr*>(e)) {
        auto it = rename_map.find(id->name);
        if (it != rename_map.end()) id->name = it->second;
    } else if (auto* un = dynamic_cast<UnaryExpr*>(e)) {
        rewrite_idents_in_expr(un->operand.get(), rename_map);
    } else if (auto* bi = dynamic_cast<BinaryExpr*>(e)) {
        rewrite_idents_in_expr(bi->left.get(), rename_map);
        rewrite_idents_in_expr(bi->right.get(), rename_map);
    } else if (auto* gr = dynamic_cast<GroupingExpr*>(e)) {
        rewrite_idents_in_expr(gr->inner.get(), rename_map);
    } else if (auto* ca = dynamic_cast<CastExpr*>(e)) {
        rewrite_idents_in_expr(ca->expr.get(), rename_map);
    } else if (auto* te = dynamic_cast<TryExpr*>(e)) {
        rewrite_idents_in_expr(te->operand.get(), rename_map);
    } else if (auto* ce = dynamic_cast<CallExpr*>(e)) {
        rewrite_idents_in_expr(ce->callee.get(), rename_map);
        for (auto& a : ce->args) rewrite_idents_in_expr(a.get(), rename_map);
    } else if (auto* ie = dynamic_cast<IndexExpr*>(e)) {
        rewrite_idents_in_expr(ie->object.get(), rename_map);
        rewrite_idents_in_expr(ie->index.get(), rename_map);
    } else if (auto* fe = dynamic_cast<FieldExpr*>(e)) {
        rewrite_idents_in_expr(fe->object.get(), rename_map);
    } else if (auto* al = dynamic_cast<ArrayLitExpr*>(e)) {
        for (auto& el : al->elements) rewrite_idents_in_expr(el.get(), rename_map);
    } else if (auto* sl = dynamic_cast<StructLitExpr*>(e)) {
        for (auto& [_, fv] : sl->fields) rewrite_idents_in_expr(fv.get(), rename_map);
    } else if (auto* ax = dynamic_cast<AllocExpr*>(e)) {
        rewrite_idents_in_expr(ax->count.get(), rename_map);
    } else if (auto* sp = dynamic_cast<SpawnExpr*>(e)) {
        rewrite_idents_in_stmt(sp->body.get(), rename_map);
    }
}

void rewrite_idents_in_stmt(Stmt* s, const std::unordered_map<std::string, std::string>& rename_map) {
    if (!s) return;
    if (auto* b = dynamic_cast<BlockStmt*>(s)) {
        for (auto& st : b->stmts) rewrite_idents_in_stmt(st.get(), rename_map);
    } else if (auto* d = dynamic_cast<VarDeclStmt*>(s)) {
        rewrite_idents_in_expr(d->init.get(), rename_map);
    } else if (auto* a = dynamic_cast<AssignStmt*>(s)) {
        rewrite_idents_in_expr(a->target.get(), rename_map);
        rewrite_idents_in_expr(a->value.get(), rename_map);
    } else if (auto* r = dynamic_cast<ReturnStmt*>(s)) {
        rewrite_idents_in_expr(r->value.get(), rename_map);
    } else if (auto* df = dynamic_cast<DeferStmt*>(s)) {
        rewrite_idents_in_stmt(df->stmt.get(), rename_map);
    } else if (auto* es = dynamic_cast<ExprStmt*>(s)) {
        rewrite_idents_in_expr(es->expr.get(), rename_map);
    } else if (auto* ifs = dynamic_cast<IfStmt*>(s)) {
        for (auto& br : ifs->branches) {
            rewrite_idents_in_expr(br.cond.get(), rename_map);
            rewrite_idents_in_stmt(br.body.get(), rename_map);
        }
        rewrite_idents_in_stmt(ifs->else_body.get(), rename_map);
    } else if (auto* wh = dynamic_cast<WhileStmt*>(s)) {
        rewrite_idents_in_expr(wh->cond.get(), rename_map);
        rewrite_idents_in_stmt(wh->body.get(), rename_map);
    } else if (auto* fr = dynamic_cast<ForStmt*>(s)) {
        rewrite_idents_in_expr(fr->start.get(), rename_map);
        rewrite_idents_in_expr(fr->end.get(), rename_map);
        rewrite_idents_in_stmt(fr->body.get(), rename_map);
    } else if (auto* lp = dynamic_cast<LoopStmt*>(s)) {
        rewrite_idents_in_stmt(lp->body.get(), rename_map);
    } else if (auto* sw = dynamic_cast<SwitchStmt*>(s)) {
        rewrite_idents_in_expr(sw->subject.get(), rename_map);
        for (auto& arm : sw->arms) rewrite_idents_in_stmt(arm.body.get(), rename_map);
    }
}

} // namespace

ModuleResolver::ModuleResolver(SourceManager& sm, DiagnosticEngine& diags, std::string exe_dir)
    : sm_(sm), diags_(diags), exe_dir_(std::move(exe_dir)) {}

std::string ModuleResolver::locate_std_dir() const {
    if (const char* env = std::getenv("AXIOVAR_STD_DIR")) {
        if (fs::exists(env)) return env;
    }
    std::vector<fs::path> candidates;
    if (!exe_dir_.empty()) {
        candidates.push_back(fs::path(exe_dir_) / "std");
        candidates.push_back(fs::path(exe_dir_) / "../std");
        candidates.push_back(fs::path(exe_dir_) / "../../std");
    }
    candidates.push_back("std");
    candidates.push_back("axiovar/std");
    candidates.push_back("../std");
    for (const auto& c : candidates) {
        std::error_code ec;
        if (fs::exists(c, ec) && fs::is_directory(c, ec)) {
            return fs::weakly_canonical(c, ec).string();
        }
    }
    return "std";
}

std::string ModuleResolver::resolve_import_path(const std::vector<std::string>& mod_path,
                                                const std::string& from_dir,
                                                const SourceSpan& span) {
    if (mod_path.empty()) return {};

    // Catálogo oficial std.* (8 módulos)
    if (mod_path[0] == "std" && mod_path.size() >= 2) {
        if (mod_path[1] == "io") {
            diags_.error("M003",
                         "El módulo 'std.io' requiere decisión del propietario (ODR-003); use 'std.fs' o 'std.console'",
                         span);
            return {};
        }
        std::string std_dir = locate_std_dir();
        fs::path p = fs::path(std_dir) / mod_path[1] / (mod_path[1] + ".axv");
        std::error_code ec;
        if (fs::exists(p, ec)) return fs::weakly_canonical(p, ec).string();
        diags_.error("M001", "Módulo estándar no encontrado: 'std." + mod_path[1] + "'", span);
        return {};
    }

    // Módulos locales relativos al archivo fuente
    fs::path rel;
    for (const auto& seg : mod_path) rel /= seg;
    std::vector<fs::path> local_cands = {
        fs::path(from_dir) / (rel.string() + ".axv"),
        fs::path(from_dir) / rel / (mod_path.back() + ".axv")
    };
    for (const auto& c : local_cands) {
        std::error_code ec;
        if (fs::exists(c, ec)) return fs::weakly_canonical(c, ec).string();
    }

    // Dependencias en axiovar.toml cercano
    if (auto manifest_path = pkg::find_manifest_upwards(from_dir)) {
        std::string err;
        if (auto manifest = pkg::PackageManifest::load_file(*manifest_path, err)) {
            auto dep_it = manifest->dependencies.find(mod_path[0]);
            if (dep_it != manifest->dependencies.end() && !dep_it->second.path.empty()) {
                fs::path base_pkg = fs::path(*manifest_path).parent_path() / dep_it->second.path;
                fs::path entry = (mod_path.size() == 1)
                                     ? (base_pkg / "src" / (mod_path[0] + ".axv"))
                                     : (base_pkg / "src" / (mod_path.back() + ".axv"));
                std::error_code ec;
                if (!fs::exists(entry, ec)) {
                    entry = base_pkg / (mod_path.back() + ".axv");
                }
                if (fs::exists(entry, ec)) return fs::weakly_canonical(entry, ec).string();
            }
        }
    }

    std::string full_name;
    for (size_t i = 0; i < mod_path.size(); ++i) {
        if (i > 0) full_name += ".";
        full_name += mod_path[i];
    }
    diags_.error("M001", "No se pudo resolver el módulo importado '" + full_name + "'", span);
    return {};
}

void ModuleResolver::load_module(const std::vector<std::string>& mod_path,
                                 const std::string& from_dir,
                                 const SourceSpan& span,
                                 ResolvedProgram& out) {
    std::string path = resolve_import_path(mod_path, from_dir, span);
    if (path.empty()) return;

    std::string alias = mod_path.back();
    std::string prefix = mangle_prefix(mod_path);

    if (active_stack_.contains(path)) {
        diags_.error("M002", "Dependencia circular detectada al importar '" + path + "'", span);
        return;
    }
    if (loaded_paths_.contains(path)) {
        return;
    }

    std::string load_err;
    auto fid = sm_.load_file(path, load_err);
    if (!fid) {
        diags_.error("M001", load_err, span);
        return;
    }

    active_stack_.insert(path);
    Lexer lex(sm_, *fid, diags_);
    auto toks = lex.tokenize();
    Parser parser(std::move(toks), diags_);
    Program sub = parser.parse_program();

    std::string sub_dir = fs::path(path).parent_path().string();

    // Resolver importaciones transitivas primero
    for (const auto& item : sub.items) {
        if (const auto* imp = dynamic_cast<const ImportItem*>(item.get())) {
            load_module(imp->path, sub_dir, imp->span, out);
        }
    }

    // Construir mapa de renombrado local para no colisionar entre módulos std/locales
    std::unordered_map<std::string, std::string> rename_map;
    for (const auto& item : sub.items) {
        if (const auto* fn = dynamic_cast<const FnDecl*>(item.get())) {
            if (!fn->is_extern) {
                rename_map[fn->name] = prefix + fn->name;
            }
        } else if (const auto* c = dynamic_cast<const ConstItem*>(item.get())) {
            rename_map[c->name] = prefix + c->name;
        }
    }

    // Exportar símbolos públicos bajo el alias del módulo y fusionar al programa resuelto
    for (auto& item : sub.items) {
        if (dynamic_cast<ImportItem*>(item.get())) continue;

        if (auto* fn = dynamic_cast<FnDecl*>(item.get())) {
            if (fn->is_extern) {
                out.module_aliases[alias][fn->name] = fn->name;
            } else {
                std::string orig = fn->name;
                fn->name = rename_map[orig];
                rewrite_idents_in_stmt(fn->body.get(), rename_map);
                if (fn->is_pub) {
                    out.module_aliases[alias][orig] = fn->name;
                }
            }
            out.program.items.push_back(std::move(item));
        } else if (auto* c = dynamic_cast<ConstItem*>(item.get())) {
            std::string orig = c->name;
            c->name = rename_map[orig];
            rewrite_idents_in_expr(c->value.get(), rename_map);
            if (c->is_pub) {
                out.module_aliases[alias][orig] = c->name;
            }
            out.program.items.push_back(std::move(item));
        } else if (auto* im = dynamic_cast<ImplItem*>(item.get())) {
            for (auto& m : im->methods) rewrite_idents_in_stmt(m->body.get(), rename_map);
            out.program.items.push_back(std::move(item));
        } else {
            out.program.items.push_back(std::move(item));
        }
    }

    active_stack_.erase(path);
    loaded_paths_.insert(path);
}

ResolvedProgram ModuleResolver::resolve(Program root_prog, const std::string& root_file_path) {
    ResolvedProgram out;
    loaded_paths_.clear();
    active_stack_.clear();

    std::error_code ec;
    fs::path abs_root = fs::weakly_canonical(root_file_path, ec);
    std::string raw_dir = ec ? fs::path(root_file_path).parent_path().string()
                              : abs_root.parent_path().string();
    std::string root_dir = raw_dir.empty() ? std::string(".") : raw_dir;

    for (const auto& item : root_prog.items) {
        if (const auto* imp = dynamic_cast<const ImportItem*>(item.get())) {
            load_module(imp->path, root_dir, imp->span, out);
        }
    }

    for (auto& item : root_prog.items) {
        if (!dynamic_cast<ImportItem*>(item.get())) {
            out.program.items.push_back(std::move(item));
        }
    }

    return out;
}

} // namespace axiovar
