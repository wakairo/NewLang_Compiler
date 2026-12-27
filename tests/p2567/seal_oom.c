/* Fails each allocation of the seals of finished calls, one at a time. The
 * context goes back to its state before the call, and the same call then
 * succeeds. */
#include "../p1463/program.h"

NLCheckStatus __real_nl_h_custody_seal_result(NLCheckedFragment *,
                                              const NLCheckedFragment *,
                                              NLCheckedNodeId,
                                              const NLSemanticContext *);
NLCheckStatus __wrap_nl_h_custody_seal_result(NLCheckedFragment *parent,
                                              const NLCheckedFragment *child,
                                              NLCheckedNodeId call,
                                              const NLSemanticContext *world)
{
    const bool saved = in_seal;
    in_seal = true;
    const NLCheckStatus status =
        __real_nl_h_custody_seal_result(parent, child, call, world);
    in_seal = saved;
    return status;
}

static bool run(const char *path)
{
    Program p = {0};
    CHECK(ready(path, &p));
    NLCopyCallAnchor anchor = {0};
    NLSemanticSnapshot before, after;
    CHECK(nl_copy_state_anchor(p.context, &anchor) == NL_CHECK_OK &&
          nl_semantic_snapshot(p.context, &before));
    size_t failed = 0;
    for (;; ++failed) {
        fault = 4;
        hits = 0;
        seal_left = failed;
        const NLCheckStatus status =
            nl_semantic_check_expression(p.context, p.call, &p.artifact, NULL);
        fault = 0;
        if (!hits) {
            CHECK(status == NL_CHECK_OK);
            break;
        }
        CHECK(status == NL_CHECK_OUT_OF_MEMORY && !p.artifact &&
              nl_copy_state_matches(p.context, &anchor) &&
              nl_semantic_snapshot(p.context, &after) &&
              !memcmp(&before, &after, sizeof(before)));
    }
    printf("seal OOM at each of %zu mallocs\n", failed);
    CHECK(failed && proved(&p) &&
          nl_h_custody_result_world_present(p.artifact,
                                            nl_checked_root(p.artifact)));
    nl_copy_state_destroy(&anchor);
    destroy(&p);
    return true;
}

int main(int argc, char **argv)
{
    return argc == 2 && run(argv[1]) ? 0 : 1;
}
