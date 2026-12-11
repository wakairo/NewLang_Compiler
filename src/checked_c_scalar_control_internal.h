#ifndef NEWLANG_CHECKED_C_SCALAR_CONTROL_INTERNAL_H
#define NEWLANG_CHECKED_C_SCALAR_CONTROL_INTERNAL_H

/* Transport only primitive values from the existing whole-root result seal.
 * This is not a branch/current/owner issuer. Ordinary IF arms below contain
 * no loans, fields, calls, allocation, mutation, or terminating edges. */
static bool scalar_control_scan(Emit *e, const NLCheckedFragment *f,
                                size_t depth, size_t *budget)
{
    if (!f || depth >= C_DEPTH || nl_checked_node_count(f) > *budget)
        return reject(e);
    *budget -= nl_checked_node_count(f);
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        if (!n)
            return reject(e);
        if (n->kind == NL_CHECKED_MATCH && n->type == e->boolean) {
            if (n->terminates || n->normal_arms != 2 || n->result_count != 1)
                return reject(e);
            e->scalar_control = true;
        }
        if (n->kind == NL_CHECKED_LINK_READ && n->type == e->option &&
            n->field.present && n->field.access == NL_ACCESS_READ) {
            NLSemanticValueView old;
            if (!nl_semantic_value_view(nl_checked_context(f),
                                        n->field.old_value, &old))
                return reject(e);
            if (old.variant == 1)
                ++e->scalar_none_expected;
        }
        const NLCheckedFragment *body = nl_checked_call_body(f, id);
        if (body && !scalar_control_scan(e, body, depth + 1, budget))
            return false;
        if (n->kind == NL_CHECKED_IF || n->kind == NL_CHECKED_MATCH)
            for (size_t a = 0; a < n->item_count; ++a) {
                const NLCheckedFragment *arm =
                    n->kind == NL_CHECKED_IF ? nl_checked_if_arm(f, id, a)
                                             : nl_checked_match_arm(f, id, a);
                if (!scalar_control_scan(e, arm, depth + 1, budget))
                    return false;
            }
    }
    return true;
}

static bool scalar_control_prepare(Emit *e, const NLCheckedFragment *body)
{
    size_t budget = 4096;
    if (!scalar_control_scan(e, body, 0, &budget))
        return false;
    if (!e->scalar_control)
        return true;
    /* Keep the existing two-original producer/receiver route. An optional
     * effect-free None read is counted independently of its write protocol. */
    return nl_h_custody_result_world_present(e->origin_root,
                                             nl_checked_root(e->origin_root)) &&
                   e->allocated && e->two_heap && e->live_tail && !e->custody &&
                   !e->qualified_unchecked && e->scalar_none_expected <= 1
               ? true
               : reject(e);
}

static bool scalar_plain(const NLSemanticContext *c, NLValueId id,
                         NLTypeId type)
{
    NLSemanticValueView v;
    return id && nl_semantic_value_view(c, id, &v) && v.type == type &&
           v.dependencies == NL_DEPENDENCY_FREE && !v.value_dependency_count &&
           !v.reference_count && !v.reference.place && !v.reference.scope &&
           !v.reference.occurrence_dependency && !v.owner_place && !v.domain &&
           !v.allocation_region && !v.slot_place && !v.occupancy.region &&
           !v.aggregate_owner && !v.field_count && !v.variant &&
           !v.sum_payload && !v.sum_owner;
}

/* The same checked scalar body is inlined with fresh C carriers. All
 * actuals are evaluated once in source order; no caller locals are imported. */
