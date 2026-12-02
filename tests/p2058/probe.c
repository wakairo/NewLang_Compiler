/* Observe a genuinely registered main and its owned source-issued worlds. */
#include "h_origin_internal.h"
#include "newlang/array4.h"
#include "node_checked.h"
#include "semantic_internal.h"

#include <stdlib.h>

static bool scalar(const NLSemanticContext *world, NLValueId id,
                   size_t expected)
{
    NLSemanticValueView value;
    return nl_semantic_value_view(world, id, &value) && value.scalar_known &&
           value.scalar_value == expected;
}

static bool check_destination(const TestNode *node, size_t variant,
                              size_t field, size_t old, const size_t post[2])
{
    const NLCheckedNodeId call = nl_checked_root(node->entry);
    const NLCheckedFragment *f = nl_checked_call_body(node->entry, call);
    NLArray4Construction original;
    CHECK(f && nl_checked_array4_view(f, &original) &&
          nl_checked_array4_valid(f, &original) &&
          nl_h_custody_result_world_present(node->entry, call));
    const NLSemanticContext *world = nl_checked_context(f);
    const NLCheckedNodeView *read = nl_checked_node_view(f, f->array4_read);
    NLSemanticValueView copy;
    CHECK(read && read->kind == NL_CHECKED_LINK_READ &&
          read->field.parent == original.root && read->field.index < 4 &&
          read->field.child == original.elements[read->field.index].place &&
          nl_semantic_value_view(f->array4_read_world, read->results[0].value,
                                 &copy) &&
          copy.variant == variant);
    CHECK(variant == 1 ? copy.sum_payload == 0
                       : scalar(f->array4_read_world, copy.sum_payload, 43));
    const NLCheckedNodeView *match = NULL, *change = NULL, *reads[2] = {NULL};
    size_t loans = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        if (v->kind == NL_CHECKED_MATCH) {
            CHECK(!match);
            match = v;
        } else if (v->kind == NL_CHECKED_REPLACE) {
            CHECK(!change);
            change = v;
        } else if (v->kind == NL_CHECKED_FIELD_READ) {
            CHECK(v->field.index < 2 && !reads[v->field.index]);
            reads[v->field.index] = v;
        } else if (v->kind == NL_CHECKED_LOAN_HEADER) {
            NLSemanticScopeView scope;
            CHECK(nl_semantic_scope_view(world, v->loan.scope, &scope) &&
                  !scope.active);
            loans += v->loan.access == NL_ACCESS_WRITE;
        }
    }
    CHECK(match && match->initializer == f->array4_read &&
          match->variant == variant && match->normal_arms == 2 &&
          scalar(world, match->results[0].value, 43));
    CHECK(reads[0] && reads[1] &&
          reads[0]->field.parent == reads[1]->field.parent &&
          reads[0]->field.parent != original.root && loans == (variant == 2));
    for (size_t i = 0; i < 2; ++i)
        CHECK(reads[i]->value_use == NL_VALUE_COPIED &&
              scalar(world, reads[i]->results[0].value, post[i]));

    if (variant == 1) {
        CHECK(!change && !match->field.present);
    } else {
        CHECK(change && match->field.present && change->field.index == field &&
              change->field.child == reads[field]->field.child &&
              change->field.child_post_fact == reads[field]->field.child_fact &&
              change->field.parent_post_fact ==
                  reads[1 - field]->field.parent_fact &&
              change->field.new_value == reads[field]->field.old_value &&
              change->field.old_value == change->results[0].value &&
              scalar(world, change->field.old_value, old) &&
              scalar(world, change->field.new_value, 43));
    }
    return true;
}

static bool rejects_changed_read(TestNode *node)
{
    const NLCheckedFragment *f =
        nl_checked_call_body(node->entry, nl_checked_root(node->entry));
    const NLCheckedNodeView *read = nl_checked_node_view(f, f->array4_read);
    NLSemanticValueView *copy =
        &f->array4_read_world->values[read->results[0].value - 1];
    const size_t variant = copy->variant;
    copy->variant = variant == 1 ? 2 : 1;
    char *c = NULL;
    size_t length = 27;
    const NLCheckStatus status =
        nl_checked_array4_c17(node->entry, &c, &length);
    copy->variant = variant;
    const bool refused =
        status == NL_CHECK_SEMANTIC_UNSUPPORTED && !c && length == 27;
    free(c);
    CHECK(refused);
    c = NULL;
    const NLCheckStatus restored =
        nl_checked_array4_c17(node->entry, &c, &length);
    const bool recovered = restored == NL_CHECK_OK && c && length > 0;
    free(c);
    CHECK(recovered);
    return true;
}

static bool registered_definition(const char *path)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *unit = NULL;
    NLSemanticContext *context = NULL;
    bool ok =
        nl_source_load(path, &source) == NL_SOURCE_OK &&
        nl_parser_create(source, &parser) == NL_PARSE_OK &&
        nl_parser_parse_function_unit(parser, &unit, NULL) == NL_PARSE_OK &&
        nl_semantic_create(&context) == NL_CHECK_OK;
    if (ok) {
        const NLSyntaxTree *inputs[] = {unit};
        ok = nl_semantic_register_function_unit(context, inputs, 1, NULL) ==
             NL_CHECK_OK;
    }
    nl_semantic_destroy(context);
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc == 2)
        return registered_definition(argv[1]) ? 0 : 1;
    if (argc != 7)
        return 2;
    const size_t variant = strtoul(argv[2], NULL, 10);
    const size_t field = strtoul(argv[3], NULL, 10);
    const size_t old = strtoul(argv[4], NULL, 10);
    const size_t post[2] = {strtoul(argv[5], NULL, 10),
                            strtoul(argv[6], NULL, 10)};
    if ((variant != 1 && variant != 2) || field >= 2)
        return 2;
    TestNode node = {0};
    const bool ok = node_checked_load(argv[1], &node) &&
                    check_destination(&node, variant, field, old, post) &&
                    rejects_changed_read(&node);
    node_checked_destroy(&node);
    return ok ? 0 : 1;
}
