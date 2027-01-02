#ifndef NEWLANG_ORDINARY_CONTROL_INTERNAL_H
#define NEWLANG_ORDINARY_CONTROL_INTERNAL_H

#include "copy_body_internal.h"
#include "division_usize_internal.h"
#include "fixed_field_internal.h"
#include "guarded_usize_internal.h"
#include "h_origin_internal.h"
#include "ordinary_integer_internal.h"
#include "scalar_comparison_internal.h"
#include "semantic_internal.h"

static inline bool nl_ordinary_integer_loan_type(const NLSemanticContext *c,
                                                 NLTypeId type)
{
    NLSemanticTypeView view;
    return nl_semantic_type_view(c, type, &view) && view.is_copy &&
           view.is_discardable &&
           nl_integer_representation(nl_integer_kind(view.kind));
}

/* The scalars that a local can lend and a ref parameter can point to. */
static inline bool nl_ordinary_scalar_loan_type(const NLSemanticContext *c,
                                                NLTypeId type)
{
    return nl_ordinary_integer_loan_type(c, type) ||
           type == nl_semantic_core_type(c, NL_TYPE_BOOL) ||
           type == nl_semantic_core_type(c, NL_TYPE_BYTE) ||
           type == nl_semantic_core_type(c, NL_TYPE_ADDR);
}

/* The loan of this place applies to the slot holding the pointer token. */
static inline bool nl_local_pointer_slot(const NLSemanticContext *c,
                                         NLSemanticPlaceView place)
{
    return place.implicit_local && place.independent_root && !place.stand_in &&
           !place.parent_aggregate && !place.parent_sum &&
           !place.governing_domain && !place.placement.region &&
           nl_root_pointer_type(c, place.type);
}

static inline bool nl_ordinary_loop_result(const NLSemanticContext *c,
                                           const NLCheckedNodeView *loop)
{
    NLSemanticTypeView type;
    return loop->terminates || loop->type == nl_semantic_unit_type(c) ||
           loop->type == nl_semantic_core_type(c, NL_TYPE_BOOL) ||
           nl_ordinary_copy_product_type(c, loop->type) ||
           nl_ordinary_copy_sum_type(c, loop->type) ||
           (loop->result_count == 1 && loop->results[0].type == loop->type &&
            nl_control_affine_sum_package(c, loop->type,
                                          loop->results[0].value)) ||
           nl_heap_array_type(c, loop->type) ||
           nl_fixed_array_type(c, loop->type) ||
           nl_owner_product_type(c, loop->type) ||
           nl_root_pointer_type(c, loop->type) ||
           loop->type == nl_semantic_domain_type(c) ||
           (nl_semantic_type_view(c, loop->type, &type) &&
            (nl_integer_kind(type.kind) || type.kind == NL_TYPE_BYTE ||
             type.kind == NL_TYPE_ADDR || type.kind == NL_TYPE_ALLOCATION ||
             type.kind == NL_TYPE_STORAGE || type.kind == NL_TYPE_SLOT));
}

#endif
