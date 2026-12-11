/* Independent public-API allocation/rollback probe.
 * Reuses the permitted, immutable R8 apparatus, not producer tests.
 * GNU ld --wrap reaches direct malloc/calloc/realloc references in linked
 * objects; it is supplementary, not the project's undisclosed failpoint.
 */
#define main r8_retained_main
#include "../r-trial8-check-if/observe.c"
#undef main

#include <errno.h>
#include <stdint.h>

static size_t fault_index, allocation_calls;
static bool armed, fault_hit;

void *__real_malloc(size_t size);
void *__real_calloc(size_t count, size_t size);
void *__real_realloc(void *ptr, size_t size);

static bool fail_here(void)
{
    if (!armed) {
        return false;
    }
    ++allocation_calls;
    if (fault_index != 0 && allocation_calls == fault_index) {
        fault_hit = true;
        errno = ENOMEM;
        return true;
    }
    return false;
}

void *__wrap_malloc(size_t size)
{
    return fail_here() ? NULL : __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size)
{
    return fail_here() ? NULL : __real_calloc(count, size);
}

void *__wrap_realloc(void *ptr, size_t size)
{
    return fail_here() ? NULL : __real_realloc(ptr, size);
}

static void start_fault(size_t index)
{
    fault_index = index;
    allocation_calls = 0;
    fault_hit = false;
    armed = true;
}

static void stop_fault(NLCheckStatus status)
{
    armed = false;
    printf("R2178 count=%zu hit=%d status=%d\n", allocation_calls,
           (int)fault_hit, (int)status);
}

static NLSyntaxTree *prepare_unit(Session *session, const char *file)
{
    REQUIRE(nl_semantic_create(&session->world) == NL_CHECK_OK);
    REQUIRE(nl_source_load(file, &session->source) == NL_SOURCE_OK);
    NLSyntaxTree *tree = parse(session->source, true);
    NLTypeId type = nl_semantic_core_type(session->world, NL_TYPE_USIZE);
    NLSemanticTypeView view;
    REQUIRE(nl_semantic_type_view(session->world, type, &view));
    if (!view.layout_known) {
        REQUIRE(nl_semantic_set_layout(session->world, type, sizeof(size_t),
                                      _Alignof(size_t)) == NL_CHECK_OK);
    } else {
        REQUIRE(view.size == sizeof(size_t));
        REQUIRE(view.alignment == _Alignof(size_t));
    }
    return tree;
}

static void seed_branch(Session *session)
{
    NLTypeId type = nl_semantic_core_type(session->world, NL_TYPE_BOOL);
    NLSymbolId branch;
    REQUIRE(nl_semantic_seed_value(session->world, "branch", type,
                                   NL_DEPENDENCY_FREE, &branch) == NL_CHECK_OK);
}

static void register_probe(const char *file, size_t index)
{
    Session session = {0};
    NLSyntaxTree *tree = prepare_unit(&session, file);
    const NLSyntaxTree *inputs[] = {tree};
    NLSemanticSnapshot before, after;
    REQUIRE(nl_semantic_snapshot(session.world, &before));
    NLFunctionUnitDiagnostic diagnostic = {0};

    start_fault(index);
    NLCheckStatus status = nl_semantic_register_function_unit(
        session.world, inputs, 1, &diagnostic);
    stop_fault(status);
    if (status != NL_CHECK_OK) {
        REQUIRE(fault_hit);
        REQUIRE(nl_semantic_snapshot(session.world, &after));
        REQUIRE(unchanged(before, after));
        /* Same world, same parsed unit, fault disabled: retry must work. */
        NLFunctionUnitDiagnostic retry = {0};
        REQUIRE(nl_semantic_register_function_unit(session.world, inputs, 1,
                                                    &retry) == NL_CHECK_OK);
        puts("R2178 rejected-and-rollback-and-retry");
    } else if (fault_hit) {
        puts("R2178 allocation-hit-recovered");
    }
    nl_syntax_tree_destroy(tree);
    seed_branch(&session);
    call_source(&session, "r9witness(branch)", false);
    REQUIRE(session.artifact);
    release(session);
}

static void fragment_probe(const char *file, size_t index)
{
    Session session = {0};
    NLSyntaxTree *unit = prepare_unit(&session, file);
    const NLSyntaxTree *inputs[] = {unit};
    NLFunctionUnitDiagnostic registration = {0};
    REQUIRE(nl_semantic_register_function_unit(session.world, inputs, 1,
                                                &registration) == NL_CHECK_OK);
    nl_syntax_tree_destroy(unit);
    seed_branch(&session);
    const char *call = "r9witness(branch)";
    REQUIRE(nl_source_create(call, strlen(call), "R2178 fragment",
                             &session.expression) == NL_SOURCE_OK);
    NLSyntaxTree *tree = parse(session.expression, false);
    NLSemanticSnapshot before, after;
    REQUIRE(nl_semantic_snapshot(session.world, &before));
    NLCheckDiagnostic diagnostic = {0};
    start_fault(index);
    NLCheckStatus status = nl_semantic_check_source_fragment(
        session.world, tree, &session.artifact, &diagnostic);
    stop_fault(status);
    if (status != NL_CHECK_OK) {
        REQUIRE(fault_hit);
        REQUIRE(!session.artifact);
        REQUIRE(nl_semantic_snapshot(session.world, &after));
        REQUIRE(unchanged(before, after));
        NLCheckDiagnostic retry = {0};
        REQUIRE(nl_semantic_check_source_fragment(
                    session.world, tree, &session.artifact, &retry) == NL_CHECK_OK);
        puts("R2178 rejected-and-rollback-and-retry");
    } else if (fault_hit) {
        puts("R2178 allocation-hit-recovered");
    }
    REQUIRE(session.artifact);
    nl_syntax_tree_destroy(tree);
    release(session);
}

int main(int argc, char **argv)
{
    REQUIRE(argc == 4);
    char *end = NULL;
    errno = 0;
    unsigned long long n = strtoull(argv[3], &end, 10);
    REQUIRE(!errno && end != argv[3] && *end == '\0');
    size_t index = (size_t)n;
    REQUIRE((unsigned long long)index == n);
    if (strcmp(argv[2], "register") == 0) {
        register_probe(argv[1], index);
    } else if (strcmp(argv[2], "fragment") == 0) {
        fragment_probe(argv[1], index);
    } else {
        REQUIRE(false);
    }
    return EXIT_SUCCESS;
}
