#ifndef NEWLANG_DIVISION_USIZE_INTERNAL_H
#define NEWLANG_DIVISION_USIZE_INTERNAL_H
#include "semantic_internal.h"

/* Existing per-parent body-call bound, shared by CHECK and C17. */
enum {
    NL_CHECKED_MAX_BODY_CALLS = 64,
    NL_QUANTITY_MAX_ARGUMENTS = 2
};

/* Borrowed finite plan, using the existing complete function-result seal. */
typedef struct {
    const NLCheckedFragment *body;
    size_t function;
    NLSymbolId formal, second_formal;
    NLCheckedNodeId division, result,
        joined_result, /* optional function-exit join; result is normal path */
        call; /* division identifies the specialized single operation */
    NLCheckedNodeId byte_selector; /* guarded product to pure u8, entry only */
    NLCheckedNodeId byte_readonly; /* optional checked scalar consumer */
    NLSymbolId byte_readonly_formal;
    NLCheckedNodeId byte_second_readonly; /* optional selected-byte consumer */
    NLSymbolId byte_second_readonly_formal;
    NLCheckedNodeId byte_descriptor,
        byte_update;                        /* original and continuation */
    NLCheckedNodeId byte_update_call;       /* optional scoped writer */
    NLCheckedNodeId byte_second_descriptor; /* optional second original */
    NLCheckedNodeId byte_second_update, byte_second_update_call;
    bool byte_snapshot_first; /* first original's observations precede second
                                 loan */
    size_t divisor;
} NLDivisionUsizePlan;
/* Known multiplication shares the existing usize arithmetic receipt. */
bool nl_usize_product_fits(size_t lhs, size_t rhs);
bool nl_usize_has_ordinary_divrem(const NLCheckedFragment *);
bool nl_usize_multiplication_valid(const NLCheckedFragment *, NLCheckedNodeId);
/* Borrow the operation receipt inside an already authenticated IF replay.
 * The caller selects the issued normal or Return world. */
bool nl_usize_replay_arithmetic_valid(const NLCheckedFragment *,
                                      NLCheckedNodeId,
                                      const NLSemanticContext *,
                                      const NLCheckedFragment *body);
bool nl_usize_division_operands(const NLCheckedFragment *,
                                const NLSemanticContext *, const NLSyntaxNode *,
                                NLCheckedNodeId, NLCheckedNodeId);
/* Value facts on an ordinary comparison edge. The continuation of a core
 * assertion can also prove that a selected usize-to-u8 conversion fits. */
typedef struct {
    const NLCheckedFragment *owner;
    NLCheckedNodeId conditional, continuation_block;
    size_t arm;
    NLValueId nonzero[2], fits_u8[2];
} NLUsizeGuard;
bool nl_usize_guard(const NLCheckedFragment *, const NLSemanticContext *,
                    NLCheckedNodeId, NLUsizeGuard *);
bool nl_usize_nonzero_operand(const NLCheckedFragment *,
                              const NLSemanticContext *,
                              const NLCheckedNodeView *, const NLUsizeGuard *);
bool nl_usize_guarded_u8_operand(const NLCheckedFragment *,
                                 const NLSemanticContext *,
                                 const NLCheckedNodeView *,
                                 const NLUsizeGuard *);
bool nl_asserted_u8_conversion(const NLCheckedFragment *,
                               const NLSemanticContext *,
                               const NLCheckedNodeView *);
bool nl_asserted_u8_conversion_valid(const NLCheckedFragment *,
                                     NLCheckedNodeId);
bool nl_ordinary_division_operands(const NLCheckedFragment *,
                                   const NLSemanticContext *,
                                   const NLSyntaxNode *, NLCheckedNodeId,
                                   NLCheckedNodeId);
NLCheckStatus nl_ordinary_division_capture(NLCheckedFragment *, NLCheckedNodeId,
                                           const NLSyntaxNode *,
                                           const NLSemanticContext *,
                                           const NLUsizeGuard *);
bool nl_usize_remainder_operands(const NLCheckedFragment *,
                                 const NLSemanticContext *,
                                 const NLSyntaxNode *, NLCheckedNodeId,
                                 NLCheckedNodeId);
bool nl_division_usize_call_valid(const NLCheckedFragment *, NLCheckedNodeId,
                                  NLDivisionUsizePlan *);
bool nl_remainder_usize_call_valid(const NLCheckedFragment *, NLCheckedNodeId,
                                   NLDivisionUsizePlan *);
const NLFunctionEntry *nl_quantity_usize_function(const NLSemanticContext *,
                                                  size_t function,
                                                  size_t parameters);
/* Signature only. Admission still requires the complete composed plan. */
const NLFunctionEntry *nl_quantity_bool_function(const NLSemanticContext *,
                                                 size_t function);
const NLFunctionEntry *
nl_quantity_report_predicate_function(const NLSemanticContext *,
                                      size_t function);
/* Borrow the adopted ordered two-quantity predicate invocation and body. */
bool nl_quantity_report_predicate_call_plan(const NLCheckedFragment *,
                                            NLCheckedNodeId,
                                            NLDivisionUsizePlan *);
bool nl_quantity_usize_body_at(const NLCheckedFragment *,
                               const NLSemanticContext *, size_t, bool entry,
                               NLDivisionUsizePlan *);
bool nl_quantity_usize_call_valid(const NLCheckedFragment *, NLCheckedNodeId,
                                  NLDivisionUsizePlan *);
NLCheckStatus nl_quantity_usize_call_plan(const NLCheckedFragment *,
                                          NLCheckedNodeId,
                                          NLDivisionUsizePlan *);
/* Staged text: every failure leaves both caller outputs untouched. */
NLCheckStatus nl_division_usize_c17(const NLCheckedFragment *, char **,
                                    size_t *);
NLCheckStatus nl_remainder_usize_c17(const NLCheckedFragment *, char **,
                                     size_t *);
NLCheckStatus nl_quantity_usize_c17(const NLCheckedFragment *, char **,
                                    size_t *);
#endif
