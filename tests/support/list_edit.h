#ifndef NEWLANG_TEST_LIST_EDIT_H
#define NEWLANG_TEST_LIST_EDIT_H

#include "../../src/semantic_internal.h"
#include <stdlib.h>
#include <string.h>

/* A member list is shared and never written after it is issued. A fault is
 * therefore injected by giving this one record another list. */
static inline void test_set_member(NLSemanticContext *c, const size_t **list,
                                   size_t count, size_t index, size_t member)
{
    size_t *const edited = malloc(count * sizeof(*edited));
    if (!edited || index >= count)
        abort();
    memcpy(edited, *list, count * sizeof(*edited));
    edited[index] = member;
    if (nl_list_ids(c, edited, count, list) != NL_CHECK_OK)
        abort();
    free(edited);
}

static inline void test_set_child(NLSemanticContext *c, NLPlaceId place,
                                  size_t index, NLPlaceId child)
{
    NLSemanticPlaceView *const p = &c->places[place - 1];
    test_set_member(c, &p->fixed_fields, p->fixed_field_count, index, child);
}

static inline void test_set_field(NLSemanticContext *c, NLValueId value,
                                  size_t index, NLValueId field)
{
    NLSemanticValueView *const v = &c->values[value - 1];
    test_set_member(c, &v->fields, v->field_count, index, field);
}

#endif
