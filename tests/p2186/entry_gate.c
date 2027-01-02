#define main newlang_driver_main
#include "../../src/main.c"
#undef main

#include <assert.h>

static const char *scenario;
static NLCheckedFragment *entry;
static NLCheckedNodeView *changed;
static NLCheckedNodeView saved;
static bool sealed;

NLCheckStatus __real_nl_semantic_check_expression(NLSemanticContext *,
                                                  const NLSyntaxTree *,
                                                  NLCheckedFragment **,
                                                  NLCheckDiagnostic *);

NLCheckStatus __wrap_nl_semantic_check_expression(NLSemanticContext *context,
                                                  const NLSyntaxTree *syntax,
                                                  NLCheckedFragment **out,
                                                  NLCheckDiagnostic *diagnostic)
{
    const NLCheckStatus status =
        __real_nl_semantic_check_expression(context, syntax, out, diagnostic);
    if (status != NL_CHECK_OK || strcmp(scenario, "valid") == 0)
        return status;

    entry = *out;
    sealed = nl_h_custody_entry_sealed(entry);
    if (strcmp(scenario, "observe") == 0)
        return status;

    assert(nl_h_custody_entry_sealed(entry));
    if (strcmp(scenario, "root") == 0) {
        changed = &entry->nodes[entry->root - 1];
    } else {
        /* the last call or arm that was walked, as deep as it goes */
        assert(strcmp(scenario, "inner") == 0);
        NLCheckedFragment *inner = entry;
        while (inner->body_count || inner->arm_count)
            inner = inner->arm_count
                        ? inner->arms[inner->arm_count - 1].artifact
                        : inner->bodies[inner->body_count - 1];
        assert(inner != entry);
        changed = &inner->nodes[inner->root - 1];
    }
    memcpy(&saved, changed, sizeof(saved));
    changed->span.end_byte++;
    return status;
}

void __real_nl_checked_destroy(NLCheckedFragment *);

void __wrap_nl_checked_destroy(NLCheckedFragment *fragment)
{
    if (changed && fragment == entry) {
        memcpy(changed, &saved, sizeof(saved));
        changed = NULL;
        assert(nl_h_custody_entry_sealed(fragment));
    }
    __real_nl_checked_destroy(fragment);
}

int main(int argc, char **argv)
{
    assert(argc == 3 || argc == 4);
    scenario = argv[1];
    const int status =
        argc == 4 ? emit_c17_to(argv[3], argv[2]) : compile_v0(argv[2], false);
    if (strcmp(scenario, "valid") != 0) {
        assert(entry && !changed);
        fprintf(stderr, "entry sealed: %d\n", sealed);
    }
    return status;
}
