/* CHECK accepts a release whose recorded evidence is wrong. Both generators of
 * ordinary allocations must refuse to emit C for it (#2476). The record changes
 * before the evidence is sealed, as a mistake of CHECK itself would do. */
#define main newlang_driver_main
#include "../../src/main.c"
#undef main
#include "../support/node_checked.h"

enum {
    FAULTS = 9
};

/* The release of the inner allocation. CHECK itself notices a wrong record of
 * the outer one, because the match on the inner one has to close it. */
static size_t first_start, inner_start; /* CHECK meets it second */
static size_t broken_fault = FAULTS, broken_count;

static void corrupt(const NLSemanticContext *c, NLSemanticValueView *allocation,
                    NLSemanticValueView *storage)
{
    const NLBackingRegionId other = allocation->allocation_region == 1 ? 2 : 1;
    NLBackingRange *range = &storage->occupancy;
    switch (broken_fault) {
    case 0:
        allocation->allocation_region = other;
        break;
    case 1:
        range->region = other;
        break;
    case 2:
        allocation->allocation_region = 0;
        break;
    case 3:
        range->region = 0;
        break;
    case 4:
        allocation->allocation_region = range->region = 0;
        break;
    case 5:
        allocation->allocation_region = range->region = c->region_count + 9;
        break;
    case 6:
        range->start = 1;
        break;
    case 7:
        range->length = 0;
        break;
    default:
        range->length = 2;
        break;
    }
}

NLCheckStatus __real_nl_raw_apply(NLSemanticContext *, const NLRawOperation *,
                                  const NLValueId *, NLCheckedNodeView *,
                                  NLCheckDiagnostic *);
NLCheckStatus __wrap_nl_raw_apply(NLSemanticContext *c,
                                  const NLRawOperation *operation,
                                  const NLValueId *inputs,
                                  NLCheckedNodeView *event,
                                  NLCheckDiagnostic *diagnostic)
{
    const NLCheckStatus status =
        __real_nl_raw_apply(c, operation, inputs, event, diagnostic);
    if (status != NL_CHECK_OK || operation->kind != NL_RAW_DEALLOCATE)
        return status;
    const size_t start = operation->span.start_byte;
    if (!first_start)
        first_start = start;
    else if (!inner_start && start != first_start)
        inner_start = start;
    if (broken_fault < FAULTS && start == inner_start) {
        corrupt(c, &c->values[inputs[0] - 1], &c->values[inputs[1] - 1]);
        ++broken_count;
    }
    return status;
}

/* One bit for each generator that lowers the program. */
static unsigned lowered(const NLCheckedFragment *entry)
{
    static CopyCallPlan plan;
    memset(&plan, 0, sizeof(plan));
    unsigned result =
        copy_call_prepare(&plan, entry, nl_h_custody_entry_evidence(entry),
                          true) == COPY_CALL_READY;
    FILE *output = tmpfile();
    int code = 1;
    if (output &&
        emit_grants(output, entry,
                    nl_checked_call_body(entry, nl_checked_root(entry)),
                    "release-region", &code) &&
        code == 0)
        result |= 2;
    if (output)
        fclose(output);
    return result;
}

static bool expect(const char *path, unsigned generators)
{
    TestNode n = {0};
    CHECK(node_checked_load(path, &n));
    CHECK(nl_h_origin_validate(n.entry) &&
          nl_h_custody_entry_evidence(n.entry) == NL_ENTRY_EVIDENCE_WORLD);
    const unsigned found = lowered(n.entry);
    node_checked_destroy(&n);
    if (found != generators)
        fprintf(stderr, "fault %zu: generators %u, not %u\n", broken_fault,
                found, generators);
    return found == generators;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    bool passed = expect(argv[1], 3) && inner_start != 0;
    for (broken_fault = 0; passed && broken_fault < FAULTS; ++broken_fault) {
        broken_count = 0;
        passed = expect(argv[1], 0) && broken_count != 0;
    }
    if (passed)
        printf("release region: %d wrong records refused by both\n", FAULTS);
    return !passed;
}
