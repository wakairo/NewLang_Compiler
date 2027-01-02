#ifndef NEWLANG_TEST_COPY_STATE_H
#define NEWLANG_TEST_COPY_STATE_H
/* A copy of the places, values, scopes and bindings of a context, and whether
 * the context still has them. */
#include "../../src/frozen_copy_internal.h"
#include "../../src/semantic_internal.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    NLFrozenCopy state; /* places, values, scopes and views of bindings */
    size_t place_count, value_count, scope_count, binding_count;
} NLCopyCallAnchor;
static void nl_copy_state_destroy(NLCopyCallAnchor *a)
{
    nl_frozen_release(&a->state);
}
static NLCheckStatus nl_copy_state_anchor(const NLSemanticContext *c,
                                          NLCopyCallAnchor *a)
{
    a->place_count = c->place_count;
    a->value_count = c->value_count;
    a->scope_count = c->scope_count;
    a->binding_count = c->binding_count;
    NLSemanticBindingView *const bindings =
        malloc((c->binding_count + 1) * sizeof(*bindings));
    if (!bindings)
        return NL_CHECK_OUT_OF_MEMORY;
    for (size_t i = 0; i < c->binding_count; ++i)
        memcpy(&bindings[i], &c->bindings[i].view, sizeof(*bindings));
    NLCheckStatus status = nl_frozen_begin(&a->state, c->frozen);
#define SAVE(from, count)                                                      \
    if (status == NL_CHECK_OK)                                                 \
    status = nl_frozen_add(&a->state, from, count, sizeof(*(from)))
    SAVE(c->places, c->place_count);
    SAVE(c->values, c->value_count);
    SAVE(c->scopes, c->scope_count);
    SAVE(bindings, c->binding_count);
#undef SAVE
    free(bindings);
    return status;
}
static bool nl_copy_state_matches(const NLSemanticContext *c,
                                  const NLCopyCallAnchor *a)
{
    if (!c || !a->state.parts || c->place_count != a->place_count ||
        c->value_count != a->value_count || c->scope_count != a->scope_count ||
        c->binding_count != a->binding_count)
        return false;
    NLFrozenReader saved = {.copy = &a->state};
    if (!nl_frozen_match(&saved, c->places,
                         c->place_count * sizeof(*c->places)) ||
        !nl_frozen_match(&saved, c->values,
                         c->value_count * sizeof(*c->values)) ||
        !nl_frozen_match(&saved, c->scopes,
                         c->scope_count * sizeof(*c->scopes)))
        return false;
    for (size_t i = 0; i < a->binding_count; ++i)
        if (!nl_frozen_match(&saved, &c->bindings[i].view,
                             sizeof(c->bindings[i].view)))
            return false;
    return nl_frozen_at_end(&saved);
}
#endif
