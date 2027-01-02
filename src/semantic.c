#include "fixed_field_internal.h"
#include "function_body_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static NLCheckStatus append_storage(void *old, size_t count, size_t size,
                                    void **out)
{
    if (count >= NL_SEMANTIC_MAX_ENTRIES || size > SIZE_MAX / (count + 1)) {
        return NL_CHECK_RESOURCE_LIMIT;
    }
    void *const replacement = realloc(old, (count + 1) * size);
    if (replacement == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    *out = replacement;
    return NL_CHECK_OK;
}

static NLCheckStatus copy_name(const char *name, char **out)
{
    const size_t length = strlen(name);
    if (length >= (size_t)PTRDIFF_MAX) {
        return NL_CHECK_RESOURCE_LIMIT;
    }
    char *const copy = malloc(length + 1);
    if (copy == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    memcpy(copy, name, length + 1);
    *out = copy;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_set_variants(NLTypeEntry *entry,
                                  const NLSumVariant *variants, size_t count)
{
    if (!count)
        return NL_CHECK_OK;
    size_t text = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t length = strlen(variants[i].name);
        if (length >= (size_t)PTRDIFF_MAX - text)
            return NL_CHECK_RESOURCE_LIMIT;
        text += length + 1;
    }
    const size_t lists = count * (sizeof(NLTypeId) + sizeof(char *));
    if (text > (size_t)PTRDIFF_MAX - lists)
        return NL_CHECK_RESOURCE_LIMIT;
    NLTypeId *const types = malloc(lists + text);
    if (!types)
        return NL_CHECK_OUT_OF_MEMORY;
    const char **const names = (const char **)(types + count);
    char *at = (char *)(names + count);
    for (size_t i = 0; i < count; ++i) {
        const size_t size = strlen(variants[i].name) + 1;
        types[i] = variants[i].payload;
        names[i] = memcpy(at, variants[i].name, size);
        at += size;
    }
    entry->variant_types = types;
    entry->variant_names = names;
    return NL_CHECK_OK;
}

static NLCheckStatus copy_array(const void *source, size_t count, size_t size,
                                void **out)
{
    if (count == 0) {
        *out = NULL;
        return NL_CHECK_OK;
    }
    void *const copy =
        malloc(count * size); /* counts bounded by module contract */
    if (copy == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    memcpy(copy, source, count * size);
    *out = copy;
    return NL_CHECK_OK;
}

void nl_semantic_destroy(NLSemanticContext *context)
{
    if (context == NULL) {
        return;
    }
    for (size_t i = 0; i < context->type_count; ++i) {
        free(context->types[i].name);
        free(context->types[i].variant_types);
        const size_t names = nl_type_label_count(&context->types[i]);
        for (size_t f = 0; f < names; ++f) {
            free(context->types[i].field_names[f]);
        }
    }
    for (size_t i = 0; i < context->binding_count; ++i) {
        free(context->bindings[i].name);
    }
    for (size_t i = 0; i < context->function_count; ++i) {
        if (context->functions[i].kind == NL_CHECKED_REGISTERED_CALL) {
            free((void *)context->functions[i].name);
            free(context->functions[i].parameters);
            nl_body_release(context->functions[i].body);
            nl_body_release(context->functions[i].summary);
        }
    }
    NLNominalFamily *family = context->nominal_family;
    if (family && --family->owners == 0) {
        free(family->name);
        free(family->formal);
        for (size_t i = 0; i < family->field_count; ++i)
            free((void *)family->fields[i].name);
        free(family);
    }
    free(context->occurrences);
    free(context->types);
    free(context->bindings);
    free(context->values);
    free(context->places);
    free(context->domains);
    free(context->scopes);
    free(context->functions);
    nl_raw_dispose(context);
    nl_lists_release(context);
    nl_frozen_parts_release(context->frozen);
    free(context);
}

/* Adds the types that only the other context has. The ones before them have to
 * be the same in both. */
NLCheckStatus nl_sem_extend_types(NLSemanticContext *copy,
                                  const NLSemanticContext *source)
{
    if (source->type_count <= copy->type_count)
        return NL_CHECK_OK;
    void *const types =
        realloc(copy->types, source->type_count * sizeof(*copy->types));
    if (types == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    copy->types = types;
    NLCheckStatus status;
    for (size_t i = copy->type_count; i < source->type_count; ++i) {
        copy->types[i] = (NLTypeEntry){
            .view = source->types[i].view,
            .nominal_family = source->types[i].nominal_family,
            .nominal_argument = source->types[i].nominal_argument,
            .incomplete = source->types[i].incomplete,
            .recursive_header = source->types[i].recursive_header,
            .linked = source->types[i].linked,
            .foreign = source->types[i].foreign,
            .ordinary_result = source->types[i].ordinary_result,
            .ordinary_sum_depth = source->types[i].ordinary_sum_depth,
            .option_target = source->types[i].option_target,
            .allocated_target = source->types[i].allocated_target,
            .one_backing_target = source->types[i].one_backing_target};
        copy->types[i].field_types = source->types[i].field_types;
        ++copy->type_count;
        NLSumVariant variants[NL_SEMANTIC_MAX_VARIANTS];
        const size_t count = source->types[i].view.variant_count;
        for (size_t v = 0; v < count; ++v)
            variants[v] = (NLSumVariant){source->types[i].variant_names[v],
                                         source->types[i].variant_types[v]};
        status = nl_sem_set_variants(&copy->types[i], variants, count);
        if (status != NL_CHECK_OK)
            return status;
        const size_t names = nl_type_label_count(&source->types[i]);
        for (size_t f = 0; f < names; ++f) {
            status = copy_name(source->types[i].field_names[f],
                               &copy->types[i].field_names[f]);
            if (status != NL_CHECK_OK)
                return status;
        }
        if (source->types[i].name != NULL &&
            (status = copy_name(source->types[i].name, &copy->types[i].name)) !=
                NL_CHECK_OK) {
            return status;
        }
    }
    return NL_CHECK_OK;
}

void nl_promises_note(NLPromises *all, NLPromise noted)
{
    for (size_t i = 0; i < all->count; ++i) {
        const NLPromise *const p = &all->items[i];
        if (p->promise == noted.promise && p->called == noted.called &&
            p->call == noted.call && p->function == noted.function)
            return;
    }
    if (all->count == all->room) {
        const size_t room = all->room ? 2 * all->room : 16;
        NLPromise *const more = realloc(all->items, room * sizeof(*more));
        if (!more) {
            all->failed = true;
            return;
        }
        all->items = more;
        all->room = room;
    }
    all->items[all->count++] = noted;
}

NLCheckStatus nl_sem_clone(const NLSemanticContext *source,
                           NLSemanticContext **out)
{
    NLSemanticContext *const copy = malloc(sizeof(*copy));
    if (copy == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    *copy = (NLSemanticContext){
        .last_incarnation = source->last_incarnation,
        .last_value_fact = source->last_value_fact,
        .definition_owner_values = source->definition_owner_values,
        .unreached_return = source->unreached_return,
        .external_arguments = source->external_arguments,
        .ordinary_only = source->ordinary_only,
        .with_bodies = source->with_bodies,
        .specialized = source->specialized,
        .unentered = source->unentered,
        .promises = source->promises,
        .definition_trace = source->definition_trace,
        .summaries = source->summaries,
        .told = source->told};
    void *storage = NULL;
    NLCheckStatus status = nl_lists_share(source, copy);
    if (status == NL_CHECK_OK)
        status = nl_frozen_parts_share(source->frozen);
    if (status != NL_CHECK_OK)
        goto failure;
    copy->frozen = source->frozen;
    if (source->nominal_family) {
        if (source->nominal_family->owners == SIZE_MAX) {
            status = NL_CHECK_RESOURCE_LIMIT;
            goto failure;
        }
        ++source->nominal_family->owners;
        copy->nominal_family = source->nominal_family;
    }
    if ((status = nl_sem_extend_types(copy, source)) != NL_CHECK_OK)
        goto failure;
    if (source->binding_count != 0) {
        copy->bindings =
            malloc(source->binding_count * sizeof(*copy->bindings));
        if (copy->bindings == NULL) {
            status = NL_CHECK_OUT_OF_MEMORY;
            goto failure;
        }
        for (size_t i = 0; i < source->binding_count; ++i) {
            copy->bindings[i] =
                (NLBindingEntry){.view = source->bindings[i].view,
                                 .hidden = source->bindings[i].hidden};
            ++copy->binding_count;
            if ((status = copy_name(source->bindings[i].name,
                                    &copy->bindings[i].name)) != NL_CHECK_OK) {
                goto failure;
            }
        }
    }
    if ((status = copy_array(source->values, source->value_count,
                             sizeof(*copy->values), &storage)) != NL_CHECK_OK) {
        goto failure;
    }
    copy->values = storage;
    copy->value_count = source->value_count;
    if ((status = copy_array(source->places, source->place_count,
                             sizeof(*copy->places), &storage)) != NL_CHECK_OK) {
        goto failure;
    }
    copy->places = storage;
    copy->place_count = source->place_count;
    if ((status = copy_array(source->domains, source->domain_count,
                             sizeof(*copy->domains), &storage)) !=
        NL_CHECK_OK) {
        goto failure;
    }
    copy->domains = storage;
    copy->domain_count = source->domain_count;
    if ((status = copy_array(source->scopes, source->scope_count,
                             sizeof(*copy->scopes), &storage)) != NL_CHECK_OK) {
        goto failure;
    }
    copy->scopes = storage;
    copy->scope_count = source->scope_count;
    if (source->function_count != 0) {
        copy->functions =
            malloc(source->function_count * sizeof(*copy->functions));
        if (copy->functions == NULL) {
            status = NL_CHECK_OUT_OF_MEMORY;
            goto failure;
        }
        for (size_t i = 0; i < source->function_count; ++i) {
            const NLFunctionEntry *const original = &source->functions[i];
            copy->functions[i] = *original;
            ++copy->function_count;
            if (original->kind == NL_CHECKED_REGISTERED_CALL) {
                copy->functions[i].name = NULL;
                copy->functions[i].parameters = NULL;
                copy->functions[i].body = NULL;
                if (original->body != NULL) {
                    status = nl_body_retain(original->body);
                    if (status != NL_CHECK_OK)
                        goto failure;
                    copy->functions[i].body = original->body;
                }
                copy->functions[i].summary = NULL;
                if (original->summary != NULL) {
                    status = nl_body_retain(original->summary);
                    if (status != NL_CHECK_OK)
                        goto failure;
                    copy->functions[i].summary = original->summary;
                }
                char *name = NULL;
                status = copy_name(original->name, &name);
                copy->functions[i].name = name;
                if (status != NL_CHECK_OK) {
                    goto failure;
                }
                status = copy_array(original->parameters, original->count,
                                    sizeof(*original->parameters), &storage);
                if (status != NL_CHECK_OK) {
                    goto failure;
                }
                copy->functions[i].parameters = storage;
            }
        }
    }
    status = copy_array(source->occurrences, source->occurrence_count,
                        sizeof(*copy->occurrences), &storage);
    if (status != NL_CHECK_OK)
        goto failure;
    copy->occurrences = storage;
    copy->occurrence_count = source->occurrence_count;
    status = nl_raw_clone(source, copy);
    if (status != NL_CHECK_OK) {
        goto failure;
    }
    *out = copy;
    return NL_CHECK_OK;
failure:
    nl_semantic_destroy(copy);
    return status;
}

void nl_sem_commit(NLSemanticContext *context, NLSemanticContext *candidate)
{
    const NLSemanticContext old = *context;
    *context = *candidate;
    *candidate = old;
    nl_semantic_destroy(candidate);
}

NLCheckStatus nl_sem_nominal(NLSemanticContext *context, const char *name,
                             bool is_copy, bool discardable, NLTypeId *out)
{
    if (is_copy && !discardable) {
        return NL_CHECK_SEMANTIC_ERROR;
    }
    for (size_t i = 0; i < context->type_count; ++i) {
        if (context->types[i].name != NULL &&
            strcmp(context->types[i].name, name) == 0) {
            return NL_CHECK_SEMANTIC_ERROR;
        }
    }
    char *owned_name = NULL;
    NLCheckStatus status = copy_name(name, &owned_name);
    if (status != NL_CHECK_OK) {
        return status;
    }
    void *storage = NULL;
    status = append_storage(context->types, context->type_count,
                            sizeof(*context->types), &storage);
    if (status != NL_CHECK_OK) {
        free(owned_name);
        return status;
    }
    context->types = storage;
    context->types[context->type_count++] =
        (NLTypeEntry){.name = owned_name,
                      .view = {.kind = NL_TYPE_NOMINAL,
                               .is_copy = is_copy,
                               .is_discardable = discardable}};
    *out = context->type_count;
    return NL_CHECK_OK;
}

NLTypeId nl_nominal_lookup(const NLSemanticContext *c, NLTypeId argument)
{
    if (!c->nominal_family)
        return 0;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].nominal_family == c->nominal_family &&
            c->types[i].nominal_argument == argument)
            return i + 1;
    return 0;
}

bool nl_nominal_instance(const NLSemanticContext *c, NLTypeId id)
{
    return c->nominal_family && id && id <= c->type_count &&
           c->types[id - 1].nominal_family == c->nominal_family;
}

static bool align_native(size_t size, size_t alignment, size_t *aligned)
{
    const size_t remainder = size % alignment;
    const size_t padding = remainder ? alignment - remainder : 0;
    if (padding > SIZE_MAX - size)
        return false;
    *aligned = size + padding;
    return true;
}

NLNominalUsizeTarget nl_native_usize_target(void)
{
    return (NLNominalUsizeTarget){sizeof(size_t), _Alignof(size_t), SIZE_MAX};
}

bool nl_nominal_prepare_usize_target(const NLSemanticContext *c,
                                     NLNominalUsizeTarget *out)
{
    const NLNominalUsizeTarget native = nl_native_usize_target();
    NLSemanticTypeView type;
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (!nl_semantic_type_view(c, usize, &type) ||
        (type.layout_known &&
         (type.size != native.size || type.alignment != native.alignment)))
        return false;
    *out = native;
    return true;
}

const NLNominalUsizeTarget *nl_nominal_usize_target(const NLSemanticContext *c)
{
    if (!c || !c->nominal_family)
        return NULL;
    const NLNominalUsizeTarget *target = &c->nominal_family->usize_target;
    NLNominalUsizeTarget native;
    if (!nl_nominal_prepare_usize_target(c, &native) ||
        target->size != native.size || target->alignment != native.alignment ||
        target->maximum != native.maximum)
        return NULL;
    return target;
}

bool nl_nominal_layout(const NLSemanticContext *c, const NLTypeId *fields,
                       size_t count, NLNominalLayout *out)
{
    *out = (NLNominalLayout){.alignment = 1};
    if (!count || count > NL_SEMANTIC_MAX_FIELDS)
        return false;
    for (size_t i = 0; i < count; ++i) {
        NLSemanticTypeView field;
        size_t offset;
        if (!nl_semantic_type_view(c, fields[i], &field))
            return false;
        if (field.kind == NL_TYPE_USIZE) {
            NLNominalUsizeTarget target;
            if (c->nominal_family && c->nominal_family->usize_target.size) {
                const NLNominalUsizeTarget *bound = nl_nominal_usize_target(c);
                if (!bound)
                    return false;
                target = *bound;
            } else if (!nl_nominal_prepare_usize_target(c, &target)) {
                return false;
            }
            field.size = target.size;
            field.alignment = target.alignment;
            field.layout_known = true;
        } else if (field.kind == NL_TYPE_BOOL) {
            if (field.layout_known && (field.size != sizeof(bool) ||
                                       field.alignment != _Alignof(bool)))
                return false;
            field.size = sizeof(bool);
            field.alignment = _Alignof(bool);
            field.layout_known = true;
        } else if (field.kind == NL_TYPE_UNIT) {
            /* C17 uses one octet for the unique stored unit value. */
            if (field.layout_known && (field.size != 1 || field.alignment != 1))
                return false;
            field.size = 1;
            field.alignment = 1;
            field.layout_known = true;
        } else if (nl_link_pointer_type(c, fields[i])) {
            /* C17 stores the address value, so that copying a link never
             * reads an expired C pointer. */
            field.size = sizeof(uintptr_t);
            field.alignment = _Alignof(uintptr_t);
            field.layout_known = true;
        } else if (field.kind == NL_TYPE_PTR || field.kind == NL_TYPE_ADDR ||
                   field.kind == NL_TYPE_ALLOCATION ||
                   field.kind == NL_TYPE_STORAGE) {
            /* The parts of one allocation travel as the same address. */
            field.size = sizeof(uintptr_t);
            field.alignment = _Alignof(uintptr_t);
            field.layout_known = true;
        } else if (fields[i] == nl_semantic_domain_type(c)) {
            field.size = 1;
            field.alignment = 1;
            field.layout_known = true;
        }
        if (!field.layout_known || !field.size || !field.alignment ||
            !align_native(out->size, field.alignment, &offset) ||
            field.size > SIZE_MAX - offset)
            return false;
        out->field_offsets[i] = offset;
        out->size = offset + field.size;
        if (field.alignment > out->alignment)
            out->alignment = field.alignment;
    }
    return align_native(out->size, out->alignment, &out->size);
}

NLCheckStatus nl_nominal_instantiate(NLSemanticContext *c, NLTypeId argument,
                                     NLTypeId *out)
{
    const NLNominalFamily *family = c->nominal_family;
    if (!family || !argument || argument > c->type_count)
        return NL_CHECK_INTERNAL_ERROR;
    *out = nl_nominal_lookup(c, argument);
    if (*out)
        return NL_CHECK_OK;
    NLTypeEntry entry = {.nominal_family = family,
                         .nominal_argument = argument,
                         .view = {.kind = NL_TYPE_NOMINAL,
                                  .is_copy = true,
                                  .is_discardable = true,
                                  .field_count = family->field_count}};
    NLTypeId members[NL_SEMANTIC_MAX_FIELDS] = {0};
    for (size_t i = 0; i < family->field_count; ++i) {
        const NLTypeId fixed = family->fields[i].type;
        const NLTypeId type = fixed ? fixed : argument;
        const NLSemanticTypeView field = c->types[type - 1].view;
        members[i] = type;
        entry.view.is_copy &= field.is_copy;
        entry.view.is_discardable &= field.is_discardable;
    }
    NLNominalLayout layout;
    if (!nl_nominal_layout(c, members, entry.view.field_count, &layout))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    entry.view.layout_known = true;
    entry.view.size = layout.size;
    entry.view.alignment = layout.alignment;

    NLCheckStatus status =
        nl_list_ids(c, members, family->field_count, &entry.field_types);
    if (status != NL_CHECK_OK)
        return status;
    for (size_t i = 0; i < family->field_count; ++i) {
        status = copy_name(family->fields[i].name, &entry.field_names[i]);
        if (status != NL_CHECK_OK)
            goto failed;
    }
    void *storage = NULL;
    status =
        append_storage(c->types, c->type_count, sizeof(*c->types), &storage);
    if (status != NL_CHECK_OK)
        goto failed;
    c->types = storage;
    c->types[c->type_count++] = entry;
    *out = c->type_count;
    return NL_CHECK_OK;
failed:
    for (size_t i = 0; i < family->field_count; ++i)
        free(entry.field_names[i]);
    return status;
}

NLCheckStatus nl_semantic_create(NLSemanticContext **out_context)
{
    if (out_context == NULL || *out_context != NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *const context = malloc(sizeof(*context));
    if (context == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    *context = (NLSemanticContext){0};
    NLTypeId type_id;
    NLCheckStatus status = nl_lists_create(context);
    if (status == NL_CHECK_OK)
        status = nl_frozen_parts_create(&context->frozen);
    if (status == NL_CHECK_OK)
        status = nl_sem_nominal(context, "unit", true, true, &type_id);
    if (status != NL_CHECK_OK) {
        goto failure;
    }
    context->types[0].view.kind = NL_TYPE_UNIT;
    status = nl_sem_nominal(context, "LifetimeDomain", false, false, &type_id);
    if (status != NL_CHECK_OK) {
        goto failure;
    }
    static const struct {
        const char *name;
        NLSemanticTypeKind kind;
        bool copy;
    } core[] = {{"Allocation", NL_TYPE_ALLOCATION, false},
                {"Storage", NL_TYPE_STORAGE, false},
                {"byte", NL_TYPE_BYTE, true},
                {"u8", NL_TYPE_U8, true},
                {"usize", NL_TYPE_USIZE, true},
                {"addr", NL_TYPE_ADDR, true},
                {"bool", NL_TYPE_BOOL, true}};
    for (size_t i = 0; i < sizeof(core) / sizeof(core[0]); ++i) {
        status = nl_sem_nominal(context, core[i].name, core[i].copy,
                                core[i].copy, &type_id);
        if (status != NL_CHECK_OK) {
            goto failure;
        }
        NLSemanticTypeView *const type = &context->types[type_id - 1].view;
        type->kind = core[i].kind;
        if (core[i].kind == NL_TYPE_BYTE || core[i].kind == NL_TYPE_U8) {
            type->layout_known = true;
            type->size = 1;
            type->alignment = 1;
        }
    }
    static const NLFunctionEntry prelude[] = {
        {.name = "LifetimeDomain",
         .kind = NL_CHECKED_DOMAIN_CREATE,
         .count = 0},
        {.name = "ptr_from_ref", .kind = NL_CHECKED_PTR_FROM_REF, .count = 1},
        {.name = "finalize_domain",
         .kind = NL_CHECKED_DOMAIN_FINALIZE,
         .count = 1},
        {.name = "initialize", .kind = NL_CHECKED_INITIALIZE, .count = 3},
        {.name = "take", .kind = NL_CHECKED_TAKE, .count = 2},
        {.name = "destroy", .kind = NL_CHECKED_DESTROY, .count = 2},
        {.name = "replace", .kind = NL_CHECKED_REPLACE, .count = 2},
        {.name = "store", .kind = NL_CHECKED_STORE, .count = 2},
        {.name = "swap", .kind = NL_CHECKED_SWAP, .count = 2}};
    context->functions = malloc(sizeof(prelude));
    if (context->functions == NULL) {
        status = NL_CHECK_OUT_OF_MEMORY;
        goto failure;
    }
    memcpy(context->functions, prelude, sizeof(prelude));
    context->function_count = sizeof(prelude) / sizeof(prelude[0]);
    *out_context = context;
    return NL_CHECK_OK;
failure:
    nl_semantic_destroy(context);
    return status;
}

NLTypeId nl_semantic_unit_type(const NLSemanticContext *context)
{
    return context == NULL ? 0 : 1;
}
NLTypeId nl_semantic_domain_type(const NLSemanticContext *context)
{
    return context == NULL ? 0 : 2;
}

bool nl_semantic_type_view(const NLSemanticContext *c, NLTypeId id,
                           NLSemanticTypeView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->type_count ||
        c->types[id - 1].incomplete) {
        return false;
    }
    *out = c->types[id - 1].view;
    return true;
}
bool nl_semantic_binding_view(const NLSemanticContext *c, NLSymbolId id,
                              NLSemanticBindingView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->binding_count) {
        return false;
    }
    *out = c->bindings[id - 1].view;
    return true;
}
bool nl_semantic_value_view(const NLSemanticContext *c, NLValueId id,
                            NLSemanticValueView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->value_count) {
        return false;
    }
    *out = c->values[id - 1];
    return true;
}
bool nl_semantic_place_view(const NLSemanticContext *c, NLPlaceId id,
                            NLSemanticPlaceView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->place_count) {
        return false;
    }
    *out = c->places[id - 1];
    return true;
}
bool nl_semantic_domain_view(const NLSemanticContext *c, NLDomainId id,
                             NLSemanticDomainView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->domain_count) {
        return false;
    }
    *out = c->domains[id - 1];
    return true;
}
bool nl_semantic_scope_view(const NLSemanticContext *c, NLScopeId id,
                            NLSemanticScopeView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->scope_count) {
        return false;
    }
    *out = c->scopes[id - 1];
    return true;
}
bool nl_semantic_snapshot(const NLSemanticContext *c, NLSemanticSnapshot *out)
{
    if (c == NULL || out == NULL) {
        return false;
    }
    *out = (NLSemanticSnapshot){.types = c->type_count,
                                .bindings = c->binding_count,
                                .values = c->value_count,
                                .places = c->place_count,
                                .domains = c->domain_count,
                                .scopes = c->scope_count,
                                .functions = c->function_count,
                                .last_incarnation = c->last_incarnation,
                                .last_value_fact = c->last_value_fact,
                                .backing_regions = c->region_count,
                                .raw_intervals = c->raw_interval_count,
                                .occurrences = c->occurrence_count};
    return true;
}
NLSymbolId nl_semantic_find_binding(const NLSemanticContext *c,
                                    const char *name)
{
    if (c != NULL && name != NULL) {
        for (size_t i = c->binding_count; i > 0; --i) {
            if (!c->bindings[i - 1].hidden &&
                strcmp(c->bindings[i - 1].name, name) == 0) {
                return i;
            }
        }
    }
    return 0;
}

