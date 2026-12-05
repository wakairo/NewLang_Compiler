#ifndef NEWLANG_C17_COPY_CALL_INTERNAL_H
#define NEWLANG_C17_COPY_CALL_INTERNAL_H

#include "unchecked_ref_internal.h"

/* Plain u8/usize Copy calls use the registered declaration and the actual
 * CHECK-owned BODY at every site. This is an internal CLI lowering plan. It
 * neither issues a receipt nor admits an independently supplied artifact. */
typedef struct {
    size_t id;
    const NLCheckedFragment *body;
    const NLFunctionEntry *declaration;
    NLSymbolId first_formal;
    NLCheckedNodeId ending;
} CopyCallFunction;

typedef struct {
    const NLSemanticContext *context;
    const NLCheckedFragment *visible[NL_SEMANTIC_MAX_ENTRIES];
    CopyCallFunction functions[NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS];
    size_t count;
    NLTypeId unit, u8, usize;
    bool uses_usize;
} CopyCallPlan;

static bool copy_call_scalar(const CopyCallPlan *plan, NLTypeId type)
{
    return type == plan->u8 || type == plan->usize;
}

static bool copy_call_value(const CopyCallPlan *plan,
                            const NLCheckedNodeView *node)
{
    NLSemanticValueView view;
    return node && !node->terminates &&
           (node->type == plan->unit
                ? node->result_count == 0 && node->results[0].value == 0
                : copy_call_scalar(plan, node->type) &&
                      predicate_value_at(plan->context, node, &view));
}

static bool copy_call_same_result(NLCheckedResult a, NLCheckedResult b)
{
    return a.type == b.type && a.value == b.value;
}

static bool copy_call_expression(CopyCallPlan *, const NLCheckedFragment *,
                                 NLCheckedNodeId, size_t, size_t *);

static bool copy_call_copy(const CopyCallPlan *plan, const NLCheckedFragment *f,
                           const NLCheckedNodeView *node)
{
    const NLSymbolId symbol = node->symbol;
    if (node->value_use != NL_VALUE_COPIED || !symbol ||
        symbol > NL_SEMANTIC_MAX_ENTRIES || plan->visible[symbol - 1] != f)
        return false;
    const NLBindingEntry *binding = &plan->context->bindings[symbol - 1];
    NLSemanticValueView before, after;
    return binding->view.type == node->type &&
           binding->view.value != node->results[0].value &&
           predicate_name(f, node->name, binding->name) &&
           nl_semantic_value_view(plan->context, binding->view.value,
                                  &before) &&
           copy_if_plain(before, node->type) &&
           predicate_value_at(plan->context, node, &after) &&
           before.scalar_known == after.scalar_known &&
           before.scalar_value == after.scalar_value;
}

static bool copy_call_binding(CopyCallPlan *plan, const NLCheckedFragment *f,
                              const NLCheckedNodeView *item,
                              const NLCheckedNodeView *init)
{
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(f, item->first_argument);
    const NLSymbolId symbol = item->symbol;
    if (!copy_call_scalar(plan, init->type) || item->argument_count != 1 ||
        !receiver || receiver->kind != NL_CHECKED_RECEIVER ||
        receiver->next_argument || receiver->symbol != symbol ||
        receiver->type != init->type || !symbol ||
        symbol > plan->context->binding_count || plan->visible[symbol - 1])
        return false;
    const NLBindingEntry *binding = &plan->context->bindings[symbol - 1];
    if (!binding->hidden || binding->view.type != init->type ||
        binding->view.value != init->results[0].value ||
        !predicate_name(f, receiver->name, binding->name))
        return false;
    plan->visible[symbol - 1] = f;
    return true;
}

