#ifndef NEWLANG_C17_COPY_CALL_INTERNAL_H
#define NEWLANG_C17_COPY_CALL_INTERNAL_H

#include "unchecked_ref_internal.h"

/* The ordinary Copy lowering walks the actual CHECK-owned BODY and ARM at
 * each site. Its temporary plan does not issue semantic evidence. */
typedef struct {
    size_t id;
    const NLCheckedFragment *body;
    const NLFunctionEntry *declaration;
    NLSymbolId first_formal;
    NLCheckedNodeId ending;
} CopyCallFunction;

typedef struct {
    NLSymbolId visible[NL_SEMANTIC_MAX_ENTRIES];
    size_t visible_count;
    CopyCallFunction functions[NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS];
    size_t count;
    NLTypeId unit, u8, usize, boolean;
    bool uses_usize, has_selection, has_predicate;
} CopyCallPlan;

typedef struct CopyCallFrame {
    const NLCheckedFragment *fragment;
    const struct CopyCallFrame *outer;
    size_t first_local, calls, arms;
} CopyCallFrame;

static bool copy_call_context(const NLSemanticContext *c)
{
    return c && c->functions && c->types &&
           (!c->binding_count || c->bindings) &&
           (!c->value_count || c->values) &&
           c->binding_count <= NL_SEMANTIC_MAX_ENTRIES;
}

static bool copy_call_scalar(const CopyCallPlan *plan, NLTypeId type)
{
    return type == plan->u8 || type == plan->usize || type == plan->boolean;
}

static bool copy_call_value(const CopyCallPlan *plan,
                            const NLCheckedFragment *f,
                            const NLCheckedNodeView *node)
{
    NLSemanticValueView view;
    return node && !node->terminates &&
           (node->type == plan->unit
                ? node->result_count == 0 && node->results[0].value == 0
                : copy_call_scalar(plan, node->type) &&
                      predicate_value(f, node, &view));
}

static bool copy_call_same_result(NLCheckedResult a, NLCheckedResult b)
{
    return a.type == b.type && a.value == b.value;
}

static bool copy_call_expression(CopyCallPlan *, CopyCallFrame *,
                                 NLCheckedNodeId, size_t);

/* A function starts a new lexical frame. Only an IF arm can refer to a
 * surrounding frame, through the prefix of its genuine forked world. */
static const NLCheckedFragment *copy_call_visible(const CopyCallPlan *plan,
                                                  const CopyCallFrame *frame,
                                                  NLSymbolId symbol,
                                                  NLValueId value)
{
    size_t last = plan->visible_count;
    for (; frame; frame = frame->outer) {
        for (size_t i = frame->first_local; i < last; ++i)
            if (plan->visible[i] == symbol)
                return frame->fragment;
        if (frame->outer && value > frame->fragment->branch_value_prefix)
            return NULL;
        last = frame->first_local;
    }
    return NULL;
}

static bool copy_call_copy(const CopyCallPlan *plan, const CopyCallFrame *frame,
                           const NLCheckedNodeView *node)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLSymbolId symbol = node->symbol;
    if (node->value_use != NL_VALUE_COPIED || !symbol ||
        symbol > c->binding_count)
        return false;
    const NLBindingEntry *binding = &c->bindings[symbol - 1];
    const NLValueId original = binding->view.value;
    const NLCheckedFragment *owner =
        copy_call_visible(plan, frame, symbol, original);
    if (!owner || symbol > owner->context->binding_count)
        return false;
    const NLBindingEntry *decl = &owner->context->bindings[symbol - 1];
    NLSemanticValueView before, after, declared;
    return binding->view.type == node->type &&
           original != node->results[0].value &&
           decl->view.type == node->type && decl->view.value == original &&
           decl->view.place == binding->view.place &&
           predicate_name(f, node->name, decl->name) &&
           predicate_name(f, node->name, binding->name) &&
           nl_semantic_value_view(owner->context, original, &declared) &&
           nl_semantic_value_view(c, original, &before) &&
           copy_if_plain(declared, node->type) &&
           copy_if_plain(before, node->type) &&
           predicate_value(f, node, &after) &&
           declared.scalar_known == before.scalar_known &&
           declared.scalar_value == before.scalar_value &&
           before.scalar_known == after.scalar_known &&
           before.scalar_value == after.scalar_value;
}

