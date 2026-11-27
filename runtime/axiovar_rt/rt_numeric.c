#include "axiovar_rt.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t width_mask_u64(uint16_t width) {
    if (width >= 64) return UINT64_MAX;
    if (width == 0) return 0;
    return (1ULL << width) - 1ULL;
}

int64_t axv_wrap_signed(uint64_t bits, uint16_t width) {
    if (width == 0) return 0;
    if (width >= 64) {
        int64_t out;
        memcpy(&out, &bits, sizeof(out));
        return out;
    }
    uint64_t masked = bits & width_mask_u64(width);
    uint64_t sign_bit = 1ULL << (width - 1);
    if (masked & sign_bit) {
        masked |= ~width_mask_u64(width);
    }
    int64_t out;
    memcpy(&out, &masked, sizeof(out));
    return out;
}

uint64_t axv_wrap_unsigned(uint64_t bits, uint16_t width) {
    return bits & width_mask_u64(width);
}

static uint64_t to_u64_bits(int64_t v) {
    uint64_t u;
    memcpy(&u, &v, sizeof(u));
    return u;
}

int64_t axv_add_i(int64_t a, int64_t b, uint16_t width) {
    return axv_wrap_signed(to_u64_bits(a) + to_u64_bits(b), width);
}

int64_t axv_sub_i(int64_t a, int64_t b, uint16_t width) {
    return axv_wrap_signed(to_u64_bits(a) - to_u64_bits(b), width);
}

int64_t axv_mul_i(int64_t a, int64_t b, uint16_t width) {
    return axv_wrap_signed(to_u64_bits(a) * to_u64_bits(b), width);
}

int64_t axv_neg_i(int64_t a, uint16_t width) {
    return axv_wrap_signed(0ULL - to_u64_bits(a), width);
}

int64_t axv_div_i(int64_t a, int64_t b, uint16_t width) {
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if (sb == 0) return 0;
    int64_t min_val = (width >= 64) ? INT64_MIN : -(1LL << (width - 1));
    if (sa == min_val && sb == -1) return min_val;
    return axv_wrap_signed(to_u64_bits(sa / sb), width);
}

int64_t axv_rem_i(int64_t a, int64_t b, uint16_t width) {
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if (sb == 0) return sa;
    int64_t min_val = (width >= 64) ? INT64_MIN : -(1LL << (width - 1));
    if (sa == min_val && sb == -1) return 0;
    return axv_wrap_signed(to_u64_bits(sa % sb), width);
}

int64_t axv_shl_i(int64_t a, int64_t b, uint16_t width) {
    uint64_t sh = (uint64_t)b;
    if (sh >= width) return 0;
    return axv_wrap_signed(to_u64_bits(a) << sh, width);
}

int64_t axv_shr_i(int64_t a, int64_t b, uint16_t width) {
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    uint64_t sh = (uint64_t)b;
    if (sh >= width) return (sa < 0) ? -1 : 0;
    if (sa >= 0) {
        return axv_wrap_signed((uint64_t)sa >> sh, width);
    }
    uint64_t ua = to_u64_bits(sa);
    uint64_t fill = ~0ULL << (64 - sh);
    return axv_wrap_signed((ua >> sh) | fill, width);
}

uint64_t axv_add_u(uint64_t a, uint64_t b, uint16_t width) {
    return axv_wrap_unsigned(a + b, width);
}

uint64_t axv_sub_u(uint64_t a, uint64_t b, uint16_t width) {
    return axv_wrap_unsigned(a - b, width);
}

uint64_t axv_mul_u(uint64_t a, uint64_t b, uint16_t width) {
    return axv_wrap_unsigned(a * b, width);
}

uint64_t axv_neg_u(uint64_t a, uint16_t width) {
    return axv_wrap_unsigned(0ULL - a, width);
}

uint64_t axv_div_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t ua = axv_wrap_unsigned(a, width);
    uint64_t ub = axv_wrap_unsigned(b, width);
    if (ub == 0) return 0;
    return axv_wrap_unsigned(ua / ub, width);
}

uint64_t axv_rem_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t ua = axv_wrap_unsigned(a, width);
    uint64_t ub = axv_wrap_unsigned(b, width);
    if (ub == 0) return ua;
    return axv_wrap_unsigned(ua % ub, width);
}

