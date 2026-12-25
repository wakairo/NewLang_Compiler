#ifndef NEWLANG_ORDINARY_CONTROL_INTERNAL_H
#define NEWLANG_ORDINARY_CONTROL_INTERNAL_H

#include "division_usize_internal.h"
#include "fixed_field_internal.h"
#include "guarded_usize_internal.h"
#include "h_origin_internal.h"
#include "if_field_internal.h"
#include "linear_break_internal.h"
#include "ordinary_integer_internal.h"
#include "scalar_comparison_internal.h"
#include "semantic_internal.h"
#include "unchecked_ref_internal.h"

typedef struct {
    bool selection, predicate_call, scalar_operation, value_expression,
        product_value, result_value, scoped_loan, root_loan, retained_loan,
        integer_pointer, integer_read, assertion, dedicated,
        retained_scalar_loop;
    /* A guarded usize formal has its own consumers. When it is the only such
     * operation, the ordinary emitter takes the shapes that they decline. */
    bool guarded_formal;
} NLOrdinaryControlProfile;

static inline bool nl_ordinary_integer_loan_type(const NLSemanticContext *c,
                                                 NLTypeId type)
{
    NLSemanticTypeView view;
    return nl_semantic_type_view(c, type, &view) && view.is_copy &&
           view.is_discardable &&
           nl_integer_representation(nl_integer_kind(view.kind));
}

/* What a ref from C can point to. A local bool or byte cannot be lent yet. */
static inline bool nl_ordinary_scalar_loan_type(const NLSemanticContext *c,
                                                NLTypeId type)
{
    return nl_ordinary_integer_loan_type(c, type) ||
           type == nl_semantic_core_type(c, NL_TYPE_BOOL) ||
           type == nl_semantic_core_type(c, NL_TYPE_BYTE);
}

static inline bool nl_ordinary_integer_pointer_type(const NLSemanticContext *c,
                                                    NLTypeId type,
                                                    NLSemanticTypeView *pointer)
{
    return nl_semantic_type_view(c, type, pointer) &&
           pointer->kind == NL_TYPE_PTR && !pointer->is_exclusive &&
           pointer->access == NL_ACCESS_READ &&
           nl_ordinary_integer_loan_type(c, pointer->target);
}

static inline bool nl_ordinary_loop_result(const NLSemanticContext *c,
                                           const NLCheckedNodeView *loop)
{
    NLSemanticTypeView type;
    return loop->terminates || loop->type == nl_semantic_unit_type(c) ||
           loop->type == nl_semantic_core_type(c, NL_TYPE_BOOL) ||
           nl_ordinary_copy_product_type(c, loop->type) ||
           nl_ordinary_copy_sum_type(c, loop->type) ||
           nl_heap_array_type(c, loop->type) ||
           (nl_semantic_type_view(c, loop->type, &type) &&
            nl_integer_kind(type.kind));
}

/* Inspect the whole owned input before selecting a specialized emitter. The
 * ordinary Copy emitter consumes the assertion and logical IF forms. */
static inline bool nl_control_requires_copy_emitter(const NLCheckedFragment *f,
                                                    size_t depth)
{
    if (!f || depth >= NL_SEMANTIC_MAX_DEPTH)
        return true;
    for (size_t i = 0; i < f->count; ++i)
        if ((f->nodes[i].kind == NL_CHECKED_LOOP &&
             nl_control_loop_changes_place(f, i + 1)) ||
            f->nodes[i].kind == NL_CHECKED_ASSERT ||
            f->nodes[i].kind == NL_CHECKED_BOOL_LITERAL ||
            f->nodes[i].kind == NL_CHECKED_SHORT_CIRCUIT_BOOL)
            return true;
    for (size_t i = 0; i < f->arm_count; ++i)
        if (nl_control_requires_copy_emitter(f->arms[i].artifact, depth + 1))
            return true;
    for (size_t i = 0; i < f->body_count; ++i)
        if (nl_control_requires_copy_emitter(f->bodies[i], depth + 1))
            return true;
    for (size_t i = 0; i < 2; ++i)
        if (f->custody_continuations[i] &&
            nl_control_requires_copy_emitter(f->custody_continuations[i],
                                             depth + 1))
            return true;
    return false;
}

/* Describe the producer's operation. Its source owner, activation and
 * operand still need the existing conversion gate. */
