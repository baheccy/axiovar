#include "optimizer/optimizer.hpp"

#include <cstring>
#include <unordered_map>

namespace axiovar::ir {

namespace {

uint64_t mask_bits(uint16_t width) {
    if (width >= 64) return ~0ULL;
    if (width == 0) return 0ULL;
    return (1ULL << width) - 1ULL;
}

int64_t wrap_signed(uint64_t bits, uint16_t width) {
    if (width == 0) return 0;
    if (width >= 64) {
        int64_t out;
        std::memcpy(&out, &bits, sizeof(out));
        return out;
    }
    uint64_t m = bits & mask_bits(width);
    uint64_t sign_bit = 1ULL << (width - 1);
    if (m & sign_bit) m |= ~mask_bits(width);
    int64_t out;
    std::memcpy(&out, &m, sizeof(out));
    return out;
}

uint64_t to_u64(int64_t v) {
    uint64_t u;
    std::memcpy(&u, &v, sizeof(u));
    return u;
}

} // namespace

void Optimizer::optimize(IrModule& mod) {
    for (auto& fn : mod.functions) {
        if (!fn.is_extern) {
            fold_constants(fn);
        }
    }
}

void Optimizer::fold_constants(IrFunction& fn) {
    struct ConstVal {
        bool is_int = false;
        int64_t i = 0;
        IrTypePtr type;
    };

    std::unordered_map<uint32_t, ConstVal> consts;

    for (auto& bb : fn.blocks) {
        for (auto& inst : bb.insts) {
            if (inst.op == IrOp::ConstInt && inst.type && inst.type->bits <= 64) {
                int64_t val = inst.type->is_signed
                                  ? wrap_signed(to_u64(inst.int_val), inst.type->bits)
                                  : static_cast<int64_t>(to_u64(inst.int_val) & mask_bits(inst.type->bits));
                consts[inst.dest] = ConstVal{true, val, inst.type};
                continue;
            }

            if (inst.args.size() == 1 && inst.type && inst.type->kind == IrType::Kind::Int &&
                inst.type->bits <= 64 && consts.contains(inst.args[0])) {
                uint16_t w = inst.type->bits;
                bool s = inst.type->is_signed;
                int64_t a = consts[inst.args[0]].i;
                if (inst.op == IrOp::INTEGER_NEG_WRAP) {
                    int64_t res = s ? wrap_signed(0ULL - to_u64(a), w)
                                    : static_cast<int64_t>((0ULL - to_u64(a)) & mask_bits(w));
                    inst.op = IrOp::ConstInt;
                    inst.args.clear();
                    inst.int_val = res;
                    consts[inst.dest] = ConstVal{true, res, inst.type};
                    continue;
                }
                if (inst.op == IrOp::INTEGER_CAST_WRAP) {
                    int64_t res = s ? wrap_signed(to_u64(a), w)
                                    : static_cast<int64_t>(to_u64(a) & mask_bits(w));
                    inst.op = IrOp::ConstInt;
                    inst.args.clear();
                    inst.int_val = res;
                    consts[inst.dest] = ConstVal{true, res, inst.type};
                    continue;
                }
            }

            if (inst.args.size() == 2 && inst.type && inst.type->kind == IrType::Kind::Int &&
                inst.type->bits <= 64 && consts.contains(inst.args[0]) && consts.contains(inst.args[1])) {
                uint16_t w = inst.type->bits;
                bool s = inst.type->is_signed;
                int64_t a = consts[inst.args[0]].i;
                int64_t b = consts[inst.args[1]].i;
                bool folded = true;
                int64_t res = 0;

                switch (inst.op) {
                    case IrOp::INTEGER_ADD_WRAP:
                        res = s ? wrap_signed(to_u64(a) + to_u64(b), w)
                                : static_cast<int64_t>((to_u64(a) + to_u64(b)) & mask_bits(w));
                        break;
                    case IrOp::INTEGER_SUB_WRAP:
                        res = s ? wrap_signed(to_u64(a) - to_u64(b), w)
                                : static_cast<int64_t>((to_u64(a) - to_u64(b)) & mask_bits(w));
                        break;
                    case IrOp::INTEGER_MUL_WRAP:
                        res = s ? wrap_signed(to_u64(a) * to_u64(b), w)
                                : static_cast<int64_t>((to_u64(a) * to_u64(b)) & mask_bits(w));
                        break;
                    case IrOp::INTEGER_DIV_DEFINED:
                        if (s) {
                            int64_t sa = wrap_signed(to_u64(a), w);
                            int64_t sb = wrap_signed(to_u64(b), w);
                            int64_t mn = (w >= 64) ? INT64_MIN : -(1LL << (w - 1));
                            if (sb == 0) res = 0;
                            else if (sa == mn && sb == -1) res = mn;
                            else res = wrap_signed(to_u64(sa / sb), w);
                        } else {
                            uint64_t ua = to_u64(a) & mask_bits(w);
                            uint64_t ub = to_u64(b) & mask_bits(w);
                            res = (ub == 0) ? 0 : static_cast<int64_t>((ua / ub) & mask_bits(w));
                        }
                        break;
                    case IrOp::INTEGER_REM_DEFINED:
                        if (s) {
                            int64_t sa = wrap_signed(to_u64(a), w);
                            int64_t sb = wrap_signed(to_u64(b), w);
                            int64_t mn = (w >= 64) ? INT64_MIN : -(1LL << (w - 1));
                            if (sb == 0) res = sa;
                            else if (sa == mn && sb == -1) res = 0;
                            else res = wrap_signed(to_u64(sa % sb), w);
                        } else {
                            uint64_t ua = to_u64(a) & mask_bits(w);
                            uint64_t ub = to_u64(b) & mask_bits(w);
                            res = static_cast<int64_t>((ub == 0 ? ua : (ua % ub)) & mask_bits(w));
                        }
                        break;
                    default:
                        folded = false;
                        break;
                }

                if (folded) {
                    inst.op = IrOp::ConstInt;
                    inst.args.clear();
                    inst.int_val = res;
                    consts[inst.dest] = ConstVal{true, res, inst.type};
                }
            }
        }
    }
}

} // namespace axiovar::ir
