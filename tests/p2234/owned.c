#include "../../src/division_usize_internal.h"
#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"
#include "newlang/usize_division.h"

static bool observe(const NLCheckedFragment *f, const NLCheckedFragment *body,
                    size_t *count)
{
    const NLSemanticContext *c = nl_checked_context(f);
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(f, id);
        if (node->kind != NL_CHECKED_USIZE_DIVISION)
            continue;
        const NLCheckedNodeView *left =
            nl_checked_node_view(f, node->first_argument);
        const NLCheckedNodeView *right =
            left ? nl_checked_node_view(f, left->next_argument) : NULL;
        CHECK(right &&
              (right->kind == NL_CHECKED_IDENTIFIER ||
               (right->kind == NL_CHECKED_USIZE_LITERAL &&
                left->kind == NL_CHECKED_FIELD_READ)) &&
              nl_usize_replay_arithmetic_valid(f, id, c, body));
        NLUsizeDivisionView public_view = {.node = id};
        CHECK(!nl_checked_usize_division_view(f, id, &public_view) &&
              public_view.node == id &&
              !nl_checked_usize_division_valid(f, id, NULL));
        ++*count;
    }
    for (size_t i = 0; i < f->arm_count; ++i) {
        const NLCheckedFragment *arm = f->arms[i].artifact;
        CHECK(nl_checked_if_arm(f, arm->if_parent_node, arm->if_arm_index) ==
                  arm &&
              observe(arm, body, count));
    }
    for (size_t i = 0; i < f->body_count; ++i) {
        const NLCheckedNodeId call = f->body_calls[i];
        const NLCheckedFragment *called = nl_h_custody_observe_body(f, call);
        CHECK(called && called == nl_checked_call_body(f, call) &&
              observe(called, called, count));
    }
    return true;
}

int main(int argc, char **argv)
{
    TestNode node = {0};
    if (argc != 2 || !node_checked_load(argv[1], &node))
        return 1;
    size_t count = 0;
    const bool valid =
        nl_h_custody_entry_evidence(node.entry) == NL_ENTRY_EVIDENCE_WORLD &&
        observe(node.entry, node.entry, &count) && count;
    if (valid)
        printf("ordinary quotient receipts %zu\n", count);
    node_checked_destroy(&node);
    return valid ? 0 : 1;
}
