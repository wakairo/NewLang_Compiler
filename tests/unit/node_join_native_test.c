#include "../../src/semantic_internal.h"
#include "../support/node_checked.h"
#include "newlang/node_join.h"
static bool controls(const char *path)
{
    TestNode n = {0};
    CHECK(node_checked_load(path, &n));
    NLCheckedFragment *f = (NLCheckedFragment *)nl_checked_call_body(
        n.entry, nl_checked_root(n.entry));
    NLNodeJoinProof *p = f->node_joins;
    CHECK(p && p->complete);
    CHECK(nl_checked_node_join_validate(f, p->view.match, NULL) == NL_CHECK_OK);
    NLPlaceId parent =
        p->entry_owned->places[p->view.changed - 1].parent_aggregate;
    NLValueFactId rf = p->post_owned->places[parent - 1].current_fact;
    p->post_owned->places[parent - 1].current_fact =
        p->entry_owned->places[parent - 1].current_fact;
    CHECK(nl_checked_node_join_validate(f, p->view.match, NULL) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    p->post_owned->places[parent - 1].current_fact = rf;
    puts("poisoned owned joined parent RF: refused");
    NLCheckedFragment *arm = (NLCheckedFragment *)p->view.arms[0].artifact;
    const NLSemanticContext *world = arm->context;
    arm->context = p->view.arms[1].world;
    CHECK(nl_checked_node_join_validate(f, p->view.match, NULL) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    arm->context = world;
    puts("foreign owned arm world: refused");
    NLCheckedNodeView *match = &f->nodes[p->view.match - 1];
    match->normal_frame_unchanged = true;
    CHECK(nl_checked_node_join_validate(f, p->view.match, NULL) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    match->normal_frame_unchanged = false;
    puts("forged unchanged flag: refused");
    CHECK(nl_checked_node_join_validate(f, p->view.match, NULL) == NL_CHECK_OK);
    node_checked_destroy(&n);
    return true;
}
int main(int argc, char **argv)
{
    return argc == 2 && controls(argv[1]) ? 0 : 1;
}