NLCheckStatus nl_sem_compound(NLSemanticContext *c, NLSemanticTypeKind kind,
                              NLTypeId target, NLAccessSyntax access,
                              bool exclusive, NLTypeId *out)
{
    if (target == 0 || target > c->type_count ||
        (kind != NL_TYPE_PTR && kind != NL_TYPE_REF && kind != NL_TYPE_SLOT &&
         kind != NL_TYPE_SPAN) ||
        (access != NL_ACCESS_READ && access != NL_ACCESS_WRITE) ||
        (kind != NL_TYPE_REF && kind != NL_TYPE_SPAN &&
         (exclusive || access != NL_ACCESS_READ)) ||
        (kind == NL_TYPE_SPAN &&
         (exclusive || !nl_array_element_type(c, target)))) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    /* Only direct ptr<H> participates before H completion. */
    if (!nl_recursive_value_type(c, target) &&
        !(kind == NL_TYPE_PTR && c->types[target - 1].incomplete &&
          (c->types[target - 1].recursive_header ||
           c->types[target - 1].linked)))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLSemanticTypeView view = c->types[i].view;
        if (view.kind == kind && view.target == target &&
            view.access == access && view.is_exclusive == exclusive) {
            *out = i + 1;
            return NL_CHECK_OK;
        }
    }
    void *storage = NULL;
    NLCheckStatus status =
        append_storage(c->types, c->type_count, sizeof(*c->types), &storage);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->types = storage;
    c->types[c->type_count++] = (NLTypeEntry){
        .view = {.kind = kind,
                 .is_copy = kind == NL_TYPE_PTR || kind == NL_TYPE_SPAN ||
                            (kind == NL_TYPE_REF && !exclusive),
                 .is_discardable = kind != NL_TYPE_SLOT,
                 .target = target,
                 .access = access,
                 .is_exclusive = exclusive}};
    *out = c->type_count;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_new_value(NLSemanticContext *c, NLSemanticValueView value,
                               NLValueId *out)
{
    if (!nl_recursive_value_type(c, value.type))
        return NL_CHECK_SEMANTIC_ERROR;
    void *storage = NULL;
    NLCheckStatus status =
        append_storage(c->values, c->value_count, sizeof(*c->values), &storage);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->values = storage;
    value.carrier = NL_CARRIER_LOOSE;
    value.owner_place = 0;
    value.aggregate_owner = 0;
    value.sum_owner = 0;
    value.entry_name = 0;
    status = nl_list_ids(c, value.fields, value.field_count, &value.fields);
    if (status == NL_CHECK_OK)
        status = nl_list_references(c, value.references, value.reference_count,
                                    &value.references);
    if (status != NL_CHECK_OK)
        return status;
    c->values[c->value_count++] = value;
    *out = c->value_count;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_set_fields(NLSemanticContext *c, NLValueId value,
                                const NLValueId *fields, size_t count)
{
    NLSemanticValueView *const v = &c->values[value - 1];
    v->field_count = count;
    return nl_list_ids(c, fields, count, &v->fields);
}

NLCheckStatus nl_sem_set_payload_bounds(NLSemanticContext *c,
                                        NLSemanticValueView *value,
                                        const NLValueId *bounds)
{
    value->payload_bounds = NULL;
    const size_t count = c->types[value->type - 1].view.variant_count;
    for (size_t i = 0; i < count; ++i)
        if (bounds[i])
            return nl_list_ids(c, bounds, count, &value->payload_bounds);
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_fresh_fact(NLSemanticContext *c, NLValueFactId *out)
{
    if (c->last_value_fact == SIZE_MAX) {
        return NL_CHECK_RESOURCE_LIMIT;
    }
    *out = ++c->last_value_fact;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_install(NLSemanticContext *c, NLPlaceId place,
                             NLValueId value, NLDomainId domain)
{
    if (c->last_incarnation == SIZE_MAX) {
        return NL_CHECK_RESOURCE_LIMIT;
    }
    NLValueFactId fact;
    NLCheckStatus status = nl_sem_fresh_fact(c, &fact);
    if (status != NL_CHECK_OK) {
        return status;
    }
    NLSemanticPlaceView *const p = &c->places[place - 1];
    p->live = true;
    p->incarnation = ++c->last_incarnation;
    p->current_fact = fact;
    p->current_value = value;
    p->governing_domain = domain;
    c->values[value - 1].carrier = NL_CARRIER_PLACE;
    c->values[value - 1].owner_place = place;
    NLCheckStatus attached = nl_sum_attach(c, place);
    return attached == NL_CHECK_OK ? nl_fixed_attach(c, place) : attached;
}

NLCheckStatus nl_sem_new_place(NLSemanticContext *c, NLTypeId type,
                               NLDomainId domain, bool root, NLValueId value,
                               NLPlaceId *out)
{
    if (!nl_recursive_value_type(c, type))
        return NL_CHECK_SEMANTIC_ERROR;
    void *storage = NULL;
    NLCheckStatus status =
        append_storage(c->places, c->place_count, sizeof(*c->places), &storage);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->places = storage;
    NLSemanticPlaceView created = {.type = type, .independent_root = root};
    status = nl_list_ids(c, NULL, 0, &created.fixed_fields);
    if (status != NL_CHECK_OK)
        return status;
    c->places[c->place_count++] = created;
    *out = c->place_count;
    return value == 0 ? NL_CHECK_OK : nl_sem_install(c, *out, value, domain);
}

bool nl_sem_lexical_name_admissible(const void *bytes, size_t length)
{
    return nl_ordinary_name_class(bytes, length) == NL_NAME_ADMISSIBLE;
}

static NLCheckStatus bind_scope(NLSemanticContext *c, const char *name,
                                NLTypeId type, NLValueId value, size_t floor,
                                NLSymbolId *out)
{
    if (!nl_sem_lexical_name_admissible(name, strlen(name)))
        return NL_CHECK_SEMANTIC_ERROR;
    for (size_t i = floor; i < c->binding_count; ++i) {
        if (!c->bindings[i].hidden && strcmp(c->bindings[i].name, name) == 0)
            return NL_CHECK_SEMANTIC_ERROR;
    }
    if (type == 0 || type > c->type_count ||
        (value && c->values[value - 1].carrier != NL_CARRIER_LOOSE)) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    char *owned_name = NULL;
    NLCheckStatus status = copy_name(name, &owned_name);
    if (status != NL_CHECK_OK) {
        return status;
    }
    NLPlaceId place;
    status = nl_sem_new_place(c, type, 0, true, value, &place);
    if (status != NL_CHECK_OK) {
        free(owned_name);
        return status;
    }
    void *storage = NULL;
    status = append_storage(c->bindings, c->binding_count, sizeof(*c->bindings),
                            &storage);
    if (status != NL_CHECK_OK) {
        free(owned_name);
        return status;
    }
    c->bindings = storage;
    c->bindings[c->binding_count++] = (NLBindingEntry){
        .name = owned_name,
        .view = {.availability = value ? NL_AVAILABLE : NL_CONSUMED,
                 .type = type,
                 .value = value,
                 .place = place}};
    *out = c->binding_count;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_bind_in_scope(NLSemanticContext *c, const char *name,
                                   NLValueId value, size_t floor,
                                   NLSymbolId *out)
{
    const NLTypeId type =
        value && value <= c->value_count ? c->values[value - 1].type : 0;
    return bind_scope(c, name, type, value, floor, out);
}

/* A held trial has a lexical name, but only the consuming MATCH can expose
 * its package. The selected arm owns the payload. */
NLCheckStatus nl_sem_bind_consumed(NLSemanticContext *c, const char *name,
                                   NLTypeId type, size_t floor)
{
    NLSymbolId symbol;
    return bind_scope(c, name, type, 0, floor, &symbol);
}

NLCheckStatus nl_sem_bind(NLSemanticContext *c, const char *name,
                          NLValueId value, NLSymbolId *out)
{
    return nl_sem_bind_in_scope(c, name, value, 0, out);
}

/* Copy owned members (including the bounded Option member) and payloads;
 * package ownership is never shared by two aggregate copies. */
static NLCheckStatus duplicate_value(NLSemanticContext *c, NLValueId source,
                                     NLValueId *out)
{
    const NLSemanticValueView original = c->values[source - 1];
    NLValueId id;
    NLCheckStatus status = nl_sem_new_value(c, original, &id);
    if (status != NL_CHECK_OK)
        return status;
    size_t *const members = original.field_count
                                ? nl_list_draft_ids(c, original.field_count)
                                : NULL;
    if (original.field_count && !members)
        return NL_CHECK_OUT_OF_MEMORY;
    for (size_t f = 0; f < original.field_count; ++f) {
        NLValueId member;
        status = duplicate_value(c, original.fields[f], &member);
        if (status != NL_CHECK_OK)
            return status;
        c->values[member - 1].carrier = NL_CARRIER_AGGREGATE;
        c->values[member - 1].aggregate_owner = id;
        members[f] = member;
    }
    if (members) {
        status = nl_sem_set_fields(c, id, members, original.field_count);
        if (status != NL_CHECK_OK)
            return status;
    }
    if (original.sum_payload != 0) {
        NLValueId payload;
        status = duplicate_value(c, original.sum_payload, &payload);
        if (status != NL_CHECK_OK)
            return status;
        c->values[payload - 1].carrier = NL_CARRIER_SUM;
        c->values[payload - 1].sum_owner = id;
        c->values[id - 1].sum_payload = payload;
    }
    *out = id;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_copy_value(NLSemanticContext *c, NLValueId source,
                                NLValueId *out)
{
    /* The whole package has one release, whoever asks for a second one. */
    return c->types[c->values[source - 1].type - 1].view.owns_heap
               ? NL_CHECK_SEMANTIC_UNSUPPORTED
               : duplicate_value(c, source, out);
}

NLCheckStatus nl_sem_transfer_value(NLSemanticContext *c, NLValueId source,
                                    NLValueId *out)
{
    const NLCheckStatus status = duplicate_value(c, source, out);
    if (status == NL_CHECK_OK)
        nl_sem_end_value(c, source);
    return status;
}

/* The same order as above. */
static NLValueId copied_part(const NLSemanticContext *c, NLValueId package,
                             size_t *offset)
{
    if (!package || package > c->value_count)
        return 0;
    if (!*offset)
        return package;
    --*offset;
    const NLSemanticValueView *const v = &c->values[package - 1];
    for (size_t f = 0; f < v->field_count; ++f) {
        const NLValueId part = copied_part(c, v->fields[f], offset);
        if (part)
            return part;
    }
    return v->sum_payload ? copied_part(c, v->sum_payload, offset) : 0;
}

NLValueId nl_sem_copied_part(const NLSemanticContext *c, NLValueId package,
                             size_t offset)
{
    return copied_part(c, package, &offset);
}

void nl_sem_end_value(NLSemanticContext *c, NLValueId value)
{
    const NLSemanticValueView original = c->values[value - 1];
    /* End only members that still belong to this package. An ended wrapper
     * keeps its historical contents after the payload moves to another sum. */
    if (original.sum_payload != 0 &&
        c->values[original.sum_payload - 1].sum_owner == value)
        nl_sem_end_value(c, original.sum_payload);
    for (size_t f = 0; f < original.field_count; ++f)
        if (c->values[original.fields[f] - 1].aggregate_owner == value)
            nl_sem_end_value(c, original.fields[f]);
    c->values[value - 1].carrier = NL_CARRIER_ENDED;
    c->values[value - 1].owner_place = 0;
    c->values[value - 1].aggregate_owner = 0;
    c->values[value - 1].sum_owner = 0;
}

NLCheckStatus nl_sem_new_domain(NLSemanticContext *c, NLDomainId *out_domain,
                                NLValueId *out_value)
{
    void *storage = NULL;
    NLCheckStatus status = append_storage(c->domains, c->domain_count,
                                          sizeof(*c->domains), &storage);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->domains = storage;
    c->domains[c->domain_count++] = (NLSemanticDomainView){.live = true};
    const NLDomainId domain = c->domain_count;
    NLValueId value;
    status = nl_sem_new_value(
        c, (NLSemanticValueView){.type = 2, .domain = domain}, &value);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->domains[domain - 1].value = value;
    *out_domain = domain;
    *out_value = value;
    return NL_CHECK_OK;
}

NLCheckStatus nl_sem_new_scope(NLSemanticContext *c, NLScopeId parent,
                               bool active, NLScopeId *out)
{
    if (parent > c->scope_count) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    void *storage = NULL;
    NLCheckStatus status =
        append_storage(c->scopes, c->scope_count, sizeof(*c->scopes), &storage);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->scopes = storage;
    c->scopes[c->scope_count++] =
        (NLSemanticScopeView){.active = active, .parent = parent};
    *out = c->scope_count;
    return NL_CHECK_OK;
}

static NLCheckStatus finish_candidate(NLSemanticContext *c,
                                      NLSemanticContext *candidate,
                                      NLCheckStatus status)
{
    if (status == NL_CHECK_OK)
        status = nl_sum_validate(candidate);
    if (status == NL_CHECK_OK) {
        nl_sem_commit(c, candidate);
    } else {
        nl_semantic_destroy(candidate);
    }
    return status;
}

NLCheckStatus nl_semantic_nominal(NLSemanticContext *c, const char *name,
                                  bool copy, bool discardable, NLTypeId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    if (!nl_sem_lexical_name_admissible(name, strlen(name)))
        return NL_CHECK_SEMANTIC_ERROR;
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLTypeId id = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_nominal(candidate, name, copy, discardable, &id);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = id;
    }
    return status;
}

NLCheckStatus nl_semantic_compound_type(NLSemanticContext *c,
                                        NLSemanticTypeKind kind,
                                        NLTypeId target, NLAccessSyntax access,
                                        bool exclusive, NLTypeId *out)
{
    if (c == NULL || out == NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLTypeId id = 0;
    if (status == NL_CHECK_OK) {
        status =
            nl_sem_compound(candidate, kind, target, access, exclusive, &id);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = id;
    }
    return status;
}

NLCheckStatus nl_semantic_seed_value(NLSemanticContext *c, const char *name,
                                     NLTypeId type,
                                     NLDependencyKnowledge dependencies,
                                     NLSymbolId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL || type == 0 ||
        type > c->type_count || dependencies > NL_DEPENDENCIES_UNKNOWN ||
        (dependencies != NL_DEPENDENCY_FREE &&
         dependencies != NL_HIDDEN_DEPENDENCIES &&
         dependencies != NL_DEPENDENCIES_UNKNOWN)) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    const NLSemanticTypeKind kind = c->types[type - 1].view.kind;
    if ((kind != NL_TYPE_NOMINAL && kind != NL_TYPE_BOOL &&
         kind != NL_TYPE_BYTE && kind != NL_TYPE_U8 && kind != NL_TYPE_USIZE &&
         kind != NL_TYPE_ADDR && type != 1) ||
        type == 2 || c->types[type - 1].view.field_count != 0) {
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLValueId value = 0;
    NLSymbolId symbol = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_value(
            candidate,
            (NLSemanticValueView){.type = type, .dependencies = dependencies},
            &value);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_bind(candidate, name, value, &symbol);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = symbol;
    }
    return status;
}

NLCheckStatus nl_semantic_seed_domain(NLSemanticContext *c, const char *name,
                                      NLSymbolId *out, NLDomainId *out_domain)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL ||
        out_domain == NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLDomainId domain = 0;
    NLValueId value = 0;
    NLSymbolId symbol = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_domain(candidate, &domain, &value);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_bind(candidate, name, value, &symbol);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = symbol;
        *out_domain = domain;
    }
    return status;
}

NLCheckStatus nl_semantic_seed_root(NLSemanticContext *c, NLTypeId type,
                                    NLDomainId domain, bool root,
                                    NLDependencyKnowledge dependencies,
                                    NLPlaceId *out, NLValueId *out_value)
{
    if (c == NULL || out == NULL || out_value == NULL || type == 0 ||
        type > c->type_count || domain == 0 || domain > c->domain_count ||
        !c->domains[domain - 1].live ||
        (dependencies != NL_DEPENDENCY_FREE &&
         dependencies != NL_HIDDEN_DEPENDENCIES &&
         dependencies != NL_DEPENDENCIES_UNKNOWN)) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    if ((c->types[type - 1].view.kind != NL_TYPE_NOMINAL &&
         c->types[type - 1].view.kind != NL_TYPE_BOOL) ||
        type == 2 || c->types[type - 1].view.field_count != 0) {
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLValueId value = 0;
    NLPlaceId place = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_value(
            candidate,
            (NLSemanticValueView){.type = type, .dependencies = dependencies},
            &value);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_place(candidate, type, domain, root, value, &place);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = place;
        *out_value = value;
    }
    return status;
}

NLCheckStatus nl_semantic_seed_slot(NLSemanticContext *c, const char *name,
                                    NLTypeId target, NLSymbolId *out,
                                    NLPlaceId *out_place)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL ||
        out_place == NULL || target == 0 || target > c->type_count) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLTypeId type = 0;
    NLPlaceId place = 0;
    NLValueId value = 0;
    NLSymbolId symbol = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_compound(candidate, NL_TYPE_SLOT, target,
                                 NL_ACCESS_READ, false, &type);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_place(candidate, target, 0, true, 0, &place);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_value(
            candidate, (NLSemanticValueView){.type = type, .slot_place = place},
            &value);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_bind(candidate, name, value, &symbol);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = symbol;
        *out_place = place;
    }
    return status;
}

