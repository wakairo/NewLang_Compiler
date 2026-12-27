#ifndef NEWLANG_ORDINARY_INTEGER_INTERNAL_H
#define NEWLANG_ORDINARY_INTEGER_INTERNAL_H

#include "newlang/semantic.h"
#include <limits.h>
#include <stdint.h>
#include <string.h>

typedef enum {
    NL_INTEGER_UNSIGNED,
    NL_INTEGER_SIGNED,
    NL_INTEGER_MODULAR
} NLIntegerFamily;

typedef struct {
    const char *name, *c_type;
    NLSemanticTypeKind kind;
    NLIntegerFamily family;
    unsigned bits;
    size_t size, alignment;
} NLIntegerType;

#define NL_INTEGER_TYPE(name, kind, family, bits, type)                        \
    {#name, #type,        NL_TYPE_##kind, NL_INTEGER_##family,                 \
     bits,  sizeof(type), _Alignof(type)}
static const NLIntegerType nl_integer_types[] = {
    NL_INTEGER_TYPE(u8, U8, UNSIGNED, 8, uint8_t),
    NL_INTEGER_TYPE(u16, U16, UNSIGNED, 16, uint16_t),
    NL_INTEGER_TYPE(u32, U32, UNSIGNED, 32, uint32_t),
    NL_INTEGER_TYPE(u64, U64, UNSIGNED, 64, uint64_t),
    NL_INTEGER_TYPE(i8, I8, SIGNED, 8, int8_t),
    NL_INTEGER_TYPE(i16, I16, SIGNED, 16, int16_t),
    NL_INTEGER_TYPE(i32, I32, SIGNED, 32, int32_t),
    NL_INTEGER_TYPE(i64, I64, SIGNED, 64, int64_t),
    NL_INTEGER_TYPE(m8, M8, MODULAR, 8, uint8_t),
    NL_INTEGER_TYPE(m16, M16, MODULAR, 16, uint16_t),
    NL_INTEGER_TYPE(m32, M32, MODULAR, 32, uint32_t),
    NL_INTEGER_TYPE(m64, M64, MODULAR, 64, uint64_t),
    NL_INTEGER_TYPE(usize, USIZE, UNSIGNED, sizeof(size_t) * CHAR_BIT, size_t),
};
#undef NL_INTEGER_TYPE

static inline const NLIntegerType *nl_integer_kind(NLSemanticTypeKind kind)
{
    for (size_t i = 0; i < sizeof(nl_integer_types) / sizeof(*nl_integer_types);
         ++i)
        if (nl_integer_types[i].kind == kind)
            return &nl_integer_types[i];
    return NULL;
}

static inline const NLIntegerType *nl_integer_type_name(const NLSource *source,
                                                        NLSourceSpan span)
{
    NLSourceView name;
    if (!nl_source_view(source, span, &name))
        return NULL;
    for (size_t i = 0; i < sizeof(nl_integer_types) / sizeof(*nl_integer_types);
         ++i) {
        const NLIntegerType *type = &nl_integer_types[i];
        if (strlen(type->name) == name.length &&
            !memcmp(name.bytes, type->name, name.length))
            return type;
    }
    return NULL;
}

static inline bool nl_integer_representation(const NLIntegerType *type)
{
    return type && type->bits <= sizeof(size_t) * CHAR_BIT && type->bits <= 64;
}

static inline uint64_t nl_integer_mask(const NLIntegerType *type)
{
    return UINT64_MAX >> (64 - type->bits);
}

static inline uint64_t nl_integer_sign(const NLIntegerType *type)
{
    return type->family == NL_INTEGER_SIGNED ? UINT64_C(1) << (type->bits - 1)
                                             : 0;
}

/* The checked scalar slot holds the exact width-bit representation. */
static inline bool nl_integer_payload(const NLIntegerType *type,
                                      const NLSource *source,
                                      NLSourceSpan spelling, bool negative,
                                      size_t *out)
{
    NLSourceView digits;
    if (!nl_integer_representation(type) ||
        !nl_source_view(source, spelling, &digits) || !digits.length)
        return false;
    const uint64_t sign = nl_integer_sign(type);
    const uint64_t limit = sign       ? sign - !negative
                           : negative ? 0
                                      : nl_integer_mask(type);
    uint64_t magnitude = 0;
    for (size_t i = 0; i < digits.length; ++i) {
        if (digits.bytes[i] < '0' || digits.bytes[i] > '9')
            return false;
        const uint64_t digit = digits.bytes[i] - '0';
        if (magnitude > limit / 10 ||
            (magnitude == limit / 10 && digit > limit % 10))
            return false;
        magnitude = magnitude * 10 + digit;
    }
    *out = (size_t)((negative ? UINT64_C(0) - magnitude : magnitude) &
                    nl_integer_mask(type));
    return true;
}

