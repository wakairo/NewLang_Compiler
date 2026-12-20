#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"

static bool receipts(const TestNode *test)
{
    const NLCheckedFragment *entry = test->entry;
    NLHCopyGrantView view;
    CHECK(nl_h_custody_entry_evidence(entry) == NL_ENTRY_EVIDENCE_WORLD);
    CHECK(nl_h_origin_copy_grant(entry, &view));
    const NLCheckedNodeView *match = nl_checked_node_view(view.body, view.site);
    CHECK(match && match->normal_arms == 2 && match->normal_frame_unchanged &&
          match->result_count == 1);
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = view.arms[i];
        const NLCheckedNodeView *result =
            nl_checked_node_view(arm, nl_checked_root(arm));
        const NLCheckedNodeView *grant =
            result ? nl_checked_node_view(arm, result->initializer) : NULL;
        CHECK(grant && grant->allocation_success == (i != 0) &&
              result->type == match->type && result->result_count == 1);
        const NLSemanticContext *world = nl_checked_context(arm);
        CHECK(world->region_count == i);
        if (i) {
            CHECK(grant->allocation_authority && grant->storage_authority &&
                  grant->backing == 1 && !world->regions[0].view.live);
        } else {
            CHECK(!grant->allocation_authority && !grant->storage_authority &&
                  !grant->backing);
        }

        /* Changing the arm's result or release invalidates the same receipt
         * that the helper emitter uses before writing any C. */
        NLCheckedNodeView *issued = &arm->nodes[nl_checked_root(arm) - 1];
        const NLValueId saved = issued->results[0].value;
        issued->results[0].value = 0;
        NLHCopyGrantView invalid = {0};
        const bool accepted_result = nl_h_origin_copy_grant(entry, &invalid);
        issued->results[0].value = saved;
        CHECK(!accepted_result);
        if (i) {
            size_t releases = 0;
            for (size_t j = 0; j < arm->count; ++j) {
                NLCheckedNodeView *node = &arm->nodes[j];
                if (node->kind != NL_CHECKED_DEALLOCATE)
                    continue;
                ++releases;
                const NLCheckedNodeId arg = node->first_argument;
                node->first_argument = 0;
                const bool accepted_release =
                    nl_h_origin_copy_grant(entry, &invalid);
                node->first_argument = arg;
                CHECK(!accepted_release);
            }
            CHECK(releases == 1);
        }
    }
    CHECK(nl_h_origin_copy_grant(entry, &view));
    return true;
}

int main(int argc, char **argv)
{
    TestNode test = {0};
    const bool ok =
        argc == 2 && node_checked_load(argv[1], &test) && receipts(&test);
    node_checked_destroy(&test);
    return ok ? 0 : 1;
}
