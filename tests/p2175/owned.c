#include "../support/node_checked.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "newlang/if_field.h"

#include <stdlib.h>

static bool inject, allocation_pending;
static size_t staged, failures;

static bool scalar_is(const NLSemanticContext *, NLValueId, size_t);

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

static bool all_return_caller_change(const char *path)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    NLCheckedNodeId id = 0;
    const NLCheckedFragment *body = first_if_body(&source, &id);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    NLIfFieldView proof;
    CHECK(body && choice && choice->normal_arms == 0 && choice->terminates &&
          !choice->result_count && choice->returned.value);
    CHECK(nl_checked_if_field_view(body, id, &proof));
    CHECK(nl_checked_if_field_validate(body, id, &proof) == NL_CHECK_OK);
    CHECK(proof.conditional == id &&
          proof.result.type == choice->returned.type &&
          proof.result.value == choice->returned.value && proof.entry &&
          proof.post && proof.root && proof.child && proof.sibling &&
          proof.base && proof.index < 2);

    NLSemanticPlaceView entry_root, entry_child, entry_sibling;
    NLSemanticPlaceView post_root, post_child, post_sibling;
    NLSemanticValueView joined;
    CHECK(
        nl_semantic_place_view(proof.entry, proof.root, &entry_root) &&
        nl_semantic_place_view(proof.entry, proof.child, &entry_child) &&
        nl_semantic_place_view(proof.entry, proof.sibling, &entry_sibling) &&
        nl_semantic_place_view(proof.post, proof.root, &post_root) &&
        nl_semantic_place_view(proof.post, proof.child, &post_child) &&
        nl_semantic_place_view(proof.post, proof.sibling, &post_sibling) &&
        entry_root.fixed_field_count == 2 &&
        entry_root.fixed_fields[proof.index] == proof.child &&
        entry_root.fixed_fields[1 - proof.index] == proof.sibling &&
        entry_root.incarnation == post_root.incarnation &&
        entry_child.incarnation == post_child.incarnation &&
        scalar_is(proof.entry, entry_child.current_value, 12) &&
        scalar_is(proof.entry, entry_sibling.current_value, 95) &&
        !test_place_equal(entry_root, post_root) &&
        !test_place_equal(entry_child, post_child) &&
        test_place_equal(entry_sibling, post_sibling) &&
        nl_semantic_value_view(proof.post, post_child.current_value, &joined) &&
        !joined.scalar_known && joined.dependencies == NL_DEPENDENCY_FREE &&
        nl_semantic_value_view(proof.post, proof.result.value, &joined) &&
        !joined.scalar_known && joined.dependencies == NL_DEPENDENCY_FREE);

    const size_t incoming[] = {79, 88};
    for (size_t arm = 0; arm < 2; ++arm) {
        const NLCheckedFragment *edge = nl_checked_if_arm(body, id, arm);
        const NLCheckedNodeView *root =
            nl_checked_node_view(edge, nl_checked_root(edge));
        const NLControlExitView *exit =
            nl_control_exit_view(nl_checked_control_exits(edge), 0);
        NLIfFieldEvent event;
        CHECK(edge && root && root->terminates && !root->result_count &&
              root->returned.value &&
              nl_control_exits_count(nl_checked_control_exits(edge)) == 1 &&
              exit && exit->count == 1 &&
              exit->values[0].type == root->returned.type &&
              exit->values[0].value == root->returned.value &&
              scalar_is(nl_checked_context(edge), root->returned.value, 12));
        CHECK(proof.arms[arm].event_count == 1 &&
              proof.arms[arm].change_count == 1 &&
              nl_checked_if_field_event(body, id, arm, 0, &event) &&
              nl_checked_if_field_event_validate(body, id, arm, 0, &event) ==
                  NL_CHECK_OK);
        CHECK(event.change && event.before && event.after &&
              event.field.parent == proof.root &&
              event.field.child == proof.child &&
              event.field.index == proof.index &&
              scalar_is(event.before, event.result, 12) &&
              scalar_is(event.before, event.incoming, incoming[arm]));
        NLSemanticPlaceView before_child, after_child, before_sibling,
            after_sibling;
        CHECK(
            nl_semantic_place_view(event.before, proof.child, &before_child) &&
            nl_semantic_place_view(event.after, proof.child, &after_child) &&
            nl_semantic_place_view(event.before, proof.sibling,
                                   &before_sibling) &&
            nl_semantic_place_view(event.after, proof.sibling,
                                   &after_sibling) &&
            scalar_is(event.before, before_child.current_value, 12) &&
            scalar_is(event.after, after_child.current_value, incoming[arm]) &&
            test_place_equal(before_sibling, after_sibling));

        NLIfFieldEvent forged = event;
        forged.incoming = event.result;
        CHECK(nl_checked_if_field_event_validate(body, id, arm, 0, &forged) ==
              NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    }
    NLIfFieldView forged = proof;
    forged.sibling = proof.child;
    CHECK(nl_checked_if_field_validate(body, id, &forged) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);

    const NLCheckedFragment *main =
        nl_checked_call_body(source.entry, nl_checked_root(source.entry));
    size_t checked_calls = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main);
         ++call) {
        const NLCheckedFragment *called = nl_checked_call_body(main, call);
        if (!called)
            continue;
        NLCheckedNodeId conditional = 1;
        while (conditional <= nl_checked_node_count(called) &&
               nl_checked_node_view(called, conditional)->kind != NL_CHECKED_IF)
            ++conditional;
        if (conditional > nl_checked_node_count(called))
            continue;
        NLIfFieldView actual;
        CHECK(nl_checked_if_field_view(called, conditional, &actual) &&
              nl_checked_if_field_validate(called, conditional, &actual) ==
                  NL_CHECK_OK);
        ++checked_calls;
    }
    CHECK(checked_calls == 2);
    node_checked_destroy(&source);
    return true;
}