typedef enum {
    NL_INTEGER_INVALID,
    NL_INTEGER_EQ,
    NL_INTEGER_NE,
    NL_INTEGER_LT,
    NL_INTEGER_LE,
    NL_INTEGER_GT,
    NL_INTEGER_GE,
    NL_INTEGER_ADD,
    NL_INTEGER_SUB,
    NL_INTEGER_MUL,
    NL_INTEGER_DIV,
    NL_INTEGER_REM,
    NL_INTEGER_SHR,
    NL_INTEGER_SHL
} NLIntegerOp;

static const char *const nl_integer_operators[] = {NULL, "==", "!=", "<", "<=",
                                                   ">",  ">=", "+",  "-", "*",
                                                   "/",  "%",  ">>", "<<"};

static inline NLIntegerOp nl_integer_read_op(const NLSource *source,
                                             NLSourceSpan span)
{
    NLSourceView spelling;
    if (!nl_source_view(source, span, &spelling))
        return NL_INTEGER_INVALID;
    for (size_t i = 1;
         i < sizeof(nl_integer_operators) / sizeof(*nl_integer_operators); ++i)
        if (strlen(nl_integer_operators[i]) == spelling.length &&
            !memcmp(nl_integer_operators[i], spelling.bytes, spelling.length))
            return (NLIntegerOp)i;
    return NL_INTEGER_INVALID;
}

static inline bool nl_integer_comparison(NLIntegerOp op)
{
    return op >= NL_INTEGER_EQ && op <= NL_INTEGER_GE;
}

static inline bool nl_integer_divrem(NLIntegerOp op)
{
    return op == NL_INTEGER_DIV || op == NL_INTEGER_REM;
}

static inline bool nl_integer_arithmetic(NLIntegerOp op)
{
    return op >= NL_INTEGER_ADD && op <= NL_INTEGER_REM;
}

static inline bool nl_integer_shift(NLIntegerOp op)
{
    return op == NL_INTEGER_SHR || op == NL_INTEGER_SHL;
}

static inline bool nl_integer_bounded_arithmetic(NLIntegerOp op)
{
    return op >= NL_INTEGER_ADD && op <= NL_INTEGER_MUL;
}

static inline bool nl_integer_operand_bits_fit(const NLIntegerType *type,
                                               NLSemanticValueView v)
{
    return nl_integer_representation(type) &&
           v.scalar_value <= nl_integer_mask(type) &&
           (v.scalar_known || !v.scalar_value);
}

typedef struct {
    /* Endpoints in mathematical order, using the sign-bit transform. */
    uint64_t lower, upper;
} NLIntegerRange;

static inline bool nl_integer_range_empty(NLIntegerRange range)
{
    return range.lower > range.upper;
}

static inline NLIntegerRange nl_integer_range_intersect(NLIntegerRange a,
                                                        NLIntegerRange b)
{
    return (NLIntegerRange){a.lower > b.lower ? a.lower : b.lower,
                            a.upper < b.upper ? a.upper : b.upper};
}

static inline NLIntegerRange nl_integer_range_hull(NLIntegerRange a,
                                                   NLIntegerRange b)
{
    if (nl_integer_range_empty(a))
        return b;
    if (nl_integer_range_empty(b))
        return a;
    return (NLIntegerRange){a.lower < b.lower ? a.lower : b.lower,
                            a.upper > b.upper ? a.upper : b.upper};
}

static inline NLIntegerRange nl_integer_type_range(const NLIntegerType *type)
{
    return (NLIntegerRange){0, nl_integer_mask(type)};
}

/* Only a usize converts to a modular integer and back (sections 5.6, E3). */
static inline bool nl_integer_conversion_pair(const NLIntegerType *source,
                                              const NLIntegerType *target)
{
    return nl_integer_representation(source) &&
           nl_integer_representation(target) &&
           (source->family != NL_INTEGER_MODULAR ||
            target->kind == NL_TYPE_USIZE) &&
           (target->family != NL_INTEGER_MODULAR ||
            source->kind == NL_TYPE_USIZE);
}

