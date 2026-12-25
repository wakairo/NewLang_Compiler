#ifndef NEWLANG_C17_NOMINAL_INTERNAL_H
#define NEWLANG_C17_NOMINAL_INTERNAL_H

/* Included by the ordinary C17 driver. All source and world storage below
 * borrows the existing CHECK-issued BODY/result seal. */
static bool nominal_c17_type(const NLSemanticContext *c, NLTypeId id,
                             NLNominalLayout *layout)
{
    if (!nl_nominal_instance(c, id))
        return false;
    const NLTypeEntry *type = &c->types[id - 1];
    const NLNominalFamily *family = c->nominal_family;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    const NLTypeId byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (nl_nominal_lookup(c, type->nominal_argument) != id ||
        (type->nominal_argument == usize && !nl_nominal_usize_target(c)) ||
        type->view.kind != NL_TYPE_NOMINAL || !type->view.layout_known ||
        !type->view.is_copy || !type->view.is_discardable ||
        type->view.field_count != family->field_count ||
        !nl_nominal_layout(c, type->field_types, type->view.field_count,
                           layout) ||
        type->view.size != layout->size ||
        type->view.alignment != layout->alignment)
        return false;
    for (size_t i = 0; i < family->field_count; ++i) {
        const NLTypeId fixed = family->fields[i].type;
        const NLTypeId field = type->field_types[i];
        if (field != (fixed ? fixed : type->nominal_argument) ||
            (field != u8 && field != byte && field != usize) ||
            strcmp(type->field_names[i], family->fields[i].name) != 0)
            return false;
    }
    return true;
}

static const NLCheckedNodeView *
nominal_earlier_binding(const NLCheckedFragment *f, NLCheckedNodeId before,
                        NLSymbolId symbol, NLTypeId type)
{
    const NLCheckedNodeView *block =
        nl_checked_node_view(f, nl_checked_root(f));
    for (NLCheckedNodeId id = block->first_item; id && id != before;) {
        const NLCheckedNodeView *binding = nl_checked_node_view(f, id);
        for (NLCheckedNodeId arg = binding->first_argument; arg;) {
            const NLCheckedNodeView *r = nl_checked_node_view(f, arg);
            if (r->kind == NL_CHECKED_RECEIVER && r->symbol == symbol &&
                r->type == type)
                return binding;
            arg = r->next_argument;
        }
        id = binding->next_item;
    }
    return NULL;
}

static bool nominal_scalar_value(const NLCheckedFragment *f,
                                 const NLCheckedNodeView *value, NLTypeId type)
{
    const NLSemanticContext *c = nl_checked_context(f);
    NLSemanticValueView actual;
    if (!value || value->type != type ||
        !address_scalar_view(c, value, &actual) || !actual.scalar_known)
        return false;
    if (type != nl_semantic_core_type(c, NL_TYPE_USIZE))
        return actual.scalar_value <= UINT8_MAX;
    const NLNominalUsizeTarget *target = nl_nominal_usize_target(c);
    return target && actual.scalar_value <= target->maximum &&
           (value->kind != NL_CHECKED_USIZE_LITERAL ||
            (value->has_scalar_result && value->scalar_result.type == type &&
             value->scalar_result.known &&
             value->scalar_result.value == actual.scalar_value));
}

static NLPlaceId nominal_receiver(const NLCheckedFragment *f,
                                  const NLCheckedNodeView *r, NLTypeId type,
                                  NLValueId value)
{
    const NLSemanticContext *c = nl_checked_context(f);
    NLSemanticBindingView binding;
    NLSemanticPlaceView place;
    if (!r || r->kind != NL_CHECKED_RECEIVER || r->type != type ||
        r->value_use != NL_VALUE_RECEIVED ||
        !nl_semantic_binding_view(c, r->symbol, &binding) ||
        binding.type != type || binding.value != value ||
        !nl_semantic_place_view(c, binding.place, &place) ||
        place.type != type || !place.independent_root ||
        place.parent_aggregate || !place.incarnation)
        return 0;
    return binding.place;
}