static bool all_return_disjoint_roots(const char *path)
{
    TestNode source = {0}, foreign_source = {0};
    CHECK(node_checked_load(path, &source) &&
          node_checked_load(path, &foreign_source) &&
          nl_h_custody_validate(source.entry));
    NLCheckedNodeId id = 0, foreign_id = 0;
    const NLCheckedFragment *body = first_if_body(&source, &id);
    const NLCheckedFragment *foreign_body =
        first_if_body(&foreign_source, &foreign_id);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    NLIfFieldView proof, foreign_proof;
    CHECK(body && foreign_body && choice && !choice->normal_arms &&
          choice->terminates && choice->returned.value);
    CHECK(nl_checked_if_field_view(body, id, &proof));
    CHECK(nl_checked_if_field_view(foreign_body, foreign_id, &foreign_proof));
    CHECK(nl_checked_if_field_validate(body, id, &proof) == NL_CHECK_OK);

    NLIfFieldEvent events[2], foreign_event;
    const size_t old[] = {12, 34};
    const size_t incoming[] = {79, 88};
    const size_t siblings[] = {95, 96};
    for (size_t arm = 0; arm < 2; ++arm) {
        const NLCheckedFragment *edge = nl_checked_if_arm(body, id, arm);
        const NLCheckedNodeView *root =
            nl_checked_node_view(edge, nl_checked_root(edge));
        CHECK(edge && root && root->terminates && root->returned.value &&
              proof.arms[arm].event_count == 1 &&
              proof.arms[arm].change_count == 1 &&
              nl_checked_if_field_event(body, id, arm, 0, &events[arm]) &&
              nl_checked_if_field_event_validate(body, id, arm, 0,
                                                 &events[arm]) == NL_CHECK_OK &&
              events[arm].change &&
              scalar_is(events[arm].before, events[arm].result, old[arm]) &&
              scalar_is(events[arm].before, events[arm].incoming,
                        incoming[arm]) &&
              scalar_is(nl_checked_context(edge), root->returned.value,
                        old[arm]));
    }
    CHECK(events[0].field.parent != events[1].field.parent &&
          events[0].field.child != events[1].field.child &&
          events[0].field.index == 0 && events[1].field.index == 0 &&
          proof.root == events[0].field.parent &&
          proof.child == events[0].field.child);

    for (size_t arm = 0; arm < 2; ++arm) {
        const NLIfFieldEvent *event = &events[arm];
        NLSemanticPlaceView before_root, after_root, before_child, after_child;
        CHECK(
            nl_semantic_place_view(event->before, event->field.parent,
                                   &before_root) &&
            nl_semantic_place_view(event->after, event->field.parent,
                                   &after_root) &&
            nl_semantic_place_view(event->before, event->field.child,
                                   &before_child) &&
            nl_semantic_place_view(event->after, event->field.child,
                                   &after_child) &&
            before_root.fixed_field_count == 2 &&
            before_root.fixed_fields[0] == event->field.child &&
            scalar_is(event->before, before_child.current_value, old[arm]) &&
            scalar_is(event->after, after_child.current_value, incoming[arm]) &&
            !test_place_equal(before_root, after_root) &&
            !test_place_equal(before_child, after_child));
        const NLPlaceId sibling = before_root.fixed_fields[1];
        NLSemanticPlaceView before_sibling, after_sibling;
        CHECK(nl_semantic_place_view(event->before, sibling, &before_sibling) &&
              nl_semantic_place_view(event->after, sibling, &after_sibling) &&
              scalar_is(event->before, before_sibling.current_value,
                        siblings[arm]) &&
              test_place_equal(before_sibling, after_sibling));

        const NLIfFieldEvent *other = &events[1 - arm];
        NLSemanticPlaceView other_before_root, other_after_root,
            other_before_child, other_after_child;
        CHECK(nl_semantic_place_view(event->before, other->field.parent,
                                     &other_before_root) &&
              nl_semantic_place_view(event->after, other->field.parent,
                                     &other_after_root) &&
              nl_semantic_place_view(event->before, other->field.child,
                                     &other_before_child) &&
              nl_semantic_place_view(event->after, other->field.child,
                                     &other_after_child) &&
              test_place_equal(other_before_root, other_after_root) &&
              test_place_equal(other_before_child, other_after_child));

        NLIfFieldEvent forged = *event;
        forged.field = other->field;
        CHECK(nl_checked_if_field_event_validate(body, id, arm, 0, &forged) ==
              NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    }

    for (size_t target = 0; target < 2; ++target) {
        const NLCheckedField field = events[target].field;
        NLSemanticPlaceView root, child, sibling;
        NLSemanticValueView value;
        CHECK(nl_semantic_place_view(proof.post, field.parent, &root) &&
              nl_semantic_place_view(proof.post, field.child, &child) &&
              root.fixed_field_count == 2 &&
              root.fixed_fields[field.index] == field.child &&
              nl_semantic_place_view(
                  proof.post, root.fixed_fields[1 - field.index], &sibling) &&
              nl_semantic_value_view(proof.post, child.current_value, &value) &&
              !value.scalar_known && value.dependencies == NL_DEPENDENCY_FREE &&
              scalar_is(proof.post, sibling.current_value, siblings[target]));
    }
    NLSemanticValueView result;
    CHECK(nl_semantic_value_view(proof.post, proof.result.value, &result) &&
          !result.scalar_known && result.dependencies == NL_DEPENDENCY_FREE);

    CHECK(nl_checked_if_field_event(foreign_body, foreign_id, 1, 0,
                                    &foreign_event) &&
          nl_checked_if_field_event_validate(body, id, 1, 0, &foreign_event) ==
              NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    NLIfFieldView forged = proof;
    forged.root = events[1].field.parent;
    CHECK(nl_checked_if_field_validate(body, id, &forged) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);

    node_checked_destroy(&foreign_source);
    node_checked_destroy(&source);
    return true;
}

static bool all_return_sequential_change(const char *path)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    NLCheckedNodeId id = 0;
    const NLCheckedFragment *body = first_if_body(&source, &id);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    NLIfFieldView proof;
    CHECK(body && choice && !choice->normal_arms && choice->terminates &&
          choice->returned.value &&
          nl_checked_if_field_view(body, id, &proof) &&
          nl_checked_if_field_validate(body, id, &proof) == NL_CHECK_OK);
    const size_t incoming[2][2] = {{127, 129}, {179, 181}};
    const size_t displaced[2][2] = {{73, 127}, {73, 179}};
    const size_t returned[2] = {127, 179};
    for (size_t arm = 0; arm < 2; ++arm) {
        const NLCheckedFragment *edge = nl_checked_if_arm(body, id, arm);
        const NLCheckedNodeView *root =
            nl_checked_node_view(edge, nl_checked_root(edge));
        CHECK(root && root->terminates &&
              scalar_is(nl_checked_context(edge), root->returned.value,
                        returned[arm]) &&
              proof.arms[arm].event_count == 2 &&
              proof.arms[arm].change_count == 2);
        for (size_t index = 0; index < 2; ++index) {
            NLIfFieldEvent event;
            NLSemanticPlaceView before, after;
            CHECK(
                nl_checked_if_field_event(body, id, arm, index, &event) &&
                nl_checked_if_field_event_validate(body, id, arm, index,
                                                   &event) == NL_CHECK_OK &&
                event.change && event.field.parent == proof.root &&
                event.field.child == proof.child &&
                scalar_is(event.before, event.result, displaced[arm][index]) &&
                scalar_is(event.before, event.incoming, incoming[arm][index]) &&
                nl_semantic_place_view(event.before, proof.child, &before) &&
                nl_semantic_place_view(event.after, proof.child, &after) &&
                scalar_is(event.before, before.current_value,
                          displaced[arm][index]) &&
                scalar_is(event.after, after.current_value,
                          incoming[arm][index]));
            if (index == 1) {
                NLIfFieldEvent forged = event;
                forged.incoming = event.result;
                CHECK(nl_checked_if_field_event_validate(body, id, arm, index,
                                                         &forged) ==
                      NL_CHECK_ANALYSIS_PRECISION_LIMIT);
            }
        }
    }
    const NLCheckedFragment *main =
        nl_checked_call_body(source.entry, nl_checked_root(source.entry));
    size_t calls = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main);
         ++call) {
        const NLCheckedFragment *called = nl_checked_call_body(main, call);
        if (!called)
            continue;
        NLCheckedNodeId conditional = 1;
        while (conditional <= nl_checked_node_count(called) &&
               nl_checked_node_view(called, conditional)->kind != NL_CHECKED_IF)
            ++conditional;
        if (conditional > nl_checked_node_count(called))
            continue;
        NLIfFieldView actual;
        CHECK(nl_checked_if_field_view(called, conditional, &actual) &&
              nl_checked_if_field_validate(called, conditional, &actual) ==
                  NL_CHECK_OK);
        ++calls;
    }
    CHECK(calls == 2);
    node_checked_destroy(&source);
    return true;
}