static bool scalar_selection_call(Emit *e, Env *env, NLCheckedNodeId id,
                                  const NLCheckedNodeView *call, Value *out)
{
    NLReadonlySelection plan = {0};
    if (!nl_readonly_selection_consumer(e->origin_root, env->artifact, id,
                                        &plan) ||
        env->depth + 1 >= C_DEPTH)
        return reject(e);
    const NLTypeId types[2] = {e->boolean, e->u8};
    Value actuals[2] = {{0}};
    NLCheckedNodeId argument = call->first_argument;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *arg = get(env, argument);
        if (!arg || !expr(e, env, argument, &actuals[i]) ||
            actuals[i].type != types[i] || !actuals[i].temp)
            return reject(e);
        argument = arg->next_argument;
    }
    Env body = {
        .artifact = plan.body, .frame = ++e->frames, .depth = env->depth + 1};
    out->type = e->u8;
    out->temp = ++e->temp;
    if (!put(e, "uint8_t nl_v_%zu;\n{\n", out->temp))
        return false;
    for (size_t i = 0; i < 2; ++i)
        if (!add_local(e, &body, plan.parameters[i], types[i], false) ||
            !put(e, "const uint8_t nl_b_%zu_%zu=nl_v_%zu;\n", body.frame,
                 plan.parameters[i], actuals[i].temp))
            return reject(e);
    const NLCheckedNodeView *root = get(&body, nl_checked_root(plan.body));
    NLCheckedNodeId item = root->first_item;
    for (size_t i = 0; i < root->item_count; ++i) {
        const NLCheckedNodeView *n = get(&body, item);
        Value ignored = {0};
        if (!n || !expr(e, &body, item, &ignored) || ignored.temp)
            return reject(e);
        item = n->next_item;
    }
    Value result = {0};
    if (item || !expr(e, &body, root->tail, &result) || result.type != e->u8 ||
        !result.temp)
        return reject(e);
    return put(e, "nl_v_%zu=nl_v_%zu;\n}\n", out->temp, result.temp);
}

/* The existing readonly-u8 walk admits only a fresh formal and its normal
 * Copy-local chains. Inline that chain using the once-evaluated runtime
 * actual, never a Known summary. T admission still needs its separate actual
 * stateful entry; no H authority enters this callee or escapes an IF arm. */
static bool direct_scalar_call(const Emit *e, const Env *env,
                               const NLCheckedNodeView *call)
{
    const NLCheckedNodeView *receiver = nl_checked_node_view(
        e->direct_receiver_issuer, e->direct_receiver_call);
    return e->direct_h && e->two_heap && e->copy_type && !e->live_tail &&
           !e->custody && !e->current && !e->producer_calls &&
           !e->owner_calls && e->direct_payload_reads == 1 &&
           e->lifecycle[0].stage == 4 && e->lifecycle[1].stage == 4 &&
           !env->stability_scope &&
           env->artifact == e->direct_receiver_issuer && receiver &&
           call->argument_count == 1 &&
           call->span.end_byte < receiver->span.start_byte;
}

static bool scalar_readonly_call(Emit *e, Env *env, NLCheckedNodeId id,
                                 const NLCheckedNodeView *call, Value *out)
{
    if (!e->scalar_issued ||
        (!e->scalar_control && !direct_scalar_call(e, env, call)) ||
        !e->copy_type || env->scalar_read_arm ||
        ++e->scalar_readonly_calls != 1)
        return reject(e);
    if (call->argument_count == 2)
        return scalar_selection_call(e, env, id, call, out);
    if (!nl_readonly_u8_consumer(env->artifact, id))
        return reject(e);
    const NLCheckedNodeView *argument = get(env, call->first_argument);
    const NLSemanticContext *c = nl_checked_context(env->artifact);
    if (!argument || !scalar_plain(c, argument->results[0].value, e->u8) ||
        !scalar_plain(c, call->results[0].value, e->u8))
        return reject(e);
    Value actual = {0};
    if (!expr(e, env, call->first_argument, &actual) || actual.type != e->u8 ||
        !actual.temp)
        return reject(e);
    out->type = e->u8;
    out->temp = ++e->temp;
    return put(e, "const uint8_t nl_v_%zu=nl_v_%zu;\n", out->temp, actual.temp);
}

static bool scalar_read_body(const Emit *e, const NLCheckedFragment *f,
                             const NLCheckedNodeView *b)
{
    const NLCheckedNodeView *l = b ? nl_checked_node_view(f, b->tail) : NULL;
    const NLSemanticContext *c = nl_checked_context(f);
    NLSemanticScopeView scope;
    return b && b->item_count == 0 && b->type == e->u8 && l &&
           l->kind == NL_CHECKED_LOAN_HEADER && l->type == e->u8 &&
           l->result_count == 1 && !l->terminates && !l->loan.implicit_local &&
           !l->loan.is_exclusive && l->loan.access == NL_ACCESS_READ &&
           l->loan.prevent_lifetime_end && l->loan.body_nonescape_proved &&
           l->loan.normal_result_forwarded &&
           nl_semantic_scope_view(c, l->loan.scope, &scope) && !scope.active &&
           scalar_observation(e, &(Env){.artifact = f}, l->initializer);
}

