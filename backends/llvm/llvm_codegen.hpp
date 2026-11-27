#pragma once

#include "ir/ir.hpp"

#include <string>

namespace axiovar::llvm {

class LlvmCodegen {
public:
    // Emite LLVM IR textual (.ll) a partir de la IR independiente de Axiovar
    std::string emit_module(const ir::IrModule& mod);

private:
    std::string map_type(const ir::IrTypePtr& t);
    static std::string llvm_escape(const std::string& s, size_t& out_len);
};

} // namespace axiovar::llvm