static bool mixed_caller_change(const char *path, size_t members)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    const NLCheckedFragment *main =
        nl_checked_call_body(source.entry, nl_checked_root(source.entry));
    size_t then_calls = 0, else_calls = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main);
         ++call) {
        const NLCheckedFragment *body = nl_checked_call_body(main, call);
        if (!body)
            continue;
        NLCheckedNodeId id = 1;
        while (id <= nl_checked_node_count(body) &&
               nl_checked_node_view(body, id)->kind != NL_CHECKED_IF)
            ++id;
        if (id > nl_checked_node_count(body))
            continue;
        NLIfReturnView proof;
        CHECK(nl_checked_if_return_view(body, id, &proof));
        CHECK(nl_checked_if_return_validate(body, id, &proof) == NL_CHECK_OK);
        NLIfReturnView forged = proof;
        forged.normal_arm = 1 - proof.normal_arm;
        CHECK(nl_checked_if_return_validate(body, id, &forged) ==
              NL_CHECK_ANALYSIS_PRECISION_LIMIT);
        CHECK(proof.field.root && proof.field.child &&
              (proof.field.sibling != 0) == (members == 2) &&
              proof.returned.value && proof.replay_events == 1 &&
              proof.replay_changes == 1);
        NLIfFieldEvent left, right, replay;
        CHECK(nl_checked_if_return_event(body, id, 0, 0, &left) &&
              nl_checked_if_return_event(body, id, 1, 0, &right) &&
              nl_checked_if_return_event(body, id, 2, 0, &replay) &&
              nl_checked_if_return_event_validate(body, id, 0, 0, &left) ==
                  NL_CHECK_OK &&
              nl_checked_if_return_event_validate(body, id, 1, 0, &right) ==
                  NL_CHECK_OK &&
              nl_checked_if_return_event_validate(body, id, 2, 0, &replay) ==
                  NL_CHECK_OK &&
              left.change && right.change && replay.change &&
              scalar_is(left.before, left.result, 73) &&
              scalar_is(right.before, right.result, 73));
        NLSemanticValueView incoming;
        CHECK(nl_semantic_value_view(left.before, left.incoming, &incoming) &&
              incoming.scalar_known);
        const bool exit_then = incoming.scalar_value == 127;
        CHECK(exit_then || incoming.scalar_value == 211);
        const size_t expected_left = exit_then ? 127 : 211;
        const size_t expected_right = exit_then ? 179 : 223;
        const size_t expected_normal = exit_then ? 1 : 0;
        CHECK(proof.normal_arm == expected_normal &&
              scalar_is(left.before, left.incoming, expected_left) &&
              scalar_is(right.before, right.incoming, expected_right) &&
              scalar_is(replay.before, replay.incoming,
                        expected_normal ? expected_right : expected_left) &&
              scalar_is(proof.return_live, proof.returned.value, 73) &&
              scalar_is(proof.field.post, proof.field.result.value, 73));
        NLSemanticPlaceView normal_child, returned_child, entry_root;
        CHECK(nl_semantic_place_view(proof.field.post, proof.field.child,
                                     &normal_child) &&
              nl_semantic_place_view(proof.return_live, proof.field.child,
                                     &returned_child) &&
              nl_semantic_place_view(proof.field.entry, proof.field.root,
                                     &entry_root) &&
              entry_root.fixed_field_count == members &&
              scalar_is(proof.field.post, normal_child.current_value,
                        expected_normal ? expected_right : expected_left) &&
              scalar_is(proof.return_live, returned_child.current_value,
                        expected_normal ? expected_left : expected_right));
        for (size_t i = 0; i < members; ++i) {
            const NLPlaceId child = entry_root.fixed_fields[i];
            if (child == proof.field.child)
                continue;
            NLSemanticPlaceView entry, normal, terminal;
            CHECK(nl_semantic_place_view(proof.field.entry, child, &entry) &&
                  nl_semantic_place_view(proof.field.post, child, &normal) &&
                  nl_semantic_place_view(proof.return_live, child, &terminal) &&
                  test_place_equal(entry, normal) &&
                  test_place_equal(entry, terminal));
        }
        then_calls += exit_then;
        else_calls += !exit_then;
    }
    CHECK(then_calls == 2 && else_calls == 2);
    node_checked_destroy(&source);
    return true;
}