uint64_t axv_shl_u(uint64_t a, uint64_t b, uint16_t width) {
    if (b >= width) return 0;
    return axv_wrap_unsigned(axv_wrap_unsigned(a, width) << b, width);
}

uint64_t axv_shr_u(uint64_t a, uint64_t b, uint16_t width) {
    if (b >= width) return 0;
    return axv_wrap_unsigned(axv_wrap_unsigned(a, width) >> b, width);
}

/* =========================================================================
 * Enteros grandes hasta 1024 bits (16 x uint64_t)
 * ========================================================================= */
static bool big_get_bit(axv_bigint a, uint16_t bit) {
    if (bit >= 1024) return false;
    return ((a.limbs[bit / 64] >> (bit % 64)) & 1ULL) != 0;
}

static void big_set_bit(axv_bigint* a, uint16_t bit) {
    if (bit < 1024) a->limbs[bit / 64] |= (1ULL << (bit % 64));
}

static bool big_is_zero(axv_bigint a, uint16_t width) {
    axv_bigint m = axv_big_mask(a, width, false);
    for (int i = 0; i < 16; ++i) {
        if (m.limbs[i] != 0) return false;
    }
    return true;
}

static bool big_is_neg(axv_bigint a, uint16_t width, bool is_signed) {
    if (!is_signed || width == 0) return false;
    return big_get_bit(a, width - 1);
}

axv_bigint axv_big_from_u64(uint64_t v) {
    axv_bigint r;
    memset(&r, 0, sizeof(r));
    r.limbs[0] = v;
    return r;
}

axv_bigint axv_big_from_i64(int64_t v, uint16_t width) {
    axv_bigint r;
    uint64_t fill = (v < 0) ? UINT64_MAX : 0ULL;
    for (int i = 0; i < 16; ++i) r.limbs[i] = fill;
    r.limbs[0] = to_u64_bits(v);
    return axv_big_mask(r, width, true);
}

axv_bigint axv_big_mask(axv_bigint a, uint16_t width, bool is_signed) {
    if (width > 1024) width = 1024;
    if (width == 0) return axv_big_from_u64(0);
    axv_bigint r = a;
    uint16_t full_limbs = width / 64;
    uint16_t rem_bits = width % 64;
    if (rem_bits > 0 && full_limbs < 16) {
        uint64_t mask = (1ULL << rem_bits) - 1ULL;
        r.limbs[full_limbs] &= mask;
        for (uint16_t i = full_limbs + 1; i < 16; ++i) r.limbs[i] = 0;
    } else {
        for (uint16_t i = full_limbs; i < 16; ++i) r.limbs[i] = 0;
    }
    if (is_signed && big_get_bit(r, width - 1)) {
        if (rem_bits > 0 && full_limbs < 16) {
            uint64_t mask = (1ULL << rem_bits) - 1ULL;
            r.limbs[full_limbs] |= ~mask;
            for (uint16_t i = full_limbs + 1; i < 16; ++i) r.limbs[i] = UINT64_MAX;
        } else {
            for (uint16_t i = full_limbs; i < 16; ++i) r.limbs[i] = UINT64_MAX;
        }
    }
    return r;
}

axv_bigint axv_big_add(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    axv_bigint r;
    uint64_t carry = 0;
    for (int i = 0; i < 16; ++i) {
        uint64_t sum1 = a.limbs[i] + b.limbs[i];
        uint64_t c1 = (sum1 < a.limbs[i]) ? 1ULL : 0ULL;
        uint64_t sum2 = sum1 + carry;
        uint64_t c2 = (sum2 < sum1) ? 1ULL : 0ULL;
        r.limbs[i] = sum2;
        carry = c1 + c2;
    }
    return axv_big_mask(r, width, is_signed);
}

axv_bigint axv_big_neg(axv_bigint a, uint16_t width, bool is_signed) {
    axv_bigint inv;
    for (int i = 0; i < 16; ++i) inv.limbs[i] = ~a.limbs[i];
    return axv_big_add(inv, axv_big_from_u64(1), width, is_signed);
}

axv_bigint axv_big_sub(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    return axv_big_add(a, axv_big_neg(b, width, is_signed), width, is_signed);
}