static bool copy_call_binding(CopyCallPlan *plan, const CopyCallFrame *frame,
                              const NLCheckedNodeView *item,
                              const NLCheckedNodeView *init)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(f, item->first_argument);
    const NLSymbolId symbol = item->symbol;
    if (!copy_call_scalar(plan, init->type) || item->argument_count != 1 ||
        !receiver || receiver->kind != NL_CHECKED_RECEIVER ||
        receiver->next_argument || receiver->symbol != symbol ||
        receiver->type != init->type || !symbol ||
        symbol > f->context->binding_count ||
        plan->visible_count == NL_SEMANTIC_MAX_ENTRIES)
        return false;
    const NLBindingEntry *binding = &f->context->bindings[symbol - 1];
    if (!binding->hidden || binding->view.type != init->type ||
        binding->view.value != init->results[0].value ||
        copy_call_visible(plan, frame, symbol, binding->view.value) ||
        !predicate_name(f, receiver->name, binding->name))
        return false;
    plan->visible[plan->visible_count++] = symbol;
    return true;
}

/* Walk only executed block items. Return is a function exit; this rule
 * requires both IF arms to reach their local join normally. */
static bool copy_call_block(CopyCallPlan *plan, CopyCallFrame *frame,
                            const NLCheckedNodeView *root, bool function,
                            size_t depth, NLCheckedNodeId *ending)
{
    const NLCheckedFragment *f = frame->fragment;
    size_t seen = 0;
    NLCheckedNodeId end = root->tail;
    for (NLCheckedNodeId id = root->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, id);
        if (!item || ++seen > root->item_count ||
            seen > nl_checked_node_count(f) || !item->initializer ||
            item->initializer >= id ||
            (item->next_item && item->next_item <= id))
            return false;
        const NLCheckedNodeId init = item->initializer;
        if (item->kind == NL_CHECKED_RETURN) {
            const NLCheckedNodeView *value = nl_checked_node_view(f, init);
            if (!function || end || !root->terminates || !f->function_target ||
                nl_control_exits_count(f->exits) != 1 ||
                !predicate_return_exit(f, item, value, 0, f->function_target) ||
                !copy_call_same_result(root->returned, item->returned))
                return false;
            end = init;
        } else {
            if (item->terminates || item->type != plan->unit ||
                item->result_count ||
                (item->kind != NL_CHECKED_BINDING &&
                 item->kind != NL_CHECKED_STATEMENT) ||
                !copy_call_expression(plan, frame, init, depth))
                return false;
            if (item->kind == NL_CHECKED_BINDING &&
                !copy_call_binding(plan, frame, item,
                                   nl_checked_node_view(f, init)))
                return false;
        }
        id = item->next_item;
    }
    if (seen != root->item_count ||
        (end && !copy_call_expression(plan, frame, end, depth)))
        return false;
    *ending = end;
    return frame->calls == f->body_count && frame->arms == f->arm_count;
}

static bool copy_call_body(CopyCallPlan *plan, CopyCallFrame *frame,
                           CopyCallFunction *fn, const NLCheckedNodeView *call,
                           size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    const NLSyntaxView *syntax =
        nl_syntax_node_view(nl_syntax_tree_root(fn->declaration->body->syntax));
    if (!root || root->kind != NL_CHECKED_BLOCK || !syntax ||
        syntax->kind != NL_SYNTAX_BLOCK ||
        root->span.start_byte != syntax->span.start_byte ||
        root->span.end_byte != syntax->span.end_byte ||
        f->custody_continuations[0] || f->custody_continuations[1] ||
        !copy_call_block(plan, frame, root, true, depth, &fn->ending))
        return false;
    const bool unit = call->type == plan->unit;
    if ((!root->terminates && (root->type != call->type ||
                               root->result_count != call->result_count ||
                               nl_control_exits_count(f->exits))) ||
        (root->terminates && !fn->ending) ||
        (!unit && !copy_call_same_result(root->terminates ? root->returned
                                                          : root->results[0],
                                         call->results[0])))
        return false;
    if (fn->ending) {
        const NLCheckedNodeView *value = nl_checked_node_view(f, fn->ending);
        if (value->type != call->type ||
            (!unit &&
             !copy_call_same_result(value->results[0], call->results[0])))
            return false;
    }
    return fn->ending || unit;
}

