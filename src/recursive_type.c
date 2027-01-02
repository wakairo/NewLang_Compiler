#include "semantic_internal.h"
#include <stdlib.h>
#include <string.h>

/* A link needs only the identity of its target. The members follow. */
NLCheckStatus nl_link_header(NLSemanticContext *c, const char *name,
                             NLTypeId *out)
{
    const NLCheckStatus s = nl_sem_nominal(c, name, false, false, out);
    if (s == NL_CHECK_OK) {
        c->types[*out - 1].incomplete = true;
        c->types[*out - 1].linked = true;
    }
    return s;
}

NLCheckStatus nl_recursive_option(NLSemanticContext *c, NLTypeId ptr,
                                  NLTypeId *out)
{
    if (ptr == 0 || ptr > c->type_count)
        return NL_CHECK_INTERNAL_ERROR;
    const NLSemanticTypeView p = c->types[ptr - 1].view;
    const bool link = nl_root_pointer_type(c, ptr);
    if (p.kind != NL_TYPE_PTR || p.target == 0 || p.target > c->type_count ||
        !link)
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].option_target == ptr) {
            *out = i + 1;
            return NL_CHECK_OK;
        }
    if (c->type_count >= NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    NLTypeEntry option = {.option_target = ptr,
                          .view = {.kind = NL_TYPE_SUM,
                                   .is_copy = p.is_copy,
                                   .is_discardable = p.is_discardable,
                                   .variant_count = 2}};
    const NLSumVariant variants[] = {{"None", 0}, {"Some", ptr}};
    if (link) {
        const NLTypeId payloads[] = {0, ptr};
        NLSumLayout layout;
        if (!nl_ordinary_sum_layout(c, payloads, 2, &layout))
            return NL_CHECK_SEMANTIC_UNSUPPORTED;
        option.ordinary_sum_depth = 2;
        option.view.layout_known = true;
        option.view.size = layout.size;
        option.view.alignment = layout.alignment;
    }
    const NLCheckStatus status = nl_sem_set_variants(&option, variants, 2);
    if (status != NL_CHECK_OK)
        return status;
    NLTypeEntry *const table =
        realloc(c->types, (c->type_count + 1) * sizeof(*table));
    if (table == NULL) {
        free(option.variant_types);
        return NL_CHECK_OUT_OF_MEMORY;
    }
    c->types = table;
    c->types[c->type_count++] = option;
    *out = c->type_count;
    return NL_CHECK_OK;
}

bool nl_recursive_value_type(const NLSemanticContext *c, NLTypeId type)
{
    if (type == 0 || type > c->type_count || c->types[type - 1].incomplete)
        return false;
    const NLTypeEntry t = c->types[type - 1];
    if (t.option_target != 0)
        return nl_recursive_value_type(c, t.option_target);
    if (t.view.kind == NL_TYPE_PTR || t.view.kind == NL_TYPE_REF ||
        t.view.kind == NL_TYPE_SLOT)
        return nl_recursive_value_type(c, t.view.target);
    return true;
}
NLCheckStatus nl_recursive_validate(const NLSemanticContext *c)
{
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].incomplete)
            return NL_CHECK_SEMANTIC_ERROR;
    return NL_CHECK_OK;
}
bool nl_semantic_type_completion(const NLSemanticContext *c, NLTypeId type,
                                 bool *out)
{
    if (c == NULL || out == NULL || type == 0 || type > c->type_count ||
        c->types[type - 1].view.kind != NL_TYPE_NOMINAL)
        return false;
    *out = !c->types[type - 1].incomplete;
    return true;
}