static bool nominal_construction(const NLCheckedFragment *f, NLCheckedNodeId at,
                                 const NLCheckedNodeView *v, NLPlaceId original,
                                 NLSymbolId producer)
{
    const NLSemanticContext *c = nl_checked_context(f);
    NLNominalLayout layout;
    NLSemanticValueView package;
    NLSemanticPlaceView parent;
    if (!nominal_c17_type(c, v->type, &layout) || v->result_count != 1 ||
        v->results[0].type != v->type ||
        !nl_semantic_value_view(c, v->results[0].value, &package) ||
        package.type != v->type ||
        !nl_semantic_place_view(c, original, &parent))
        return false;
    const NLTypeEntry *type = &c->types[v->type - 1];
    if (package.field_count != type->view.field_count ||
        v->argument_count != package.field_count)
        return false;

    bool seen[NL_SEMANTIC_MAX_FIELDS] = {false};
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    NLCheckedNodeId id = v->first_argument;
    for (size_t i = 0; i < package.field_count; ++i) {
        const NLCheckedNodeView *field = nl_checked_node_view(f, id);
        if (!field || field->kind != NL_CHECKED_AGGREGATE_FIELD ||
            field->field_index >= package.field_count ||
            seen[field->field_index])
            return false;
        const size_t index = field->field_index;
        const NLTypeId member = type->field_types[index];
        const NLCheckedNodeView *init =
            nl_checked_node_view(f, field->initializer);
        if (field->type != member || !nominal_scalar_value(f, init, member) ||
            package.fields[index] != init->results[0].value)
            return false;
        if (member == usize) {
            if (init->kind != NL_CHECKED_USIZE_LITERAL)
                return false;
        } else if (init->kind == NL_CHECKED_IDENTIFIER) {
            if (!address_name(init, member) ||
                !nominal_earlier_binding(f, at, init->symbol, member) ||
                (member == nl_semantic_core_type(c, NL_TYPE_BYTE) &&
                 init->symbol != producer))
                return false;
        } else if (init->kind != NL_CHECKED_U8_LITERAL ||
                   member != nl_semantic_core_type(c, NL_TYPE_U8)) {
            return false;
        }
        /* Scope exit retires the places. The sealed history still relates
         * each fixed child to this originally bound parent and its generation.
         */
        size_t children = 0;
        for (size_t j = 0; j < c->place_count; ++j) {
            const NLSemanticPlaceView *child = &c->places[j];
            if (child->parent_aggregate == original &&
                child->parent_incarnation == parent.incarnation &&
                child->parent_field_index == index && child->type == member &&
                child->incarnation && !child->independent_root)
                ++children;
        }
        if (children != 1)
            return false;
        seen[index] = true;
        id = field->next_argument;
    }
    return id == 0;
}

static bool nominal_destructuring(const NLCheckedFragment *f,
                                  NLCheckedNodeId at,
                                  const NLCheckedNodeView *v)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *rhs = nl_checked_node_view(f, v->initializer);
    NLSemanticBindingView original;
    NLSemanticValueView copy;
    if (!rhs || rhs->kind != NL_CHECKED_IDENTIFIER ||
        rhs->value_use != NL_VALUE_COPIED || rhs->result_count != 1 ||
        rhs->type != rhs->results[0].type ||
        !nl_nominal_instance(c, rhs->type) ||
        !nominal_earlier_binding(f, at, rhs->symbol, rhs->type) ||
        !nl_semantic_binding_view(c, rhs->symbol, &original) ||
        original.type != rhs->type || original.value == rhs->results[0].value ||
        !nl_semantic_value_view(c, rhs->results[0].value, &copy) ||
        copy.type != rhs->type ||
        copy.field_count != c->types[rhs->type - 1].view.field_count ||
        copy.field_count != v->argument_count)
        return false;
    const NLTypeEntry *type = &c->types[rhs->type - 1];
    bool seen[NL_SEMANTIC_MAX_FIELDS] = {false};
    NLCheckedNodeId arg = v->first_argument;
    for (size_t i = 0; i < copy.field_count; ++i) {
        const NLCheckedNodeView *r = nl_checked_node_view(f, arg);
        if (!r || r->field_index >= copy.field_count || seen[r->field_index] ||
            !nominal_receiver(f, r, type->field_types[r->field_index],
                              copy.fields[r->field_index]))
            return false;
        seen[r->field_index] = true;
        arg = r->next_argument;
    }
    return arg == 0;
}

