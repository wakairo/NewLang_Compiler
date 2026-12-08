#include "../support/node_checked.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"

#include <stdlib.h>

static bool inject, allocation_pending;
static size_t staged, failures;

void *__real_realloc(void *, size_t);
NLCheckStatus __real_nl_fixed_change(NLSemanticContext *, NLPlaceId, NLValueId,
                                     bool);

void *__wrap_realloc(void *previous, size_t bytes)
{
    if (allocation_pending) {
        allocation_pending = false;
        ++failures;
        return NULL;
    }
    return __real_realloc(previous, bytes);
}

NLCheckStatus __wrap_nl_fixed_change(NLSemanticContext *world, NLPlaceId child,
                                     NLValueId incoming, bool discard)
{
    /* The frozen nested-product input uses Replace in each actual arm.
     * Its sole discarding Change is the private staged continuation join. */
    const bool observe =
        discard && child && child <= world->place_count &&
        nl_ordinary_copy_product_type(world, world->places[child - 1].type);
    if (!observe)
        return __real_nl_fixed_change(world, child, incoming, discard);
    const NLSemanticPlaceView target = world->places[child - 1];
    const NLPlaceId original = target.parent_aggregate;
    if (!original || original > world->place_count)
        return NL_CHECK_INTERNAL_ERROR;
    const NLSemanticPlaceView parent = world->places[original - 1];
    if (parent.fixed_field_count != 2 || target.parent_field_index >= 2)
        return NL_CHECK_INTERNAL_ERROR;
    const NLPlaceId sibling =
        parent.fixed_fields[1 - target.parent_field_index];
    const NLSemanticPlaceView stable = world->places[sibling - 1];
    const NLValueFactId fact_prefix = world->last_value_fact;
    const NLCheckStatus status =
        __real_nl_fixed_change(world, child, incoming, discard);
    if (status != NL_CHECK_OK)
        return status;
    if (nl_fixed_validate(world) != NL_CHECK_OK ||
        world->places[original - 1].incarnation != parent.incarnation ||
        world->places[original - 1].current_fact <= fact_prefix ||
        world->places[child - 1].incarnation != target.incarnation ||
        world->places[child - 1].current_fact <= fact_prefix ||
        !test_place_equal(stable, world->places[sibling - 1]))
        return NL_CHECK_INTERNAL_ERROR;
    for (size_t i = 0; i < target.fixed_field_count; ++i) {
        const NLSemanticPlaceView descendant =
            world->places[target.fixed_fields[i] - 1];
        if (descendant.current_fact <= fact_prefix ||
            world->values[descendant.current_value - 1].scalar_known)
            return NL_CHECK_INTERNAL_ERROR;
    }
    ++staged;
    allocation_pending = inject;
    return status;
}

static const NLCheckedFragment *first_if_body(const TestNode *source,
                                              NLCheckedNodeId *id)
{
    const NLCheckedFragment *entry =
        nl_checked_call_body(source->entry, nl_checked_root(source->entry));
    if (!entry)
        return NULL;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(entry); ++i) {
        const NLCheckedFragment *body = nl_checked_call_body(entry, i);
        for (NLCheckedNodeId node = 1; node <= nl_checked_node_count(body);
             ++node)
            if (nl_checked_node_view(body, node)->kind == NL_CHECKED_IF) {
                *id = node;
                return body;
            }
    }
    return NULL;
}