NLCheckStatus nl_semantic_seed_reference(NLSemanticContext *c, const char *name,
                                         NLTypeId type, NLReferenceFacts facts,
                                         NLSymbolId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL || type == 0 ||
        type > c->type_count || facts.place > c->place_count ||
        facts.scope > c->scope_count ||
        facts.occurrence_dependency > c->occurrence_count ||
        (facts.provenance != NL_PROVENANCE_UNKNOWN &&
         facts.provenance != NL_PROVENANCE_VALID &&
         facts.provenance != NL_PROVENANCE_INVALID)) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    const NLSemanticTypeKind kind = c->types[type - 1].view.kind;
    if ((kind != NL_TYPE_PTR && kind != NL_TYPE_REF) ||
        (kind == NL_TYPE_PTR &&
         (facts.scope != 0 || facts.occurrence_dependency != 0))) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLValueId value = 0;
    NLSymbolId symbol = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_value(
            candidate, (NLSemanticValueView){.type = type, .reference = facts},
            &value);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_bind(candidate, name, value, &symbol);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = symbol;
    }
    return status;
}

NLCheckStatus nl_semantic_scope(NLSemanticContext *c, NLScopeId parent,
                                bool active, NLScopeId *out)
{
    if (c == NULL || out == NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLScopeId scope = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_scope(candidate, parent, active, &scope);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = scope;
    }
    return status;
}

