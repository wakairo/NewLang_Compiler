/* Two references that differ in one member are two references, also where
 * lists are shared and where the worlds after two arms are compared. What a
 * definition calls a root tells none apart. */
#include "../../../src/semantic_internal.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(x)                                                               \
    do {                                                                       \
        if (!(x)) {                                                            \
            fprintf(stderr, "%d: %s\n", __LINE__, #x);                         \
            return 1;                                                          \
        }                                                                      \
    } while (0)

enum {
    MEMBERS = 8
};
static NLReferenceFacts other(NLReferenceFacts r, size_t member)
{
    switch (member) {
    case 0:
        r.place = 0;
        break;
    case 1:
        ++r.incarnation;
        break;
    case 2:
        r.scope = 0;
        break;
    case 3:
        r.provenance = r.provenance == NL_PROVENANCE_VALID
                           ? NL_PROVENANCE_INVALID
                           : NL_PROVENANCE_VALID;
        break;
    case 4:
        r.readable = !r.readable;
        break;
    case 5:
        r.writable = !r.writable;
        break;
    case 6:
        r.occurrence_dependency = 0;
        break;
    default:
        r.assumed = !r.assumed;
    }
    return r;
}

/* Whether the worlds go on alike if one ends in each of these values. */
static int alike(const NLSemanticContext *entry, NLSemanticValueView left,
                 NLSemanticValueView right, bool *same, bool *renamed)
{
    NLSemanticContext *a = NULL, *b = NULL;
    NLValueId x, y;
    *renamed = false;
    CHECK(nl_sem_clone(entry, &a) == NL_CHECK_OK &&
          nl_sem_clone(entry, &b) == NL_CHECK_OK &&
          nl_sem_new_value(a, left, &x) == NL_CHECK_OK &&
          nl_sem_new_value(b, right, &y) == NL_CHECK_OK &&
          nl_sem_same_continuation(entry, a, x, b, y, same, renamed) ==
              NL_CHECK_OK);
    nl_semantic_destroy(a);
    nl_semantic_destroy(b);
    return 0;
}

int main(void)
{
    NLSemanticContext *c = NULL;
    CHECK(nl_semantic_create(&c) == NL_CHECK_OK);
    c->places = calloc(1, sizeof(*c->places));
    c->scopes = calloc(1, sizeof(*c->scopes));
    c->occurrences = calloc(1, sizeof(*c->occurrences));
    CHECK(c->places && c->scopes && c->occurrences);
    c->place_count = c->scope_count = c->occurrence_count = 1;
    const NLReferenceFacts one = {.place = 1,
                                  .incarnation = 1,
                                  .scope = 1,
                                  .readable = true,
                                  .occurrence_dependency = 1};
    const NLReferenceFacts *list, *again;
    CHECK(nl_list_references(c, &one, 1, &list) == NL_CHECK_OK &&
          nl_list_references(c, &one, 1, &again) == NL_CHECK_OK &&
          list == again && nl_same_reference(one, one));
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_U8);
    const NLSemanticValueView single = {.type = type, .reference = one},
                              joined = {.type = type,
                                        .reference_count = 1,
                                        .references = list};
    bool same = false, renamed = false;
    CHECK(!alike(c, single, single, &same, &renamed) && same);
    CHECK(!alike(c, joined, joined, &same, &renamed) && same);
    for (size_t i = 0; i < MEMBERS; ++i) {
        const NLReferenceFacts two = other(one, i);
        CHECK(!nl_same_reference(one, two));
        CHECK(nl_list_references(c, &two, 1, &again) == NL_CHECK_OK &&
              again != list);
        NLSemanticValueView changed = single;
        changed.reference = two;
        CHECK(!alike(c, single, changed, &same, &renamed) && !same);
        changed = joined;
        changed.references = again;
        CHECK(!alike(c, joined, changed, &same, &renamed) && !same);
    }
    NLSemanticValueView called = single;
    called.reference.named = 1;
    CHECK(nl_same_reference(one, called.reference));
    CHECK(!alike(c, single, single, &same, &renamed) && same && !renamed);
    CHECK(!alike(c, single, called, &same, &renamed) && same && renamed);
    /* Nobody knows the root, so the names say whether it can be another. */
    called.reference.place = 0;
    CHECK(!nl_same_reference(other(one, 0), called.reference));
    nl_semantic_destroy(c);
    puts("8 members tell references apart");
    return 0;
}