axv_bigint axv_big_mul(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    axv_bigint ma = axv_big_mask(a, width, false);
    axv_bigint mb = axv_big_mask(b, width, false);
    /* Multiplicación portátil por palabras de 32 bits (sin __uint128_t) */
    uint32_t wa[32], wb[32];
    uint32_t wc[32] = {0};
    for (int i = 0; i < 16; ++i) {
        wa[2 * i] = (uint32_t)(ma.limbs[i] & 0xFFFFFFFFU);
        wa[2 * i + 1] = (uint32_t)(ma.limbs[i] >> 32);
        wb[2 * i] = (uint32_t)(mb.limbs[i] & 0xFFFFFFFFU);
        wb[2 * i + 1] = (uint32_t)(mb.limbs[i] >> 32);
    }
    for (int i = 0; i < 32; ++i) {
        if (wa[i] == 0) continue;
        uint64_t carry = 0;
        for (int j = 0; j + i < 32; ++j) {
            uint64_t prod = (uint64_t)wa[i] * (uint64_t)wb[j] + (uint64_t)wc[i + j] + carry;
            wc[i + j] = (uint32_t)(prod & 0xFFFFFFFFU);
            carry = prod >> 32;
        }
    }
    axv_bigint r;
    for (int i = 0; i < 16; ++i) {
        r.limbs[i] = (uint64_t)wc[2 * i] | ((uint64_t)wc[2 * i + 1] << 32);
    }
    return axv_big_mask(r, width, is_signed);
}

static int big_cmp_unsigned(axv_bigint a, axv_bigint b) {
    for (int i = 15; i >= 0; --i) {
        if (a.limbs[i] < b.limbs[i]) return -1;
        if (a.limbs[i] > b.limbs[i]) return 1;
    }
    return 0;
}

static void big_divmod_unsigned(axv_bigint n, axv_bigint d, uint16_t width,
                                axv_bigint* q_out, axv_bigint* r_out) {
    axv_bigint q = axv_big_from_u64(0);
    axv_bigint r = axv_big_from_u64(0);
    for (int bit = (int)width - 1; bit >= 0; --bit) {
        // r = (r << 1) | bit(n, bit)
        uint64_t carry = big_get_bit(n, (uint16_t)bit) ? 1ULL : 0ULL;
        for (int i = 0; i < 16; ++i) {
            uint64_t next_carry = r.limbs[i] >> 63;
            r.limbs[i] = (r.limbs[i] << 1) | carry;
            carry = next_carry;
        }
        if (big_cmp_unsigned(r, d) >= 0) {
            r = axv_big_sub(r, d, 1024, false);
            big_set_bit(&q, (uint16_t)bit);
        }
    }
    *q_out = axv_big_mask(q, width, false);
    *r_out = axv_big_mask(r, width, false);
}

axv_bigint axv_big_div(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    if (big_is_zero(b, width)) return axv_big_from_u64(0);
    if (!is_signed) {
        axv_bigint q, r;
        big_divmod_unsigned(axv_big_mask(a, width, false), axv_big_mask(b, width, false), width, &q, &r);
        return q;
    }
    axv_bigint min_val = axv_big_from_u64(0);
    big_set_bit(&min_val, width - 1);
    min_val = axv_big_mask(min_val, width, true);
    axv_bigint neg_one = axv_big_from_i64(-1, width);
    if (axv_big_cmp(a, min_val, width, true) == 0 && axv_big_cmp(b, neg_one, width, true) == 0) {
        return min_val;
    }
    bool neg_a = big_is_neg(a, width, true);
    bool neg_b = big_is_neg(b, width, true);
    axv_bigint ua = neg_a ? axv_big_neg(a, width, false) : axv_big_mask(a, width, false);
    axv_bigint ub = neg_b ? axv_big_neg(b, width, false) : axv_big_mask(b, width, false);
    axv_bigint q, r;
    big_divmod_unsigned(ua, ub, width, &q, &r);
    if (neg_a != neg_b) return axv_big_neg(q, width, true);
    return axv_big_mask(q, width, true);
}