NLCheckStatus nl_semantic_end_scope(NLSemanticContext *c, NLScopeId scope)
{
    if (c == NULL || scope == 0 || scope > c->scope_count) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    for (size_t i = 0; i < c->scope_count; ++i) {
        if (c->scopes[i].active && c->scopes[i].parent == scope) {
            return NL_CHECK_SEMANTIC_ERROR;
        }
    }
    c->scopes[scope - 1].active = false;
    return NL_CHECK_OK;
}

NLCheckStatus nl_semantic_bind_result(NLSemanticContext *c, const char *name,
                                      NLValueId value, NLSymbolId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLSymbolId symbol = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_bind(candidate, name, value, &symbol);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = symbol;
    }
    return status;
}

static NLCheckStatus register_function(NLSemanticContext *c, const char *name,
                                       const NLTypeId *parameters, size_t count,
                                       NLTypeId result, bool effects,
                                       bool dependencies, NLFunctionBody *body)
{
    if (c == NULL || name == NULL || name[0] == 0 ||
        (count != 0 && parameters == NULL) || result == 0 ||
        result > c->type_count) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    if (!nl_sem_lexical_name_admissible(name, strlen(name)))
        return NL_CHECK_SEMANTIC_ERROR;
    if (count > NL_SEMANTIC_MAX_PARAMETERS) {
        return NL_CHECK_RESOURCE_LIMIT;
    }
    if (!nl_recursive_value_type(c, result))
        return NL_CHECK_SEMANTIC_ERROR;
    const bool relay =
        body && nl_transport_relay_signature(c, parameters, count, result);
    const bool choice =
        body && nl_owner_choice_signature(c, parameters, count, result);
    if ((c->types[result - 1].view.field_count != 0 ||
         c->types[result - 1].view.kind == NL_TYPE_ARRAY) &&
        !relay && !choice &&
        (!body || (!nl_ordinary_copy_product_type(c, result) &&
                   !nl_owner_product_type(c, result) &&
                   !nl_fixed_array_type(c, result)))) {
        return NL_CHECK_SEMANTIC_UNSUPPORTED; /* no opaque aggregate result mint
                                               */
    }
    for (size_t i = 0; i < count; ++i) {
        if (parameters[i] == 0 || parameters[i] > c->type_count) {
            return NL_CHECK_INTERNAL_ERROR;
        }
        if (!nl_recursive_value_type(c, parameters[i]))
            return NL_CHECK_SEMANTIC_ERROR;
    }
    for (size_t i = 0; i < c->function_count; ++i) {
        if (strcmp(c->functions[i].name, name) == 0) {
            return NL_CHECK_SEMANTIC_ERROR;
        }
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    char *owned_name = NULL;
    void *params = NULL;
    void *storage = NULL;
    if (status == NL_CHECK_OK) {
        status = copy_name(name, &owned_name);
    }
    if (status == NL_CHECK_OK) {
        status = copy_array(parameters, count, sizeof(*parameters), &params);
    }
    if (status == NL_CHECK_OK) {
        status = append_storage(candidate->functions, candidate->function_count,
                                sizeof(*candidate->functions), &storage);
    }
    if (status == NL_CHECK_OK) {
        candidate->functions = storage;
        if (body)
            status = nl_body_retain(body);
    }
    if (status == NL_CHECK_OK) {
        candidate->functions[candidate->function_count++] =
            (NLFunctionEntry){.name = owned_name,
                              .body = body,
                              .kind = NL_CHECKED_REGISTERED_CALL,
                              .parameters = params,
                              .count = count,
                              .result = result,
                              .caller_effects = effects,
                              .hidden_dependencies = dependencies};
    } else {
        free(owned_name);
        free(params);
    }
    return finish_candidate(c, candidate, status);
}

NLCheckStatus nl_semantic_register_function(NLSemanticContext *c,
                                            const char *name,
                                            const NLTypeId *parameters,
                                            size_t count, NLTypeId result,
                                            bool effects, bool dependencies)
{
    return register_function(c, name, parameters, count, result, effects,
                             dependencies, NULL);
}

NLCheckStatus nl_sem_register_source_function(NLSemanticContext *c,
                                              const char *name,
                                              const NLTypeId *parameters,
                                              size_t count, NLTypeId result,
                                              NLFunctionBody *body)
{
    if (!body || !body->syntax || body->count != count ||
        nl_syntax_tree_source(body->syntax) != body->source)
        return NL_CHECK_INTERNAL_ERROR;
    return register_function(c, name, parameters, count, result, false, false,
                             body);
}

static NLCheckStatus register_aggregate(NLSemanticContext *c, const char *name,
                                        const NLAggregateField *fields,
                                        size_t count, bool product,
                                        NLTypeId header, NLTypeId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || fields == NULL ||
        out == NULL)
        return NL_CHECK_INTERNAL_ERROR;
    if (!nl_sem_lexical_name_admissible(name, strlen(name)))
        return NL_CHECK_SEMANTIC_ERROR;
    if (count == 0)
        return NL_CHECK_SEMANTIC_ERROR;
    if (count > NL_SEMANTIC_MAX_FIELDS)
        return NL_CHECK_RESOURCE_LIMIT;
    bool copy = true, discard = true, owning = false, heap = false;
    for (size_t f = 0; product && f < count; ++f)
        owning |= nl_product_owner_member(c, fields[f].type);
    for (size_t f = 0; f < count; ++f) {
        if (fields[f].name == NULL || fields[f].name[0] == 0 ||
            fields[f].type == 0 || fields[f].type > c->type_count)
            return NL_CHECK_INTERNAL_ERROR;
        if (c->types[fields[f].type - 1].incomplete)
            return NL_CHECK_SEMANTIC_ERROR;
        const NLSemanticTypeView t = c->types[fields[f].type - 1].view;
        if (product ? !nl_product_member_type(c, fields[f].type, owning)
                    : (t.field_count != 0 || fields[f].type == 2 ||
                       (t.kind != NL_TYPE_NOMINAL && t.kind != NL_TYPE_BOOL &&
                        t.kind != NL_TYPE_BYTE && t.kind != NL_TYPE_U8 &&
                        t.kind != NL_TYPE_USIZE && t.kind != NL_TYPE_ADDR)))
            return NL_CHECK_SEMANTIC_UNSUPPORTED;
        for (size_t j = 0; j < f; ++j)
            if (strcmp(fields[f].name, fields[j].name) == 0)
                return NL_CHECK_SEMANTIC_ERROR;
        copy = copy && t.is_copy;
        discard = discard && t.is_discardable;
        heap |= t.owns_heap;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLTypeId id = header;
    if (status == NL_CHECK_OK && !header)
        status = nl_sem_nominal(candidate, name, copy, discard, &id);
    if (status == NL_CHECK_OK) {
        NLTypeEntry *entry = &candidate->types[id - 1];
        entry->incomplete = false;
        entry->view.is_copy = copy;
        entry->view.is_discardable = discard;
        entry->view.owns_heap = heap;
        entry->view.field_count = count;
        NLTypeId members[NL_SEMANTIC_MAX_FIELDS];
        for (size_t f = 0; f < count; ++f)
            members[f] = fields[f].type;
        status = nl_list_ids(candidate, members, count, &entry->field_types);
        for (size_t f = 0; status == NL_CHECK_OK && f < count; ++f) {
            status = copy_name(fields[f].name, &entry->field_names[f]);
            if (status != NL_CHECK_OK)
                break;
        }
    }
    if (status == NL_CHECK_OK && product) {
        NLTypeEntry *entry = &candidate->types[id - 1];
        NLNominalLayout layout;
        if (!nl_nominal_layout(candidate, entry->field_types, count, &layout))
            status = NL_CHECK_SEMANTIC_ERROR;
        else {
            entry->view.layout_known = true;
            entry->view.size = layout.size;
            entry->view.alignment = layout.alignment;
        }
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK)
        *out = id;
    return status;
}

NLCheckStatus nl_semantic_register_aggregate(NLSemanticContext *c,
                                             const char *name,
                                             const NLAggregateField *fields,
                                             size_t count, NLTypeId *out)
{
    return register_aggregate(c, name, fields, count, false, 0, out);
}

NLCheckStatus nl_sem_register_copy_product(NLSemanticContext *c,
                                           const char *name,
                                           const NLAggregateField *fields,
                                           size_t count, NLTypeId *out)
{
    /* A link may already have named this product. */
    const NLTypeId header = *out;
    if (header && (header > c->type_count || !c->types[header - 1].linked ||
                   !c->types[header - 1].incomplete))
        return NL_CHECK_INTERNAL_ERROR;
    return register_aggregate(c, name, fields, count, true, header, out);
}

bool nl_semantic_aggregate_field_view(const NLSemanticContext *c, NLTypeId type,
                                      size_t index, NLAggregateField *out)
{
    if (c == NULL || out == NULL || type == 0 || type > c->type_count ||
        index >= c->types[type - 1].view.field_count)
        return false;
    const NLTypeEntry *entry = &c->types[type - 1];
    *out = (NLAggregateField){entry->field_names[index],
                              entry->field_types[index]};
    return true;
}

NLTypeId nl_semantic_core_type(const NLSemanticContext *c,
                               NLSemanticTypeKind kind)
{
    if (c != NULL && kind != NL_TYPE_NOMINAL && kind != NL_TYPE_PTR &&
        kind != NL_TYPE_REF && kind != NL_TYPE_SLOT && kind != NL_TYPE_SUM &&
        kind != NL_TYPE_ARRAY && kind != NL_TYPE_SPAN) {
        for (size_t i = 0; i < c->type_count; ++i) {
            if (c->types[i].view.kind == kind) {
                return i + 1;
            }
        }
    }
    return 0;
}

NLCheckStatus nl_semantic_set_layout(NLSemanticContext *c, NLTypeId type,
                                     size_t size, size_t alignment)
{
    if (c == NULL || type == 0 || type > c->type_count) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    if (size == 0 || alignment == 0) {
        return NL_CHECK_SEMANTIC_ERROR;
    }
    if (c->types[type - 1].incomplete)
        return NL_CHECK_SEMANTIC_ERROR;
    const NLSemanticTypeView old = c->types[type - 1].view;
    if (old.layout_known) {
        return old.size == size && old.alignment == alignment
                   ? NL_CHECK_OK
                   : NL_CHECK_SEMANTIC_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    if (status == NL_CHECK_OK) {
        candidate->types[type - 1].view.layout_known = true;
        candidate->types[type - 1].view.size = size;
        candidate->types[type - 1].view.alignment = alignment;
    }
    return finish_candidate(c, candidate, status);
}

NLCheckStatus nl_semantic_seed_scalar(NLSemanticContext *c, const char *name,
                                      NLScalarValue scalar, NLSymbolId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || out == NULL ||
        scalar.type == 0 || scalar.type > c->type_count) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    const NLSemanticTypeKind kind = c->types[scalar.type - 1].view.kind;
    if (kind != NL_TYPE_BYTE && kind != NL_TYPE_U8 && kind != NL_TYPE_USIZE &&
        kind != NL_TYPE_ADDR) {
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    }
    if (scalar.known && (kind == NL_TYPE_BYTE || kind == NL_TYPE_U8) &&
        scalar.value > 255) {
        return NL_CHECK_SEMANTIC_ERROR;
    }
    NLSemanticContext *candidate = NULL;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    NLValueId value = 0;
    NLSymbolId symbol = 0;
    if (status == NL_CHECK_OK) {
        status = nl_sem_new_value(
            candidate,
            (NLSemanticValueView){.type = scalar.type,
                                  .scalar_known = scalar.known,
                                  .scalar_value =
                                      scalar.known ? scalar.value : 0},
            &value);
    }
    if (status == NL_CHECK_OK) {
        status = nl_sem_bind(candidate, name, value, &symbol);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK) {
        *out = symbol;
    }
    return status;
}

bool nl_ordinary_sum_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!c || !type || type > c->type_count)
        return false;
    const NLTypeEntry *entry = &c->types[type - 1];
    return entry->ordinary_sum_depth && !entry->incomplete &&
           entry->view.kind == NL_TYPE_SUM && entry->view.layout_known &&
           entry->view.variant_count &&
           entry->view.variant_count <= NL_SEMANTIC_MAX_VARIANTS;
}

