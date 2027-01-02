#include "../../src/h_origin_internal.h"
#include "../support/node_checked.h"

static bool print_package(const NLSemanticContext *c, NLTypeId type,
                          NLValueId id, size_t depth)
{
    NLSemanticValueView value;
    CHECK(depth < NL_SEMANTIC_MAX_DEPTH &&
          nl_semantic_value_view(c, id, &value) && value.type == type);
    if (value.field_count) {
        printf(" (");
        for (size_t i = 0; i < value.field_count; ++i) {
            NLAggregateField field;
            CHECK(nl_semantic_aggregate_field_view(c, type, i, &field) &&
                  print_package(c, field.type, value.fields[i], depth + 1));
        }
        printf(" )");
    } else if (type == nl_semantic_unit_type(c)) {
        CHECK(!value.scalar_known && !value.scalar_value);
        printf(" unit");
    } else if (value.scalar_known) {
        printf(" %zu", value.scalar_value);
    } else {
        printf(" unknown");
    }
    return true;
}

static bool observe(const NLCheckedFragment *f, NLTypeId *record_type)
{
    const NLSemanticContext *c = nl_checked_context(f);
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        const NLCheckedFragment *body = nl_checked_call_body(f, id);
        if (body) {
            CHECK(nl_checked_context(body) == c && n->body_backed);
            const NLCheckedNodeView *root =
                nl_checked_node_view(body, nl_checked_root(body));
            CHECK(root && root->kind == NL_CHECKED_BLOCK);
            for (NLCheckedNodeId a = n->first_argument; a;) {
                const NLCheckedNodeView *arg = nl_checked_node_view(f, a);
                CHECK(arg && arg->result_count == 1 &&
                      arg->type == arg->parameter_type);
                a = arg->next_argument;
            }
            if (n->result_count) {
                const NLCheckedResult actual =
                    root->terminates ? root->returned : root->results[0];
                NLSemanticValueView product;
                CHECK(n->result_count == 1 && actual.type == n->type &&
                      actual.value == n->results[0].value &&
                      nl_semantic_value_view(c, actual.value, &product));
                if (product.field_count) {
                    *record_type = actual.type;
                    printf("product");
                    for (size_t i = 0; i < product.field_count; ++i) {
                        NLAggregateField field;
                        CHECK(
                            nl_semantic_aggregate_field_view(c, actual.type, i,
                                                             &field) &&
                            print_package(c, field.type, product.fields[i], 0));
                    }
                    puts("");
                }
            }
            CHECK(observe(body, record_type));
        }
        if (n->kind == NL_CHECKED_LOAN_HEADER && n->field.present) {
            NLSemanticScopeView scope;
            CHECK(nl_semantic_scope_view(c, n->loan.scope, &scope) &&
                  !scope.active && n->loan.body_nonescape_proved &&
                  n->loan.place == n->field.child);
        }
        if (n->kind == NL_CHECKED_REPLACE) {
            const NLCheckedField *e = &n->field;
            NLSemanticValueView old, next;
            CHECK(e->present && n->result_count == 1 &&
                  e->old_value == n->results[0].value &&
                  e->access == NL_ACCESS_WRITE && e->parent != e->child &&
                  e->child_fact != e->child_post_fact &&
                  e->parent_fact != e->parent_post_fact &&
                  nl_semantic_value_view(c, e->old_value, &old) &&
                  nl_semantic_value_view(c, e->new_value, &next) &&
                  old.type == next.type);
            printf("change %zu", e->index);
            CHECK(print_package(c, old.type, e->old_value, 0) &&
                  print_package(c, next.type, e->new_value, 0));
            puts("");
        }
    }
    return true;
}

static bool opaque_stays_refused(NLSemanticContext *c, NLTypeId type)
{
    if (!type)
        return true;
    NLSemanticSnapshot before, after;
    CHECK(nl_semantic_snapshot(c, &before) &&
          nl_semantic_register_function(c, "opaque", NULL, 0, type, false,
                                        false) ==
              NL_CHECK_SEMANTIC_UNSUPPORTED &&
          nl_semantic_snapshot(c, &after) &&
          before.functions == after.functions &&
          before.bindings == after.bindings && before.values == after.values &&
          before.places == after.places);
    return true;
}

int main(int argc, char **argv)
{
    TestNode n = {0};
    NLTypeId record_type = 0;
    const bool ok = argc == 2 && node_checked_load(argv[1], &n) &&
                    observe(n.entry, &record_type) &&
                    opaque_stays_refused(n.context, record_type);
    if (ok)
        printf("sealed %d\n", nl_h_custody_entry_sealed(n.entry));
    node_checked_destroy(&n);
    return ok ? 0 : 1;
}
