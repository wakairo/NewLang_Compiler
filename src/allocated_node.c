#include "allocated_node_internal.h"
#include "fixed_field_internal.h"
#include "semantic_internal.h"
#include <stdlib.h>
#include <string.h>

bool nl_allocated_copy_type(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView view;
    return nl_semantic_type_view(c, type, &view) && view.layout_known &&
           view.size && view.alignment && !view.owns_heap &&
           (nl_ordinary_copy_member_type(c, type) ||
            nl_fixed_array_type(c, type));
}

bool nl_allocated_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_allocated_copy_type(c, type) || nl_recursive_local_type(c, type);
}

bool nl_allocated_copy_body(const NLCheckedFragment *body,
                            const NLSemanticContext *c)
{
    for (size_t i = 0; i < body->count; ++i) {
        const NLCheckedNodeView *node = &body->nodes[i];
        if (node->kind == NL_CHECKED_TRY_ALLOCATE_ONE)
            return node->allocation_trial &&
                   nl_allocated_copy_type(c, node->allocation_target);
    }
    return false;
}

NLCheckStatus nl_allocated_write_access(const NLSemanticContext *c,
                                        NLValueId pointer)
{
    if (pointer == 0 || pointer > c->value_count)
        return NL_CHECK_SEMANTIC_ERROR;
    const NLSemanticValueView v = c->values[pointer - 1];
    const NLSemanticTypeView t = c->types[v.type - 1].view;
    const NLReferenceFacts f = v.reference;
    if (v.reference_count != 0 || f.provenance == NL_PROVENANCE_UNKNOWN)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (t.kind != NL_TYPE_PTR || !nl_allocated_type(c, t.target) ||
        f.provenance != NL_PROVENANCE_VALID || !f.writable || !f.readable ||
        !nl_fixed_live(c, f.place))
        return NL_CHECK_SEMANTIC_ERROR;
    const NLSemanticPlaceView root = c->places[f.place - 1];
    const NLSemanticTypeView h = c->types[t.target - 1].view;
    if (root.type != t.target || root.incarnation != f.incarnation ||
        !root.independent_root || root.parent_aggregate != 0 ||
        root.parent_sum != 0 || root.governing_domain == 0 ||
        !c->domains[root.governing_domain - 1].live ||
        root.placement.region == 0 || root.placement.region > c->region_count ||
        !h.layout_known || h.alignment == 0 ||
        root.placement.length != h.size ||
        root.placement.start % h.alignment != 0)
        return NL_CHECK_SEMANTIC_ERROR;
    const NLSemanticBackingView backing =
        c->regions[root.placement.region - 1].view;
    return backing.live && backing.ordinary_write &&
                   backing.alignment >= h.alignment &&
                   root.placement.start <= backing.size &&
                   root.placement.length <= backing.size - root.placement.start
               ? NL_CHECK_OK
               : NL_CHECK_SEMANTIC_ERROR;
}

/* Private candidate operations. The caller owns clone/rollback on any failure.
 * No host pointer, address, allocation event or live authority at registration.
 * The existing Linux x86_64 execution target uses one word tag + one pointer
 * word per link, followed by u8 and alignment padding: private size 24 for
 * one link, 56 for three links, alignment 8. The three-link plan is used only
 * by this semantic gate; no native three-link lowering is enabled here.
 * This is a target representation plan, never a source ABI/layout guarantee. */
