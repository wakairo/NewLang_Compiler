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

#endif