static bool nominal_c17_main(const NLCheckedFragment *entry, NLCheckedNodeId id,
                             V0Program *p)
{
    if (p->u8_export || !nl_h_custody_result_world_present(entry, id) ||
        !nl_h_custody_result_valid(entry, id))
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(entry, id);
    const NLCheckedFragment *body = nl_checked_call_body(entry, id);
    const NLSemanticContext *c = nl_checked_context(body);
    if (!call || !c || !c->nominal_family ||
        call->kind != NL_CHECKED_REGISTERED_CALL || !call->body_backed ||
        call->terminates || call->argument_count || call->result_count ||
        call->type != p->unit || !call->function ||
        call->function != c->nominal_family->function ||
        call->function > c->function_count || !body->body_owner ||
        body->body_owner != c->functions[call->function - 1].body)
        return false;
    const NLCheckedNodeView *block =
        nl_checked_node_view(body, nl_checked_root(body));
    const NLCheckedNodeView *tail =
        block ? nl_checked_node_view(body, block->tail) : NULL;
    if (!block || block->kind != NL_CHECKED_BLOCK || block->type != p->unit ||
        block->terminates || block->result_count ||
        (tail && tail->kind != NL_CHECKED_UNIT))
        return false;

    const NLTypeId byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    bool uses_usize = false;
    NLSymbolId producer = 0;
    const NLCheckedNodeView *pattern = NULL;
    for (NLCheckedNodeId item = block->first_item; item;) {
        const NLCheckedNodeView *v = nl_checked_node_view(body, item);
        if (v->kind == NL_CHECKED_AGGREGATE_BINDING) {
            if (pattern || !nominal_destructuring(body, item, v))
                return false;
            pattern = v;
        } else if (v->kind == NL_CHECKED_BINDING && v->argument_count == 1) {
            const NLCheckedNodeView *init =
                nl_checked_node_view(body, v->initializer);
            const NLCheckedNodeView *r =
                nl_checked_node_view(body, v->first_argument);
            if (!init || init->result_count != 1 || !r ||
                r->symbol != v->symbol || init->results[0].type != init->type ||
                r->next_argument)
                return false;
            const NLPlaceId place =
                nominal_receiver(body, r, init->type, init->results[0].value);
            if (!place)
                return false;
            if (init->kind == NL_CHECKED_AGGREGATE) {
                if (pattern ||
                    !nominal_construction(body, item, init, place, producer))
                    return false;
                uses_usize |=
                    c->types[init->type - 1].nominal_argument == usize;
            } else if (init->kind == NL_CHECKED_NUMERIC_CONVERSION) {
                if (pattern || producer || init->type != byte ||
                    !gate_numeric_conversion(body, v->initializer, p))
                    return false;
                producer = v->symbol;
            } else if (init->kind == NL_CHECKED_IDENTIFIER) {
                if (!pattern ||
                    (init->type != p->u8 && init->type != byte &&
                     init->type != usize) ||
                    !nominal_scalar_value(body, init, init->type) ||
                    !address_name(init, init->type) ||
                    nominal_earlier_binding(body, item, init->symbol,
                                            init->type) != pattern)
                    return false;
            } else if (pattern || init->kind != NL_CHECKED_U8_LITERAL ||
                       !nominal_scalar_value(body, init, p->u8)) {
                return false;
            }
        } else {
            return false;
        }
        item = v->next_item;
    }
    const V0Function function = {
        .function = call->function,
        .body = body,
        .result = p->unit,
    };
    if (!v0_record_function(p, &function))
        return false;
    p->nominal_body = body;
    p->uses_usize |= uses_usize;
    return true;
}

static bool emit_nominal_carrier(FILE *stream, const NLSemanticContext *c,
                                 NLTypeId id, const NLTypeId *fields,
                                 size_t count, const NLNominalLayout *layout)
{
    if (fputs("typedef struct { ", stream) < 0)
        return false;
    for (size_t i = 0; i < count; ++i) {
        const bool domain = fields[i] == nl_semantic_domain_type(c);
        const bool handle =
            !domain && (nl_product_owner_member(c, fields[i]) ||
                        c->types[fields[i] - 1].view.kind == NL_TYPE_PTR);
        const bool nested =
            c->types[fields[i] - 1].view.kind == NL_TYPE_NOMINAL ||
            nl_link_type(c, fields[i]);
        if (domain || handle) {
            if (fprintf(stream, "%s f%zu; ", domain ? "uint8_t" : "uintptr_t",
                        i) < 0)
                return false;
            continue;
        }
        if (nested ? fprintf(stream, "nl_type_%zu f%zu; ", fields[i], i) < 0
                   : fprintf(stream, "%s f%zu; ",
                             nl_heap_array_type(c, fields[i])
                                 ? "nl_heap_array"
                                 : v1_c_scalar_type(c, fields[i]),
                             i) < 0)
            return false;
    }
    if (fprintf(stream,
                "} nl_type_%zu;\n"
                "_Static_assert(sizeof(nl_type_%zu) == %zu && "
                "_Alignof(nl_type_%zu) == %zu, \"NewLang nominal target "
                "layout\");\n",
                id, id, layout->size, id, layout->alignment) < 0)
        return false;
    for (size_t i = 0; i < count; ++i)
        if (fprintf(stream,
                    "_Static_assert(offsetof(nl_type_%zu, f%zu) == %zu, "
                    "\"NewLang nominal field layout\");\n",
                    id, i, layout->field_offsets[i]) < 0)
            return false;
    return true;
}

static bool emit_nominal_types(FILE *stream, const V0Program *p)
{
    if (!p->nominal_body)
        return true;
    const NLSemanticContext *c = nl_checked_context(p->nominal_body);
    if (fputs("#include <stddef.h>\n", stream) < 0)
        return false;
    for (NLTypeId id = 1; id <= c->type_count; ++id) {
        if (!nl_nominal_instance(c, id))
            continue;
        NLNominalLayout layout;
        const NLTypeEntry *entry = &c->types[id - 1];
        if (!nominal_c17_type(c, id, &layout) ||
            !emit_nominal_carrier(stream, c, id, entry->field_types,
                                  entry->view.field_count, &layout))
            return false;
    }
    return fputc('\n', stream) != EOF;
}
#endif
