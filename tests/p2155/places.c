#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"
#include "semantic_internal.h"

#include <stdlib.h>

static size_t observed_changes;
static size_t changes_with_other_original;
static NLPlaceId last_root;
static NLPlaceId last_child;

NLCheckStatus __real_nl_fixed_change(NLSemanticContext *, NLPlaceId, NLValueId,
                                     bool);

static bool updated_place(const NLSemanticContext *c,
                          const NLSemanticPlaceView *before, NLPlaceId place,
                          NLValueId value, NLValueFactId last_fact)
{
    const NLSemanticPlaceView after = c->places[place - 1];
    NLSemanticPlaceView expected = before[place - 1];
    CHECK(after.current_value == value && after.current_fact > last_fact);
    expected.current_value = value;
    expected.current_fact = after.current_fact;
    return test_place_equal(expected, after);
}

static bool updated_tree(const NLSemanticContext *c,
                         const NLSemanticPlaceView *before, NLPlaceId place,
                         NLValueId value, NLValueFactId last_fact,
                         bool *updated, size_t *count)
{
    const NLSemanticPlaceView old = before[place - 1];
    const NLSemanticValueView input = c->values[value - 1];
    CHECK(!updated[place - 1] &&
          updated_place(c, before, place, value, last_fact));
    CHECK(old.current_value != value &&
          old.fixed_field_count == input.field_count);
    updated[place - 1] = true;
    ++*count;
    for (size_t i = 0; i < old.fixed_field_count; ++i)
        CHECK(updated_tree(c, before, old.fixed_fields[i], input.fields[i],
                           last_fact, updated, count));
    return true;
}

static bool rejects_stale_descendant(const NLSemanticContext *c,
                                     NLPlaceId child, NLValueId old_value)
{
    const NLPlaceId descendant = c->places[child - 1].fixed_fields[0];
    NLSemanticContext *copy = NULL;
    CHECK(descendant && nl_sem_clone(c, &copy) == NL_CHECK_OK);
    copy->places[descendant - 1].current_value = old_value;
    const bool stale_value = nl_fixed_validate(copy) != NL_CHECK_OK;
    copy->places[descendant - 1].current_value =
        c->places[descendant - 1].current_value;
    copy->places[descendant - 1].current_fact = 0;
    const bool missing_fact = nl_fixed_validate(copy) != NL_CHECK_OK;
    copy->places[descendant - 1].current_fact =
        c->places[descendant - 1].current_fact;
    ++copy->places[descendant - 1].parent_incarnation;
    const bool wrong_parent = nl_fixed_validate(copy) != NL_CHECK_OK;
    nl_semantic_destroy(copy);
    return stale_value && missing_fact && wrong_parent;
}

static bool after_change(const NLSemanticContext *c,
                         const NLSemanticPlaceView *before, NLPlaceId child,
                         NLValueId incoming, NLValueFactId last_fact,
                         bool *updated)
{
    const NLPlaceId root = before[child - 1].parent_aggregate;
    const NLSemanticPlaceView original = before[root - 1];
    const NLValueId now = c->places[root - 1].current_value;
    size_t changed = 0;
    CHECK(
        nl_fixed_validate(c) == NL_CHECK_OK && original.current_value != now &&
        updated_place(c, before, root, now, last_fact) &&
        updated_tree(c, before, child, incoming, last_fact, updated, &changed));
    CHECK(changed == 4 && original.fixed_field_count == 2);
    CHECK(rejects_stale_descendant(
        c, child, c->values[before[child - 1].current_value - 1].fields[0]));
    CHECK(c->values[before[child - 1].current_value - 1].carrier ==
          NL_CARRIER_LOOSE);
    updated[root - 1] = true;
    bool has_other_original = false;
    for (size_t i = 0; i < c->place_count; ++i) {
        if (updated[i])
            continue;
        CHECK(test_place_equal(before[i], c->places[i]));
        has_other_original |= before[i].live && before[i].independent_root &&
                              before[i].type == original.type;
    }
    ++observed_changes;
    changes_with_other_original += has_other_original ? 1u : 0u;
    last_root = root;
    last_child = child;
    return true;
}

NLCheckStatus __wrap_nl_fixed_change(NLSemanticContext *c, NLPlaceId child,
                                     NLValueId incoming, bool discard)
{
    if (discard || nl_fixed_validate(c) != NL_CHECK_OK)
        return NL_CHECK_INTERNAL_ERROR;
    const size_t count = c->place_count;
    const NLValueFactId last_fact = c->last_value_fact;
    NLSemanticPlaceView *before = malloc(count * sizeof(*before));
    bool *updated = calloc(count, sizeof(*updated));
    NLCheckStatus status = NL_CHECK_OUT_OF_MEMORY;
    if (before && updated) {
        memcpy(before, c->places, count * sizeof(*before));
        status = __real_nl_fixed_change(c, child, incoming, discard);
        if (status == NL_CHECK_OK &&
            (c->place_count != count ||
             !after_change(c, before, child, incoming, last_fact, updated)))
            status = NL_CHECK_INTERNAL_ERROR;
    }
    free(updated);
    free(before);
    return status;
}

static bool cleaned(const NLCheckedFragment *entry)
{
    const NLSemanticContext *c = nl_checked_context(entry);
    CHECK(observed_changes > 0 && changes_with_other_original > 0);
    CHECK(nl_h_custody_entry_sealed(entry) &&
          nl_fixed_validate(c) == NL_CHECK_OK);
    CHECK(last_root && last_child && last_child <= c->place_count &&
          c->places[last_child - 1].parent_aggregate == last_root);
    size_t descendants = 0;
    for (size_t i = 0; i < c->place_count; ++i) {
        const NLSemanticPlaceView p = c->places[i];
        if (!p.parent_aggregate)
            continue;
        CHECK(!p.live && !p.current_value && !p.current_fact &&
              !p.fixed_field_count);
        descendants += p.parent_aggregate == last_child ? 1u : 0u;
    }
    CHECK(descendants == 2);
    printf("coherent four-place Change and cleanup, %zu observations, "
           "%zu with an unchanged other original\n",
           observed_changes, changes_with_other_original);
    return true;
}

int main(int argc, char **argv)
{
    TestNode checked = {0};
    const bool ok = argc == 2 && node_checked_load(argv[1], &checked) &&
                    cleaned(checked.entry);
    node_checked_destroy(&checked);
    return ok ? 0 : 1;
}