typedef struct {
    size_t normal_arm;
    NLSemanticTypeKind normal_type, return_type;
    size_t normal_value, return_value;
    struct {
        bool change;
        size_t current;
    } arms[2];
} MixedExpectation;

static bool package_is(const NLSemanticContext *world, NLCheckedResult value,
                       NLSemanticTypeKind type, size_t expected)
{
    return value.type == nl_semantic_core_type(world, type) &&
           (type == NL_TYPE_UNIT ? !value.value
                                 : scalar_is(world, value.value, expected));
}

static bool observe_mixed_packages(const NLCheckedFragment *body,
                                   NLCheckedNodeId id,
                                   const MixedExpectation *expected)
{
    NLIfReturnView p;
    CHECK(nl_checked_if_return_view(body, id, &p) &&
          nl_checked_if_return_validate(body, id, &p) == NL_CHECK_OK &&
          p.normal_arm == expected->normal_arm &&
          package_is(p.field.post, p.field.result, expected->normal_type,
                     expected->normal_value) &&
          package_is(p.return_live, p.returned, expected->return_type,
                     expected->return_value) &&
          package_is(p.return_ended, p.returned, expected->return_type,
                     expected->return_value));
    const NLCheckedFragment *normal = nl_checked_if_arm(body, id, p.normal_arm);
    const NLCheckedNodeView *result =
        nl_checked_node_view(normal, nl_checked_root(normal));
    const bool unit = expected->normal_type == NL_TYPE_UNIT;
    CHECK(result && result->type == p.field.result.type &&
          result->result_count == (unit ? 0U : 1U) &&
          (unit || package_is(nl_checked_context(normal), result->results[0],
                              expected->normal_type, expected->normal_value)));
    NLIfReturnView forged = p;
    forged.return_ended = p.field.post;
    CHECK(nl_checked_if_return_validate(body, id, &forged) ==
          NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    if (p.field.result.type != p.returned.type) {
        forged = p;
        forged.field.result = p.returned;
        CHECK(nl_checked_if_return_validate(body, id, &forged) ==
              NL_CHECK_ANALYSIS_PRECISION_LIMIT);
    }

    NLSemanticPlaceView original, child, ended;
    CHECK(nl_semantic_place_view(p.field.entry, p.field.root, &original) &&
          original.fixed_field_count == 3 &&
          nl_semantic_place_view(p.field.entry, p.field.child, &child) &&
          nl_semantic_place_view(p.return_ended, p.field.child, &ended));
    for (size_t arm = 0; arm < 2; ++arm) {
        const NLSemanticContext *world =
            arm == p.normal_arm ? p.field.post : p.return_live;
        NLSemanticPlaceView after;
        CHECK(nl_semantic_place_view(world, p.field.child, &after) &&
              after.incarnation == child.incarnation &&
              after.parent_aggregate == p.field.root);
        if (arm != p.normal_arm)
            CHECK(test_place_equal(after, ended));
        for (size_t i = 0; i < original.fixed_field_count; ++i) {
            NLPlaceId sibling = original.fixed_fields[i];
            if (sibling == p.field.child)
                continue;
            NLSemanticPlaceView entry_sibling, arm_sibling;
            CHECK(nl_semantic_place_view(p.field.entry, sibling,
                                         &entry_sibling) &&
                  nl_semantic_place_view(world, sibling, &arm_sibling) &&
                  test_place_equal(entry_sibling, arm_sibling));
        }
        NLIfFieldEvent event;
        CHECK(nl_checked_if_return_event(body, id, arm, 0, &event) ==
              expected->arms[arm].change);
        if (expected->arms[arm].change) {
            CHECK(nl_checked_if_return_event_validate(body, id, arm, 0,
                                                      &event) == NL_CHECK_OK &&
                  event.change && event.field.child == p.field.child &&
                  event.field.parent == p.field.root &&
                  event.field.old_value == child.current_value &&
                  event.result == child.current_value &&
                  after.current_fact != child.current_fact &&
                  scalar_is(world, after.current_value,
                            expected->arms[arm].current));
            CHECK(nl_checked_if_return_event_validate(body, id, 1 - arm, 0,
                                                      &event) ==
                  NL_CHECK_ANALYSIS_PRECISION_LIMIT);
        } else {
            CHECK(test_place_equal(child, after));
        }
    }
    CHECK(p.replay_changes == expected->arms[p.normal_arm].change);
    return true;
}

static bool mixed_packages(const char *path, const MixedExpectation *expected,
                           size_t count)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    const NLCheckedFragment *main =
        nl_checked_call_body(source.entry, nl_checked_root(source.entry));
    size_t seen = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main);
         ++call) {
        const NLCheckedFragment *body = nl_checked_call_body(main, call);
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id)
            if (nl_checked_node_view(body, id)->kind == NL_CHECKED_IF) {
                CHECK(seen < count &&
                      observe_mixed_packages(body, id, &expected[seen]));
                ++seen;
            }
    }
    CHECK(seen == count);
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

