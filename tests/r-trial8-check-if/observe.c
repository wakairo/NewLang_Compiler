#include "newlang/if_field.h"
#include "newlang/parser.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(predicate)                                                     \
    do {                                                                       \
        if (!(predicate)) {                                                    \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #predicate);    \
            exit(EXIT_FAILURE);                                                \
        }                                                                      \
    } while (0)

typedef struct {
    NLSemanticContext *world;
    NLSource *source, *expression;
    NLCheckedFragment *artifact;
} Session;

typedef struct {
    bool exits;
    size_t changes, value_count;
    size_t values[3];
    size_t after_count, after[2];
} Edge;

typedef struct {
    const char *kind;
    Edge then_edge, else_edge;
} Case;

static bool interface_gap;

static const Case cases[] = {
    {"both",
     {false, 1, 3, {41, 19, 513}, 2, {29, 701}},
     {false, 1, 3, {53, 19, 513}, 2, {31, 887}}},
    {"one", {false, 1, 1, {16}, 1, {67}}, {false, 0, 1, {16}, 0, {0}}},
    {"unchanged", {false, 0, 1, {23}, 0, {0}}, {false, 0, 1, {23}, 0, {0}}},
    {"return-then",
     {true, 1, 1, {61}, 1, {61}},
     {false, 1, 2, {47, 92}, 1, {47}}},
    {"return-else",
     {false, 1, 1, {17}, 1, {57}},
     {true, 1, 2, {73, 94}, 1, {73}}},
    {"all-return", {true, 1, 1, {79}, 1, {79}}, {true, 1, 1, {88}, 1, {88}}},
    {"nested-inner", {true, 1, 1, {68}, 1, {68}}, {false, 1, 1, {38}, 1, {38}}},
};

static bool unchanged(NLSemanticSnapshot a, NLSemanticSnapshot b)
{
    return a.types == b.types && a.bindings == b.bindings &&
           a.values == b.values && a.places == b.places &&
           a.domains == b.domains && a.scopes == b.scopes &&
           a.functions == b.functions &&
           a.last_incarnation == b.last_incarnation &&
           a.last_value_fact == b.last_value_fact &&
           a.backing_regions == b.backing_regions &&
           a.raw_intervals == b.raw_intervals && a.occurrences == b.occurrences;
}

static NLSyntaxTree *parse(const NLSource *source, bool unit)
{
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    NLParseDiagnostic diagnostic = {0};
    REQUIRE(nl_parser_create(source, &parser) == NL_PARSE_OK);
    NLParseStatus status =
        unit ? nl_parser_parse_function_unit(parser, &tree, &diagnostic)
             : nl_parser_parse_source_fragment(parser, &tree, &diagnostic);
    printf("SOURCE status=%d\n", (int)status);
    if (status != NL_PARSE_OK) {
        nl_parse_diagnostic_render(stderr, source, &diagnostic);
    }
    REQUIRE(status == NL_PARSE_OK && tree);
    nl_parser_destroy(parser);
    return tree;
}

static void call_source(Session *session, const char *expression, bool reject)
{
    NLCheckDiagnostic diagnostic = {0};
    NLSemanticSnapshot before, after;
    REQUIRE(nl_source_create(expression, strlen(expression), "R CHECK call",
                             &session->expression) == NL_SOURCE_OK);
    NLSyntaxTree *tree = parse(session->expression, false);
    REQUIRE(nl_semantic_snapshot(session->world, &before));
    NLCheckStatus status = nl_semantic_check_source_fragment(
        session->world, tree, &session->artifact, &diagnostic);
    printf("CHECK fragment status=%d\n", (int)status);
    if (status != NL_CHECK_OK) {
        nl_check_diagnostic_render(stderr, session->expression, &diagnostic);
    }
    if (reject) {
        REQUIRE(status == NL_CHECK_SEMANTIC_ERROR && !session->artifact);
        REQUIRE(nl_semantic_snapshot(session->world, &after));
        REQUIRE(unchanged(before, after));
    } else {
        REQUIRE(status == NL_CHECK_OK && session->artifact);
    }
    nl_syntax_tree_destroy(tree);
}