static inline bool nl_integer_conversion_fits(const NLIntegerType *source,
                                              const NLIntegerType *target,
                                              NLIntegerRange range)
{
    if (nl_integer_range_empty(range))
        return false;
    /* Ordered endpoints are offsets from the source type's minimum. Work
     * in magnitudes so neither signed minimum nor u64 maximum overflows. */
    const uint64_t zero = nl_integer_sign(source);
    const uint64_t negative = nl_integer_sign(target);
    const uint64_t positive = nl_integer_mask(target) - negative;
    return (range.lower >= zero || zero - range.lower <= negative) &&
           (range.upper < zero || range.upper - zero <= positive);
}

static inline size_t nl_integer_conversion_bits(const NLIntegerType *source,
                                                const NLIntegerType *target,
                                                size_t input)
{
    const uint64_t extended = input & nl_integer_sign(source)
                                  ? input | ~nl_integer_mask(source)
                                  : input;
    return (size_t)(extended & nl_integer_mask(target));
}

static inline NLIntegerRange nl_integer_value_range(const NLIntegerType *type,
                                                    NLSemanticValueView value,
                                                    NLIntegerRange range)
{
    if (!value.scalar_known)
        return range;
    const uint64_t ordered = value.scalar_value ^ nl_integer_sign(type);
    /* An exact call can supply a value that fails a prior assertion. The
     * continuing edge still has to prove the operation from its own bounds. */
    return ordered >= range.lower && ordered <= range.upper
               ? (NLIntegerRange){ordered, ordered}
               : range;
}

/* A signed quotient also needs the MIN / -1 pair excluded. Either of its
 * operands can rule it out. The same pair is defined for remainder. */
static inline bool nl_integer_needs_quotient_guard(const NLIntegerType *type,
                                                   NLIntegerOp op,
                                                   NLSemanticValueView lhs,
                                                   NLSemanticValueView rhs)
{
    const uint64_t sign = nl_integer_sign(type);
    return op == NL_INTEGER_DIV && sign &&
           (!lhs.scalar_known || lhs.scalar_value == sign) &&
           (!rhs.scalar_known || rhs.scalar_value == nl_integer_mask(type));
}

typedef enum {
    NL_INTEGER_PROVEN,
    NL_INTEGER_UNPROVEN,
    NL_INTEGER_FORBIDDEN,
    NL_INTEGER_OUT_OF_RANGE,
    NL_INTEGER_ZERO_DIVISOR
} NLIntegerEvaluation;

/* Exact actuals may describe an impossible normal edge. On that edge the
 * guard still has to rule out the offending value and the result stays Unknown.
 */
static inline bool nl_integer_divrem_can_use_guard(const NLIntegerType *type,
                                                   NLIntegerOp op,
                                                   NLIntegerEvaluation result,
                                                   NLSemanticValueView lhs,
                                                   NLSemanticValueView rhs)
{
    if (!nl_integer_divrem(op))
        return false;
    if (result == NL_INTEGER_UNPROVEN || result == NL_INTEGER_ZERO_DIVISOR)
        return true;
    const uint64_t sign = nl_integer_sign(type);
    return result == NL_INTEGER_OUT_OF_RANGE && op == NL_INTEGER_DIV && sign &&
           lhs.scalar_known && rhs.scalar_known && lhs.scalar_value == sign &&
           rhs.scalar_value == nl_integer_mask(type);
}

/* Use unsigned intermediates even when computing a signed result. Both
 * CHECK and the ordinary C emitter's validation replay this calculation. */