typedef struct {
    size_t count, result;
    struct {
        size_t index, old, incoming;
    } changes[2];
} ExpectedExit;

typedef struct {
    size_t fields, targets;
    NLSemanticTypeKind result;
    ExpectedExit exits[2];
} ExpectedProduct;

static bool product_returns(const char *path, const ExpectedProduct *expected)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    NLCheckedNodeId id = 0;
    const NLCheckedFragment *body = first_if_body(&source, &id);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    NLIfFieldView proof;
    CHECK(choice && choice->terminates && !choice->normal_arms &&
          nl_checked_if_field_view(body, id, &proof) &&
          nl_checked_if_field_validate(body, id, &proof) == NL_CHECK_OK);
    const NLTypeId result =
        nl_semantic_core_type(proof.entry, expected->result);
    NLSemanticPlaceView entry_root;
    CHECK(proof.result.type == result &&
          choice->returned.value == proof.result.value &&
          (proof.result.value == 0) == (expected->result == NL_TYPE_UNIT) &&
          nl_semantic_place_view(proof.entry, proof.root, &entry_root) &&
          entry_root.fixed_field_count == expected->fields);

    NLCheckedField changes[2][2] = {0};
    const NLControlTarget *target = NULL;
    for (size_t a = 0; a < 2; ++a) {
        const ExpectedExit *want = &expected->exits[a];
        const NLCheckedFragment *arm = nl_checked_if_arm(body, id, a);
        const NLControlExitView *exit =
            nl_control_exit_view(nl_checked_control_exits(arm), 0);
        CHECK(arm && exit && exit->kind == NL_EXIT_RETURN &&
              exit->target == body->function_target &&
              (!target || exit->target == target) && exit->count == 1 &&
              exit->values[0].type == result &&
              proof.arms[a].event_count == want->count &&
              proof.arms[a].change_count == want->count);
        target = exit->target;
        const NLSemanticContext *world =
            nl_control_state_context((NLControlState *)exit->state);
        CHECK(world && nl_fixed_validate(world) == NL_CHECK_OK);
        if (expected->result == NL_TYPE_UNIT)
            CHECK(exit->values[0].value == 0);
        else
            CHECK(scalar_is(world, exit->values[0].value, want->result));
        for (size_t i = 0; i < want->count; ++i) {
            NLIfFieldEvent event;
            CHECK(nl_checked_if_field_event(body, id, a, i, &event) &&
                  nl_checked_if_field_event_validate(body, id, a, i, &event) ==
                      NL_CHECK_OK &&
                  event.change && event.field.index == want->changes[i].index &&
                  scalar_is(event.before, event.result, want->changes[i].old) &&
                  scalar_is(event.before, event.incoming,
                            want->changes[i].incoming));
            changes[a][i] = event.field;
            NLSemanticPlaceView installed;
            CHECK(
                nl_semantic_place_view(world, event.field.child, &installed) &&
                installed.incarnation == event.field.child_incarnation &&
                scalar_is(world, installed.current_value,
                          want->changes[i].incoming));
            NLIfFieldEvent wrong_member = event;
            ++wrong_member.field.index;
            CHECK(nl_checked_if_field_event_validate(body, id, a, i,
                                                     &wrong_member) ==
                  NL_CHECK_ANALYSIS_PRECISION_LIMIT);
        }
    }

    NLPlaceId affected[4] = {0};
    size_t count = 0;
    for (size_t a = 0; a < 2; ++a)
        for (size_t i = 0; i < expected->exits[a].count; ++i) {
            const NLPlaceId child = changes[a][i].child;
            size_t j = 0;
            while (j < count && affected[j] != child)
                ++j;
            if (j == count)
                affected[count++] = child;
        }
    CHECK(count == expected->targets &&
          nl_fixed_validate(proof.post) == NL_CHECK_OK);
    for (size_t i = 0; i < count; ++i) {
        NLSemanticPlaceView before, after, original;
        NLSemanticValueView joined;
        CHECK(
            nl_semantic_place_view(proof.entry, affected[i], &before) &&
            nl_semantic_place_view(proof.post, affected[i], &after) &&
            before.type == after.type &&
            before.incarnation == after.incarnation &&
            before.current_fact != after.current_fact &&
            nl_semantic_value_view(proof.post, after.current_value, &joined) &&
            joined.type == before.type && !joined.scalar_known &&
            joined.dependencies == NL_DEPENDENCY_FREE &&
            nl_semantic_place_view(proof.entry, before.parent_aggregate,
                                   &original));
        for (size_t index = 0; index < original.fixed_field_count; ++index) {
            const NLPlaceId sibling = original.fixed_fields[index];
            size_t j = 0;
            while (j < count && affected[j] != sibling)
                ++j;
            if (j != count)
                continue;
            NLSemanticPlaceView initial, preserved;
            CHECK(nl_semantic_place_view(proof.entry, sibling, &initial) &&
                  nl_semantic_place_view(proof.post, sibling, &preserved) &&
                  test_place_equal(initial, preserved));
        }
        for (size_t a = 0; a < 2; ++a) {
            bool changed = false;
            for (size_t j = 0; j < expected->exits[a].count; ++j)
                changed |= changes[a][j].child == affected[i];
            if (!changed) {
                NLSemanticPlaceView untouched;
                CHECK(nl_semantic_place_view(proof.arms[a].world, affected[i],
                                             &untouched) &&
                      test_place_equal(before, untouched));
            }
        }
    }
    printf("ordinary product Return proof: %zu members, %zu targets, %s\n",
           expected->fields, count, path);
    node_checked_destroy(&source);
    return true;
}

