#include "../../src/h_origin_internal.h"
#include "../../src/semantic_internal.h"
#include "../support/node_checked.h"
#include "../support/parts.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

void *__real_malloc(size_t);
void *__real_calloc(size_t, size_t);
void *__real_realloc(void *, size_t);

static bool inject;
static size_t attempts, fail_at;

void *__wrap_malloc(size_t size)
{
    return inject && attempts++ == fail_at ? NULL : __real_malloc(size);
}

void *__wrap_calloc(size_t count, size_t size)
{
    return inject && attempts++ == fail_at ? NULL : __real_calloc(count, size);
}

void *__wrap_realloc(void *old, size_t size)
{
    return inject && attempts++ == fail_at ? NULL : __real_realloc(old, size);
}

static bool observe(const char *path)
{
    TestNode loaded = {0};
    CHECK(node_checked_load(path, &loaded));
    const NLCheckedNodeId root = nl_checked_root(loaded.entry);
    CHECK(nl_h_custody_result_world_present(loaded.entry, root) &&
          nl_h_custody_result_valid(loaded.entry, root));
    const NLCheckedFragment *body = nl_checked_call_body(loaded.entry, root);
    const NLSemanticContext *c = nl_checked_context(body);
    const NLCheckedNodeView *block =
        nl_checked_node_view(body, nl_checked_root(body));
    CHECK(c && block && block->kind == NL_CHECKED_BLOCK);
    for (NLCheckedNodeId id = block->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(body, id);
        CHECK(item);
        const NLCheckedNodeView *init =
            nl_checked_node_view(body, item->initializer);
        CHECK(init && init->result_count == 1);
        NLSemanticValueView actual;
        CHECK(nl_semantic_value_view(c, init->results[0].value, &actual));
        if (init->kind == NL_CHECKED_AGGREGATE) {
            NLSemanticBindingView binding;
            NLSemanticTypeView type;
            CHECK(nl_semantic_binding_view(c, item->symbol, &binding) &&
                  binding.type == actual.type &&
                  binding.value == init->results[0].value &&
                  nl_semantic_type_view(c, binding.type, &type) &&
                  type.is_copy && type.is_discardable && type.layout_known &&
                  type.field_count == 2 && actual.field_count == 2);
            printf("original %zu %zu %zu %zu", binding.type, binding.place,
                   type.size, type.alignment);
            for (size_t field = 0; field < actual.field_count; ++field) {
                NLSemanticValueView value;
                NLAggregateField declared;
                CHECK(nl_semantic_aggregate_field_view(c, binding.type, field,
                                                       &declared) &&
                      nl_semantic_value_view(c, actual.fields[field], &value) &&
                      value.type == declared.type && value.scalar_known);
                printf(" %zu", value.scalar_value);
            }
            putchar('\n');
        } else if (item->kind == NL_CHECKED_AGGREGATE_BINDING) {
            CHECK(init->kind == NL_CHECKED_IDENTIFIER &&
                  init->value_use == NL_VALUE_COPIED &&
                  nl_nominal_instance(c, init->type));
            printf("pattern %zu\n", init->type);
        } else if (init->kind == NL_CHECKED_IDENTIFIER) {
            CHECK(init->value_use == NL_VALUE_COPIED && actual.scalar_known &&
                  (actual.type == nl_semantic_core_type(c, NL_TYPE_U8) ||
                   actual.type == nl_semantic_core_type(c, NL_TYPE_BYTE)));
            printf("copy %s %zu\n",
                   actual.type == nl_semantic_core_type(c, NL_TYPE_BYTE)
                       ? "byte"
                       : "u8",
                   actual.scalar_value);
        }
        id = item->next_item;
    }
    node_checked_destroy(&loaded);
    return true;
}

static bool same_snapshot(NLSemanticSnapshot a, NLSemanticSnapshot b)
{
    return a.types == b.types && a.functions == b.functions &&
           a.bindings == b.bindings && a.values == b.values &&
           a.places == b.places && a.scopes == b.scopes &&
           a.domains == b.domains && a.last_incarnation == b.last_incarnation &&
           a.last_value_fact == b.last_value_fact &&
           a.backing_regions == b.backing_regions &&
           a.raw_intervals == b.raw_intervals && a.occurrences == b.occurrences;
}