bool nl_ordinary_copy_sum_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_sum_type(c, type) &&
           nl_package_type(&c->types[type - 1].view);
}

bool nl_custody_sum_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!nl_ordinary_sum_type(c, type) || !c->types[type - 1].name ||
        c->types[type - 1].view.is_copy)
        return false;
    const NLTypeEntry *entry = &c->types[type - 1];
    bool owner = false;
    for (size_t i = 0; i < entry->view.variant_count; ++i) {
        const NLTypeId payload = entry->variant_types[i];
        if (!payload)
            continue;
        if (nl_custody_owner_type(c, payload))
            owner = true;
        else if (!c->types[payload - 1].view.is_copy ||
                 c->types[payload - 1].view.owns_heap)
            return false;
    }
    return owner;
}

bool nl_ordinary_sum_payload_layout(const NLSemanticContext *c, NLTypeId type,
                                    NLNominalLayout *layout)
{
    /* An ordinary C17 Domain carrier uses a single octet. Its identity
     * and obligations belong to the original semantic package. */
    if (type == nl_semantic_domain_type(c)) {
        *layout = (NLNominalLayout){.size = 1, .alignment = 1};
        return true;
    }
    if (c->types[type - 1].view.kind == NL_TYPE_SPAN) {
        struct span {
            const void *data;
            size_t length;
        };
        *layout = (NLNominalLayout){.size = sizeof(struct span),
                                    .alignment = _Alignof(struct span)};
        return true;
    }
    return (nl_ordinary_copy_sum_type(c, type) ||
            nl_ordinary_copy_member_type(c, type) ||
            nl_sum_owner_type(c, type) || nl_root_pointer_type(c, type)) &&
           nl_nominal_layout(c, &type, 1, layout);
}