static inline NLIntegerEvaluation nl_integer_eval(const NLIntegerType *type,
                                                  NLIntegerOp op,
                                                  NLSemanticValueView lhs,
                                                  NLSemanticValueView rhs,
                                                  bool *known, size_t *bits)
{
    if (!nl_integer_representation(type) || op == NL_INTEGER_INVALID ||
        (type->family == NL_INTEGER_MODULAR && op != NL_INTEGER_EQ &&
         op != NL_INTEGER_NE && !nl_integer_bounded_arithmetic(op)))
        return NL_INTEGER_FORBIDDEN;
    const uint64_t mask = nl_integer_mask(type), sign = nl_integer_sign(type);
    const uint64_t a = lhs.scalar_value, b = rhs.scalar_value;
    if (!nl_integer_operand_bits_fit(type, lhs) ||
        !nl_integer_operand_bits_fit(type, rhs))
        return NL_INTEGER_OUT_OF_RANGE;
    *known = lhs.scalar_known && rhs.scalar_known;
    *bits = 0;
    if (nl_integer_comparison(op)) {
        const uint64_t x = a ^ sign, y = b ^ sign;
        const bool truth = op == NL_INTEGER_EQ   ? x == y
                           : op == NL_INTEGER_NE ? x != y
                           : op == NL_INTEGER_LT ? x < y
                           : op == NL_INTEGER_LE ? x <= y
                           : op == NL_INTEGER_GT ? x > y
                                                 : x >= y;
        *bits = *known && truth;
        return NL_INTEGER_PROVEN;
    }
    if ((op == NL_INTEGER_DIV || op == NL_INTEGER_REM) && !b)
        return rhs.scalar_known ? NL_INTEGER_ZERO_DIVISOR : NL_INTEGER_UNPROVEN;
    if (!*known) {
        if (type->family == NL_INTEGER_MODULAR ||
            (rhs.scalar_known &&
             (op == NL_INTEGER_REM ||
              (op == NL_INTEGER_DIV && (!sign || b != mask)))))
            return NL_INTEGER_PROVEN;
        /* These identities are representable over the entire operand type. */
        if ((op == NL_INTEGER_ADD && lhs.scalar_known && a == 0) ||
            ((op == NL_INTEGER_ADD || op == NL_INTEGER_SUB) &&
             rhs.scalar_known && b == 0) ||
            (op == NL_INTEGER_MUL &&
             ((lhs.scalar_known && a <= 1) || (rhs.scalar_known && b <= 1))))
            return NL_INTEGER_PROVEN;
        return NL_INTEGER_UNPROVEN;
    }
    if (op == NL_INTEGER_ADD || op == NL_INTEGER_SUB) {
        const bool add = op == NL_INTEGER_ADD;
        const uint64_t result = (add ? a + b : a - b) & mask;
        if (type->family != NL_INTEGER_MODULAR &&
            (sign ? (((add ? b ^ result : a ^ b) & (a ^ result) & sign) != 0)
                  : (add ? a > mask - b : a < b)))
            return NL_INTEGER_OUT_OF_RANGE;
        *bits = (size_t)result;
        return NL_INTEGER_PROVEN;
    }
    const bool a_negative = (a & sign) != 0, b_negative = (b & sign) != 0;
    const uint64_t am = a_negative ? (UINT64_C(0) - a) & mask : a;
    const uint64_t bm = b_negative ? (UINT64_C(0) - b) & mask : b;
    const bool negative =
        op == NL_INTEGER_REM ? a_negative : a_negative != b_negative;
    const uint64_t limit = sign ? sign - !negative : mask;
    if ((op == NL_INTEGER_MUL && type->family != NL_INTEGER_MODULAR && bm &&
         am > limit / bm) ||
        (op == NL_INTEGER_DIV && sign && a == sign && b == mask))
        return NL_INTEGER_OUT_OF_RANGE;
    const uint64_t magnitude = op == NL_INTEGER_MUL   ? am * bm
                               : op == NL_INTEGER_DIV ? am / bm
                                                      : am % bm;
    *bits = (size_t)((negative ? UINT64_C(0) - magnitude : magnitude) & mask);
    return NL_INTEGER_PROVEN;
}

static inline size_t nl_integer_negated(const NLIntegerType *type, size_t bits)
{
    return (size_t)((UINT64_C(0) - bits) & nl_integer_mask(type));
}

/* The count is a usize. It is not converted to the type of the operand, so
 * it has no place in the same-type evaluation above. A left shift discards the
 * bits above the width. */
static inline NLIntegerEvaluation
nl_integer_shift_eval(const NLIntegerType *type, NLIntegerOp op,
                      NLSemanticValueView value, NLSemanticValueView count,
                      bool *known, size_t *bits)
{
    if (!nl_integer_representation(type) ||
        type->family != NL_INTEGER_UNSIGNED || type->kind == NL_TYPE_USIZE)
        return NL_INTEGER_FORBIDDEN;
    if (!nl_integer_operand_bits_fit(type, value) ||
        (count.scalar_known && count.scalar_value >= type->bits))
        return NL_INTEGER_OUT_OF_RANGE;
    if (!count.scalar_known)
        return NL_INTEGER_UNPROVEN;
    *known = value.scalar_known;
    *bits = op == NL_INTEGER_SHR ? value.scalar_value >> count.scalar_value
                                 : (value.scalar_value << count.scalar_value) &
                                       nl_integer_mask(type);
    return NL_INTEGER_PROVEN;
}