static bool copy_call_body(CopyCallPlan *plan, CopyCallFunction *fn,
                           const NLCheckedNodeView *call, size_t depth)
{
    const NLCheckedFragment *f = fn->body;
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    const NLSyntaxView *syntax =
        nl_syntax_node_view(nl_syntax_tree_root(fn->declaration->body->syntax));
    if (!root || root->kind != NL_CHECKED_BLOCK || !syntax ||
        syntax->kind != NL_SYNTAX_BLOCK ||
        root->span.start_byte != syntax->span.start_byte ||
        root->span.end_byte != syntax->span.end_byte || f->arm_count ||
        f->custody_continuations[0] || f->custody_continuations[1])
        return false;
    const bool unit = call->type == plan->unit;
    size_t seen = 0, calls = 0;
    NLCheckedNodeId end = root->tail;
    for (NLCheckedNodeId id = root->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, id);
        if (!item || ++seen > root->item_count ||
            seen > nl_checked_node_count(f))
            return false;
        const NLCheckedNodeId init = item->initializer;
        if (item->kind == NL_CHECKED_RETURN) {
            const NLCheckedNodeView *value = nl_checked_node_view(f, init);
            if (end || !root->terminates || !f->function_target ||
                nl_control_exits_count(f->exits) != 1 ||
                !predicate_return_exit(f, item, value, 0, f->function_target) ||
                !copy_call_same_result(root->returned, item->returned))
                return false;
            end = init;
        } else {
            if ((item->kind != NL_CHECKED_BINDING &&
                 item->kind != NL_CHECKED_STATEMENT) ||
                !copy_call_expression(plan, f, init, depth, &calls))
                return false;
            if (item->kind == NL_CHECKED_BINDING &&
                !copy_call_binding(plan, f, item,
                                   nl_checked_node_view(f, init)))
                return false;
        }
        id = item->next_item;
    }
    if (seen != root->item_count ||
        (!root->terminates && (root->type != call->type ||
                               root->result_count != call->result_count ||
                               nl_control_exits_count(f->exits))) ||
        (root->terminates && !end) ||
        (!unit && !copy_call_same_result(root->terminates ? root->returned
                                                          : root->results[0],
                                         call->results[0])))
        return false;
    if (end) {
        if (!copy_call_expression(plan, f, end, depth, &calls))
            return false;
        const NLCheckedNodeView *value = nl_checked_node_view(f, end);
        if (value->type != call->type ||
            (!unit &&
             !copy_call_same_result(value->results[0], call->results[0])))
            return false;
    }
    fn->ending = end;
    return (end || unit) && calls == f->body_count;
}

static bool copy_call_invocation(CopyCallPlan *plan, const NLCheckedFragment *f,
                                 NLCheckedNodeId id, size_t depth,
                                 size_t *calls)
{
    const NLSemanticContext *c = plan->context;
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
        if (!actual || !copy_call_scalar(plan, actual->type) ||
            actual->parameter_type != decl->parameters[i] ||
            actual->type != decl->parameters[i] ||
            !copy_call_expression(plan, f, arg, depth + 1, calls))
            return false;
        if (i == 0)
            first = scalar_actual_formal(c, decl->body->parameter_names[i],
                                         actual->results[0]);
        if (!first || first + i > c->binding_count ||
            plan->visible[first + i - 1] ||
            !scalar_formal_matches(&c->bindings[first + i - 1],
                                   decl->body->parameter_names[i],
                                   actual->results[0]))
            return false;
        plan->visible[first + i - 1] = body;
        arg = actual->next_argument;
    }
    if (arg || ++*calls > f->body_count)
        return false;

    CopyCallFunction fn = {.id = call->function,
                           .body = body,
                           .declaration = decl,
                           .first_formal = first};
    if (!copy_call_body(plan, &fn, call, depth + 1))
        return false;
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

static bool copy_call_expression(CopyCallPlan *plan, const NLCheckedFragment *f,
                                 NLCheckedNodeId id, size_t depth,
                                 size_t *calls)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (depth >= NL_SEMANTIC_MAX_DEPTH || !copy_call_value(plan, node))
        return false;
    plan->uses_usize |= node->type == plan->usize;
    switch (node->kind) {
    case NL_CHECKED_UNIT:
        return node->type == plan->unit;
    case NL_CHECKED_IDENTIFIER:
        return copy_call_scalar(plan, node->type) &&
               copy_call_copy(plan, f, node);
    case NL_CHECKED_U8_LITERAL:
        return node->type == plan->u8 &&
               copy_if_literal_value_at(plan->context, node, node->kind,
                                        UINT8_MAX);
    case NL_CHECKED_USIZE_LITERAL:
        return node->type == plan->usize &&
               copy_if_literal_value_at(plan->context, node, node->kind,
                                        SIZE_MAX);
    case NL_CHECKED_REGISTERED_CALL:
        return copy_call_invocation(plan, f, id, depth, calls);
    default:
        return false;
    }
}

