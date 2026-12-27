#include "../../src/control.h"
#include "../../src/h_origin_internal.h"
#include "../../src/semantic_internal.h"
#include "../support/node_checked.h"

typedef struct Loan Loan;
struct Loan {
    const NLCheckedNodeView *node;
    const NLSemanticContext *world;
    const Loan *outer;
};

typedef struct {
    bool emitted[NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS + 1];
    size_t calls;
} Observation;

typedef struct {
    const NLCheckedFragment *fragment;
    const NLControlTarget *target;
    const char *function;
    size_t activation, exit_index;
    bool executing, canonical;
    const Loan *loan;
    const NLScalarLoopView *iteration;
} Frame;

static const char *symbol(const NLSemanticContext *c, NLSymbolId id)
{
    return id && id <= c->binding_count ? c->bindings[id - 1].name : NULL;
}

static bool known(const NLSemanticContext *c, NLValueId id, size_t *out)
{
    NLSemanticValueView value;
    if (!nl_semantic_value_view(c, id, &value) || !value.scalar_known)
        return false;
    *out = value.scalar_value;
    return true;
}

static bool observe_node(Observation *, Frame *, NLCheckedNodeId);

static const Loan *active_loan(const Frame *frame, const NLReferenceFacts *ref)
{
    for (const Loan *loan = frame->loan; loan; loan = loan->outer)
        if (loan->node->loan.scope == ref->scope &&
            loan->node->loan.place == ref->place &&
            loan->node->loan.incarnation == ref->incarnation)
            return loan;
    return NULL;
}

static bool observe_change(Observation *o, Frame *frame,
                           const NLCheckedNodeView *replace)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedField *field = &replace->field;
    const NLCheckedNodeView *actual =
        nl_checked_node_view(f, replace->first_argument);
    CHECK(actual && actual->result_count == 1 && frame->loan);
    const NLCheckedNodeView *incoming =
        nl_checked_node_view(f, actual->next_argument);
    CHECK(incoming && observe_node(o, frame, actual->next_argument));
    NLSemanticValueView capability;
    CHECK(replace->argument_count == 2 &&
          nl_semantic_value_view(c, actual->results[0].value, &capability) &&
          !capability.reference_count && capability.reference.writable &&
          capability.reference.provenance == NL_PROVENANCE_VALID);
    const Loan *active = active_loan(frame, &capability.reference);
    CHECK(active);
    if (!field->present) {
        NLSemanticPlaceView root;
        CHECK(!active->node->field.present &&
              nl_semantic_place_view(c, capability.reference.place, &root) &&
              root.type == replace->type && capability.reference.readable &&
              !capability.reference.occurrence_dependency &&
              replace->result_count == 1 && incoming->result_count == 1 &&
              incoming->type == replace->type);
        if (frame->executing) {
            size_t old, next;
            const char *base = symbol(active->world, active->node->loan.source);
            CHECK(base && known(c, replace->results[0].value, &old) &&
                  known(c, incoming->results[0].value, &next));
            printf("root-write %s %zu %zu\n", base, old, next);
        }
        return true;
    }
    CHECK(field->access == NL_ACCESS_WRITE && field->dependency_compatible &&
          active->node->field.child == field->child &&
          active->node->field.parent == field->parent &&
          active->node->field.index == field->index &&
          active->node->field.child_incarnation == field->child_incarnation &&
          active->node->field.parent_incarnation == field->parent_incarnation);
    CHECK(field->child_fact && field->parent_fact &&
          field->child_post_fact != field->child_fact &&
          field->parent_post_fact != field->parent_fact &&
          replace->type == field->type && incoming->type == field->type &&
          replace->result_count == 1 && incoming->result_count == 1 &&
          replace->results[0].value == field->old_value &&
          incoming->results[0].value == field->new_value);
    if (frame->executing) {
        size_t old, next;
        const char *base = symbol(active->world, active->node->field.base);
        CHECK(base && known(c, field->old_value, &old) &&
              known(c, field->new_value, &next));
        printf("write %s %zu %zu %zu %zu %zu %zu %zu\n", base, field->index,
               old, next, field->child, field->child_fact,
               field->child_post_fact, field->old_value);
    }
    return true;
}