static bool copy_call_invocation(CopyCallPlan *plan, CopyCallFrame *frame,
                                 NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLSemanticContext *c = f->context;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    if (!call->body_backed || call->owner_call.definition.definition_checked ||
        !call->function || call->function > c->function_count)
        return false;
    const NLFunctionEntry *decl = &c->functions[call->function - 1];
    const NLCheckedFragment *body = nl_h_custody_observe_body(f, id);
    if (!body || body->context != c || body->h_origin != f->h_origin ||
        !decl->body || body->body_owner != decl->body || !decl->body->syntax ||
        body->source != decl->body->source ||
        nl_syntax_tree_source(decl->body->syntax) != body->source ||
        decl->kind != NL_CHECKED_REGISTERED_CALL ||
        decl->count != call->argument_count ||
        decl->count != decl->body->count ||
        decl->count > NL_SEMANTIC_MAX_PARAMETERS ||
        (decl->count && !decl->parameters) || decl->result != call->type ||
        decl->caller_effects || decl->hidden_dependencies ||
        decl->owner_receiver || decl->owner_producer ||
        decl->custody_recipient || !predicate_name(f, call->name, decl->name))
        return false;

    NLSymbolId first = 0;
    NLCheckedNodeId arg = call->first_argument;
    /* The checker appends fresh formals contiguously after checking every
     * actual. Anchor the first by its exact Copy package, then match every
     * subsequent position in that same invocation. */
    for (size_t i = 0; i < decl->count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        if (!actual || arg == id || !copy_call_scalar(plan, actual->type) ||
            actual->parameter_type != decl->parameters[i] ||
            actual->type != decl->parameters[i] ||
            !copy_call_expression(plan, frame, arg, depth + 1))
            return false;
        if (i == 0)
            first = scalar_actual_formal(c, decl->body->parameter_names[i],
                                         actual->results[0]);
        if (!first || first + i > c->binding_count ||
            !scalar_formal_matches(&c->bindings[first + i - 1],
                                   decl->body->parameter_names[i],
                                   actual->results[0]))
            return false;
        arg = actual->next_argument;
    }
    if (arg || ++frame->calls > f->body_count ||
        decl->count > NL_SEMANTIC_MAX_ENTRIES - plan->visible_count)
        return false;

    CopyCallFrame entered = {.fragment = body,
                             .first_local = plan->visible_count};
    for (size_t i = 0; i < decl->count; ++i)
        plan->visible[plan->visible_count++] = first + i;
    CopyCallFunction fn = {.id = call->function,
                           .body = body,
                           .declaration = decl,
                           .first_formal = first};
    if (!copy_call_body(plan, &entered, &fn, call, depth + 1))
        return false;
    plan->visible_count = entered.first_local;
    /* All invocations above are checked even though identical registered
     * syntax needs just one C function. Its formals and locals are symbolic. */
    for (size_t i = 0; i < plan->count; ++i)
        if (plan->functions[i].id == call->function)
            return true;
    if (plan->count == NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS)
        return false;
    plan->functions[plan->count++] = fn;
    return true;
}

