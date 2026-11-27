#pragma once

#include "ir/ir.hpp"

namespace axiovar::ir {

class Optimizer {
public:
    // Ejecuta pases de optimización preservando exactamente la semántica modular e IEEE 754
    void optimize(IrModule& mod);

private:
    void fold_constants(IrFunction& fn);
};

} // namespace axiovar::ir
