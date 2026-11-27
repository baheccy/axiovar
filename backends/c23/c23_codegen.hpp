#pragma once

#include "ir/ir.hpp"

#include <string>
#include <unordered_map>

namespace axiovar::c23 {

class C23Codegen {
public:
    std::string emit_header(const ir::IrModule& mod, const std::string& guard = "AXIOVAR_GENERATED_H");
    std::string emit_cpp_wrapper(const ir::IrModule& mod, const std::string& c_header_name);
    std::string emit_source(const ir::IrModule& mod, const std::string& c_header_name = {});

private:
    std::unordered_map<std::string, std::string> extra_typedefs_;
    std::string extra_defs_code_;

    std::string map_type(const ir::IrTypePtr& t);
    std::string mangle_type(const ir::IrTypePtr& t);
    static std::string escape_c_string(const std::string& s);
    void collect_composite_typedefs(const ir::IrModule& mod);
};

} // namespace axiovar::c23
