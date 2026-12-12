#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"
#include "newlang/raw_storage.h"

#include <stdio.h>
#include <string.h>

static NLCheckedNodeId find(const NLCheckedFragment *f, NLCheckedKind kind)
{
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i)
        if (nl_checked_node_view(f, i)->kind == kind)
            return i;
    return 0;
}

static const NLCheckedFragment *actual_some(const NLCheckedFragment *f)
{
    const NLCheckedNodeId id = find(f, NL_CHECKED_MATCH);
    return id ? nl_checked_match_arm(f, id, 1) : NULL;
}

/* Check the package and both original backing states in this edge's world. */
static bool original_result(const NLSemanticContext *world,
                            NLCheckedResult result, NLBackingRegionId original)
{
    NLSemanticValueView package, allocation, storage;
    NLSemanticBackingView kept, peer;
    CHECK(nl_semantic_value_view(world, result.value, &package) &&
          package.type == result.type && package.carrier == NL_CARRIER_LOOSE &&
          package.field_count == 2 && !package.owner_place &&
          nl_semantic_value_view(world, package.fields[0], &allocation) &&
          nl_semantic_value_view(world, package.fields[1], &storage) &&
          allocation.allocation_region == original &&
          storage.occupancy.region == original &&
          storage.occupancy.start == 0 &&
          nl_semantic_backing_view(world, original, &kept) && kept.live &&
          storage.occupancy.length == kept.size &&
          nl_semantic_backing_view(world, 3 - original, &peer) && !peer.live);
    return true;
}

static bool observe_path(const NLCheckedFragment *caller, unsigned returns,
                         size_t path, bool report_only)
{
    const NLCheckedNodeId call = find(caller, NL_CHECKED_REGISTERED_CALL);
    const NLCheckedFragment *body = nl_checked_call_body(caller, call);
    const NLCheckedNodeId id = find(body, NL_CHECKED_IF);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    CHECK(choice);

    NLCheckedResult normal = {0};
    size_t normal_count = 0;
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = nl_checked_if_arm(body, id, a);
        const NLCheckedNodeView *edge =
            nl_checked_node_view(arm, nl_checked_root(arm));
        const bool returning = (returns & (1u << a)) != 0;
        CHECK(edge && edge->kind == NL_CHECKED_IF_ARM &&
              edge->terminates == returning);
        const NLControlExits *exits = nl_checked_control_exits(arm);
        CHECK(nl_control_exits_count(exits) == (returning ? 1u : 0u));
        if (returning) {
            const NLControlExitView *exit = nl_control_exit_view(exits, 0);
            CHECK(exit && exit->kind == NL_EXIT_RETURN &&
                  exit->target == body->function_target && exit->count == 1 &&
                  !edge->result_count &&
                  exit->values[0].type == edge->returned.type &&
                  exit->values[0].value == edge->returned.value &&
                  original_result(
                      nl_control_state_context((NLControlState *)exit->state),
                      exit->values[0], a + 1));
        } else {
            CHECK(edge->result_count == 1 &&
                  original_result(nl_checked_context(arm), edge->results[0],
                                  a + 1));
            ++normal_count;
            if (!normal.value || a == path)
                normal = edge->results[0];
        }
    }
    printf("replay=%zu normal=%zu terminates=%u type=%zu results=%zu"
           " value=%zu issued_normal=%zu replay_node_visible=%u\n",
           path, choice->normal_arms, (unsigned)choice->terminates,
           choice->type, choice->result_count, choice->results[0].value,
           normal.value, (unsigned)(choice->tail != 0));
    if (report_only)
        return true;
    CHECK(choice->normal_arms == normal_count &&
          choice->terminates == (normal_count == 0) && !choice->tail &&
          !choice->returned.type && !choice->returned.value &&
          choice->result_count == (normal_count ? 1u : 0u) &&
          choice->type == normal.type &&
          choice->results[0].type == normal.type &&
          choice->results[0].value == normal.value);
    const NLCheckedNodeView *completion =
        nl_checked_node_view(body, nl_checked_root(body));
    CHECK(completion &&
          completion->terminates == ((returns & (1u << path)) != 0));
    return true;
}

static bool observe(const char *path, unsigned returns, bool report_only)
{
    TestNode n = {0};
    CHECK(node_checked_load(path, &n));
    const NLCheckedFragment *invocation =
        nl_checked_call_body(n.entry, nl_checked_root(n.entry));
    const NLCheckedFragment *primary = actual_some(actual_some(invocation));
    const NLCheckedFragment *alternate = nl_h_owner_alternate(primary);
    printf("%s\n", path);
    const bool ok = primary && alternate &&
                    observe_path(primary, returns, 0, report_only) &&
                    observe_path(alternate, returns, 1, report_only);
    node_checked_destroy(&n);
    return ok;
}

int main(int argc, char **argv)
{
    const bool report_only = argc > 1 && !strcmp(argv[1], "--observe");
    const int first = report_only ? 2 : 1;
    if (argc <= first || (argc - first) % 2)
        return 2;
    for (int i = first; i < argc; i += 2)
        if (strlen(argv[i]) != 1 || argv[i][0] < '0' || argv[i][0] > '3' ||
            !observe(argv[i + 1], (unsigned)(argv[i][0] - '0'), report_only))
            return 1;
    return 0;
}