static bool copy_call_selection(CopyCallPlan *plan, CopyCallFrame *frame,
                                NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeView *condition =
        nl_checked_node_view(f, node->initializer);
    NLSemanticValueView result;
    if (node->type != plan->usize || node->normal_arms != 2 ||
        node->item_count != 2 || node->tail || !condition ||
        condition->type != plan->boolean || node->initializer >= id ||
        !predicate_value(f, node, &result) || node->has_scalar_result ||
        result.scalar_known || result.scalar_value ||
        !copy_call_expression(plan, frame, node->initializer, depth + 1) ||
        frame->arms + 2 > f->arm_count)
        return false;
    frame->arms += 2;
    plan->has_selection = true;
    size_t previous = condition->span.end_byte;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(f, id, i);
        if (!copy_if_arm_origin(f, id, i, arm) ||
            arm->h_origin != f->h_origin || arm->context == f->context ||
            !copy_call_context(arm->context) ||
            arm->branch_value_prefix != condition->results[0].value ||
            node->results[0].value != arm->branch_value_prefix + 1 ||
            nl_control_exits_count(arm->exits) ||
            arm->custody_continuations[0] || arm->custody_continuations[1])
            return false;
        const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
        const NLCheckedNodeView *block =
            root ? nl_checked_node_view(arm, root->initializer) : NULL;
        if (!root || root->kind != NL_CHECKED_IF_ARM ||
            root->type != node->type || !predicate_value(arm, root, &result) ||
            root->span.start_byte < previous ||
            root->span.end_byte > node->span.end_byte || !block ||
            block->kind != NL_CHECKED_BLOCK || block->type != node->type ||
            !predicate_value(arm, block, &result) ||
            !copy_call_same_result(root->results[0], block->results[0]) ||
            block->span.start_byte != root->span.start_byte ||
            block->span.end_byte != root->span.end_byte || !block->tail)
            return false;
        CopyCallFrame branch = {.fragment = arm,
                                .outer = frame,
                                .first_local = plan->visible_count};
        NLCheckedNodeId tail = 0;
        if (!copy_call_block(plan, &branch, block, false, depth + 1, &tail))
            return false;
        const NLCheckedNodeView *value = nl_checked_node_view(arm, tail);
        if (value->type != node->type ||
            !copy_call_same_result(value->results[0], block->results[0]))
            return false;
        plan->visible_count = branch.first_local;
        previous = root->span.end_byte;
    }
    return previous == node->span.end_byte;
}

static bool copy_call_quantity_binary(CopyCallPlan *plan, CopyCallFrame *frame,
                                      NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const NLCheckedNodeId lhs = node->first_argument;
    const NLCheckedNodeView *left = nl_checked_node_view(f, lhs);
    const NLCheckedNodeId rhs = left ? left->next_argument : 0;
    const NLCheckedNodeView *right = nl_checked_node_view(f, rhs);
    if (node->argument_count != 2 || !left || !right || lhs >= rhs ||
        rhs >= id || right->next_argument || left->type != plan->usize ||
        right->type != plan->usize ||
        !copy_call_expression(plan, frame, lhs, depth + 1) ||
        !copy_call_expression(plan, frame, rhs, depth + 1))
        return false;
    plan->has_predicate = true;
    if (node->kind == NL_CHECKED_USIZE_SUBTRACTION)
        return node->type == plan->usize &&
               nl_checked_usize_subtraction_valid(f, id, NULL);
    const NLScalarComparison op = nl_checked_usize_comparison(f->source, node);
    NLSemanticValueView a, b, result;
    if (op == NL_COMPARE_INVALID || node->type != plan->boolean ||
        !node->has_scalar_result ||
        left->span.start_byte != node->span.start_byte ||
        right->span.end_byte != node->span.end_byte ||
        left->span.end_byte > node->name.start_byte ||
        node->name.end_byte > right->span.start_byte ||
        !predicate_value(f, left, &a) || !predicate_value(f, right, &b) ||
        !predicate_value(f, node, &result))
        return false;
    const bool known = a.scalar_known && b.scalar_known;
    return result.scalar_known == known &&
           result.scalar_value ==
               (known &&
                nl_comparison_truth(op, a.scalar_value, b.scalar_value));
}

