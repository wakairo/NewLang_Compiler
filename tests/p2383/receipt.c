#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"
#include <stdlib.h>

static bool receipt(const NLCheckedFragment *entry,
                    const NLCheckedFragment *body, NLCheckedNodeId site)
{
    const NLCheckedFragment *arms[2];
    CHECK(nl_h_origin_copy_arms(entry, body, site, arms));
    const NLCheckedNodeView *match = nl_checked_node_view(body, site);
    CHECK(match && match->normal_arms == 2 && match->normal_frame_unchanged &&
          match->result_count == 1);
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = arms[i];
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
        const NLCheckedFragment *invalid[2];
        const bool accepted_result =
            nl_h_origin_copy_arms(entry, body, site, invalid);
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
                    nl_h_origin_copy_arms(entry, body, site, invalid);
                node->first_argument = arg;
                CHECK(!accepted_release);
            }
            CHECK(releases == 1);
        }
    }
    CHECK(nl_h_origin_copy_arms(entry, body, site, arms));
    return true;
}

static bool receipts(const TestNode *test, size_t expected)
{
    const NLCheckedFragment *entry = test->entry;
    CHECK(nl_h_custody_entry_evidence(entry) == NL_ENTRY_EVIDENCE_WORLD);
    const NLCheckedFragment *main =
        nl_checked_call_body(entry, nl_checked_root(entry));
    CHECK(main);
    size_t count = 0;
    for (size_t i = 0; i < main->body_count; ++i) {
        const NLCheckedFragment *body =
            nl_checked_call_body(main, main->body_calls[i]);
        CHECK(body);
        for (NLCheckedNodeId site = 1; site <= nl_checked_node_count(body);
             ++site) {
            const NLCheckedNodeView *match = nl_checked_node_view(body, site);
            const NLCheckedNodeView *trial =
                nl_checked_node_view(body, match->initializer);
            if (match->kind == NL_CHECKED_MATCH && trial &&
                trial->kind == NL_CHECKED_TRY_ALLOCATE_ONE) {
                CHECK(receipt(entry, body, site));
                ++count;
            }
        }
    }
    CHECK(count == expected);
    return true;
}

int main(int argc, char **argv)
{
    TestNode test = {0};
    const bool ok = (argc == 2 || argc == 3) &&
                    node_checked_load(argv[1], &test) &&
                    receipts(&test, argc == 2 ? 1 : (size_t)atoi(argv[2]));
    node_checked_destroy(&test);
    return ok ? 0 : 1;
}