static NLCheckStatus string_copy(const char *text, char **out)
{
    *out = malloc(strlen(text) + 1);
    if (*out == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    memcpy(*out, text, strlen(text) + 1);
    return NL_CHECK_OK;
}
/* Prepare only the existing supported-target type plan, never an allocation
 * or lifetime fact. Registration owns a private clone. Unsupported targets
 * acquire no layout knowledge here; actual allocation keeps its old fence. */
NLCheckStatus nl_allocated_prepare_layout(NLSemanticContext *c, NLTypeId h)
{
    NLSemanticTypeView view;
    if (!nl_semantic_type_view(c, h, &view))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    if (!nl_recursive_local_type(c, h)) {
        /* These core scalars get the same target layout used in ordinary
         * product members. Publish it in this private world for slot checks. */
        if (view.kind == NL_TYPE_USIZE || view.kind == NL_TYPE_BOOL ||
            view.kind == NL_TYPE_UNIT) {
            NLNominalLayout layout;
            if (!nl_nominal_layout(c, &h, 1, &layout))
                return NL_CHECK_SEMANTIC_UNSUPPORTED;
            c->types[h - 1].view.layout_known = true;
            c->types[h - 1].view.size = layout.size;
            c->types[h - 1].view.alignment = layout.alignment;
        }
        return nl_allocated_copy_type(c, h) ? NL_CHECK_OK
                                            : NL_CHECK_SEMANTIC_UNSUPPORTED;
    }
#if defined(__linux__) && defined(__x86_64__)
    const size_t size = c->types[h - 1].view.field_count == 4 ? 56 : 24;
    if (c->types[h - 1].view.layout_known &&
        (c->types[h - 1].view.size != size ||
         c->types[h - 1].view.alignment != 8))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    c->types[h - 1].view.layout_known = true;
    c->types[h - 1].view.size = size;
    c->types[h - 1].view.alignment = 8;
#endif
    return NL_CHECK_OK;
}
NLCheckStatus nl_allocated_registry(NLSemanticContext *c, NLTypeId h,
                                    NLTypeId *option)
{
#if !defined(__linux__) || !defined(__x86_64__)
    return NL_CHECK_SEMANTIC_UNSUPPORTED;
#endif
    NLCheckStatus layout = nl_allocated_prepare_layout(c, h);
    if (layout != NL_CHECK_OK)
        return layout;
    for (size_t i = 0; i < c->type_count; ++i) {
        if (c->types[i].allocated_target != 0) {
            if (c->types[i].allocated_target != h &&
                !(nl_allocated_copy_type(c, h) &&
                  nl_allocated_copy_type(c, c->types[i].allocated_target)))
                return NL_CHECK_SEMANTIC_UNSUPPORTED;
            *option = i + 1;
            return NL_CHECK_OK;
        }
    }
    NLTypeId bundle, sum;
    NLCheckStatus s = nl_sem_nominal(c, "OneBacking", false, false, &bundle);
    if (s != NL_CHECK_OK)
        return s;
    c->types[bundle - 1].one_backing_target = h;
    c->types[bundle - 1].view.field_count = 2;
    const NLTypeId members[] = {nl_semantic_core_type(c, NL_TYPE_ALLOCATION),
                                nl_semantic_core_type(c, NL_TYPE_STORAGE)};
    s = nl_list_ids(c, members, 2, &c->types[bundle - 1].field_types);
    if (s != NL_CHECK_OK)
        return s;
    s = string_copy("allocation", &c->types[bundle - 1].field_names[0]);
    if (s == NL_CHECK_OK)
        s = string_copy("raw", &c->types[bundle - 1].field_names[1]);
    if (s != NL_CHECK_OK)
        return s;
    s = nl_sem_nominal(c, "<allocated-option>", false, false, &sum);
    if (s != NL_CHECK_OK)
        return s;
    c->types[sum - 1].allocated_target = h;
    c->types[sum - 1].view.kind = NL_TYPE_SUM;
    c->types[sum - 1].view.variant_count = 2;
    c->types[sum - 1].variant_types[1] = bundle;
    s = string_copy("None", &c->types[sum - 1].variant_names[0]);
    if (s == NL_CHECK_OK)
        s = string_copy("Some", &c->types[sum - 1].variant_names[1]);
    if (s == NL_CHECK_OK)
        *option = sum;
    return s;
}
/* Resolve the already registered concrete carrier. This is a source
 * selection and layout query; eligibility never creates an original. */
NLTypeId nl_transport_target(const NLSemanticContext *c, NLTypeId type)
{
    if (!type || type > c->type_count)
        return 0;
    const NLTypeEntry *entry = &c->types[type - 1];
    const NLTypeId target = entry->live_tail_target ? entry->live_tail_target
                                                    : entry->one_backing_target;
    return target && nl_recursive_local_type(c, target) &&
                   c->types[target - 1].view.field_count == 2
               ? target
               : 0;
}

bool nl_transport_relay_signature(const NLSemanticContext *c,
                                  const NLTypeId *parameters, size_t count,
                                  NLTypeId result)
{
    return count == 1 && parameters[0] == result &&
           nl_transport_target(c, result);
}

/* Shape of a source definition, with no authority at an actual call.
 * Only CHECK can establish the two incoming originals and their exits. */
bool nl_owner_choice_signature(const NLSemanticContext *c,
                               const NLTypeId *parameters, size_t count,
                               NLTypeId result)
{
    if (count < 2 || !nl_transport_target(c, result) ||
        !c->types[result - 1].one_backing_target)
        return false;
    size_t owners = 0;
    for (size_t i = 0; i < count; ++i) {
        const NLTypeId type = parameters[i];
        if (type == result)
            ++owners;
        else if (type != nl_semantic_core_type(c, NL_TYPE_BOOL) &&
                 type != nl_semantic_core_type(c, NL_TYPE_U8) &&
                 type != nl_semantic_core_type(c, NL_TYPE_USIZE))
            return false;
    }
    return owners == 2;
}

/* Select the ordinary two-H unit by the roles of its registered definitions.
 * This predicate has no authority over a checked call or allocation edge. */
NLTypeId nl_transport_entry(const NLSemanticContext *c, size_t function)
{
    if (!function || function > c->function_count)
        return 0;
    const NLFunctionEntry *entry = &c->functions[function - 1];
    if (entry->count || entry->result != nl_semantic_unit_type(c) ||
        strcmp(entry->name, "main"))
        return 0;
    for (NLTypeId i = 1; i <= c->type_count; ++i)
        if (nl_ordinary_copy_product_type(c, i))
            return 0;
    NLTypeId packet = 0;
    bool terminal = false;
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *f = &c->functions[i];
        if (!f->body || f == entry)
            continue;
        if (f->owner_producer)
            packet = f->result;
        else if (f->owner_receiver)
            terminal = true;
        else if (!f->custody_recipient &&
                 !nl_transport_relay_signature(c, f->parameters, f->count,
                                               f->result))
            return 0;
    }
    return terminal && nl_transport_target(c, packet) ? packet : 0;
}