static Session from_file(const char *file, const char *expression, bool reject)
{
    Session session = {0};
    REQUIRE(nl_semantic_create(&session.world) == NL_CHECK_OK);
    REQUIRE(nl_source_load(file, &session.source) == NL_SOURCE_OK);
    NLSyntaxTree *tree = parse(session.source, true);
    const NLSyntaxTree *inputs[] = {tree};
    NLTypeId usize_type = nl_semantic_core_type(session.world, NL_TYPE_USIZE);
    NLSemanticTypeView type;
    REQUIRE(nl_semantic_type_view(session.world, usize_type, &type));
    if (!type.layout_known) {
        REQUIRE(nl_semantic_set_layout(session.world, usize_type,
                                       sizeof(size_t),
                                       _Alignof(size_t)) == NL_CHECK_OK);
    } else {
        REQUIRE(type.size == sizeof(size_t) &&
                type.alignment == _Alignof(size_t));
    }
    NLSemanticSnapshot before, after;
    REQUIRE(nl_semantic_snapshot(session.world, &before));
    NLFunctionUnitDiagnostic diagnostic = {0};
    NLCheckStatus status = nl_semantic_register_function_unit(
        session.world, inputs, 1, &diagnostic);
    printf("CHECK unit status=%d\n", (int)status);
    if (status != NL_CHECK_OK) {
        nl_check_diagnostic_render(stderr, session.source,
                                   &diagnostic.diagnostic);
    }
    nl_syntax_tree_destroy(tree);
    if (reject) {
        REQUIRE(status == NL_CHECK_SEMANTIC_ERROR);
        REQUIRE(nl_semantic_snapshot(session.world, &after));
        REQUIRE(unchanged(before, after));
        return session;
    }
    REQUIRE(status == NL_CHECK_OK);
    if (strcmp(expression, "main()") != 0) {
        NLTypeId type_bool = nl_semantic_core_type(session.world, NL_TYPE_BOOL);
        NLSymbolId branch, other;
        REQUIRE(nl_semantic_seed_value(session.world, "branch", type_bool,
                                       NL_DEPENDENCY_FREE,
                                       &branch) == NL_CHECK_OK);
        REQUIRE(nl_semantic_seed_value(session.world, "other", type_bool,
                                       NL_DEPENDENCY_FREE,
                                       &other) == NL_CHECK_OK);
        REQUIRE(branch != other);
    }
    call_source(&session, expression, false);
    return session;
}

static void release(Session session)
{
    nl_checked_destroy(session.artifact);
    nl_semantic_destroy(session.world);
    nl_source_destroy(session.expression);
    nl_source_destroy(session.source);
}

static NLCheckedNodeId find_kind(const NLCheckedFragment *owner,
                                 NLCheckedKind kind)
{
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(owner); ++id) {
        const NLCheckedNodeView *view = nl_checked_node_view(owner, id);
        if (view && view->kind == kind) {
            return id;
        }
    }
    return 0;
}

static const NLCheckedFragment *call_body(const Session *session)
{
    NLCheckedNodeId id = nl_checked_root(session->artifact);
    const NLCheckedFragment *body = nl_checked_call_body(session->artifact, id);
    REQUIRE(body && nl_checked_source(body));
    return body;
}

static void scalar_leaves(const NLSemanticContext *world, NLValueId id,
                          const size_t *expect, size_t count, size_t *seen)
{
    NLSemanticValueView value;
    REQUIRE(id && nl_semantic_value_view(world, id, &value));
    REQUIRE(value.dependencies == NL_DEPENDENCY_FREE);
    if (value.field_count) {
        for (size_t i = 0; i < value.field_count; ++i) {
            scalar_leaves(world, value.fields[i], expect, count, seen);
        }
    } else {
        REQUIRE(*seen < count && value.scalar_known);
        REQUIRE(value.scalar_value == expect[*seen]);
        printf(" %zu", value.scalar_value);
        ++*seen;
    }
}

static void compare_package(const NLSemanticContext *world, NLValueId id,
                            const size_t *expect, size_t count)
{
    size_t seen = 0;
    scalar_leaves(world, id, expect, count, &seen);
    REQUIRE(seen == count);
    putchar('\n');
}

static void fixed_tree(const NLSemanticContext *world, NLPlaceId id,
                       NLSemanticPlaceView place)
{
    NLSemanticValueView value;
    REQUIRE(place.live && place.incarnation && place.current_fact);
    REQUIRE(nl_semantic_value_view(world, place.current_value, &value));
    REQUIRE(value.type == place.type &&
            value.field_count == place.fixed_field_count);
    for (size_t index = 0; index < place.fixed_field_count; ++index) {
        NLSemanticPlaceView child;
        REQUIRE(
            nl_semantic_place_view(world, place.fixed_fields[index], &child));
        REQUIRE(child.parent_aggregate == id &&
                child.parent_field_index == index);
        REQUIRE(child.parent_incarnation == place.incarnation);
        REQUIRE(child.current_value == value.fields[index]);
        fixed_tree(world, place.fixed_fields[index], child);
    }
}