static bool distinct_edges(const char *path)
{
    TestNode a = {0}, b = {0};
    CHECK(node_checked_load(path, &a) && node_checked_load(path, &b));
    NLCheckedNodeId id = 0, other_id = 0;
    const NLCheckedFragment *body = first_if_body(&a, &id);
    const NLCheckedFragment *other = first_if_body(&b, &other_id);
    CHECK(body && other);
    const NLCheckedFragment *left = nl_checked_if_arm(body, id, 0);
    const NLCheckedFragment *right = nl_checked_if_arm(body, id, 1);
    const NLCheckedFragment *foreign = nl_checked_if_arm(other, other_id, 0);
    CHECK(left && right && foreign);
    const NLCheckedResult result =
        nl_checked_node_view(left, left->root)->results[0];
    const NLCheckedResult alternate =
        nl_checked_node_view(right, right->root)->results[0];
    const NLCheckedResult independent =
        nl_checked_node_view(foreign, foreign->root)->results[0];
    NLSemanticValueView first, second, third;
    CHECK(nl_semantic_value_view(left->context, result.value, &first));
    CHECK(nl_semantic_value_view(right->context, alternate.value, &second));
    CHECK(nl_semantic_value_view(foreign->context, independent.value, &third));
    CHECK(first.scalar_known && second.scalar_known && third.scalar_known &&
          first.scalar_value == 16 && second.scalar_value == 16 &&
          third.scalar_value == 16 && result.value == independent.value);
    CHECK(
        nl_h_custody_normal_if_edge(body, id, 0, left, left->context, result));
    CHECK(nl_h_custody_normal_if_edge(body, id, 1, right, right->context,
                                      alternate));
    CHECK(nl_h_custody_normal_if_edge(other, other_id, 0, foreign,
                                      foreign->context, independent));
    CHECK(!nl_h_custody_normal_if_edge(body, id, 0, left, right->context,
                                       result));
    CHECK(!nl_h_custody_normal_if_edge(body, id, 0, left, foreign->context,
                                       result));
    CHECK(!nl_h_custody_normal_if_edge(body, id, 0, foreign, foreign->context,
                                       independent));
    node_checked_destroy(&b);
    node_checked_destroy(&a);
    return true;
}

static bool staged_rollback(const char *path)
{
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *unit = NULL;
    NLSemanticContext *world = NULL;
    CHECK(nl_source_load(path, &source) == NL_SOURCE_OK);
    CHECK(nl_parser_create(source, &parser) == NL_PARSE_OK);
    CHECK(nl_parser_parse_function_unit(parser, &unit, NULL) == NL_PARSE_OK);
    CHECK(nl_semantic_create(&world) == NL_CHECK_OK);
    const NLSyntaxTree *inputs[] = {unit};
    CHECK(nl_semantic_register_function_unit(world, inputs, 1, NULL) ==
          NL_CHECK_OK);
    NLSymbolId branch;
    CHECK(nl_semantic_seed_value(world, "branch",
                                 nl_semantic_core_type(world, NL_TYPE_BOOL),
                                 NL_DEPENDENCY_FREE, &branch) == NL_CHECK_OK);
    TestState before;
    CHECK(test_state(world, &before));
    TestChecked result = {0};
    staged = 0;
    inject = true;
    CHECK(test_run(world, "both_paths(branch)", TEST_SOURCE,
                   NL_CHECK_OUT_OF_MEMORY, NULL, &result));
    CHECK(staged == 1 && failures == 1 && !allocation_pending &&
          !result.artifact && test_unchanged(world, &before));
    test_checked_destroy(&result);
    inject = false;
    CHECK(test_run(world, "both_paths(branch)", TEST_SOURCE, NL_CHECK_OK, NULL,
                   &result));
    CHECK(staged == 2 && failures == 1 &&
          nl_h_custody_validate(result.artifact));
    test_checked_destroy(&result);
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    nl_semantic_destroy(world);
    return true;
}

static bool no_normal_edge(const char *path)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source));
    NLCheckedNodeId id = 0;
    const NLCheckedFragment *body = first_if_body(&source, &id);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    CHECK(choice && choice->terminates && !choice->normal_arms &&
          !choice->result_count && !choice->type && !choice->returned.value);
    const NLControlExits *exits = nl_checked_control_exits(body);
    CHECK(nl_control_exits_count(exits) == 2 &&
          nl_control_exits_only_return(exits, body->function_target));
    const size_t expected[] = {127, 179};
    for (size_t i = 0; i < 2; ++i) {
        const NLControlExitView *exit = nl_control_exit_view(exits, i);
        const NLSemanticContext *post =
            nl_control_state_context((NLControlState *)exit->state);
        NLSemanticValueView package, current;
        CHECK(nl_semantic_value_view(post, exit->values[0].value, &package) &&
              package.field_count == 3 &&
              nl_ordinary_copy_loose_product(post, exit->values[0].type,
                                             exit->values[0].value));
        CHECK(nl_semantic_value_view(post, package.fields[1], &current) &&
              current.scalar_known && current.scalar_value == expected[i]);
    }
    node_checked_destroy(&source);
    return true;
}