NLCheckStatus nl_allocated_grant(NLSemanticContext *c, NLTypeId option,
                                 NLTypeId h, bool success,
                                 NLCheckedNodeView *event,
                                 NLCheckDiagnostic *diagnostic)
{
    /* The Option carrier is shared. The trial selects the actual layout. */
    if (h == 0 || !nl_allocated_type(c, h))
        return NL_CHECK_INTERNAL_ERROR;
    event->kind = NL_CHECKED_TRY_ALLOCATE_ONE;
    event->type = option;
    event->allocation_trial = true;
    event->allocation_success = success;
    event->allocation_target = h;
    event->allocation_size = c->types[h - 1].view.size;
    event->allocation_alignment = c->types[h - 1].view.alignment;
    NLValueId bundle = 0;
    if (success) {
        NLRawOperation op = {
            .kind = NL_RAW_ALLOCATE,
            .span = event->span,
            .data.allocate = {.size = {true, event->allocation_size},
                              .alignment = {true, event->allocation_alignment},
                              .ordinary_read = true,
                              .ordinary_write = true}};
        NLCheckedNodeView raw = {.kind = NL_CHECKED_ALLOCATE};
        const NLValueId inputs[2] = {0};
        NLCheckStatus s = nl_raw_apply(c, &op, inputs, &raw, diagnostic);
        if (s != NL_CHECK_OK)
            return s;
        event->allocation_authority = raw.results[0].value;
        event->storage_authority = raw.results[1].value;
        event->backing =
            c->values[event->allocation_authority - 1].allocation_region;
        NLTypeId type = c->types[option - 1].variant_types[1];
        const NLValueId members[] = {event->allocation_authority,
                                     event->storage_authority};
        s = nl_sem_new_value(c,
                             (NLSemanticValueView){.type = type,
                                                   .field_count = 2,
                                                   .fields = members},
                             &bundle);
        if (s != NL_CHECK_OK)
            return s;
        for (size_t i = 0; i < 2; ++i) {
            NLValueId member = c->values[bundle - 1].fields[i];
            c->values[member - 1].carrier = NL_CARRIER_AGGREGATE;
            c->values[member - 1].aggregate_owner = bundle;
        }
    }
    NLValueId sum;
    NLCheckStatus s = nl_sem_new_value(
        c,
        (NLSemanticValueView){
            .type = option, .variant = success ? 2 : 1, .sum_payload = bundle},
        &sum);
    if (s != NL_CHECK_OK)
        return s;
    if (bundle != 0) {
        c->values[bundle - 1].carrier = NL_CARRIER_SUM;
        c->values[bundle - 1].sum_owner = sum;
    }
    event->result_count = 1;
    event->results[0] = (NLCheckedResult){option, sum};
    return NL_CHECK_OK;
}

