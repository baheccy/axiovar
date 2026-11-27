#pragma once

#include "ast/ast.hpp"

#include <ostream>
#include <string>

namespace axiovar {

class AstPrinter {
public:
    explicit AstPrinter(std::ostream& os);

    void print(const Program& prog);
    std::string type_to_string(const TypeNode& t) const;

private:
    std::ostream& os_;
    int indent_ = 0;

    void write_indent() const;
    void print_item(const Item& item);
    void print_fn(const FnDecl& fn);
    void print_stmt(const Stmt& stmt);
    void print_expr(const Expr& expr);
    void print_pattern(const Pattern& pat);
};

} // namespace axiovar