static bool copy_call_expression(CopyCallPlan *plan, CopyCallFrame *frame,
                                 NLCheckedNodeId id, size_t depth)
{
    const NLCheckedFragment *f = frame->fragment;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (depth >= NL_SEMANTIC_MAX_DEPTH || !copy_call_value(plan, f, node))
        return false;
    plan->uses_usize |= node->type == plan->usize;
    plan->has_predicate |= node->type == plan->boolean;
    switch (node->kind) {
    case NL_CHECKED_UNIT:
        return node->type == plan->unit;
    case NL_CHECKED_IDENTIFIER:
        return copy_call_scalar(plan, node->type) &&
               copy_call_copy(plan, frame, node);
    case NL_CHECKED_U8_LITERAL:
        return node->type == plan->u8 &&
               copy_if_literal_value_at(f->context, node, node->kind,
                                        UINT8_MAX);
    case NL_CHECKED_USIZE_LITERAL:
        return node->type == plan->usize &&
               copy_if_literal_value_at(f->context, node, node->kind, SIZE_MAX);
    case NL_CHECKED_REGISTERED_CALL:
        return copy_call_invocation(plan, frame, id, depth);
    case NL_CHECKED_IF:
        return copy_call_selection(plan, frame, id, depth);
    case NL_CHECKED_USIZE_EQUALITY:
    case NL_CHECKED_USIZE_LESS_THAN:
    case NL_CHECKED_USIZE_COMPARISON:
    case NL_CHECKED_USIZE_SUBTRACTION:
        return copy_call_quantity_binary(plan, frame, id, depth);
    default:
        return false;
    }
}

static bool copy_call_emit_value(FILE *stream, const NLCheckedFragment *f,
                                 NLCheckedNodeId id, size_t depth)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (node->kind == NL_CHECKED_REGISTERED_CALL)
        return fprintf(stream, "nl_call_%zu", id) >= 0;
    if (node->kind == NL_CHECKED_IF)
        return fprintf(stream, "nl_if_value_%zu_%zu", depth, id) >= 0;
    if (node->kind == NL_CHECKED_USIZE_SUBTRACTION ||
        nl_checked_usize_comparison_kind(node->kind))
        return fprintf(stream, "nl_binary_%zu", id) >= 0;
    return v1_emit_scalar(stream, node);
}

static bool copy_call_emit_expression(FILE *, const NLCheckedFragment *,
                                      NLCheckedNodeId, size_t, NLTypeId);

/* C17 leaves the evaluation order of call arguments unspecified. Emit each
 * actual and its nested calls as separate full expressions before the call. */
static bool copy_call_emit_invocation(FILE *stream, const NLCheckedFragment *f,
                                      NLCheckedNodeId id, size_t depth,
                                      NLTypeId unit)
{
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    NLCheckedNodeId arg = call->first_argument;
    for (size_t i = 0; i < call->argument_count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        if (!copy_call_emit_expression(stream, f, arg, depth, unit) ||
            !v0_indent(stream, depth) ||
            fprintf(stream, "const %s nl_actual_%zu_%zu = ",
                    v1_c_scalar_type(f->context, actual->type), id, i) < 0 ||
            !copy_call_emit_value(stream, f, arg, depth) ||
            fputs(";\n", stream) < 0)
            return false;
        arg = actual->next_argument;
    }
    if (!v0_indent(stream, depth) ||
        (call->result_count &&
         fprintf(stream, "const %s nl_call_%zu = ",
                 v1_c_scalar_type(f->context, call->type), id) < 0) ||
        fprintf(stream, "nl_fn_%zu(", call->function) < 0)
        return false;
    for (size_t i = 0; i < call->argument_count; ++i)
        if (fprintf(stream, "%snl_actual_%zu_%zu", i ? ", " : "", id, i) < 0)
            return false;
    return fputs(");\n", stream) >= 0;
}