typedef struct {
    const char *name;
    size_t original[2];
} Original;

typedef struct {
    size_t root, index, incoming;
} Change;

typedef struct {
    Original originals[2];
    Change changes[2];
} DistinctChanges;

typedef struct {
    NLPlaceId id;
    NLSemanticPlaceView root, fields[2];
} OriginalState;

static bool scalar_is(const NLSemanticContext *world, NLValueId id, size_t want)
{
    NLSemanticValueView value;
    return nl_semantic_value_view(world, id, &value) && value.scalar_known &&
           value.scalar_value == want &&
           value.dependencies == NL_DEPENDENCY_FREE;
}

static bool observe_changes(const NLCheckedFragment *body, NLCheckedNodeId id,
                            size_t a, const DistinctChanges *example,
                            OriginalState states[2], NLCheckedField *field)
{
    const NLCheckedFragment *arm = nl_checked_if_arm(body, id, a);
    const NLSemanticContext *world = nl_checked_context(arm);
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    CHECK(root && world && !root->terminates && root->result_count == 1);
    const NLCheckedResult result = root->results[0];
    CHECK(nl_h_custody_normal_if_edge(body, id, a, arm, world, result));
    CHECK(nl_fixed_validate(world) == NL_CHECK_OK);
    size_t changes = 0, closed = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(arm); ++i) {
        const NLCheckedNodeView *node = nl_checked_node_view(arm, i);
        if (node->kind == NL_CHECKED_REPLACE) {
            *field = node->field;
            ++changes;
        } else if (node->kind == NL_CHECKED_LOAN_HEADER && node->loan.scope) {
            NLSemanticScopeView scope;
            CHECK(node->loan.body_nonescape_proved &&
                  nl_semantic_scope_view(world, node->loan.scope, &scope) &&
                  !scope.active);
            ++closed;
        }
    }
    const Change change = example->changes[a];
    CHECK(changes == 1 && closed == 1 && field->present &&
          field->dependency_compatible && field->index == change.index);
    CHECK(scalar_is(world, result.value,
                    example->originals[change.root].original[change.index]));
    CHECK(scalar_is(world, field->new_value, change.incoming));

    for (size_t n = 0; n < 2 && example->originals[n].name; ++n) {
        const Original *original = &example->originals[n];
        OriginalState *state = &states[n];
        NLSemanticBindingView binding;
        CHECK(nl_semantic_binding_view(
            world, nl_semantic_find_binding(world, original->name), &binding));
        state->id = binding.place;
        CHECK(nl_semantic_place_view(world, state->id, &state->root) &&
              state->root.live && state->root.fixed_field_count == 2 &&
              state->root.current_value == binding.value);
        for (size_t i = 0; i < 2; ++i) {
            NLSemanticPlaceView *member = &state->fields[i];
            CHECK(nl_semantic_place_view(world, state->root.fixed_fields[i],
                                         member));
            const bool installed = n == change.root && i == change.index;
            CHECK(
                scalar_is(world, member->current_value,
                          installed ? change.incoming : original->original[i]));
            if (installed) {
                CHECK(state->id == field->parent &&
                      state->root.incarnation == field->parent_incarnation &&
                      state->root.current_fact == field->parent_post_fact &&
                      field->parent_post_fact != field->parent_fact &&
                      state->root.fixed_fields[i] == field->child &&
                      member->incarnation == field->child_incarnation &&
                      member->current_fact == field->child_post_fact &&
                      field->child_post_fact != field->child_fact &&
                      member->current_value == field->new_value);
            }
        }
    }
    return true;
}