/* Addition, subtraction, multiplication and division by a sign-definite
 * interval reach their extrema at the corners. Remainder instead has the
 * dividend's sign and is bounded by its magnitude and the divisor magnitude
 * minus one. Use the same ordered coordinates as the other range facts. */
static inline bool nl_integer_range_result(const NLIntegerType *type,
                                           NLIntegerOp op, NLIntegerRange lhs,
                                           NLIntegerRange rhs,
                                           NLIntegerRange *result)
{
    /* An empty interval does not witness a representable value. Unentered
     * expressions are handled by the existing control-flow proof. */
    if (!nl_integer_arithmetic(op) || !nl_integer_representation(type) ||
        type->family == NL_INTEGER_MODULAR || nl_integer_range_empty(lhs) ||
        nl_integer_range_empty(rhs) || lhs.upper > nl_integer_mask(type) ||
        rhs.upper > nl_integer_mask(type))
        return false;
    const uint64_t sign = nl_integer_sign(type);
    if (nl_integer_divrem(op) && rhs.lower <= sign && sign <= rhs.upper)
        return false;
    if (op == NL_INTEGER_REM) {
        const uint64_t divisor =
            rhs.upper < sign ? sign - rhs.lower : rhs.upper - sign;
        const uint64_t below = lhs.lower < sign ? sign - lhs.lower : 0;
        const uint64_t above = lhs.upper > sign ? lhs.upper - sign : 0;
        const uint64_t limit = divisor - 1;
        if (result)
            *result = (NLIntegerRange){sign - (below < limit ? below : limit),
                                       sign + (above < limit ? above : limit)};
        return true;
    }
    const uint64_t left[] = {lhs.lower ^ sign, lhs.upper ^ sign};
    const uint64_t right[] = {rhs.lower ^ sign, rhs.upper ^ sign};
    NLIntegerRange bounds = {UINT64_MAX, 0};
    for (size_t i = 0; i < 2; ++i) {
        for (size_t j = 0; j < 2; ++j) {
            const NLSemanticValueView a = {.scalar_known = true,
                                           .scalar_value = (size_t)left[i]};
            const NLSemanticValueView b = {.scalar_known = true,
                                           .scalar_value = (size_t)right[j]};
            bool known;
            size_t bits;
            if (nl_integer_eval(type, op, a, b, &known, &bits) !=
                NL_INTEGER_PROVEN)
                return false;
            if (result) {
                const uint64_t ordered = (uint64_t)bits ^ sign;
                bounds = nl_integer_range_hull(
                    bounds, (NLIntegerRange){ordered, ordered});
            }
        }
    }
    if (result)
        *result = bounds;
    return true;
}

/* A larger count never gives a larger result to the right, nor a smaller one
 * to the left where no value loses a bit. */
static inline bool nl_integer_shift_range(const NLIntegerType *type,
                                          NLIntegerOp op, NLIntegerRange value,
                                          NLIntegerRange count,
                                          NLIntegerRange *result)
{
    if (nl_integer_range_empty(value) || nl_integer_range_empty(count) ||
        count.lower >= type->bits)
        return false;
    const uint64_t most =
        count.upper < type->bits ? count.upper : type->bits - 1;
    if (op == NL_INTEGER_SHR)
        *result =
            (NLIntegerRange){value.lower >> most, value.upper >> count.lower};
    else if (value.upper <= nl_integer_mask(type) >> most)
        *result =
            (NLIntegerRange){value.lower << count.lower, value.upper << most};
    else
        return false;
    return true;
}

static inline bool nl_integer_range_fits(const NLIntegerType *type,
                                         NLIntegerOp op, NLIntegerRange lhs,
                                         NLIntegerRange rhs)
{
    /* Divisor and signed-quotient admission keep their own proof path. */
    return nl_integer_bounded_arithmetic(op) &&
           nl_integer_range_result(type, op, lhs, rhs, NULL);
}

#endif
