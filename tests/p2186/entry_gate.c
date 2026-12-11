#define main newlang_driver_main
#include "../../src/main.c"
#undef main

#include <assert.h>

static const char *scenario;
static NLCheckedFragment *entry;
static NLCheckedNodeView *changed;
static NLCheckedNodeView saved;
static size_t quantity_plans, quantity_probes;
static bool world;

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
    world = nl_h_custody_entry_evidence(entry) == NL_ENTRY_EVIDENCE_WORLD;
    if (strcmp(scenario, "observe") == 0)
        return status;

    assert(nl_h_custody_result_world_present(entry, entry->root));
    assert(nl_h_custody_result_valid(entry, entry->root));
    if (strcmp(scenario, "root") == 0) {
        changed = &entry->nodes[entry->root - 1];
    } else {
        assert(strcmp(scenario, "arm") == 0);
        NLCheckedFragment *body = entry->bodies[0];
        assert(body->arm_count);
        NLCheckedFragment *arm = body->arms[0].artifact;
        changed = &arm->nodes[arm->root - 1];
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
        assert(nl_h_custody_entry_evidence(fragment) ==
               NL_ENTRY_EVIDENCE_WORLD);
    }
    __real_nl_checked_destroy(fragment);
}

bool __real_nl_quantity_usize_body_at(const NLCheckedFragment *,
                                      const NLSemanticContext *, size_t, bool,
                                      NLDivisionUsizePlan *);
bool __wrap_nl_quantity_usize_body_at(const NLCheckedFragment *fragment,
                                      const NLSemanticContext *context,
                                      size_t function, bool actual_entry,
                                      NLDivisionUsizePlan *plan)
{
    quantity_plans += actual_entry;
    return __real_nl_quantity_usize_body_at(fragment, context, function,
                                            actual_entry, plan);
}

#define COUNT_QUANTITY_EMITTER(name)                                           \
    NLCheckStatus __real_##name(const NLCheckedFragment *, char **, size_t *); \
    NLCheckStatus __wrap_##name(const NLCheckedFragment *fragment, char **out, \
                                size_t *length)                                \
    {                                                                          \
        ++quantity_probes;                                                     \
        return __real_##name(fragment, out, length);                           \
    }

COUNT_QUANTITY_EMITTER(nl_division_usize_c17)
COUNT_QUANTITY_EMITTER(nl_remainder_usize_c17)
COUNT_QUANTITY_EMITTER(nl_quantity_usize_c17)

int main(int argc, char **argv)
{
    assert(argc == 3 || argc == 4);
    scenario = argv[1];
    const int status = argc == 4 ? emit_c17_to(argv[3], argv[2])
                                 : compile_v0(argv[2], false, NULL);
    if (strcmp(scenario, "valid") != 0) {
        assert(entry && !changed);
        fprintf(stderr, "entry world: %d\n", world);
        fprintf(stderr, "quantity entry plans after CHECK: %zu\n",
                quantity_plans);
        fprintf(stderr, "quantity probes after CHECK: %zu\n", quantity_probes);
    }
    return status;
}