axv_bigint axv_big_rem(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    if (big_is_zero(b, width)) return axv_big_mask(a, width, is_signed);
    if (!is_signed) {
        axv_bigint q, r;
        big_divmod_unsigned(axv_big_mask(a, width, false), axv_big_mask(b, width, false), width, &q, &r);
        return r;
    }
    axv_bigint min_val = axv_big_from_u64(0);
    big_set_bit(&min_val, width - 1);
    min_val = axv_big_mask(min_val, width, true);
    axv_bigint neg_one = axv_big_from_i64(-1, width);
    if (axv_big_cmp(a, min_val, width, true) == 0 && axv_big_cmp(b, neg_one, width, true) == 0) {
        return axv_big_from_u64(0);
    }
    bool neg_a = big_is_neg(a, width, true);
    bool neg_b = big_is_neg(b, width, true);
    axv_bigint ua = neg_a ? axv_big_neg(a, width, false) : axv_big_mask(a, width, false);
    axv_bigint ub = neg_b ? axv_big_neg(b, width, false) : axv_big_mask(b, width, false);
    axv_bigint q, r;
    big_divmod_unsigned(ua, ub, width, &q, &r);
    if (neg_a) return axv_big_neg(r, width, true);
    return axv_big_mask(r, width, true);
}

axv_bigint axv_big_and(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    axv_bigint r;
    for (int i = 0; i < 16; ++i) r.limbs[i] = a.limbs[i] & b.limbs[i];
    return axv_big_mask(r, width, is_signed);
}

axv_bigint axv_big_or(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    axv_bigint r;
    for (int i = 0; i < 16; ++i) r.limbs[i] = a.limbs[i] | b.limbs[i];
    return axv_big_mask(r, width, is_signed);
}

axv_bigint axv_big_xor(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    axv_bigint r;
    for (int i = 0; i < 16; ++i) r.limbs[i] = a.limbs[i] ^ b.limbs[i];
    return axv_big_mask(r, width, is_signed);
}

axv_bigint axv_big_not(axv_bigint a, uint16_t width, bool is_signed) {
    axv_bigint r;
    for (int i = 0; i < 16; ++i) r.limbs[i] = ~a.limbs[i];
    return axv_big_mask(r, width, is_signed);
}

axv_bigint axv_big_shl(axv_bigint a, uint32_t shift, uint16_t width, bool is_signed) {
    if (shift >= width) return axv_big_from_u64(0);
    axv_bigint ma = axv_big_mask(a, width, false);
    axv_bigint r = axv_big_from_u64(0);
    uint32_t word_shift = shift / 64;
    uint32_t bit_shift = shift % 64;
    for (int i = 15; i >= 0; --i) {
        if ((uint32_t)i < word_shift) continue;
        uint64_t val = ma.limbs[i - word_shift] << bit_shift;
        if (bit_shift > 0 && (uint32_t)i > word_shift) {
            val |= ma.limbs[i - word_shift - 1] >> (64 - bit_shift);
        }
        r.limbs[i] = val;
    }
    return axv_big_mask(r, width, is_signed);
}

axv_bigint axv_big_shr(axv_bigint a, uint32_t shift, uint16_t width, bool is_signed) {
    bool neg = big_is_neg(a, width, is_signed);
    if (shift >= width) {
        return neg ? axv_big_from_i64(-1, width) : axv_big_from_u64(0);
    }
    axv_bigint ma = axv_big_mask(a, width, is_signed);
    axv_bigint r;
    uint64_t fill = neg ? UINT64_MAX : 0ULL;
    for (int i = 0; i < 16; ++i) r.limbs[i] = fill;

    uint32_t word_shift = shift / 64;
    uint32_t bit_shift = shift % 64;
    for (uint32_t i = 0; i < 16; ++i) {
        if (i + word_shift >= 16) {
            r.limbs[i] = fill;
        } else {
            uint64_t val = ma.limbs[i + word_shift] >> bit_shift;
            if (bit_shift > 0) {
                uint64_t hi = (i + word_shift + 1 < 16) ? ma.limbs[i + word_shift + 1] : fill;
                val |= hi << (64 - bit_shift);
            }
            r.limbs[i] = val;
        }
    }
    return axv_big_mask(r, width, is_signed);
}

int axv_big_cmp(axv_bigint a, axv_bigint b, uint16_t width, bool is_signed) {
    if (is_signed) {
        bool na = big_is_neg(a, width, true);
        bool nb = big_is_neg(b, width, true);
        if (na != nb) return na ? -1 : 1;
    }
    return big_cmp_unsigned(axv_big_mask(a, width, false), axv_big_mask(b, width, false));
}