static bool copy_call_emit_value(FILE *stream, const NLCheckedFragment *f,
                                 NLCheckedNodeId id)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (node->kind == NL_CHECKED_REGISTERED_CALL)
        return fprintf(stream, "nl_call_%zu", id) >= 0;
    return v1_emit_scalar(stream, node);
}

/* C17 leaves the evaluation order of call arguments unspecified. Emit each
 * actual and its nested calls as separate full expressions before the call. */
static bool copy_call_emit_invocation(FILE *stream, const NLCheckedFragment *f,
                                      NLCheckedNodeId id)
{
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    if (call->kind != NL_CHECKED_REGISTERED_CALL)
        return true;
    NLCheckedNodeId arg = call->first_argument;
    for (size_t i = 0; i < call->argument_count; ++i) {
        const NLCheckedNodeView *actual = nl_checked_node_view(f, arg);
        if (!copy_call_emit_invocation(stream, f, arg) ||
            fprintf(stream, "    const %s nl_actual_%zu_%zu = ",
                    v1_c_scalar_type(f->context, actual->type), id, i) < 0 ||
            !copy_call_emit_value(stream, f, arg) || fputs(";\n", stream) < 0)
            return false;
        arg = actual->next_argument;
    }
    if (fputs("    ", stream) < 0 ||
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
    for (NLCheckedNodeId id = root->first_item; id;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, id);
        if (item->kind == NL_CHECKED_RETURN)
            break;
        const NLCheckedNodeId init = item->initializer;
        const NLCheckedNodeView *value = nl_checked_node_view(f, init);
        if (!copy_call_emit_invocation(stream, f, init))
            return false;
        if (item->kind == NL_CHECKED_BINDING) {
            if (fprintf(stream, "    const %s nl_local_%zu = ",
                        v1_c_scalar_type(f->context, value->type),
                        item->symbol) < 0 ||
                !copy_call_emit_value(stream, f, init) ||
                fprintf(stream, ";\n    (void)nl_local_%zu;\n", item->symbol) <
                    0)
                return false;
        } else if (value->type != unit &&
                   (fputs("    (void)", stream) < 0 ||
                    !copy_call_emit_value(stream, f, init) ||
                    fputs(";\n", stream) < 0))
            return false;
        id = item->next_item;
    }
    if (fn->ending && !copy_call_emit_invocation(stream, f, fn->ending))
        return false;
    if (decl->result == unit)
        return fputs("    return;\n}\n\n", stream) >= 0;
    return fputs("    return ", stream) >= 0 &&
           copy_call_emit_value(stream, f, fn->ending) &&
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
    if (!c || !c->functions || !c->types ||
        (c->binding_count && !c->bindings) || (c->value_count && !c->values) ||
        c->binding_count > NL_SEMANTIC_MAX_ENTRIES ||
        !nl_h_custody_validate(entry) || nl_h_unchecked_present(entry) ||
        nl_h_origin_has_sites(entry))
        return false;
    plan->context = c;
    plan->unit = nl_semantic_unit_type(c);
    plan->u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    plan->usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLCheckedNodeId id = nl_checked_root(entry);
    const NLCheckedNodeView *root = nl_checked_node_view(entry, id);
    size_t calls = 0;
    return root && root->kind == NL_CHECKED_REGISTERED_CALL &&
           root->type == plan->unit && !root->argument_count &&
           predicate_name(entry, root->name, "main") &&
           entry->body_count == 1 &&
           copy_call_expression(plan, entry, id, 0, &calls);
}

#endif