static void inspect_arm(const NLCheckedFragment *arm, Edge edge)
{
    const NLSemanticContext *world = nl_checked_context(arm);
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    REQUIRE(world && root && root->terminates == edge.exits);
    NLCheckedResult outgoing;
    if (edge.exits) {
        NLCheckedNodeId id = find_kind(arm, NL_CHECKED_RETURN);
        REQUIRE(id);
        outgoing = nl_checked_node_view(arm, id)->returned;
        REQUIRE(root->result_count == 0);
    } else {
        REQUIRE(root->result_count == 1);
        outgoing = root->results[0];
    }
    REQUIRE(outgoing.type && outgoing.value);
    printf("%s package:", edge.exits ? "RETURN" : "normal");
    compare_package(world, outgoing.value, edge.values, edge.value_count);

    size_t changes = 0, closed_loans = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(arm); ++id) {
        const NLCheckedNodeView *view = nl_checked_node_view(arm, id);
        if (!view) {
            continue;
        }
        if (view->loan.ref_symbol && view->loan.scope) {
            NLSemanticScopeView scope;
            REQUIRE(nl_semantic_scope_view(world, view->loan.scope, &scope));
            REQUIRE(!scope.active);
            ++closed_loans;
        }
        if (view->kind != NL_CHECKED_REPLACE) {
            continue;
        }
        ++changes;
        NLCheckedField field = view->field;
        REQUIRE(field.present && field.dependency_compatible);
        REQUIRE(field.parent && field.child && field.parent_incarnation &&
                field.child_incarnation);
        REQUIRE(field.parent_fact != field.parent_post_fact);
        REQUIRE(field.child_fact != field.child_post_fact);
        printf("Change incoming:");
        compare_package(world, field.new_value, edge.after, edge.after_count);
        if (!edge.exits) {
            NLSemanticPlaceView parent, child;
            REQUIRE(nl_semantic_place_view(world, field.parent, &parent));
            REQUIRE(nl_semantic_place_view(world, field.child, &child));
            REQUIRE(parent.type == field.nominal && child.type == field.type);
            REQUIRE(parent.incarnation == field.parent_incarnation);
            REQUIRE(child.incarnation == field.child_incarnation);
            REQUIRE(parent.current_fact == field.parent_post_fact);
            REQUIRE(child.current_fact == field.child_post_fact);
            REQUIRE(field.index < parent.fixed_field_count);
            REQUIRE(parent.fixed_fields[field.index] == field.child);
            fixed_tree(world, field.parent, parent);
            if (edge.after_count == 2) {
                NLSymbolId archive = nl_semantic_find_binding(world, "archive");
                NLSemanticBindingView binding;
                NLSemanticPlaceView original, sibling;
                REQUIRE(nl_semantic_binding_view(world, archive, &binding));
                REQUIRE(binding.availability == NL_AVAILABLE &&
                        binding.place != field.parent);
                REQUIRE(
                    nl_semantic_place_view(world, binding.place, &original));
                REQUIRE(original.incarnation != parent.incarnation);
                REQUIRE(original.fixed_fields[field.index] != field.child);
                fixed_tree(world, binding.place, original);
                printf("preserved archive:");
                compare_package(world, original.current_value,
                                (const size_t[]){19, 513, 109}, 3);
                REQUIRE(parent.fixed_field_count == 2 && field.index == 0);
                REQUIRE(nl_semantic_place_view(world, parent.fixed_fields[1],
                                               &sibling));
                printf("preserved working sibling:");
                compare_package(world, sibling.current_value,
                                (const size_t[]){109}, 1);
            }
            printf("Change installed:");
            compare_package(world, child.current_value, edge.after,
                            edge.after_count);
        }
    }
    REQUIRE(changes == edge.changes);
    printf("edge Changes=%zu closed loan views=%zu\n", changes, closed_loans);
}

static const NLCheckedFragment *arm_at(const NLCheckedFragment *owner,
                                       NLCheckedNodeId conditional,
                                       size_t index)
{
    const NLCheckedFragment *arm = nl_checked_if_arm(owner, conditional, index);
    REQUIRE(arm && nl_checked_context(arm) != nl_checked_context(owner));
    return arm;
}