axv_bigint axv_big_from_dec(const char* s, uint16_t width, bool is_signed) {
    if (!s) return axv_big_from_u64(0);
    bool neg = false;
    if (*s == '-') {
        neg = true;
        ++s;
    } else if (*s == '+') {
        ++s;
    }
    axv_bigint acc = axv_big_from_u64(0);
    axv_bigint ten = axv_big_from_u64(10);
    while (*s) {
        if (*s == '_') { ++s; continue; }
        if (*s < '0' || *s > '9') break;
        acc = axv_big_mul(acc, ten, 1024, false);
        acc = axv_big_add(acc, axv_big_from_u64((uint64_t)(*s - '0')), 1024, false);
        ++s;
    }
    if (neg) acc = axv_big_neg(acc, width, is_signed);
    return axv_big_mask(acc, width, is_signed);
}

int64_t axv_big_to_i64(axv_bigint a) {
    int64_t v;
    memcpy(&v, &a.limbs[0], sizeof(v));
    return v;
}

uint64_t axv_big_to_u64(axv_bigint a) {
    return a.limbs[0];
}

/* =========================================================================
 * Minifloats: f4 (E2M1) y f8 (E5M2) con round-to-nearest ties-to-even
 * ========================================================================= */
float axv_f4_to_f32(axv_f4 v) {
    static const float mag_table[8] = {0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f};
    float val = mag_table[v & 0x07];
    return (v & 0x08) ? -val : val;
}

axv_f4 axv_f32_to_f4(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof(bits));
    uint8_t sign = (bits & 0x80000000U) ? 0x08 : 0x00;
    if (isnan(f)) return 0; /* E2M1 no tiene NaN; 0.0 */
    float af = fabsf(f);
    if (isinf(f) || af >= 6.0f) return sign | 0x07;

    static const float mag_table[8] = {0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 6.0f};
    uint8_t best = 0;
    float best_diff = fabsf(af - mag_table[0]);
    for (uint8_t i = 1; i < 8; ++i) {
        float diff = fabsf(af - mag_table[i]);
        if (diff < best_diff || (diff == best_diff && (i & 1) == 0)) {
            best = i;
            best_diff = diff;
        }
    }
    return sign | best;
}

axv_f4 axv_f4_add(axv_f4 a, axv_f4 b) { return axv_f32_to_f4(axv_f4_to_f32(a) + axv_f4_to_f32(b)); }
axv_f4 axv_f4_sub(axv_f4 a, axv_f4 b) { return axv_f32_to_f4(axv_f4_to_f32(a) - axv_f4_to_f32(b)); }
axv_f4 axv_f4_mul(axv_f4 a, axv_f4 b) { return axv_f32_to_f4(axv_f4_to_f32(a) * axv_f4_to_f32(b)); }
axv_f4 axv_f4_div(axv_f4 a, axv_f4 b) { return axv_f32_to_f4(axv_f4_to_f32(a) / axv_f4_to_f32(b)); }

float axv_f8_to_f32(axv_f8 v) {
    uint32_t sign = ((uint32_t)(v & 0x80)) << 24;
    uint32_t exp = (v >> 2) & 0x1F;
    uint32_t mant = v & 0x03;

    uint32_t out_bits;
    if (exp == 0x1F) {
        if (mant == 0) {
            out_bits = sign | 0x7F800000U; /* Inf */
        } else {
            out_bits = sign | 0x7FC00000U | (mant << 21); /* NaN */
        }
    } else if (exp == 0) {
        if (mant == 0) {
            out_bits = sign; /* +/- 0.0 */
        } else {
            float sub = ((float)mant / 4.0f) * ldexpf(1.0f, -14);
            return sign ? -sub : sub;
        }
    } else {
        uint32_t exp32 = exp - 15 + 127;
        out_bits = sign | (exp32 << 23) | (mant << 21);
    }
    float out;
    memcpy(&out, &out_bits, sizeof(out));
    return out;
}