/* The ordinary carrier is an octet tag followed by the aligned union of
 * registered payload carriers. Case labels do not affect representation. */
bool nl_ordinary_sum_layout(const NLSemanticContext *c,
                            const NLTypeId *payloads, size_t count,
                            NLSumLayout *out)
{
    _Static_assert(NL_SEMANTIC_MAX_VARIANTS <= UINT8_MAX,
                   "all variant IDs fit the ordinary sum tag");
    if (!count || count > NL_SEMANTIC_MAX_VARIANTS)
        return false;
    size_t largest = 0, alignment = 1;
    for (size_t i = 0; i < count; ++i) {
        const NLTypeId payload = payloads[i];
        if (!payload)
            continue;
        NLNominalLayout layout;
        if (!nl_ordinary_sum_payload_layout(c, payload, &layout))
            return false;
        if (layout.size > largest)
            largest = layout.size;
        if (layout.alignment > alignment)
            alignment = layout.alignment;
    }
    size_t offset = 0, extent = 0, size = 1;
    if (largest && (!align_native(1, alignment, &offset) ||
                    !align_native(largest, alignment, &extent) ||
                    extent > SIZE_MAX - offset ||
                    !align_native(offset + extent, alignment, &size)))
        return false;
    *out = (NLSumLayout){size, alignment, offset};
    return true;
}