static inline bool nl_ordinary_byte_producer(const NLSemanticContext *c,
                                             const NLCheckedNodeView *node)
{
    const NLSyntaxView *source =
        c->nominal_family ? c->nominal_family->producer : NULL;
    return source && node->type == nl_semantic_core_type(c, NL_TYPE_BYTE) &&
           source->span.start_byte == node->span.start_byte &&
           source->span.end_byte == node->span.end_byte;
}

/* CHECK inventories the actual BODY for retention. C17 uses the same
 * inventory after authenticating the published entry. */
static inline NLCheckStatus nl_control_profile_tree(
    const NLCheckedFragment *f, const NLSemanticContext *destination,
    const NLSemanticContext *candidate, NLOrdinaryControlProfile *profile,
    bool predicate_body, size_t depth)
{
    if (!f || !f->context)
        return NL_CHECK_INTERNAL_ERROR;
    if (depth >= NL_SEMANTIC_MAX_DEPTH)
        return NL_CHECK_RESOURCE_LIMIT;
    const NLSemanticContext *world =
        f->context == destination ? candidate : f->context;
    profile->dedicated |= f->array4_read;
    profile->guarded_formal |= nl_usize_has_guarded_arithmetic(f);
    profile->value_expression |= nl_usize_has_ordinary_divrem(f);
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *node = &f->nodes[i];
        const NLCheckedNodeView *matched =
            node->kind == NL_CHECKED_MATCH
                ? nl_checked_node_view(f, node->initializer)
                : NULL;
        const NLCheckedFragment *iteration =
            node->kind == NL_CHECKED_LOOP ? nl_checked_loop_body(f, i + 1)
                                          : NULL;
        const bool scalar_loop = iteration && iteration->scalar_loop_header &&
                                 iteration->scalar_loop_owner == f &&
                                 iteration->scalar_loop_site == i + 1 &&
                                 nl_ordinary_loop_result(world, node);
        NLSemanticTypeView matched_type;
        const NLCheckedFragment *borrowed_arm =
            matched && node->borrowed_match ? nl_checked_match_arm(f, i + 1, 0)
                                            : NULL;
        const bool result_match =
            matched &&
            (!node->borrowed_match
                 ? nl_ordinary_copy_sum_type(world, matched->type)
                 : borrowed_arm && borrowed_arm->result_match_parent == f &&
                       borrowed_arm->result_match_node == i + 1 &&
                       nl_semantic_type_view(world, matched->type,
                                             &matched_type) &&
                       matched_type.kind == NL_TYPE_REF &&
                       !matched_type.is_exclusive &&
                       nl_ordinary_copy_sum_type(world, matched_type.target));
        const bool integer_conversion =
            nl_ordinary_integer_conversion(f, world, node);
        profile->selection |= node->kind == NL_CHECKED_IF;
        profile->retained_scalar_loop |=
            scalar_loop && nl_linear_break_scalar_cycle(f, i + 1);
        profile->assertion |= node->kind == NL_CHECKED_ASSERT;
        profile->integer_read |=
            node->kind == NL_CHECKED_LINK_READ && !node->field.present &&
            nl_ordinary_integer_loan_type(world, node->type);
        profile->scalar_operation |= nl_if_field_scalar_operation(node->kind);
        profile->value_expression |=
            scalar_loop || integer_conversion ||
            node->kind == NL_CHECKED_FIXED_ARRAY_CONSTRUCTOR ||
            node->kind == NL_CHECKED_BOOL_LITERAL ||
            node->kind == NL_CHECKED_INTEGER_LITERAL ||
            node->kind == NL_CHECKED_INTEGER_BINARY;
        profile->product_value |=
            nl_ordinary_copy_product_type(world, node->type);
        profile->result_value |=
            result_match || nl_ordinary_copy_sum_type(world, node->type);
        profile->predicate_call |=
            predicate_body && nl_checked_usize_comparison_kind(node->kind);
        if (node->kind == NL_CHECKED_LOAN_HEADER) {
            const NLCheckedLoanPlan *loan = &node->loan;
            const bool product_field =
                node->field.present && loan->implicit_local &&
                !loan->from_ptr && !loan->is_exclusive &&
                nl_ordinary_copy_product_type(world, node->field.nominal);
            profile->scoped_loan |= product_field;
            if (!node->field.present) {
                profile->root_loan = true;
                NLSemanticPlaceView place;
                const bool lexical =
                    loan->implicit_local && !loan->is_exclusive &&
                    nl_semantic_place_view(world, loan->place, &place);
                const bool integer =
                    lexical && nl_ordinary_integer_loan_type(world, place.type);
                const bool sum = lexical && !loan->from_ptr &&
                                 nl_ordinary_copy_sum_type(world, place.type);
                const bool array = lexical && !loan->from_ptr &&
                                   nl_fixed_array_type(world, place.type);
                const bool product =
                    lexical && !loan->from_ptr &&
                    nl_ordinary_copy_product_type(world, place.type);
                profile->retained_loan |=
                    (!integer && !sum && !array && !product) ||
                    (loan->from_ptr && loan->access != NL_ACCESS_READ);
                profile->integer_pointer |= integer && loan->from_ptr;
            } else if (loan->access != NL_ACCESS_WRITE && !product_field) {
                profile->retained_loan = true;
            }
        }
        if (node->kind == NL_CHECKED_PTR_FROM_REF) {
            NLSemanticTypeView type;
            if (node->has_reference_result &&
                !node->reference_result.writable &&
                nl_ordinary_integer_pointer_type(world, node->type, &type))
                profile->integer_pointer = true;
            else if (!node->has_reference_result ||
                     !nl_link_pointer_type(world, node->type))
                profile->retained_loan = true;
        }
        profile->retained_loan |= node->kind == NL_CHECKED_SWAP;
        profile->dedicated |=
            (node->kind == NL_CHECKED_LOOP && !scalar_loop) ||
            (node->kind == NL_CHECKED_MATCH && !result_match) ||
            node->kind == NL_CHECKED_ARRAY4_CONSTRUCTOR ||
            node->kind == NL_CHECKED_ADDR_FROM_PTR ||
            node->kind == NL_CHECKED_ADDRESS_DATA_CONVERSION ||
            (node->kind == NL_CHECKED_NUMERIC_CONVERSION &&
             !nl_ordinary_byte_producer(world, node) && !integer_conversion);
    }
    for (size_t i = 0; i < f->arm_count; ++i) {
        const NLCheckStatus status =
            nl_control_profile_tree(f->arms[i].artifact, destination, candidate,
                                    profile, predicate_body, depth + 1);
        if (status != NL_CHECK_OK)
            return status;
    }
    for (size_t i = 0; i < f->body_count; ++i) {
        const NLCheckedNodeView *call =
            nl_checked_node_view(f, f->body_calls[i]);
        if (!call)
            return NL_CHECK_INTERNAL_ERROR;
        const bool predicate =
            call->kind == NL_CHECKED_REGISTERED_CALL &&
            call->type == nl_semantic_core_type(world, NL_TYPE_BOOL);
        const NLCheckStatus status =
            nl_control_profile_tree(f->bodies[i], destination, candidate,
                                    profile, predicate, depth + 1);
        if (status != NL_CHECK_OK)
            return status;
    }
    return NL_CHECK_OK;
}