static bool scalar_if_body(const Emit *e, const NLCheckedFragment *f,
                           const NLCheckedNodeView *arm, NLCheckedNodeId id)
{
    const NLCheckedNodeView *b = nl_checked_node_view(f, id);
    if (!e->scalar_control || !arm || arm->kind != NL_CHECKED_IF_ARM ||
        arm->terminates || !scalar_result_type(e, arm->type) ||
        arm->result_count != 1 || !b || b->kind != NL_CHECKED_BLOCK ||
        b->terminates || b->type != arm->type || b->result_count != 1 ||
        arm->results[0].value != b->results[0].value ||
        !scalar_plain(nl_checked_context(f), b->results[0].value, b->type))
        return false;
    const bool read = scalar_read_body(e, f, b);
    size_t loans = 0, refs = 0, fields = 0, loads = 0;
    for (NLCheckedNodeId j = 1; j <= nl_checked_node_count(f); ++j) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, j);
        if (!n || n->terminates)
            return false;
        switch (n->kind) {
        case NL_CHECKED_IF_ARM:
        case NL_CHECKED_BLOCK:
        case NL_CHECKED_BINDING:
        case NL_CHECKED_RECEIVER:
        case NL_CHECKED_STATEMENT:
        case NL_CHECKED_UNIT:
        case NL_CHECKED_U8_LITERAL:
        case NL_CHECKED_USIZE_LITERAL:
        case NL_CHECKED_USIZE_LESS_THAN:
        case NL_CHECKED_USIZE_EQUALITY:
            break;
        case NL_CHECKED_IDENTIFIER:
            if (n->value_use != NL_VALUE_COPIED || n->result_count != 1)
                return false;
            if (n->type == e->u8 || n->type == e->boolean ||
                n->type == e->usize) {
                if (!scalar_plain(nl_checked_context(f), n->results[0].value,
                                  n->type))
                    return false;
            } else {
                NLSemanticTypeView t;
                if (!read ||
                    !nl_semantic_type_view(nl_checked_context(f), n->type,
                                           &t) ||
                    (n->type != e->ptr &&
                     !(t.kind == NL_TYPE_REF && !t.is_exclusive &&
                       t.access == NL_ACCESS_READ &&
                       (t.target == e->node ||
                        t.target ==
                            nl_semantic_domain_type(nl_checked_context(f))))))
                    return false;
            }
            break;
        case NL_CHECKED_LOAN_HEADER:
            if (!read || ++loans != 1)
                return false;
            break;
        case NL_CHECKED_REF_FROM_PTR:
            if (!read || ++refs != 1 || !n->has_reference_result ||
                !n->reference_result.readable || n->reference_result.writable)
                return false;
            break;
        case NL_CHECKED_FIELD_REF:
        case NL_CHECKED_LINK_READ:
            if (!read || !n->field.present || n->field.nominal != e->node ||
                n->field.index != 1 || n->field.type != e->u8 ||
                n->field.access != NL_ACCESS_READ ||
                (n->kind == NL_CHECKED_FIELD_REF ? ++fields : ++loads) != 1)
                return false;
            break;
        default:
            return false;
        }
    }
    return !read || (loans == 1 && refs == 1 && fields == 1 && loads == 1);
}