static NLCheckStatus complete_ordinary_sum(const NLSemanticContext *c,
                                           NLTypeEntry *entry,
                                           const NLSumVariant *variants,
                                           size_t count)
{
    if (!count || count > NL_SEMANTIC_MAX_VARIANTS)
        return NL_CHECK_RESOURCE_LIMIT;
    NLTypeEntry completed = *entry;
    NLTypeId payloads[NL_SEMANTIC_MAX_VARIANTS];
    bool copy = true, discardable = true, heap = false, packages = true;
    bool custody = false, custody_members = true;
    for (size_t i = 0; i < count; ++i) {
        const NLTypeId payload = variants[i].payload;
        if (payload) {
            if (payload > c->type_count ||
                (!entry->name && nl_sum_owner_type(c, payload)))
                return NL_CHECK_SEMANTIC_UNSUPPORTED;
            const NLSemanticTypeView view = c->types[payload - 1].view;
            const bool owner = nl_custody_owner_type(c, payload);
            custody |= owner;
            custody_members &= owner || (view.is_copy && !view.owns_heap);
            /* Section 26.26a: a sum carries an owner as its own payload. */
            if (view.owns_heap &&
                (view.kind == NL_TYPE_SUM || entry->ordinary_result))
                return NL_CHECK_SEMANTIC_UNSUPPORTED;
            packages &= nl_package_type(&view);
            heap |= view.owns_heap;
            copy &= view.is_copy;
            discardable &= view.is_discardable;
        }
        payloads[i] = payload;
    }
    if ((heap && !packages) || (custody && (!entry->name || !custody_members)))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    NLSumLayout layout;
    if (!nl_ordinary_sum_layout(c, payloads, count, &layout))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    size_t depth = 1;
    for (size_t i = 0; i < count; ++i) {
        const NLTypeId payload = variants[i].payload;
        if (payload) {
            const size_t children = c->types[payload - 1].ordinary_sum_depth;
            const size_t path = children ? children + 1 : 2;
            if (path > depth)
                depth = path;
        }
    }
    if (depth > NL_SEMANTIC_MAX_DEPTH)
        return NL_CHECK_RESOURCE_LIMIT;
    const NLCheckStatus status =
        nl_sem_set_variants(&completed, variants, count);
    if (status != NL_CHECK_OK)
        return status;
    completed.incomplete = false;
    completed.ordinary_sum_depth = depth;
    completed.view = (NLSemanticTypeView){.kind = NL_TYPE_SUM,
                                          .is_copy = copy,
                                          .is_discardable = discardable,
                                          .layout_known = true,
                                          .size = layout.size,
                                          .alignment = layout.alignment,
                                          .variant_count = count,
                                          .owns_heap = heap};
    *entry = completed;
    return NL_CHECK_OK;
}