static bool fault_pass(const NLSyntaxTree *unit, const NLSyntaxTree *entry,
                       bool registration, size_t stop, size_t *count)
{
    NLSemanticContext *c = NULL;
    CHECK(nl_semantic_create(&c) == NL_CHECK_OK);
    const NLSyntaxTree *inputs[] = {unit};
    NLCheckedFragment *result = NULL;
    if (!registration)
        CHECK(nl_semantic_register_function_unit(c, inputs, 1, NULL) ==
              NL_CHECK_OK);
    const NLNominalFamily *family = c->nominal_family;
    NLSemanticSnapshot before, after;
    CHECK(nl_semantic_snapshot(c, &before));
    attempts = 0;
    fail_at = stop;
    inject = true;
    NLCheckStatus status =
        registration ? nl_semantic_register_function_unit(c, inputs, 1, NULL)
                     : nl_semantic_check_expression(c, entry, &result, NULL);
    inject = false;
    if (count)
        *count = attempts;
    if (stop == SIZE_MAX) {
        CHECK(status == NL_CHECK_OK && (registration || result));
    } else {
        CHECK(status == NL_CHECK_OUT_OF_MEMORY && !result &&
              c->nominal_family == family && nl_semantic_snapshot(c, &after) &&
              same_snapshot(before, after));
        /* Retrying on the same owner also checks that no hidden duplicate,
         * unavailable place or partial CHECK artifact survived. */
        status = registration
                     ? nl_semantic_register_function_unit(c, inputs, 1, NULL)
                     : nl_semantic_check_expression(c, entry, &result, NULL);
        CHECK(status == NL_CHECK_OK && (registration || result));
    }
    nl_checked_destroy(result);
    nl_semantic_destroy(c);
    return true;
}

/* One of `parts` runs takes every parts-th failure point, starting at `part`.
 * Together the runs take each point once. */
static bool rollback(const char *path, size_t part, size_t parts)
{
    NLSource *source = NULL, *entry_source = NULL;
    NLParser *parser = NULL, *entry_parser = NULL;
    NLSyntaxTree *unit = NULL, *entry = NULL;
    CHECK(nl_source_load(path, &source) == NL_SOURCE_OK &&
          nl_parser_create(source, &parser) == NL_PARSE_OK &&
          nl_parser_parse_function_unit(parser, &unit, NULL) == NL_PARSE_OK &&
          nl_source_create("main()", 6, "nominal-test-entry", &entry_source) ==
              NL_SOURCE_OK &&
          nl_parser_create(entry_source, &entry_parser) == NL_PARSE_OK &&
          nl_parser_parse_expression_fragment(entry_parser, &entry, NULL) ==
              NL_PARSE_OK);
    for (int registration = 1; registration >= 0; --registration) {
        size_t count = 0, tested = 0;
        CHECK(fault_pass(unit, entry, registration, SIZE_MAX, &count) && count);
        for (size_t i = part; i < count; i += parts, ++tested)
            CHECK(fault_pass(unit, entry, registration, i, NULL));
        printf("%s OOM rollback %zu of %zu\n",
               registration ? "registration" : "actual CHECK", tested, count);
    }
    nl_syntax_tree_destroy(entry);
    nl_parser_destroy(entry_parser);
    nl_source_destroy(entry_source);
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return true;
}

int main(int argc, char **argv)
{
    size_t part = 0, parts = 1;
    if (!nl_test_part(&part, &parts) ||
        (argc != 3 && (argc != 5 || strcmp(argv[1], "rollback") != 0 ||
                       sscanf(argv[3], "%zu", &part) != 1 ||
                       sscanf(argv[4], "%zu", &parts) != 1 || part >= parts)))
        return 1;
    return (strcmp(argv[1], "observe") == 0 ? observe(argv[2])
                                            : rollback(argv[2], part, parts))
               ? 0
               : 1;
}