static void inspect_if(const NLCheckedFragment *owner, NLCheckedNodeId id,
                       Case test)
{
    const NLCheckedNodeView *conditional = nl_checked_node_view(owner, id);
    REQUIRE(conditional && conditional->kind == NL_CHECKED_IF);
    size_t normal =
        (size_t)!test.then_edge.exits + (size_t)!test.else_edge.exits;
    REQUIRE(conditional->normal_arms == normal);
    REQUIRE(conditional->terminates == (normal == 0));
    REQUIRE(conditional->result_count == (size_t)(normal != 0));
    if (normal) {
        NLCheckedResult result = conditional->results[0];
        NLSemanticValueView package;
        REQUIRE(result.type && result.value);
        REQUIRE(nl_semantic_value_view(nl_checked_context(owner), result.value,
                                       &package));
        REQUIRE(package.type == result.type);
    }
    const NLCheckedFragment *then_arm = arm_at(owner, id, 0);
    const NLCheckedFragment *else_arm = arm_at(owner, id, 1);
    REQUIRE(nl_checked_context(then_arm) != nl_checked_context(else_arm));
    inspect_arm(then_arm, test.then_edge);
    inspect_arm(else_arm, test.else_edge);
}

static void refused(NLCheckStatus status)
{
    printf("validator refused status=%d\n", (int)status);
    REQUIRE(status == NL_CHECK_SEMANTIC_ERROR ||
            status == NL_CHECK_SEMANTIC_UNSUPPORTED ||
            status == NL_CHECK_ANALYSIS_PRECISION_LIMIT);
}

static void field_validator(const Session *session, const char *file,
                            const char *expression)
{
    const NLCheckedFragment *body = call_body(session);
    NLCheckedNodeId id = find_kind(body, NL_CHECKED_IF);
    NLIfFieldView actual;
    if (!nl_checked_if_field_view(body, id, &actual)) {
        puts("INTERFACE GAP narrow IF field receipt");
        interface_gap = true;
        return;
    }
    REQUIRE(nl_checked_if_field_validate(body, id, &actual) == NL_CHECK_OK);
    REQUIRE(actual.arms[0].change_count == 1 &&
            actual.arms[1].change_count == 0);

    NLIfFieldEvent event;
    bool found = false;
    for (size_t i = 0; i < actual.arms[0].event_count; ++i) {
        REQUIRE(nl_checked_if_field_event(body, id, 0, i, &event));
        if (!event.change) {
            continue;
        }
        found = true;
        REQUIRE(nl_checked_if_field_event_validate(body, id, 0, i, &event) ==
                NL_CHECK_OK);
        NLIfFieldEvent stale = event;
        REQUIRE(event.field.child_fact != event.field.child_post_fact);
        stale.field.child_post_fact = event.field.child_fact;
        refused(nl_checked_if_field_event_validate(body, id, 0, i, &stale));
        NLIfFieldEvent wrong_owner = event;
        REQUIRE(event.field.child != actual.sibling);
        wrong_owner.field.child = actual.sibling;
        refused(
            nl_checked_if_field_event_validate(body, id, 0, i, &wrong_owner));
    }
    REQUIRE(found);

    Session foreign = from_file(file, expression, false);
    const NLCheckedFragment *foreign_body = call_body(&foreign);
    NLCheckedNodeId foreign_id = find_kind(foreign_body, NL_CHECKED_IF);
    NLIfFieldView other;
    REQUIRE(nl_checked_if_field_view(foreign_body, foreign_id, &other));
    REQUIRE(nl_checked_if_field_validate(foreign_body, foreign_id, &other) ==
            NL_CHECK_OK);
    refused(nl_checked_if_field_validate(body, id, &other));
    NLIfFieldView cross = actual;
    REQUIRE(other.post != actual.post);
    cross.post = other.post;
    refused(nl_checked_if_field_validate(body, id, &cross));

    unsigned char previous[sizeof(event)];
    memcpy(previous, &event, sizeof(event));
    REQUIRE(!nl_checked_if_field_event(body, id, 2, 0, &event));
    REQUIRE(memcmp(previous, &event, sizeof(event)) == 0);
    release(foreign);
    puts("authenticated IF field-validator controls and getter no-clobber");
}