static bool observe_read(const Frame *frame, const NLCheckedNodeView *read)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *actual =
        nl_checked_node_view(f, read->first_argument);
    NLSemanticValueView ref;
    NLSemanticPlaceView place;
    CHECK(actual && actual->result_count == 1 && read->result_count == 1 &&
          read->value_use == NL_VALUE_COPIED &&
          nl_semantic_value_view(c, actual->results[0].value, &ref) &&
          !ref.reference_count && ref.reference.readable &&
          ref.reference.provenance == NL_PROVENANCE_VALID &&
          nl_semantic_place_view(c, ref.reference.place, &place) &&
          place.type == read->type && read->results[0].type == read->type);
    const Loan *loan = active_loan(frame, &ref.reference);
    CHECK(loan && !loan->node->field.present);
    const char *base = symbol(loan->world, loan->node->loan.source);
    CHECK(base);
    size_t value;
    if (frame->executing && known(c, read->results[0].value, &value))
        printf("root-read %s %zu\n", base, value);
    return true;
}

static bool observe_pointer(const Frame *frame, const NLCheckedNodeView *node)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *actual =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticValueView ref, pointer;
    CHECK(actual && actual->result_count == 1 && node->result_count == 1 &&
          nl_semantic_value_view(c, actual->results[0].value, &ref) &&
          nl_semantic_value_view(c, node->results[0].value, &pointer) &&
          active_loan(frame, &ref.reference) && ref.reference.readable &&
          pointer.reference.provenance == NL_PROVENANCE_VALID &&
          pointer.reference.readable && !pointer.reference.scope &&
          pointer.reference.place == ref.reference.place &&
          pointer.reference.incarnation == ref.reference.incarnation);
    if (frame->executing)
        printf("pointer-origin %zu %zu %zu\n", ref.reference.place,
               ref.reference.incarnation, ref.reference.scope);
    return true;
}

static bool observe_call(Observation *o, Frame *frame, NLCheckedNodeId id,
                         const NLCheckedNodeView *call)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = nl_checked_context(f);
    /* The body of an earlier call answers this one. */
    if (call->answered) {
        for (NLCheckedNodeId arg = call->first_argument; arg;
             arg = nl_checked_node_view(f, arg)->next_argument)
            CHECK(observe_node(o, frame, arg));
        return true;
    }
    const NLCheckedFragment *body = nl_h_custody_observe_body(f, id);
    CHECK(body && body == nl_checked_call_body(f, id) &&
          body->h_origin == f->h_origin && c == nl_checked_context(body) &&
          call->function && call->function <= c->function_count &&
          call->function <= NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS);
    const NLFunctionEntry *function = &c->functions[call->function - 1];
    CHECK(function->body == body->body_owner &&
          function->result == call->type &&
          function->count == call->argument_count);
    NLCheckedNodeId arg = call->first_argument;
    const NLSymbolId first = nl_h_custody_exact_formals(f, id);
    NLPlaceId places[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    for (size_t i = 0; i < function->count; ++i) {
        const NLCheckedNodeView *value = nl_checked_node_view(f, arg);
        NLSemanticBindingView formal;
        NLSemanticTypeView type;
        CHECK(value && first &&
              value->parameter_type == function->parameters[i] &&
              value->type == function->parameters[i] &&
              nl_semantic_binding_view(c, first + i, &formal) && formal.place &&
              formal.type == value->type &&
              nl_semantic_type_view(c, formal.type, &type));
        if (type.kind == NL_TYPE_UNIT && !value->result_count) {
            NLSemanticValueView package;
            CHECK(!value->results[0].value && !value->terminates &&
                  nl_semantic_value_view(c, formal.value, &package) &&
                  package.type == formal.type && !package.field_count &&
                  !package.reference_count &&
                  package.dependencies == NL_DEPENDENCY_FREE &&
                  !package.value_dependency_count && !package.scalar_known);
        } else if (type.kind == NL_TYPE_NOMINAL && type.field_count) {
            CHECK(value->result_count == 1);
            if (value->kind == NL_CHECKED_IDENTIFIER) {
                NLSemanticBindingView original;
                CHECK(nl_semantic_binding_view(c, value->symbol, &original) &&
                      original.place != formal.place);
            }
            for (size_t j = 0; j < i; ++j)
                CHECK(places[j] != formal.place);
        } else {
            CHECK(value->result_count == 1 &&
                  formal.value == value->results[0].value);
        }
        if (frame->executing && type.kind == NL_TYPE_UNIT)
            printf("unit-actual %s %zu %zu\n", function->name, i,
                   value->result_count);
        places[i] = formal.place;
        CHECK(observe_node(o, frame, arg));
        arg = value->next_argument;
    }
    const NLCheckedNodeView *block = nl_checked_node_view(body, body->root);
    CHECK(block && !arg);
    if (call->result_count) {
        const NLCheckedResult result =
            block->terminates ? block->returned : block->results[0];
        CHECK(call->result_count == 1 && result.type == call->type &&
              result.value == call->results[0].value);
    }
    const bool canonical = !o->emitted[call->function];
    if (canonical) {
        printf("function %s %zu\n", function->name, call->function);
        for (size_t i = 0; i < function->count; ++i)
            printf("binding %s %s %zu\n", function->name,
                   function->body->parameter_names[i], first + i);
        o->emitted[call->function] = true;
    }
    Frame invoked = {body, body->function_target, function->name, ++o->calls,
                     0,    frame->executing,      canonical,      frame->loan,
                     NULL};
    CHECK(observe_node(o, &invoked, body->root) &&
          invoked.exit_index == nl_control_exits_count(body->exits));
    return true;
}