static bool different_changes(const char *path, const DistinctChanges *example)
{
    TestNode node = {0};
    CHECK(node_checked_load(path, &node));
    const NLCheckedFragment *body =
        nl_checked_call_body(node.entry, nl_checked_root(node.entry));
    NLCheckedNodeId id = 1;
    while (id <= nl_checked_node_count(body) &&
           nl_checked_node_view(body, id)->kind != NL_CHECKED_IF)
        ++id;
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    CHECK(choice && choice->normal_arms == 2 && choice->result_count == 1);
    OriginalState edges[2][2] = {0};
    NLCheckedField fields[2] = {0};
    for (size_t a = 0; a < 2; ++a)
        CHECK(observe_changes(body, id, a, example, edges[a], &fields[a]));
    CHECK(fields[0].child != fields[1].child);
    for (size_t a = 0; a < 2; ++a) {
        size_t original = example->changes[a].root;
        size_t index = example->changes[a].index;
        const OriginalState taken = edges[a][original],
                            untouched = edges[1 - a][original];
        CHECK(taken.id == untouched.id &&
              taken.root.incarnation == untouched.root.incarnation &&
              nl_fixed_frame_same(taken.root, untouched.root));
        CHECK(untouched.fields[index].current_fact == fields[a].child_fact &&
              untouched.fields[index].current_value == fields[a].old_value);
        if (original != example->changes[1 - a].root)
            CHECK(untouched.root.current_fact == fields[a].parent_fact &&
                  test_place_equal(taken.fields[1 - index],
                                   untouched.fields[1 - index]));
    }
    const NLSemanticContext *joined = nl_checked_context(body);
    NLSemanticValueView package;
    CHECK(nl_semantic_value_view(joined, choice->results[0].value, &package) &&
          package.dependencies == NL_DEPENDENCY_FREE && !package.scalar_known);
    size_t affected_reads = 0;
    for (NLCheckedNodeId i = id + 1; i <= nl_checked_node_count(body); ++i) {
        const NLCheckedNodeView *read = nl_checked_node_view(body, i);
        if (read->kind != NL_CHECKED_FIELD_READ ||
            read->span.start_byte < choice->span.end_byte)
            continue;
        for (size_t n = 0; n < 2 && example->originals[n].name; ++n) {
            if (read->field.parent != edges[0][n].id)
                continue;
            CHECK(read->field.index < 2 && read->result_count == 1);
            bool differs = read->field.child == fields[0].child ||
                           read->field.child == fields[1].child;
            if (differs) {
                CHECK(nl_semantic_value_view(joined, read->results[0].value,
                                             &package) &&
                      !package.scalar_known &&
                      package.dependencies == NL_DEPENDENCY_FREE);
                ++affected_reads;
            } else {
                CHECK(scalar_is(
                    joined, read->results[0].value,
                    example->originals[n].original[read->field.index]));
            }
        }
    }
    CHECK(affected_reads);
    printf("actual edge package, distinct current fields and preserved facts: "
           "%s\n",
           path);
    node_checked_destroy(&node);
    return true;
}

int main(int argc, char **argv)
{
    static const DistinctChanges cases[] = {
        {{{"settings", {42, 111}}, {"other", {39, 88}}},
         {{0, 1, 205}, {1, 1, 17}}},
        {{{"settings", {42, 111}}, {0}}, {{0, 1, 205}, {0, 0, 17}}},
        {{{"original", {66, 192}}, {0}}, {{0, 0, 137}, {0, 1, 23}}},
        {{{"primary", {155, 129}}, {"secondary", {211, 47}}},
         {{1, 0, 47}, {0, 1, 83}}},
    };
    if (argc != 8 || !distinct_edges(argv[1]) || !staged_rollback(argv[2]) ||
        !no_normal_edge(argv[3]))
        return EXIT_FAILURE;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        if (!different_changes(argv[i + 4], &cases[i]))
            return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