static bool normal_three_fields(const char *path)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source));
    NLCheckedNodeId id = 0;
    const NLCheckedFragment *body = first_if_body(&source, &id);
    const NLCheckedNodeView *choice = nl_checked_node_view(body, id);
    CHECK(choice && !choice->terminates && choice->normal_arms == 2);
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = nl_checked_if_arm(body, id, a);
        const NLSemanticContext *world = nl_checked_context(arm);
        const NLCheckedNodeView *root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        CHECK(root && root->result_count == 1 &&
              nl_h_custody_normal_if_edge(body, id, a, arm, world,
                                          root->results[0]) &&
              scalar_is(world, root->results[0].value, 12));
        size_t observed = 0;
        for (NLCheckedNodeId node = 1; node <= nl_checked_node_count(arm);
             ++node) {
            const NLCheckedNodeView *n = nl_checked_node_view(arm, node);
            if (n->kind != NL_CHECKED_REPLACE)
                continue;
            NLSemanticPlaceView product, changed, sibling, tag;
            CHECK(
                nl_semantic_place_view(world, n->field.parent, &product) &&
                product.fixed_field_count == 3 &&
                nl_semantic_place_view(world, n->field.child, &changed) &&
                nl_semantic_place_view(world, product.fixed_fields[1],
                                       &sibling) &&
                nl_semantic_place_view(world, product.fixed_fields[2], &tag) &&
                scalar_is(world, changed.current_value, a ? 88 : 79) &&
                scalar_is(world, sibling.current_value, 95) &&
                scalar_is(world, tag.current_value, 7));
            ++observed;
        }
        CHECK(observed == 1);
    }
    node_checked_destroy(&source);
    return true;
}