axv_f8 axv_f32_to_f8(float f) {
    uint32_t bits;
    memcpy(&bits, &f, sizeof(bits));
    uint8_t sign = (uint8_t)((bits >> 24) & 0x80);
    int32_t exp32 = (int32_t)((bits >> 23) & 0xFF);
    uint32_t mant32 = bits & 0x7FFFFFU;

    if (exp32 == 255) {
        if (mant32 == 0) return sign | 0x7C; /* Inf */
        return sign | 0x7E; /* qNaN */
    }

    int32_t exp8 = exp32 - 127 + 15;
    if (exp8 >= 31) {
        return sign | 0x7C; /* Overflow -> Inf en IEEE E5M2 */
    }

    if (exp8 <= 0) {
        if (exp32 == 0 && mant32 == 0) return sign; /* +/- 0.0 */
        /* Subnormal */
        uint32_t full_mant = (exp32 == 0) ? mant32 : (0x800000U | mant32);
        int32_t shift = 1 - exp8 + 21; /* alinear a bits 1..0 */
        if (shift >= 26) return sign;
        uint32_t q = full_mant >> shift;
        uint32_t rem_mask = (1U << shift) - 1U;
        uint32_t rem = full_mant & rem_mask;
        uint32_t half = 1U << (shift - 1);
        if (rem > half || (rem == half && (q & 1U))) {
            ++q;
        }
        return (axv_f8)(sign | (uint8_t)q);
    }

    /* Normal: mantener los 2 bits más altos de mant32 (bits 22..21) */
    uint32_t q = mant32 >> 21;
    uint32_t rem = mant32 & 0x1FFFFFU;
    uint32_t half = 0x100000U;
    if (rem > half || (rem == half && (q & 1U))) {
        ++q;
        if (q == 4) {
            q = 0;
            ++exp8;
            if (exp8 >= 31) return sign | 0x7C;
        }
    }
    return (axv_f8)(sign | ((uint8_t)exp8 << 2) | (uint8_t)q);
}

axv_f8 axv_f8_add(axv_f8 a, axv_f8 b) { return axv_f32_to_f8(axv_f8_to_f32(a) + axv_f8_to_f32(b)); }
axv_f8 axv_f8_sub(axv_f8 a, axv_f8 b) { return axv_f32_to_f8(axv_f8_to_f32(a) - axv_f8_to_f32(b)); }
axv_f8 axv_f8_mul(axv_f8 a, axv_f8 b) { return axv_f32_to_f8(axv_f8_to_f32(a) * axv_f8_to_f32(b)); }
axv_f8 axv_f8_div(axv_f8 a, axv_f8 b) { return axv_f32_to_f8(axv_f8_to_f32(a) / axv_f8_to_f32(b)); }

int64_t axv_f64_to_i_sat(double v, uint16_t width) {
    if (isnan(v)) return 0;
    int64_t min_v = (width >= 64) ? INT64_MIN : -(1LL << (width - 1));
    int64_t max_v = (width >= 64) ? INT64_MAX : ((1LL << (width - 1)) - 1LL);
    if (v <= (double)min_v) return min_v;
    if (v >= (double)max_v) return max_v;
    return (int64_t)v;
}

uint64_t axv_f64_to_u_sat(double v, uint16_t width) {
    if (isnan(v) || v <= 0.0) return 0;
    uint64_t max_v = width_mask_u64(width);
    if (v >= (double)max_v) return max_v;
    return (uint64_t)v;
}

/* =========================================================================
 * Operaciones seguras (safe.*)
 * ========================================================================= */
static void signed_bounds(uint16_t width, int64_t* out_min, int64_t* out_max) {
    if (width >= 64) {
        *out_min = INT64_MIN;
        *out_max = INT64_MAX;
    } else {
        *out_min = -(1LL << (width - 1));
        *out_max = (1LL << (width - 1)) - 1LL;
    }
}

axv_safe_i64_result axv_safe_add_i(int64_t a, int64_t b, uint16_t width) {
    int64_t mn, mx;
    signed_bounds(width, &mn, &mx);
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if ((sb > 0 && sa > mx - sb) || (sb < 0 && sa < mn - sb)) {
        return (axv_safe_i64_result){false, 0, "desbordamiento en suma"};
    }
    return (axv_safe_i64_result){true, axv_add_i(sa, sb, width), NULL};
}

axv_safe_i64_result axv_safe_sub_i(int64_t a, int64_t b, uint16_t width) {
    int64_t mn, mx;
    signed_bounds(width, &mn, &mx);
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if ((sb < 0 && sa > mx + sb) || (sb > 0 && sa < mn + sb)) {
        return (axv_safe_i64_result){false, 0, "desbordamiento en resta"};
    }
    return (axv_safe_i64_result){true, axv_sub_i(sa, sb, width), NULL};
}

