#include "ir/ir_builder.hpp"
#include "lexer/lexer.hpp"
#include "optimizer/optimizer.hpp"
#include "parser/parser.hpp"
#include "source/source_manager.hpp"

extern "C" {
#include "axiovar_rt.h"
}

#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
#include <vector>

namespace {

int64_t eval_ir_fold(const std::string& src) {
    axiovar::SourceManager sm;
    uint32_t fid = sm.add_memory_file("<arith>", src);
    axiovar::DiagnosticEngine diags;
    axiovar::Lexer lex(sm, fid, diags);
    axiovar::Parser parser(lex.tokenize(), diags);
    axiovar::Program prog = parser.parse_program();
    assert(!diags.has_errors());
    axiovar::ir::IrBuilder b(diags, 64);
    auto mod = b.build(prog);
    axiovar::ir::Optimizer opt;
    opt.optimize(mod);
    assert(!mod.functions.empty());
    const auto& fn = mod.functions[0];
    for (const auto& inst : fn.blocks[0].insts) {
        if (inst.op == axiovar::ir::IrOp::RET && !inst.args.empty()) {
            uint32_t rv = inst.args[0];
            for (const auto& ins2 : fn.blocks[0].insts) {
                if (ins2.dest == rv && ins2.op == axiovar::ir::IrOp::ConstInt) {
                    return ins2.int_val;
                }
            }
        }
    }
    return 0;
}

void test_modular_wrap_and_div() {
    // Wrap-around signed i4, i8, i16, i32, i64
    assert(axv_add_i(7, 1, 4) == -8);
    assert(axv_sub_i(-8, 1, 4) == 7);
    assert(axv_add_i(127, 1, 8) == -128);
    assert(axv_sub_i(-128, 1, 8) == 127);
    assert(axv_mul_i(20, 20, 8) == -112); // 400 mod 256 = 144 -> -112
    assert(axv_add_i(INT64_MAX, 1, 64) == INT64_MIN);
    assert(axv_sub_i(INT64_MIN, 1, 64) == INT64_MAX);

    // Wrap-around unsigned u4, u8, u64
    assert(axv_add_u(15, 1, 4) == 0);
    assert(axv_sub_u(0, 1, 4) == 15);
    assert(axv_add_u(255, 1, 8) == 0);
    assert(axv_sub_u(0, 1, 8) == 255);
    assert(axv_add_u(UINT64_MAX, 1, 64) == 0ULL);

    // Division & modulo defined by Axiovar rules
    assert(axv_div_i(42, 0, 32) == 0);
    assert(axv_rem_i(42, 0, 32) == 42);
    assert(axv_div_u(42, 0, 32) == 0);
    assert(axv_rem_u(42, 0, 32) == 42);

    // MIN / -1 = MIN, MIN % -1 = 0
    assert(axv_div_i(-8, -1, 4) == -8);
    assert(axv_rem_i(-8, -1, 4) == 0);
    assert(axv_div_i(-128, -1, 8) == -128);
    assert(axv_rem_i(-128, -1, 8) == 0);
    assert(axv_div_i(INT64_MIN, -1, 64) == INT64_MIN);
    assert(axv_rem_i(INT64_MIN, -1, 64) == 0);

    // Negación de MIN conserva MIN en módulo 2^N
    assert(axv_neg_i(-128, 8) == -128);
    assert(axv_neg_i(-8, 4) == -8);
}

void test_bigint_widths() {
    for (uint16_t w : std::vector<uint16_t>{128, 256, 512, 1024}) {
        axv_bigint one = axv_big_from_u64(1);
        axv_bigint max_u = axv_big_sub(axv_big_shl(one, w, w, false), one, w, false);
        axv_bigint wrapped = axv_big_add(max_u, one, w, false);
        assert(axv_big_to_u64(wrapped) == 0);

        // Division por cero en 128..1024 bits
        axv_bigint x = axv_big_from_u64(12345);
        axv_bigint zero = axv_big_from_u64(0);
        assert(axv_big_cmp(axv_big_div(x, zero, w, false), zero, w, false) == 0);
        assert(axv_big_cmp(axv_big_rem(x, zero, w, false), x, w, false) == 0);

        // Signed MIN / -1 == MIN
        axv_bigint smin = axv_big_shl(one, w - 1, w, true);
        axv_bigint neg1 = axv_big_from_i64(-1, w);
        assert(axv_big_cmp(axv_big_div(smin, neg1, w, true), smin, w, true) == 0);
        assert(axv_big_cmp(axv_big_rem(smin, neg1, w, true), zero, w, true) == 0);

        // Multiplicación grande en ancho N: 2^60 * 2^60 == 2^120 mod 2^w
        axv_bigint a = axv_big_shl(one, 60, w, false);
        axv_bigint prod = axv_big_mul(a, a, w, false);
        axv_bigint expected = axv_big_shl(one, 120, w, false);
        assert(axv_big_cmp(prod, expected, w, false) == 0);
    }

    // Conversión decimal >64 bits (2^100 = 1267650600228229401496703205376)
    axv_bigint b100 = axv_big_from_dec("1267650600228229401496703205376", 128, false);
    axv_bigint exp100 = axv_big_shl(axv_big_from_u64(1), 100, 128, false);
    assert(axv_big_cmp(b100, exp100, 128, false) == 0);
}

void test_safe_ops() {
    auto s1 = axv_safe_add_i(127, 1, 8);
    assert(!s1.is_ok);
    auto s2 = axv_safe_add_i(100, 27, 8);
    assert(s2.is_ok && s2.value == 127);

    auto d0 = axv_safe_div_i(10, 0, 32);
    assert(!d0.is_ok);
    auto dmin = axv_safe_div_i(-128, -1, 8);
    assert(!dmin.is_ok);

    auto c1 = axv_safe_cast_i(300, 8);
    assert(!c1.is_ok);
    auto c2 = axv_safe_cast_i(-128, 8);
    assert(c2.is_ok && c2.value == -128);

    auto u1 = axv_safe_add_u(255, 1, 8);
    assert(!u1.is_ok);
    auto u2 = axv_safe_sub_u(3, 5, 8);
    assert(!u2.is_ok);
    auto u3 = axv_safe_mul_u(16, 15, 8);
    assert(u3.is_ok && u3.value == 240);
}

void test_minifloats_and_saturation() {
    // f4 E2M1: 1.5 + 2.0 = 3.5 -> saturates/rounds in f4 (max = 6.0)
    axv_f4 a4 = axv_f32_to_f4(1.5f);
    axv_f4 b4 = axv_f32_to_f4(2.0f);
    axv_f4 c4 = axv_f4_add(a4, b4);
    assert(std::fabs(axv_f4_to_f32(c4) - 3.5f) < 0.6f);

    // f8 E5M2: round-trip exact representable powers and sums
    axv_f8 a8 = axv_f32_to_f8(1.5f);
    axv_f8 b8 = axv_f32_to_f8(2.5f);
    axv_f8 c8 = axv_f8_add(a8, b8);
    assert(axv_f8_to_f32(c8) == 4.0f);

    // Exhaustive check all 256 f8 values don't produce unexpected crashes
    for (int v = 0; v < 256; ++v) {
        float f = axv_f8_to_f32(static_cast<axv_f8>(v));
        axv_f8 rt = axv_f32_to_f8(f);
        if (!std::isnan(f) && !std::isinf(f) && f != 0.0f) {
            assert(rt == static_cast<axv_f8>(v));
        }
    }

    // Float -> Int saturation + NaN -> 0
    assert(axv_f64_to_i_sat(300.0, 8) == 127);
    assert(axv_f64_to_i_sat(-300.0, 8) == -128);
    assert(axv_f64_to_i_sat(NAN, 32) == 0);
    assert(axv_f64_to_u_sat(300.0, 8) == 255);
    assert(axv_f64_to_u_sat(-5.0, 8) == 0);
    assert(axv_f64_to_u_sat(NAN, 32) == 0);
}

void test_differential_ir_vs_rt() {
    assert(eval_ir_fold("fn i8:f() { return 127 + 1 }") == axv_add_i(127, 1, 8));
    assert(eval_ir_fold("fn i8:f() { return -128 / -1 }") == axv_div_i(-128, -1, 8));
    assert(eval_ir_fold("fn i32:f() { return 42 / 0 }") == axv_div_i(42, 0, 32));
    assert(eval_ir_fold("fn i32:f() { return 42 % 0 }") == axv_rem_i(42, 0, 32));
    assert(eval_ir_fold("fn u8:f() { return 0 - 1 }") == static_cast<int64_t>(axv_sub_u(0, 1, 8)));
}

} // namespace

int main() {
    test_modular_wrap_and_div();
    test_bigint_widths();
    test_safe_ops();
    test_minifloats_and_saturation();
    test_differential_ir_vs_rt();
    std::cout << "[PASS] arithmetic tests\n";
    return 0;
}