static bool scalar_if(Emit *e, Env *env, NLCheckedNodeId id,
                      const NLCheckedNodeView *v, Value *out)
{
    const NLCheckedFragment *f = env->artifact;
    const NLCheckedNodeView *condition = get(env, v->initializer);
    if (!e->scalar_control || !e->scalar_issued || v->terminates || v->tail ||
        v->normal_arms != 2 || v->item_count != 2 || v->result_count != 1 ||
        !scalar_result_type(e, v->type) || !condition ||
        condition->kind != NL_CHECKED_IDENTIFIER ||
        condition->type != e->boolean || condition->result_count != 1 ||
        condition->value_use != NL_VALUE_COPIED ||
        !scalar_plain(nl_checked_context(f), condition->results[0].value,
                      e->boolean) ||
        !scalar_plain(nl_checked_context(f), v->results[0].value, v->type))
        return reject(e);
    Value actual = {0};
    if (!expr(e, env, v->initializer, &actual) || !actual.temp ||
        actual.type != e->boolean)
        return reject(e);
    out->type = v->type;
    out->temp = ++e->temp;
    if (!put(e, "uint8_t nl_v_%zu;\nNL_SCALAR_IF_CONDITION(nl_v_%zu);\n",
             out->temp, actual.temp))
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = nl_checked_if_arm(f, id, a);
        const NLCheckedNodeView *root =
            arm ? nl_checked_node_view(arm, nl_checked_root(arm)) : NULL;
        if (!arm || arm->if_parent != f || arm->if_parent_node != id ||
            arm->if_arm_index != a ||
            nl_checked_source(arm) != nl_checked_source(f) ||
            arm->branch_value_prefix != condition->results[0].value || !root ||
            root->type != v->type ||
            !scalar_if_body(e, arm, root, root->initializer) ||
            env->depth + 1 >= C_DEPTH)
            return reject(e);
        Env branch = {.artifact = arm,
                      .parent = env,
                      .prefix = SIZE_MAX,
                      .scalar_prefix = arm->branch_value_prefix,
                      .scalar_read_arm = scalar_read_body(
                          e, arm, nl_checked_node_view(arm, root->initializer)),
                      .frame = ++e->frames,
                      .depth = env->depth + 1};
        if (!(a == 0 ? put(e, "if(nl_v_%zu){\n", actual.temp)
                     : put(e, "}else{\n")))
            return false;
        Value result = {0};
        if (!block(e, &branch, root->initializer, &result) ||
            result.type != v->type || !result.temp ||
            !put(e, "nl_v_%zu=nl_v_%zu;\nNL_SCALAR_IF_RESULT(%zu,nl_v_%zu);\n",
                 out->temp, result.temp, a, out->temp))
            return reject(e);
    }
    return put(e, "}\n");
}

static bool scalar_comparison(Emit *e, Env *env, const NLCheckedNodeView *v,
                              Value *out)
{
    size_t left_value, right_value;
    if (v->kind == NL_CHECKED_USIZE_LITERAL) {
        if (!copy_if_literal(env->artifact, v, e->usize, SIZE_MAX, &left_value))
            return reject(e);
        out->temp = ++e->temp;
        return put(e, "size_t nl_v_%zu=(size_t)UINTMAX_C(%zu);\n", out->temp,
                   left_value);
    }
    const NLCheckedNodeView *left = get(env, v->first_argument),
                            *right =
                                left ? get(env, left->next_argument) : NULL;
    if (v->type != e->boolean || v->argument_count != 2 ||
        v->result_count != 1 || !left || !right || right->next_argument ||
        left->kind != NL_CHECKED_USIZE_LITERAL ||
        right->kind != NL_CHECKED_USIZE_LITERAL ||
        !copy_if_literal(env->artifact, left, e->usize, SIZE_MAX,
                         &left_value) ||
        !copy_if_literal(env->artifact, right, e->usize, SIZE_MAX,
                         &right_value))
        return reject(e);
    const size_t lhs = ++e->temp, rhs = ++e->temp;
    out->temp = ++e->temp;
    return put(e,
               "size_t nl_v_%zu=(size_t)UINTMAX_C(%zu);\n"
               "size_t nl_v_%zu=(size_t)UINTMAX_C(%zu);\n"
               "uint8_t nl_v_%zu=(uint8_t)(nl_v_%zu%s nl_v_%zu);\n",
               lhs, left_value, rhs, right_value, out->temp, lhs,
               v->kind == NL_CHECKED_USIZE_LESS_THAN ? "<" : "==", rhs);
}

static bool scalar_control_preamble(Emit *e)
{
    return (!e->scalar_control && !e->transport_if) ||
           put(e,
               "_Static_assert(SIZE_MAX==UINTMAX_C(%zu),\"usize width\");\n"
               "#ifndef NL_SCALAR_BOOL_RESULT\n"
               "#define NL_SCALAR_BOOL_RESULT(...) ((void)0)\n#endif\n"
               "#ifndef NL_SCALAR_IF_CONDITION\n"
               "#define NL_SCALAR_IF_CONDITION(...) ((void)0)\n#endif\n"
               "#ifndef NL_SCALAR_IF_RESULT\n"
               "#define NL_SCALAR_IF_RESULT(...) ((void)0)\n#endif\n",
               SIZE_MAX);
}

#endif