static bool observe_node(Observation *o, Frame *frame, NLCheckedNodeId id)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    CHECK(n);
    if (n->kind == NL_CHECKED_LINK_READ && !n->field.present)
        return observe_read(frame, n);
    switch (n->kind) {
    case NL_CHECKED_BLOCK:
        for (NLCheckedNodeId item = n->first_item; item;
             item = nl_checked_node_view(f, item)->next_item)
            CHECK(observe_node(o, frame, item));
        return !n->tail || observe_node(o, frame, n->tail);
    case NL_CHECKED_BINDING: {
        const char *name = symbol(c, n->symbol);
        const NLCheckedNodeView *value =
            nl_checked_node_view(f, n->initializer);
        CHECK(name && value && observe_node(o, frame, n->initializer));
        if (frame->canonical)
            printf("binding %s %s %zu\n", frame->function, name, n->symbol);
        if (frame->executing && value->result_count == 1) {
            size_t bits;
            if (known(c, value->results[0].value, &bits))
                printf("value %s %zu %s %zu %zu\n", frame->function,
                       frame->activation, name, bits, value->results[0].value);
        }
        return true;
    }
    case NL_CHECKED_RETURN: {
        CHECK(observe_node(o, frame, n->initializer));
        const NLControlExitView *edge =
            nl_control_exit_view(f->exits, frame->exit_index++);
        CHECK(edge && edge->state && edge->kind == NL_EXIT_RETURN &&
              edge->target == frame->target && edge->count == 1 &&
              edge->values[0].type == n->returned.type &&
              edge->values[0].value == n->returned.value);
        frame->executing = false;
        return true;
    }
    case NL_CHECKED_STATEMENT:
    case NL_CHECKED_AGGREGATE_FIELD:
        return observe_node(o, frame, n->initializer);
    case NL_CHECKED_ASSERT: {
        /* Inspect the checked predicate without predicting runtime trap. */
        Frame predicate = *frame;
        predicate.executing = false;
        return observe_node(o, &predicate, n->initializer);
    }
    case NL_CHECKED_LOOP: {
        NLScalarLoopView iteration;
        CHECK(!frame->executing && nl_control_scalar_loop(f, id, &iteration));
        for (NLCheckedNodeId arg = n->first_argument; arg;
             arg = nl_checked_node_view(f, arg)->next_argument)
            CHECK(observe_node(o, frame, arg));
        Frame body = *frame;
        body.fragment = iteration.body;
        body.iteration = &iteration;
        body.exit_index = 0;
        CHECK(observe_node(o, &body, iteration.body->root) &&
              body.exit_index == nl_control_exits_count(iteration.body->exits));
        if (n->terminates) {
            CHECK(!n->type && !n->result_count && !n->break_edges);
            printf("no-normal-loop %zu %zu\n", iteration.count,
                   n->continue_edges);
        }
        frame->exit_index += n->return_edges;
        return true;
    }
    case NL_CHECKED_BREAK:
    case NL_CHECKED_CONTINUE:
        CHECK(frame->iteration &&
              nl_control_scalar_loop_exit(
                  frame->iteration, f, id, frame->exit_index++,
                  n->kind == NL_CHECKED_BREAK ? NL_EXIT_BREAK
                                              : NL_EXIT_CONTINUE));
        for (NLCheckedNodeId arg = n->initializer; arg;
             arg = nl_checked_node_view(f, arg)->next_argument)
            CHECK(observe_node(o, frame, arg));
        return true;
    case NL_CHECKED_IF: {
        const NLCheckedNodeView *condition =
            nl_checked_node_view(f, n->initializer);
        size_t selected = 0, normals = 0;
        CHECK(condition && observe_node(o, frame, n->initializer));
        CHECK(!frame->executing ||
              (known(c, condition->results[0].value, &selected) &&
               selected <= 1));
        for (size_t index = 0; index < 2; ++index) {
            const NLCheckedFragment *arm = nl_checked_if_arm(f, id, index);
            const NLCheckedNodeView *root =
                nl_checked_node_view(arm, nl_checked_root(arm));
            CHECK(root && root->kind == NL_CHECKED_IF_ARM);
            if (!root->terminates) {
                const NLCheckedResult result =
                    root->result_count ? root->results[0]
                                       : (NLCheckedResult){root->type, 0};
                CHECK(nl_h_custody_normal_if_edge(
                    f, id, index, arm, nl_checked_context(arm), result));
                ++normals;
            }
            Frame branch = *frame;
            branch.fragment = arm;
            branch.executing &= index == (selected ? 0 : 1);
            branch.exit_index = 0;
            CHECK(observe_node(o, &branch, root->initializer) &&
                  branch.exit_index == nl_control_exits_count(arm->exits));
            frame->exit_index += branch.exit_index;
            if (index == (selected ? 0 : 1) && !branch.executing)
                frame->executing = false;
        }
        CHECK(normals == n->normal_arms && n->terminates == !normals);
        return true;
    }
    case NL_CHECKED_LOAN_HEADER: {
        const NLCheckedNodeView *body = nl_checked_node_view(f, n->initializer);
        NLSemanticScopeView scope;
        CHECK(
            body && !body->terminates && body->type == n->type &&
            body->result_count == n->result_count &&
            body->results[0].value == n->results[0].value &&
            n->loan.normal_result_forwarded && n->loan.body_nonescape_proved &&
            nl_semantic_scope_view(c, n->loan.scope, &scope) && !scope.active);
        if (n->field.present) {
            CHECK(n->field.child == n->loan.place);
        } else {
            NLSemanticPlaceView root;
            NLSemanticBindingView original;
            CHECK(n->loan.implicit_local &&
                  (n->loan.access == NL_ACCESS_READ ||
                   n->loan.access == NL_ACCESS_WRITE) &&
                  nl_semantic_binding_view(c, n->loan.source, &original) &&
                  nl_semantic_place_view(c, n->loan.place, &root) &&
                  root.independent_root && root.implicit_local &&
                  root.incarnation == n->loan.incarnation);
            if (n->loan.from_ptr) {
                NLSemanticTypeView type;
                NLSemanticValueView pointer;
                CHECK(n->loan.access == NL_ACCESS_READ &&
                      nl_semantic_type_view(c, original.type, &type) &&
                      type.kind == NL_TYPE_PTR && type.target == root.type &&
                      nl_semantic_value_view(c, original.value, &pointer) &&
                      pointer.type == original.type &&
                      !pointer.reference_count &&
                      pointer.reference.provenance == NL_PROVENANCE_VALID &&
                      pointer.reference.readable && !pointer.reference.scope &&
                      pointer.reference.place == n->loan.place &&
                      pointer.reference.incarnation == n->loan.incarnation);
                if (frame->executing)
                    printf("pointer-reloan %zu %zu %zu %zu\n", n->loan.place,
                           n->loan.incarnation, n->loan.scope,
                           n->loan.ref_symbol);
            } else {
                CHECK(original.place == n->loan.place &&
                      root.type == original.type);
            }
        }
        const Loan active = {n, c, frame->loan};
        frame->loan = &active;
        CHECK(observe_node(o, frame, n->initializer));
        frame->loan = active.outer;
        return true;
    }
    case NL_CHECKED_REPLACE:
        return observe_change(o, frame, n);
    case NL_CHECKED_PTR_FROM_REF:
        return observe_pointer(frame, n);
    case NL_CHECKED_REGISTERED_CALL:
        return observe_call(o, frame, id, n);
    default:
        for (NLCheckedNodeId arg = n->first_argument; arg;
             arg = nl_checked_node_view(f, arg)->next_argument)
            CHECK(observe_node(o, frame, arg));
        return true;
    }
}

int main(int argc, char **argv)
{
    TestNode node = {0};
    const bool names_only = argc == 3 && strcmp(argv[1], "--names-only") == 0;
    if ((!names_only && argc != 2) || !node_checked_load(argv[argc - 1], &node))
        return 1;
    Observation observation = {0};
    Frame entry = {.fragment = node.entry, .executing = !names_only};
    const bool valid =
        nl_h_custody_entry_evidence(node.entry) == NL_ENTRY_EVIDENCE_WORLD &&
        observe_node(&observation, &entry, nl_checked_root(node.entry));
    node_checked_destroy(&node);
    return valid ? 0 : 1;
}