static bool unilateral_arm(const NLCheckedFragment *body, NLCheckedNodeId id,
                           const NLIfFieldView *proof, size_t index)
{
    const NLCheckedFragment *arm = nl_checked_if_arm(body, id, index);
    const NLSemanticContext *world = nl_checked_context(arm);
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    const bool changed = index == 0;
    NLSemanticPlaceView rate, sibling, original_sibling;
    NLIfFieldEvent event;
    CHECK(arm == proof->arms[index].artifact &&
          world == proof->arms[index].world && root && !root->terminates &&
          root->result_count == 1 &&
          nl_h_custody_normal_if_edge(body, id, index, arm, world,
                                      root->results[0]) &&
          scalar_is(world, root->results[0].value, 16) &&
          proof->arms[index].event_count == 1 &&
          proof->arms[index].change_count == (size_t)changed &&
          nl_checked_if_field_event(body, id, index, 0, &event) &&
          nl_checked_if_field_event_validate(body, id, index, 0, &event) ==
              NL_CHECK_OK &&
          event.change == changed && event.field.parent == proof->root &&
          event.field.child == proof->child &&
          nl_semantic_place_view(world, proof->child, &rate) &&
          nl_semantic_place_view(world, proof->sibling, &sibling) &&
          nl_semantic_place_view(proof->entry, proof->sibling,
                                 &original_sibling) &&
          rate.incarnation == proof->child_incarnation &&
          scalar_is(world, rate.current_value, changed ? 67 : 16) &&
          test_place_equal(sibling, original_sibling) &&
          scalar_is(world, sibling.current_value, 91));
    if (changed)
        CHECK(scalar_is(event.before, event.result, 16) &&
              scalar_is(event.before, event.incoming, 67) &&
              rate.current_fact == event.field.child_post_fact);
    return true;
}

static bool two_normal_scalar_calls(const char *path)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    const NLCheckedFragment *main =
        nl_checked_call_body(source.entry, nl_checked_root(source.entry));
    size_t calls = 0;
    for (NLCheckedNodeId call = 1; call <= nl_checked_node_count(main);
         ++call) {
        const NLCheckedFragment *body = nl_checked_call_body(main, call);
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
            const NLCheckedNodeView *node = nl_checked_node_view(body, id);
            if (node->kind != NL_CHECKED_IF || node->normal_arms != 2)
                continue;
            const NLCheckedNodeView *actual = nl_checked_node_view(
                main, nl_checked_node_view(main, call)->first_argument);
            NLIfFieldView proof;
            CHECK(calls < 2 && actual && actual->result_count == 1 &&
                  scalar_is(nl_checked_context(main), actual->results[0].value,
                            calls == 0) &&
                  nl_checked_if_field_view(body, id, &proof) &&
                  nl_checked_if_field_validate(body, id, &proof) ==
                      NL_CHECK_OK &&
                  unilateral_arm(body, id, &proof, 0) &&
                  unilateral_arm(body, id, &proof, 1));
            ++calls;
        }
    }
    node_checked_destroy(&source);
    CHECK(calls == 2);
    return true;
}