/* Type registration only: no concrete root, region, domain, value or grant. */
NLCheckStatus nl_custody_registry(NLSemanticContext *c, NLTypeId h,
                                  NLTypeId *out)
{
    NLTypeId packet = 0;
    NLCheckStatus status = nl_live_tail_registry(c, h, &packet);
    if (status != NL_CHECK_OK)
        return status;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].option_target == packet) {
            *out = i + 1;
            return NL_CHECK_OK;
        }
    NLTypeId sum = 0;
    status = nl_sem_nominal(c, "<custody-option>", false, false, &sum);
    if (status != NL_CHECK_OK)
        return status;
    c->types[sum - 1].option_target = packet;
    c->types[sum - 1].view.kind = NL_TYPE_SUM;
    c->types[sum - 1].view.variant_count = 2;
    c->types[sum - 1].variant_types[1] = packet;
    status = string_copy("None", &c->types[sum - 1].variant_names[0]);
    if (status == NL_CHECK_OK)
        status = string_copy("Some", &c->types[sum - 1].variant_names[1]);
    if (status == NL_CHECK_OK)
        *out = sum;
    return status;
}

NLCheckStatus nl_live_tail_registry(NLSemanticContext *c, NLTypeId h,
                                    NLTypeId *out)
{
    if (!nl_recursive_local_type(c, h))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    for (size_t i = 0; i < c->type_count; ++i) {
        if (c->types[i].live_tail_target == h) {
            *out = i + 1;
            return NL_CHECK_OK;
        }
        if (c->types[i].name != NULL &&
            strcmp(c->types[i].name, "LiveTail") == 0)
            return NL_CHECK_SEMANTIC_ERROR;
    }
    for (size_t i = 0; i < c->function_count; ++i)
        if (strcmp(c->functions[i].name, "LiveTail") == 0)
            return NL_CHECK_SEMANTIC_ERROR;
    for (size_t i = 0; i < c->binding_count; ++i)
        if (!c->bindings[i].hidden &&
            strcmp(c->bindings[i].name, "LiveTail") == 0)
            return NL_CHECK_SEMANTIC_ERROR;
    NLTypeId ptr, t;
    NLCheckStatus s =
        nl_sem_compound(c, NL_TYPE_PTR, h, NL_ACCESS_READ, false, &ptr);
    if (s != NL_CHECK_OK)
        return s;
    s = nl_sem_nominal(c, "LiveTail", false, false, &t);
    if (s != NL_CHECK_OK)
        return s;
    c->types[t - 1].live_tail_target = h;
    c->types[t - 1].view.field_count = 3;
    const NLTypeId fields[] = {ptr,
                               nl_semantic_core_type(c, NL_TYPE_ALLOCATION),
                               nl_semantic_domain_type(c)};
    const char *names[] = {"owned_ptr", "owned_allocation", "owned_domain"};
    s = nl_list_ids(c, fields, 3, &c->types[t - 1].field_types);
    if (s != NL_CHECK_OK)
        return s;
    for (size_t i = 0; i < 3; ++i) {
        s = string_copy(names[i], &c->types[t - 1].field_names[i]);
        if (s != NL_CHECK_OK)
            return s;
    }
    *out = t;
    return NL_CHECK_OK;
}
