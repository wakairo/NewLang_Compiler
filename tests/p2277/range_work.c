#include "../../src/integer_guard_internal.h"
#include "../support/node_checked.h"

const NLCheckedNodeView *__real_nl_checked_node_view(const NLCheckedFragment *,
                                                     NLCheckedNodeId);

static bool count_views;
static size_t views;

const NLCheckedNodeView *__wrap_nl_checked_node_view(const NLCheckedFragment *f,
                                                     NLCheckedNodeId id)
{
    if (count_views)
        ++views;
    return __real_nl_checked_node_view(f, id);
}

static bool compare_proofs(const NLCheckedFragment *entry)
{
    const NLCheckedFragment *main =
        nl_checked_call_body(entry, nl_checked_root(entry));
    const NLCheckedNodeView *main_root =
        nl_checked_node_view(main, nl_checked_root(main));
    CHECK(main_root && main_root->kind == NL_CHECKED_BLOCK);
    const NLCheckedNodeView *binding =
        nl_checked_node_view(main, main_root->first_item);
    CHECK(binding && binding->kind == NL_CHECKED_BINDING);
    const NLCheckedFragment *body =
        nl_checked_call_body(main, binding->initializer);
    const NLCheckedNodeView *root =
        nl_checked_node_view(body, nl_checked_root(body));
    CHECK(root && root->kind == NL_CHECKED_BLOCK);
    const NLCheckedFragment *arm = nl_checked_if_arm(body, root->tail, 0);
    const NLCheckedNodeView *arm_root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    CHECK(arm_root && arm_root->kind == NL_CHECKED_IF_ARM);
    const NLCheckedNodeView *block =
        nl_checked_node_view(arm, arm_root->initializer);
    CHECK(block && block->kind == NL_CHECKED_BLOCK);
    const NLCheckedNodeView *addition = nl_checked_node_view(arm, block->tail);
    CHECK(addition && addition->kind == NL_CHECKED_INTEGER_BINARY);
    const NLCheckedNodeView *lhs =
        nl_checked_node_view(arm, addition->first_argument);
    CHECK(lhs);
    const NLCheckedNodeView *rhs =
        nl_checked_node_view(arm, lhs->next_argument);
    CHECK(rhs);
    const NLSemanticContext *world = nl_checked_context(arm);
    NLIntegerGuard guard;
    CHECK(nl_integer_guard_at(body, nl_checked_context(body), root->tail, 0,
                              &guard));
    const NLCheckedNodeView *operands[] = {lhs, rhs};
    const uint64_t limits[] = {250, 5};
    size_t check_views = 0, replay_views = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLIntegerRange domain = {0, 255};
        views = 0;
        count_views = true;
        NLIntegerRange checked = domain;
        const bool check_ok =
            nl_integer_guard_range(&guard, arm, world, operands[i], &checked);
        count_views = false;
        printf("CHECK operand %zu view reads %zu\n", i, views);
        check_views += views;
        CHECK(check_ok && checked.lower == 0 && checked.upper == limits[i]);
        views = 0;
        count_views = true;
        NLIntegerRange replayed = domain;
        const bool replay_ok = nl_integer_replay_range(arm, block->tail, body,
                                                       operands[i], &replayed);
        count_views = false;
        printf("C17 replay operand %zu view reads %zu\n", i, views);
        replay_views += views;
        CHECK(replay_ok && replayed.lower == 0 && replayed.upper == limits[i]);
    }
    /* Count checked-node accesses rather than impose a wall-clock budget.
     * The tree walk used 650 CHECK and 2,085 replay accesses for these bounds.
     */
    CHECK(check_views <= 640 && replay_views <= 1800);
    return true;
}

int main(int argc, char **argv)
{
    TestNode loaded = {0};
    const bool ok = argc == 2 && node_checked_load(argv[1], &loaded) &&
                    compare_proofs(loaded.entry);
    node_checked_destroy(&loaded);
    return ok ? 0 : 1;
}