static inline NLCheckStatus
nl_control_profile(const NLCheckedFragment *f, const NLSemanticContext *c,
                   NLOrdinaryControlProfile *profile)
{
    *profile = (NLOrdinaryControlProfile){
        .dedicated = c->domain_count || c->region_count ||
                     nl_h_origin_has_sites(f) || nl_h_unchecked_present(f)};
    for (size_t i = 0; i < c->occurrence_count; ++i) {
        const NLPlaceId root = c->occurrences[i].root;
        profile->dedicated |=
            !root || root > c->place_count ||
            !nl_ordinary_copy_sum_type(c, c->places[root - 1].type);
    }
    for (size_t i = 0; i < c->type_count; ++i)
        profile->dedicated |= c->types[i].recursive_header;
    if (profile->dedicated)
        return NL_CHECK_OK;
    const NLCheckStatus status =
        nl_control_profile_tree(f, f->context, c, profile, false, 0);
    /* Ordinary integer reads can use a pointer-backed loan in the same
     * owned-world consumer. Keep the existing plans for pointer observation
     * without an integer read, swap, and other retained loans. */
    profile->retained_loan |=
        profile->integer_pointer && !profile->integer_read;
    profile->scoped_loan |= profile->root_loan && !profile->retained_loan;
    profile->dedicated |= profile->root_loan && !profile->scoped_loan;
    profile->guarded_formal &= !profile->dedicated;
    profile->dedicated |= profile->guarded_formal;
    return status;
}

static inline bool nl_control_profile_needs_world(NLOrdinaryControlProfile p)
{
    return !p.dedicated && (p.selection || p.predicate_call || p.result_value ||
                            p.scoped_loan || p.value_expression || p.assertion);
}

#endif