static void return_receipt(const NLCheckedFragment *body, NLCheckedNodeId id,
                           size_t normal_arm)
{
    NLIfReturnView actual;
    if (!nl_checked_if_return_view(body, id, &actual)) {
        puts("INTERFACE GAP narrow IF/Return receipt");
        interface_gap = true;
        return;
    }
    REQUIRE(nl_checked_if_return_validate(body, id, &actual) == NL_CHECK_OK);
    REQUIRE(actual.normal_arm == normal_arm && actual.return_live &&
            actual.return_ended && actual.field.post);
    REQUIRE(actual.field.post != actual.return_live);
    REQUIRE(actual.field.post != actual.return_ended);
    printf(
        "authenticated normal arm=%zu, replay Changes=%zu, Return node=%zu\n",
        actual.normal_arm, actual.replay_changes, actual.return_node);
    NLIfReturnView swapped = actual;
    swapped.normal_arm = 1 - normal_arm;
    refused(nl_checked_if_return_validate(body, id, &swapped));
}

static void noncopy_join(void)
{
    Session session = {0};
    REQUIRE(nl_semantic_create(&session.world) == NL_CHECK_OK);
    NLTypeId affine;
    NLSymbolId owned, branch;
    REQUIRE(nl_semantic_nominal(session.world, "Owned", false, true, &affine) ==
            NL_CHECK_OK);
    REQUIRE(nl_semantic_seed_value(session.world, "owned", affine,
                                   NL_DEPENDENCY_FREE, &owned) == NL_CHECK_OK);
    NLTypeId type_bool = nl_semantic_core_type(session.world, NL_TYPE_BOOL);
    REQUIRE(nl_semantic_seed_value(session.world, "branch", type_bool,
                                   NL_DEPENDENCY_FREE, &branch) == NL_CHECK_OK);
    NLTypeId unit = nl_semantic_unit_type(session.world);
    REQUIRE(nl_semantic_register_function(session.world, "consume_once",
                                          &affine, 1, unit, false,
                                          false) == NL_CHECK_OK);
    call_source(&session, "if (branch) { consume_once(owned) } else { unit }",
                true);
    NLSemanticBindingView binding;
    REQUIRE(nl_semantic_binding_view(session.world, owned, &binding));
    REQUIRE(binding.availability == NL_AVAILABLE);
    nl_source_destroy(session.expression);
    session.expression = NULL;
    call_source(
        &session,
        "if (branch) { consume_once(owned) } else { consume_once(owned) }",
        false);
    release(session);
}

int main(int argc, char **argv)
{
    REQUIRE(argc == 4);
    const char *kind = argv[3];
    if (strcmp(kind, "availability") == 0) {
        noncopy_join();
        return EXIT_SUCCESS;
    }
    bool reject = strcmp(kind, "reject") == 0;
    Session session = from_file(argv[1], argv[2], reject);
    if (!reject) {
        const NLCheckedFragment *body = call_body(&session);
        NLCheckedNodeId conditional = find_kind(body, NL_CHECKED_IF);
        if (strcmp(kind, "old") == 0) {
            REQUIRE(find_kind(body, NL_CHECKED_REPLACE));
        } else if (strcmp(kind, "nested") == 0) {
            REQUIRE(conditional);
            const NLCheckedNodeView *outer =
                nl_checked_node_view(body, conditional);
            REQUIRE(outer->normal_arms == 2 && !outer->terminates);
            const NLCheckedFragment *then_arm = arm_at(body, conditional, 0);
            const NLCheckedFragment *else_arm = arm_at(body, conditional, 1);
            inspect_arm(else_arm, (Edge){false, 0, 1, {24}, 0, {0}});
            NLCheckedNodeId inner = find_kind(then_arm, NL_CHECKED_IF);
            REQUIRE(inner);
            inspect_if(then_arm, inner, cases[6]);
        } else {
            bool handled = false;
            for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
                if (strcmp(kind, cases[i].kind) == 0) {
                    REQUIRE(conditional);
                    inspect_if(body, conditional, cases[i]);
                    handled = true;
                    break;
                }
            }
            REQUIRE(handled);
            if (strcmp(kind, "one") == 0) {
                field_validator(&session, argv[1], argv[2]);
            } else if (strcmp(kind, "return-then") == 0) {
                return_receipt(body, conditional, 1);
            } else if (strcmp(kind, "return-else") == 0) {
                return_receipt(body, conditional, 0);
            }
        }
    }
    release(session);
    return interface_gap ? 2 : EXIT_SUCCESS;
}
