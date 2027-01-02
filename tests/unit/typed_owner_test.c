#define NEWLANG_TEST_ORDINARY
#include "../../src/semantic_internal.h"
#include "../support/node_checked.h"
#include "../support/owner_call.h"
#include <stdint.h>
#include <stdlib.h>

void *__real_malloc(size_t);
void *__real_realloc(void *, size_t);
NLCheckStatus __real_nl_owner_package_relations(const NLSemanticContext *,
                                                const NLValueId *, NLTypeId,
                                                NLValueId, NLSourceSpan,
                                                NLCheckDiagnostic *);
static bool injecting;
static size_t allocation_index, fail_at;
void *__wrap_malloc(size_t n)
{
    if (injecting && allocation_index++ == fail_at)
        return NULL;
    return __real_malloc(n);
}
void *__wrap_realloc(void *p, size_t n)
{
    if (injecting && allocation_index++ == fail_at)
        return NULL;
    return __real_realloc(p, n);
}
typedef struct {
    size_t trials, grants, calls, ends, releases;
} Counts;
static bool inspect(const NLCheckedFragment *f, Counts *counts)
{
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        if (v->kind == NL_CHECKED_TRY_ALLOCATE_ONE) {
            counts->trials += v->result_count == 0;
            counts->grants += v->allocation_success;
        }
        counts->ends += v->kind == NL_CHECKED_DESTROY;
        counts->releases += v->kind == NL_CHECKED_DEALLOCATE;
        const NLCheckedFragment *body = nl_checked_call_body(f, id);
        const OwnerCall o = owner_call(f, id);
        if (o.present) {
            ++counts->calls;
            const NLSemanticContext *after = nl_checked_context(f);
            CHECK(after->region_count == 2 && after->domain_count == 2);
            CHECK(!after->places[o.root - 1].live &&
                  after->places[o.root - 1].placement.region == 0 &&
                  after->places[o.root - 1].current_value == 0);
            CHECK(!after->regions[o.region - 1].view.live &&
                  !after->domains[o.domain - 1].live);
            for (size_t i = 1; i < 3; ++i)
                CHECK(after->bindings[o.donor[i] - 1].view.availability ==
                          NL_CONSUMED &&
                      after->bindings[o.parameters[i] - 1].view.availability ==
                          NL_CONSUMED &&
                      after->values[o.inputs[i] - 1].carrier ==
                          NL_CARRIER_ENDED);
            size_t ends = 0, frees = 0;
            for (NLCheckedNodeId n = 1; n <= nl_checked_node_count(body); ++n) {
                const NLCheckedNodeView *op = nl_checked_node_view(body, n);
                if (op->kind == NL_CHECKED_DESTROY) {
                    ++ends;
                    CHECK(op->lifetime_place == o.root &&
                          op->lifetime_incarnation == o.incarnation &&
                          op->lifetime_domain == o.domain &&
                          op->backing == o.region);
                    CHECK(after->values[op->results[0].value - 1]
                              .occupancy.region == o.region);
                }
                if (op->kind == NL_CHECKED_ERASE_SLOT)
                    CHECK(after->values[op->results[0].value - 1]
                              .occupancy.region == o.region);
                if (op->kind == NL_CHECKED_DEALLOCATE) {
                    ++frees;
                    const NLCheckedNodeView *a =
                        nl_checked_node_view(body, op->first_argument);
                    const NLCheckedNodeView *raw =
                        nl_checked_node_view(body, a->next_argument);
                    CHECK(a->result_count == 1 && raw->result_count == 1);
                    CHECK(after->values[a->results[0].value - 1]
                              .allocation_region == o.region);
                    CHECK(after->values[raw->results[0].value - 1]
                              .occupancy.region == o.region);
                }
            }
            CHECK(ends == 1 && frees == 1);
        }
        if (body != NULL)
            CHECK(inspect(body, counts));
        if (v->kind == NL_CHECKED_MATCH) {
            const NLCheckedNodeView *trial =
                nl_checked_node_view(f, v->initializer);
            if (trial != NULL && trial->kind == NL_CHECKED_TRY_ALLOCATE_ONE) {
                const NLCheckedFragment *none = nl_checked_match_arm(f, id, 0),
                                        *some = nl_checked_match_arm(f, id, 1);
                Counts no = {0}, yes = {0};
                CHECK(inspect(none, &no) && inspect(some, &yes));
                CHECK(nl_checked_node_view(none, nl_checked_root(none))
                          ->variant == 1);
                CHECK(nl_checked_node_view(some, nl_checked_root(some))
                          ->variant == 2);
                /* The second trial is in the arm that has the first grant. */
                if (nl_checked_context(none)->region_count == 1) {
                    CHECK(no.calls == 0 && no.ends == 1 && no.releases == 1);
                    CHECK(yes.calls == 1 && yes.ends == 2 && yes.releases == 2);
                    CHECK(nl_checked_context(some)->region_count == 2);
                    const NLSemanticContext *worlds[] = {
                        nl_checked_context(none), nl_checked_context(some)};
                    for (size_t w = 0; w < 2; ++w) {
                        for (size_t r = 0; r < worlds[w]->region_count; ++r)
                            CHECK(!worlds[w]->regions[r].view.live);
                        for (size_t d = 0; d < worlds[w]->domain_count; ++d)
                            CHECK(!worlds[w]->domains[d].live);
                    }
                } else {
                    CHECK(no.trials == 0 && no.grants == 0 && no.calls == 0 &&
                          no.ends == 0 && no.releases == 0);
                    CHECK(nl_checked_context(none)->region_count == 0 &&
                          nl_checked_context(none)->domain_count == 0);
                }
            }
            for (size_t a = 0; a < v->item_count; ++a)
                CHECK(inspect(nl_checked_match_arm(f, id, a), counts));
        }
    }
    return true;
}
static bool evidence(const char *path)
{
    TestNode n = {0};
    CHECK(node_checked_load(path, &n)); /* destroys original AST/source */
    Counts counts = {0};
    CHECK(inspect(n.entry, &counts));
    CHECK(counts.trials == 2 && counts.grants == 2 && counts.calls == 1 &&
          counts.ends == 3 && counts.releases == 3);
    node_checked_destroy(&n);
    return true;
}
static bool definition(const char *path)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    NLSemanticContext *c = NULL;
    CHECK(nl_source_load(path, &source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(source, &parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_function_unit(parser, &tree, NULL) == NL_PARSE_OK);
    CHECK(nl_semantic_create(&c) == NL_CHECK_OK);
    ordinary_reading(c, tree);
    const NLSyntaxTree *inputs[] = {tree};
    CHECK(nl_semantic_register_function_unit(c, inputs, 1, NULL) ==
          NL_CHECK_OK);
    nl_syntax_tree_destroy(tree);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    /* Conditional registration produced no concrete grant/world, even though
     * main's separate definition validation checked hypothetical source paths.
     */
    CHECK(c->binding_count == 0 && c->value_count == 0 && c->place_count == 0 &&
          c->region_count == 0 && c->domain_count == 0);
    nl_semantic_destroy(c);
    return true;
}
/* The first package that a real check proves is the baseline. Each mutation
 * breaks one of the facts that the proof stands on. */
static size_t tested;
static bool mutations(const NLSemanticContext *entry, const NLValueId *values,
                      NLTypeId target, NLValueId aggregate)
{
    const NLPlaceId root = entry->values[values[0] - 1].reference.place;
    const NLBackingRegionId region =
        entry->values[values[1] - 1].allocation_region;
    for (size_t mutation = 0; mutation < 11; ++mutation) {
        NLSemanticContext *c = NULL;
        CHECK(nl_sem_clone(entry, &c) == NL_CHECK_OK);
        NLSemanticValueView *p = &c->values[values[0] - 1],
                            *a = &c->values[values[1] - 1],
                            *d = &c->values[values[2] - 1];
        NLCheckStatus expected = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        switch (mutation) {
        case 0:
            expected = NL_CHECK_OK;
            break;
        case 1:
            p->reference.provenance = NL_PROVENANCE_UNKNOWN;
            break;
        case 2:
            p->reference_count = 2;
            break;
        case 3:
            p->dependencies = NL_DEPENDENCIES_UNKNOWN;
            break;
        case 4:
            c->places[root - 1].placement.length -= 1;
            break;
        case 5:
            c->regions[region - 1].view.size += 1;
            break;
        case 6:
            p->reference.incarnation += 1;
            expected = NL_CHECK_SEMANTIC_ERROR;
            break;
        case 7:
            a->allocation_region += 1;
            expected = NL_CHECK_SEMANTIC_ERROR;
            break;
        case 8:
            d->domain += 1;
            expected = NL_CHECK_SEMANTIC_ERROR;
            break;
        case 9:
            c->places[root - 1].live = false;
            expected = NL_CHECK_SEMANTIC_ERROR;
            break;
        case 10:
            c->regions[region - 1].view.ordinary_read = false;
            break;
        }
        NLCheckDiagnostic diagnostic = {0};
        NLSemanticSnapshot before = {0}, after = {0};
        CHECK(nl_semantic_snapshot(c, &before));
        CHECK(__real_nl_owner_package_relations(c, values, target, aggregate,
                                                (NLSourceSpan){0},
                                                &diagnostic) == expected);
        CHECK(nl_semantic_snapshot(c, &after) &&
              memcmp(&before, &after, sizeof(before)) == 0);
        nl_semantic_destroy(c);
        ++tested;
    }
    return true;
}
NLCheckStatus __wrap_nl_owner_package_relations(
    const NLSemanticContext *c, const NLValueId *values, NLTypeId target,
    NLValueId aggregate, NLSourceSpan span, NLCheckDiagnostic *diagnostic)
{
    const NLCheckStatus status = __real_nl_owner_package_relations(
        c, values, target, aggregate, span, diagnostic);
    if (status == NL_CHECK_OK && values[2] && !tested &&
        !mutations(c, values, target, aggregate))
        return NL_CHECK_INTERNAL_ERROR;
    return status;
}
static bool precision(const char *path)
{
    TestNode n = {0};
    CHECK(node_checked_load(path, &n) && tested == 11);
    node_checked_destroy(&n);
    return true;
}
static bool faults(const char *path)
{
    NLSource *source = NULL, *entry = NULL;
    NLParser *parser = NULL, *ep = NULL;
    NLSyntaxTree *tree = NULL, *et = NULL;
    CHECK(nl_source_load(path, &source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(source, &parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_function_unit(parser, &tree, NULL) == NL_PARSE_OK);
    const NLSyntaxTree *inputs[] = {tree};
    bool complete = false;
    for (fail_at = 0; fail_at < 30000; ++fail_at) {
        NLSemanticContext *c = NULL;
        CHECK(nl_semantic_create(&c) == NL_CHECK_OK);
        ordinary_reading(c, tree);
        NLSemanticSnapshot before = {0}, after = {0};
        CHECK(nl_semantic_snapshot(c, &before));
        allocation_index = 0;
        injecting = true;
        NLCheckStatus status =
            nl_semantic_register_function_unit(c, inputs, 1, NULL);
        injecting = false;
        if (status == NL_CHECK_OK) {
            complete = true;
            nl_semantic_destroy(c);
            break;
        }
        CHECK(status == NL_CHECK_OUT_OF_MEMORY);
        CHECK(nl_semantic_snapshot(c, &after) &&
              memcmp(&before, &after, sizeof(before)) == 0);
        CHECK(nl_semantic_register_function_unit(c, inputs, 1, NULL) ==
              NL_CHECK_OK);
        nl_semantic_destroy(c);
    }
    CHECK(complete);
    printf("registration fault points: %zu\n", fail_at);
    NLSemanticContext *c = NULL;
    CHECK(nl_semantic_create(&c) == NL_CHECK_OK);
    ordinary_reading(c, tree);
    CHECK(nl_semantic_register_function_unit(c, inputs, 1, NULL) ==
          NL_CHECK_OK);
    CHECK(nl_source_create("main()", 6, "entry", &entry) == NL_SOURCE_OK);
    CHECK(nl_parser_create(entry, &ep) == NL_PARSE_OK);
    CHECK(nl_parser_parse_expression_fragment(ep, &et, NULL) == NL_PARSE_OK);
    NLSemanticSnapshot before = {0}, after = {0};
    CHECK(nl_semantic_snapshot(c, &before));
    complete = false;
    for (fail_at = 0; fail_at < 30000; ++fail_at) {
        NLCheckedFragment *out = NULL;
        CHECK(nl_semantic_snapshot(c, &before));
        allocation_index = 0;
        injecting = true;
        NLCheckStatus status = nl_semantic_check_expression(c, et, &out, NULL);
        injecting = false;
        if (status == NL_CHECK_OK) {
            complete = true;
            nl_checked_destroy(out);
            break;
        }
        CHECK(status == NL_CHECK_OUT_OF_MEMORY && out == NULL);
        CHECK(nl_semantic_snapshot(c, &after) &&
              memcmp(&before, &after, sizeof(before)) == 0);
        CHECK(nl_semantic_check_expression(c, et, &out, NULL) == NL_CHECK_OK);
        nl_checked_destroy(out);
    }
    CHECK(complete);
    printf("call/branch/snapshot fault points: %zu\n", fail_at);
    nl_syntax_tree_destroy(et);
    nl_parser_destroy(ep);
    nl_source_destroy(entry);
    nl_semantic_destroy(c);
    nl_syntax_tree_destroy(tree);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return true;
}
int main(int argc, char **argv)
{
    if (argc != 3)
        return EXIT_FAILURE;
    const bool ok = strcmp(argv[1], "definition") == 0 ? definition(argv[2])
                    : strcmp(argv[1], "evidence") == 0 ? evidence(argv[2])
                    : strcmp(argv[1], "precision") == 0
                        ? precision(argv[2])
                        : strcmp(argv[1], "faults") == 0 && faults(argv[2]);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