/* The source-unit transaction owns the incomplete identity, and can neither
 * commit it nor issue a value until its dependencies have completed. */
NLCheckStatus nl_complete_source_sum(NLSemanticContext *c, NLTypeId id,
                                     const NLSumVariant *variants, size_t count)
{
    if (!id || id > c->type_count)
        return NL_CHECK_INTERNAL_ERROR;
    NLTypeEntry *entry = &c->types[id - 1];
    if (!entry->incomplete || entry->view.kind != NL_TYPE_SUM || !entry->name)
        return NL_CHECK_INTERNAL_ERROR;
    return complete_ordinary_sum(c, entry, variants, count);
}

/* The family marker and ordered payload types determine nominal identity.
 * Array4 and ordinary Option share this Option instance. */
static NLCheckStatus ordinary_sum_instance(NLSemanticContext *c, bool result,
                                           NLTypeId first, NLTypeId second,
                                           NLTypeId *out)
{
    if (!second || (result ? !first : first != 0))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    const NLTypeId option_target = result ? 0 : second;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].ordinary_sum_depth &&
            c->types[i].view.variant_count == 2 &&
            c->types[i].ordinary_result == result &&
            c->types[i].option_target == option_target &&
            c->types[i].variant_types[0] == first &&
            c->types[i].variant_types[1] == second) {
            *out = i + 1;
            return NL_CHECK_OK;
        }
    NLTypeEntry entry = {.ordinary_result = result,
                         .option_target = option_target};
    const NLSumVariant variants[] = {{result ? "Ok" : "None", first},
                                     {result ? "Err" : "Some", second}};
    NLCheckStatus status = complete_ordinary_sum(c, &entry, variants, 2);
    if (status != NL_CHECK_OK)
        return status;
    void *storage = NULL;
    status =
        append_storage(c->types, c->type_count, sizeof(*c->types), &storage);
    if (status != NL_CHECK_OK) {
        free(entry.variant_types);
        return status;
    }
    c->types = storage;
    c->types[c->type_count++] = entry;
    *out = c->type_count;
    return NL_CHECK_OK;
}

NLCheckStatus nl_ordinary_result_registry(NLSemanticContext *c, NLTypeId ok,
                                          NLTypeId err, NLTypeId *out)
{
    return ordinary_sum_instance(c, true, ok, err, out);
}

NLCheckStatus nl_ordinary_option_registry(NLSemanticContext *c,
                                          NLTypeId payload, NLTypeId *out)
{
    return ordinary_sum_instance(c, false, 0, payload, out);
}

NLCheckStatus nl_semantic_register_sum(NLSemanticContext *c, const char *name,
                                       const NLSumVariant *variants,
                                       size_t count, NLTypeId *out)
{
    if (c == NULL || name == NULL || name[0] == 0 || variants == NULL ||
        out == NULL)
        return NL_CHECK_INTERNAL_ERROR;
    if (!nl_sem_lexical_name_admissible(name, strlen(name)))
        return NL_CHECK_SEMANTIC_ERROR;
    if (count == 0)
        return NL_CHECK_SEMANTIC_ERROR;
    if (count > NL_SEMANTIC_MAX_VARIANTS)
        return NL_CHECK_RESOURCE_LIMIT;
    bool copy = true, discard = true;
    for (size_t i = 0; i < count; ++i) {
        if (variants[i].name == NULL || variants[i].name[0] == 0 ||
            variants[i].payload > c->type_count)
            return NL_CHECK_INTERNAL_ERROR;
        for (size_t j = 0; j < i; ++j)
            if (strcmp(variants[i].name, variants[j].name) == 0)
                return NL_CHECK_SEMANTIC_ERROR;
        if (variants[i].payload != 0) {
            if (c->types[variants[i].payload - 1].incomplete)
                return NL_CHECK_SEMANTIC_ERROR;
            const NLSemanticTypeView t = c->types[variants[i].payload - 1].view;
            if (t.kind == NL_TYPE_SUM || t.field_count != 0 ||
                t.kind == NL_TYPE_REF || t.kind == NL_TYPE_PTR)
                return NL_CHECK_SEMANTIC_UNSUPPORTED;
            copy = copy && t.is_copy;
            discard = discard && t.is_discardable;
        }
    }
    NLSemanticContext *candidate = NULL;
    NLTypeId id = 0;
    NLCheckStatus status = nl_sem_clone(c, &candidate);
    if (status == NL_CHECK_OK)
        status = nl_sem_nominal(candidate, name, copy, discard, &id);
    if (status == NL_CHECK_OK) {
        NLTypeEntry *e = &candidate->types[id - 1];
        e->view.kind = NL_TYPE_SUM;
        e->view.variant_count = count;
        status = nl_sem_set_variants(e, variants, count);
    }
    status = finish_candidate(c, candidate, status);
    if (status == NL_CHECK_OK)
        *out = id;
    return status;
}

bool nl_semantic_occurrence_view(const NLSemanticContext *c, NLOccurrenceId id,
                                 NLSemanticOccurrenceView *out)
{
    if (c == NULL || out == NULL || id == 0 || id > c->occurrence_count)
        return false;
    *out = c->occurrences[id - 1];
    return true;
}