static bool copy_call_emit_items(FILE *stream, const NLCheckedFragment *f,
                                 const NLCheckedNodeView *block, size_t depth,
                                 NLTypeId unit)
{
    for (NLCheckedNodeId id = block->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, id);
        if (item->kind == NL_CHECKED_RETURN)
            break;
        const NLCheckedNodeId init = item->initializer;
        const NLCheckedNodeView *value = nl_checked_node_view(f, init);
        if (!copy_call_emit_expression(stream, f, init, depth, unit))
            return false;
        if (item->kind == NL_CHECKED_BINDING) {
            if (!v0_indent(stream, depth) ||
                fprintf(stream, "const %s nl_local_%zu = ",
                        v1_c_scalar_type(f->context, value->type),
                        item->symbol) < 0 ||
                !copy_call_emit_value(stream, f, init, depth) ||
                fputs(";\n", stream) < 0 || !v0_indent(stream, depth) ||
                fprintf(stream, "(void)nl_local_%zu;\n", item->symbol) < 0)
                return false;
        } else if (value->type != unit &&
                   (!v0_indent(stream, depth) || fputs("(void)", stream) < 0 ||
                    !copy_call_emit_value(stream, f, init, depth) ||
                    fputs(";\n", stream) < 0)) {
            return false;
        }
        id = item->next_item;
    }
    return true;
}

static bool copy_call_emit_selection(FILE *stream, const NLCheckedFragment *f,
                                     NLCheckedNodeId id, size_t depth,
                                     NLTypeId unit)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (!copy_call_emit_expression(stream, f, node->initializer, depth, unit) ||
        !v0_indent(stream, depth) ||
        fprintf(stream, "size_t nl_if_value_%zu_%zu;\n", depth, id) < 0 ||
        !v0_indent(stream, depth) || fputs("if (", stream) < 0 ||
        !copy_call_emit_value(stream, f, node->initializer, depth) ||
        fputs(") {\n", stream) < 0)
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_if_arm(f, id, i);
        const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
        const NLCheckedNodeView *block =
            nl_checked_node_view(arm, root->initializer);
        if (!copy_call_emit_items(stream, arm, block, depth + 1, unit) ||
            !copy_call_emit_expression(stream, arm, block->tail, depth + 1,
                                       unit) ||
            !v0_indent(stream, depth + 1) ||
            fprintf(stream, "nl_if_value_%zu_%zu = ", depth, id) < 0 ||
            !copy_call_emit_value(stream, arm, block->tail, depth + 1) ||
            fputs(";\n", stream) < 0 || !v0_indent(stream, depth) ||
            fputs(i ? "}\n" : "} else {\n", stream) < 0)
            return false;
    }
    return true;
}

static bool copy_call_emit_binary(FILE *stream, const NLCheckedFragment *f,
                                  NLCheckedNodeId id, size_t depth,
                                  NLTypeId unit)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    const bool subtraction = node->kind == NL_CHECKED_USIZE_SUBTRACTION;
    const char *op = subtraction
                         ? "-"
                         : nl_comparison_spelling(
                               nl_checked_usize_comparison(f->source, node));
    const NLCheckedNodeId lhs = node->first_argument;
    const NLCheckedNodeId rhs = nl_checked_node_view(f, lhs)->next_argument;
    return op && copy_call_emit_expression(stream, f, lhs, depth, unit) &&
           copy_call_emit_expression(stream, f, rhs, depth, unit) &&
           v0_indent(stream, depth) &&
           fprintf(stream, "const %s nl_binary_%zu = ",
                   subtraction ? "size_t" : "_Bool", id) >= 0 &&
           copy_call_emit_value(stream, f, lhs, depth) &&
           fprintf(stream, " %s ", op) >= 0 &&
           copy_call_emit_value(stream, f, rhs, depth) &&
           fputs(";\n", stream) >= 0;
}

static bool copy_call_emit_expression(FILE *stream, const NLCheckedFragment *f,
                                      NLCheckedNodeId id, size_t depth,
                                      NLTypeId unit)
{
    const NLCheckedKind kind = nl_checked_node_view(f, id)->kind;
    if (kind == NL_CHECKED_REGISTERED_CALL)
        return copy_call_emit_invocation(stream, f, id, depth, unit);
    if (kind == NL_CHECKED_IF)
        return copy_call_emit_selection(stream, f, id, depth, unit);
    if (kind == NL_CHECKED_USIZE_SUBTRACTION ||
        nl_checked_usize_comparison_kind(kind))
        return copy_call_emit_binary(stream, f, id, depth, unit);
    return true;
}