axv_safe_i64_result axv_safe_mul_i(int64_t a, int64_t b, uint16_t width) {
    int64_t mn, mx;
    signed_bounds(width, &mn, &mx);
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if (sa == 0 || sb == 0) return (axv_safe_i64_result){true, 0, NULL};
    if (sa > 0 && sb > 0 && sa > mx / sb) return (axv_safe_i64_result){false, 0, "desbordamiento en multiplicación"};
    if (sa > 0 && sb < 0 && sb < mn / sa) return (axv_safe_i64_result){false, 0, "desbordamiento en multiplicación"};
    if (sa < 0 && sb > 0 && sa < mn / sb) return (axv_safe_i64_result){false, 0, "desbordamiento en multiplicación"};
    if (sa < 0 && sb < 0 && (sa == mn || sb == mn || -sa > mx / -sb)) {
        return (axv_safe_i64_result){false, 0, "desbordamiento en multiplicación"};
    }
    return (axv_safe_i64_result){true, axv_mul_i(sa, sb, width), NULL};
}

axv_safe_i64_result axv_safe_div_i(int64_t a, int64_t b, uint16_t width) {
    int64_t mn, mx;
    signed_bounds(width, &mn, &mx);
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if (sb == 0) return (axv_safe_i64_result){false, 0, "división por cero"};
    if (sa == mn && sb == -1) return (axv_safe_i64_result){false, 0, "desbordamiento MIN / -1"};
    return (axv_safe_i64_result){true, sa / sb, NULL};
}

axv_safe_i64_result axv_safe_rem_i(int64_t a, int64_t b, uint16_t width) {
    int64_t sa = axv_wrap_signed(to_u64_bits(a), width);
    int64_t sb = axv_wrap_signed(to_u64_bits(b), width);
    if (sb == 0) return (axv_safe_i64_result){false, 0, "módulo por cero"};
    return (axv_safe_i64_result){true, axv_rem_i(sa, sb, width), NULL};
}

axv_safe_i64_result axv_safe_cast_i(int64_t v, uint16_t target_width) {
    int64_t mn, mx;
    signed_bounds(target_width, &mn, &mx);
    if (v < mn || v > mx) return (axv_safe_i64_result){false, 0, "conversión fuera de rango"};
    return (axv_safe_i64_result){true, v, NULL};
}

axv_safe_u64_result axv_safe_add_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t mx = width_mask_u64(width);
    uint64_t ua = a & mx;
    uint64_t ub = b & mx;
    if (ua > mx - ub) return (axv_safe_u64_result){false, 0, "desbordamiento en suma sin signo"};
    return (axv_safe_u64_result){true, ua + ub, NULL};
}

axv_safe_u64_result axv_safe_sub_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t mx = width_mask_u64(width);
    uint64_t ua = a & mx;
    uint64_t ub = b & mx;
    if (ua < ub) return (axv_safe_u64_result){false, 0, "desbordamiento en resta sin signo"};
    return (axv_safe_u64_result){true, ua - ub, NULL};
}

axv_safe_u64_result axv_safe_mul_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t mx = width_mask_u64(width);
    uint64_t ua = a & mx;
    uint64_t ub = b & mx;
    if (ua == 0 || ub == 0) return (axv_safe_u64_result){true, 0, NULL};
    if (ua > mx / ub) return (axv_safe_u64_result){false, 0, "desbordamiento en multiplicación sin signo"};
    return (axv_safe_u64_result){true, ua * ub, NULL};
}

axv_safe_u64_result axv_safe_div_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t mx = width_mask_u64(width);
    uint64_t ua = a & mx;
    uint64_t ub = b & mx;
    if (ub == 0) return (axv_safe_u64_result){false, 0, "división por cero"};
    return (axv_safe_u64_result){true, ua / ub, NULL};
}

axv_safe_u64_result axv_safe_rem_u(uint64_t a, uint64_t b, uint16_t width) {
    uint64_t mx = width_mask_u64(width);
    uint64_t ua = a & mx;
    uint64_t ub = b & mx;
    if (ub == 0) return (axv_safe_u64_result){false, 0, "módulo por cero"};
    return (axv_safe_u64_result){true, ua % ub, NULL};
}

axv_safe_u64_result axv_safe_cast_u(uint64_t v, uint16_t target_width) {
    uint64_t mx = width_mask_u64(target_width);
    if (v > mx) return (axv_safe_u64_result){false, 0, "conversión sin signo fuera de rango"};
    return (axv_safe_u64_result){true, v, NULL};
}
