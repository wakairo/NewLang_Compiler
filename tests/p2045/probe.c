/* Observe the existing source-owned body after the parser input is gone. */
#include "newlang/array4.h"
#include "node_checked.h"
#include "semantic_internal.h"
#include <stdio.h>
#include <stdlib.h>

static bool observe(const char *source, size_t original, size_t index)
{
    TestNode node = {0};
    CHECK(node_checked_load(source, &node));
    const NLCheckedNodeId entry = nl_checked_root(node.entry);
    const NLCheckedFragment *body = nl_checked_call_body(node.entry, entry);
    const size_t count = nl_checked_array4_count(body);
    CHECK(body && count && count <= 2 && original < count && index < 4);
    NLArray4Construction construction[2];
    for (size_t i = 0; i < count; ++i)
        CHECK(nl_checked_array4_view_at(body, i, &construction[i]) &&
              nl_checked_array4_valid_at(body, i, &construction[i]));
    const NLArray4Construction p = construction[original];
    const NLArray4Element e = p.elements[index];
    const NLCheckedNodeView *read =
        nl_checked_node_view(body, body->array4_read);
    CHECK(read && read->kind == NL_CHECKED_LINK_READ &&
          read->value_use == NL_VALUE_COPIED && read->result_count == 1 &&
          read->field.parent == p.root &&
          read->field.parent_incarnation == p.incarnation &&
          read->field.index == index && read->field.child == e.place &&
          read->field.child_incarnation == e.incarnation &&
          read->field.child_fact == e.fact &&
          read->field.old_value == e.value &&
          read->results[0].value != e.value);
    const NLCheckedNodeView *project =
        nl_checked_node_view(body, read->first_argument);
    CHECK(project && project->kind == NL_CHECKED_FIELD_REF);
    const NLCheckedNodeView *parent =
        nl_checked_node_view(body, project->first_argument);
    CHECK(parent && parent->kind == NL_CHECKED_IDENTIFIER &&
          parent->symbol == project->field.base);
    const NLCheckedNodeView *at =
        nl_checked_node_view(body, parent->next_argument);
    CHECK(at && at->kind == NL_CHECKED_USIZE_LITERAL &&
          at->scalar_result.known && at->scalar_result.value == index);
    NLSemanticValueView before, child, copy;
    NLSemanticScopeView scope;
    const NLSemanticContext *during = body->array4_read_world;
    CHECK(during &&
          nl_semantic_value_view(during, parent->results[0].value, &before) &&
          nl_semantic_value_view(during, project->results[0].value, &child) &&
          nl_semantic_value_view(during, read->results[0].value, &copy));
    CHECK(before.reference.place == p.root &&
          before.reference.incarnation == p.incarnation &&
          child.reference.place == e.place &&
          child.reference.incarnation == e.incarnation &&
          before.reference.scope == child.reference.scope &&
          child.reference.readable && !child.reference.writable &&
          copy.type == p.element_type && copy.variant == 1 &&
          nl_semantic_scope_view(during, child.reference.scope, &scope) &&
          scope.active &&
          nl_semantic_scope_view(nl_checked_context(body),
                                 child.reference.scope, &scope) &&
          !scope.active);
    char *text = NULL;
    size_t length = 0;
    CHECK(nl_checked_array4_c17(node.entry, &text, &length) == NL_CHECK_OK &&
          text && length);
    free(text);
    printf("%zu,%zu,%zu,%zu,%zu\n", p.symbol, index, p.root, e.place,
           e.incarnation);
    node_checked_destroy(&node);
    return true;
}

int main(int argc, char **argv)
{
    if (argc != 4)
        return 2;
    return observe(argv[1], (size_t)strtoul(argv[2], NULL, 10),
                   (size_t)strtoul(argv[3], NULL, 10))
               ? 0
               : 1;
}