static bool copy_call_emit_function(FILE *stream, const CopyCallFunction *fn,
                                    NLTypeId unit, bool definition)
{
    const NLCheckedFragment *f = fn->body;
    const NLFunctionEntry *decl = fn->declaration;
    if (fprintf(stream, "static %s nl_fn_%zu(",
                decl->result == unit
                    ? "void"
                    : v1_c_scalar_type(f->context, decl->result),
                fn->id) < 0 ||
        (!decl->count && fputs("void", stream) < 0))
        return false;
    for (size_t i = 0; i < decl->count; ++i)
        if (fprintf(stream, "%sconst %s nl_local_%zu", i ? ", " : "",
                    v1_c_scalar_type(f->context, decl->parameters[i]),
                    fn->first_formal + i) < 0)
            return false;
    if (!definition)
        return fputs(");\n", stream) >= 0;
    if (fputs(")\n{\n", stream) < 0)
        return false;
    for (size_t i = 0; i < decl->count; ++i)
        if (fprintf(stream, "    (void)nl_local_%zu;\n", fn->first_formal + i) <
            0)
            return false;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    if (!copy_call_emit_items(stream, f, root, 1, unit) ||
        (fn->ending &&
         !copy_call_emit_expression(stream, f, fn->ending, 1, unit)))
        return false;
    if (decl->result == unit)
        return fputs("    return;\n}\n\n", stream) >= 0;
    return fputs("    return ", stream) >= 0 &&
           copy_call_emit_value(stream, f, fn->ending, 1) &&
           fputs(";\n}\n\n", stream) >= 0;
}

static bool copy_call_emit(FILE *stream, const CopyCallPlan *plan,
                           size_t entry_function)
{
    const NLNominalUsizeTarget native = nl_native_usize_target();
    if (fputs("#include <stdint.h>\n\n" NL_C17_U8_TARGET_GUARD, stream) < 0 ||
        (plan->uses_usize && !emit_usize_target(stream, &native, false)))
        return false;
    for (size_t i = 0; i < plan->count; ++i)
        if (!copy_call_emit_function(stream, &plan->functions[i], plan->unit,
                                     false))
            return false;
    if (fputc('\n', stream) == EOF)
        return false;
    for (size_t i = 0; i < plan->count; ++i)
        if (!copy_call_emit_function(stream, &plan->functions[i], plan->unit,
                                     true))
            return false;
    return fprintf(stream,
                   "int main(void)\n{\n    nl_fn_%zu();\n    return 0;\n}\n",
                   entry_function) >= 0;
}

static bool copy_call_prepare(CopyCallPlan *plan,
                              const NLCheckedFragment *entry)
{
    const NLSemanticContext *c = nl_checked_context(entry);
    /* Pure calls need the real owned BODY graph, with no unchecked read or H
     * site. They do not consume the separate qualified result-world seal. */
    if (!copy_call_context(c) || !nl_h_custody_validate(entry) ||
        nl_h_unchecked_present(entry) || nl_h_origin_has_sites(entry))
        return false;
    plan->unit = nl_semantic_unit_type(c);
    plan->u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    plan->usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    plan->boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    const NLCheckedNodeId id = nl_checked_root(entry);
    const NLCheckedNodeView *root = nl_checked_node_view(entry, id);
    CopyCallFrame frame = {.fragment = entry};
    return root && root->kind == NL_CHECKED_REGISTERED_CALL &&
           root->type == plan->unit && !root->argument_count &&
           predicate_name(entry, root->name, "main") &&
           entry->body_count == 1 &&
           copy_call_expression(plan, &frame, id, 0) &&
           /* Keep the selected predicate extension tied to quantity IF. */
           (plan->has_selection || !plan->has_predicate);
}

#endif