static bool mixed_local_scalar(const char *path)
{
    TestNode source = {0};
    CHECK(node_checked_load(path, &source) &&
          nl_h_custody_validate(source.entry));
    const NLCheckedFragment *body =
        nl_checked_call_body(source.entry, nl_checked_root(source.entry));
    size_t observed = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(body); ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(body, id);
        if (node->kind != NL_CHECKED_IF || node->normal_arms != 1)
            continue;
        NLIfReturnView proof;
        NLIfFieldEvent change;
        NLSemanticPlaceView current, sibling;
        CHECK(nl_checked_if_return_view(body, id, &proof) &&
              nl_checked_if_return_validate(body, id, &proof) == NL_CHECK_OK &&
              proof.normal_arm == 1 && proof.returned.type == 1 &&
              proof.field.arms[0].change_count == 0 &&
              proof.field.arms[1].change_count == 1 &&
              proof.replay_changes == 1 &&
              nl_checked_if_return_event(body, id, 2, 0, &change) &&
              change.change && change.field.child == proof.field.child &&
              nl_checked_if_return_event_validate(body, id, 2, 0, &change) ==
                  NL_CHECK_OK &&
              scalar_is(change.before, change.result, 62) &&
              scalar_is(change.before, change.incoming, 173) &&
              nl_semantic_place_view(proof.field.post, proof.field.child,
                                     &current) &&
              nl_semantic_place_view(proof.field.post, proof.field.sibling,
                                     &sibling) &&
              current.incarnation == proof.field.child_incarnation &&
              scalar_is(proof.field.post, current.current_value, 173) &&
              scalar_is(proof.field.post, sibling.current_value, 211));
        ++observed;
    }
    node_checked_destroy(&source);
    CHECK(observed == 1);
    return true;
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
    static const ExpectedProduct products[] = {
        {3, 1, NL_TYPE_U8, {{1, 12, {{0, 12, 79}}}, {1, 12, {{0, 12, 88}}}}},
        {1, 1, NL_TYPE_U8, {{1, 12, {{0, 12, 79}}}, {1, 12, {{0, 12, 88}}}}},
        {4, 1, NL_TYPE_U8, {{1, 12, {{3, 12, 79}}}, {1, 12, {{3, 12, 88}}}}},
        {3, 1, NL_TYPE_U8, {{1, 12, {{0, 12, 79}}}, {0, 61, {{0}}}}},
        {2,
         3,
         NL_TYPE_U8,
         {{2, 12, {{0, 12, 79}, {0, 45, 57}}}, {1, 34, {{0, 34, 88}}}}},
        {2, 2, NL_TYPE_U8, {{1, 12, {{0, 12, 79}}}, {1, 95, {{1, 95, 88}}}}},
        {3,
         1,
         NL_TYPE_USIZE,
         {{1, 12, {{0, 12, 279}}}, {1, 12, {{0, 12, 288}}}}},
        {3, 1, NL_TYPE_UNIT, {{1, 0, {{0, 12, 79}}}, {1, 0, {{0, 12, 88}}}}},
        {3, 1, NL_TYPE_BOOL, {{1, 0, {{0, 0, 1}}}, {1, 0, {{0, 0, 0}}}}},
    };
    static const MixedExpectation units[] = {
        {1, NL_TYPE_UNIT, NL_TYPE_UNIT, 0, 0, {{true, 79}, {true, 88}}},
        {1, NL_TYPE_UNIT, NL_TYPE_UNIT, 0, 0, {{true, 79}, {true, 88}}},
    };
    static const MixedExpectation distinct[] = {
        {1, NL_TYPE_USIZE, NL_TYPE_U8, 5, 73, {{true, 127}, {true, 179}}},
        {1, NL_TYPE_USIZE, NL_TYPE_U8, 5, 73, {{true, 127}, {true, 179}}},
        {0, NL_TYPE_U8, NL_TYPE_U8, 73, 73, {{true, 211}, {true, 223}}},
        {0, NL_TYPE_U8, NL_TYPE_U8, 73, 73, {{true, 211}, {true, 223}}},
    };
    static const MixedExpectation unchanged[] = {
        {0, NL_TYPE_USIZE, NL_TYPE_UNIT, 5, 0, {{true, 97}, {false, 0}}},
        {0, NL_TYPE_UNIT, NL_TYPE_U8, 0, 23, {{false, 0}, {true, 107}}},
    };
    static const MixedExpectation scalar_families[] = {
        {0, NL_TYPE_USIZE, NL_TYPE_USIZE, 4, 5, {{true, 97}, {true, 107}}},
        {0, NL_TYPE_USIZE, NL_TYPE_USIZE, 4, 5, {{true, 97}, {true, 107}}},
    };
    static const ExpectedProduct scalar_returns[] = {
        {3, 1, NL_TYPE_UNIT, {{1, 0, {{0, 12, 79}}}, {1, 0, {{0, 12, 88}}}}},
        {3, 1, NL_TYPE_USIZE, {{1, 4, {{0, 12, 97}}}, {1, 5, {{0, 12, 107}}}}},
    };
    if (argc != 34 || !distinct_edges(argv[1]) || !staged_rollback(argv[2]) ||
        !no_normal_edge(argv[3]) || !all_return_caller_change(argv[8]) ||
        !all_return_sequential_change(argv[9]) ||
        !mixed_caller_change(argv[10], 2) ||
        !all_return_caller_change(argv[11]) ||
        !all_return_disjoint_roots(argv[12]) ||
        !mixed_caller_change(argv[22], 3) || !normal_three_fields(argv[23]) ||
        !mixed_packages(argv[24], units, sizeof(units) / sizeof(units[0])) ||
        !mixed_packages(argv[25], distinct,
                        sizeof(distinct) / sizeof(distinct[0])) ||
        !mixed_packages(argv[26], unchanged,
                        sizeof(unchanged) / sizeof(unchanged[0])) ||
        !mixed_packages(argv[27], units, sizeof(units) / sizeof(units[0])) ||
        !mixed_packages(argv[28], scalar_families,
                        sizeof(scalar_families) / sizeof(scalar_families[0])) ||
        !two_normal_scalar_calls(argv[31]) ||
        !two_normal_scalar_calls(argv[32]) || !mixed_local_scalar(argv[33]))
        return EXIT_FAILURE;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
        if (!different_changes(argv[i + 4], &cases[i]))
            return EXIT_FAILURE;
    for (size_t i = 0; i < sizeof(products) / sizeof(products[0]); ++i)
        if (!product_returns(argv[i + 13], &products[i]))
            return EXIT_FAILURE;
    for (size_t i = 0; i < sizeof(scalar_returns) / sizeof(scalar_returns[0]);
         ++i)
        if (!product_returns(argv[i + 29], &scalar_returns[i]))
            return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
