#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "newlang/checked.h"
#include "semantic_internal.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Issuance anchors are private, not writable public views or host inputs.
 * The completed graph seal authenticates identity, not lost lifetime state:
 * those facts are captured independently while the original is still live. */
#include "copy_body_internal.h"
#include "guarded_usize_internal.h"
#include "integer_guard_internal.h"
#include "newlang/parser.h"
#include "numeric_conversion_internal.h"
#include "scalar_view_internal.h"
static bool same_type_view(const NLSemanticTypeView *a,
                           const NLSemanticTypeView *b, bool learned_core)
{
    return a->kind == b->kind && a->is_copy == b->is_copy &&
           a->is_discardable == b->is_discardable && a->target == b->target &&
           a->access == b->access && a->is_exclusive == b->is_exclusive &&
           a->variant_count == b->variant_count &&
           a->field_count == b->field_count &&
           a->element_count == b->element_count &&
           ((a->layout_known == b->layout_known && a->size == b->size &&
             a->alignment == b->alignment) ||
            (learned_core && a->kind != NL_TYPE_NOMINAL &&
             a->layout_known != b->layout_known));
}

static bool same_types(const NLSemanticContext *c,
                       const NLSemanticContext *reference, bool learned_core)
{
    if (!c || !reference)
        return false;
    for (size_t i = 0;
         i < (reference->type_count < c->type_count ? reference->type_count
                                                    : c->type_count);
         ++i) {
        const NLTypeEntry *a = &c->types[i], *b = &reference->types[i];
        if (!same_type_view(&a->view, &b->view, learned_core) ||
            !nl_same_ids(a->field_types, b->field_types, a->view.field_count) ||
            !nl_same_ids(a->variant_types, b->variant_types,
                         a->view.variant_count) ||
            a->nominal_family != b->nominal_family ||
            a->nominal_argument != b->nominal_argument ||
            a->incomplete != b->incomplete ||
            a->view.variant_count > NL_SEMANTIC_MAX_VARIANTS)
            return false;
        for (size_t j = 0; j < nl_type_label_count(a); ++j)
            if (!a->field_names[j] || !b->field_names[j] ||
                strcmp(a->field_names[j], b->field_names[j]))
                return false;
    }
    return true;
}

bool nl_copy_same_types(const NLSemanticContext *c,
                        const NLSemanticContext *reference)
{
    return same_types(c, reference, false);
}

/* A core layout is installed when one arm first allocates the type. It is a
 * fact of the type, so an arm that never asked for it still agrees. */
bool nl_copy_same_arm_types(const NLSemanticContext *arm,
                            const NLSemanticContext *entry)
{
    return same_types(arm, entry, true);
}
