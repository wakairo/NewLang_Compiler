#include "fixed_field_internal.h"
#include "ordinary_control_internal.h"
#include "semantic_internal.h"

#include <stdlib.h>

bool nl_sum_authority(const NLSemanticContext *c, NLTypeId type)
{
    if (type == 2 || c->types[type - 1].one_backing_target != 0)
        return true;
    const NLSemanticTypeView t = c->types[type - 1].view;
    if (t.kind == NL_TYPE_SLOT || t.kind == NL_TYPE_STORAGE ||
        t.kind == NL_TYPE_ALLOCATION)
        return true;
    if (t.kind == NL_TYPE_SUM)
        for (size_t i = 0; i < t.variant_count; ++i) {
            NLTypeId p = c->types[type - 1].variant_types[i];
            if (p != 0 && nl_sum_authority(c, p))
                return true;
        }
    return false;
}

static bool unknown_sum(NLSemanticValueView v)
{
    return !v.variant && !v.sum_payload &&
           v.dependencies == NL_DEPENDENCY_FREE && !v.value_dependency_count &&
           !v.reference_count && !v.reference.place &&
           !v.reference.incarnation && !v.reference.scope &&
           v.reference.provenance == NL_PROVENANCE_UNKNOWN &&
           !v.reference.readable && !v.reference.writable &&
           !v.reference.occurrence_dependency && !v.field_count &&
           !v.scalar_known && !v.scalar_value && !v.domain && !v.slot_place &&
           !v.allocation_region && !v.occupancy.region && !v.occupancy.start &&
           !v.occupancy.length;
}

bool nl_ordinary_sum_unknown(const NLSemanticContext *c, NLSemanticValueView v)
{
    return nl_ordinary_copy_sum_type(c, v.type) && unknown_sum(v);
}

/* A Held occurrence transports the existing member IDs of its actual
 * product. Semantic world validation still owns the raw and Domain records. */
static bool custody_payload(const NLSemanticContext *c, NLValueId id,
                            NLSemanticValueView v)
{
    const NLTypeEntry *owner = &c->types[v.type - 1];
    if (v.field_count != owner->view.field_count ||
        !nl_list_holds(v.fields, v.field_count))
        return false;
    for (size_t i = 0; i < v.field_count; ++i) {
        NLSemanticValueView member;
        if (!nl_semantic_value_view(c, v.fields[i], &member) ||
            member.type != owner->field_types[i] || member.sum_owner ||
            (v.carrier != NL_CARRIER_ENDED &&
             (member.aggregate_owner != id ||
              member.carrier != NL_CARRIER_AGGREGATE)))
            return false;
        for (size_t j = 0; j < i; ++j)
            if (v.fields[i] == v.fields[j])
                return false;
        if (nl_root_pointer_type(c, member.type)) {
            member.aggregate_owner = 0;
            if (!nl_link_pointer_package(c, member.type, member))
                return false;
        } else if (member.type == nl_semantic_domain_type(c)) {
            if (!member.domain || member.domain > c->domain_count)
                return false;
        } else if (c->types[member.type - 1].view.kind == NL_TYPE_ALLOCATION) {
            const bool formal = v.fields[i] <= c->definition_owner_values;
            if ((!member.allocation_region && !formal) ||
                member.allocation_region > c->region_count)
                return false;
        }
    }
    return true;
}

static bool ordinary_transport_package(const NLSemanticContext *, NLTypeId,
                                       NLValueId, size_t);

/* A non-owning outcome can carry a scalar without lending any authority. */
bool nl_custody_copy_payload(const NLSemanticContext *c, NLTypeId type,
                             NLValueId id)
{
    return type == 0 ? id == 0
                     : (nl_ordinary_scalar_loan_type(c, type) ||
                        type == nl_semantic_unit_type(c)) &&
                           ordinary_transport_package(c, type, id, 0);
}

bool nl_custody_same_copy_payload(const NLSemanticContext *a, NLValueId left,
                                  const NLSemanticContext *b, NLValueId right,
                                  NLTypeId type)
{
    if (!nl_custody_copy_payload(a, type, left) ||
        !nl_custody_copy_payload(b, type, right))
        return false;
    if (!type)
        return true;
    const NLSemanticValueView x = a->values[left - 1], y = b->values[right - 1];
    const NLScalarBounds m = x.scalar_bounds, n = y.scalar_bounds;
    return x.scalar_known == y.scalar_known &&
           x.scalar_value == y.scalar_value && m.present == n.present &&
           m.unentered == n.unentered && m.excludes_zero == n.excludes_zero &&
           m.excludes_ones == n.excludes_ones && m.lower == n.lower &&
           m.upper == n.upper;
}

/* A whole optional owner carries its possible payload before the tag is
 * selected. It has no unconditional payload occurrence. Without a payload
 * only tags that own nothing are possible, and the owned variant is 0. */
bool nl_custody_sum_cases(const NLSemanticContext *c, NLValueId id,
                          size_t *owned_variant, uint64_t *other_variants)
{
    NLSemanticValueView value, payload;
    if (!nl_semantic_value_view(c, id, &value) || value.variant ||
        !nl_custody_sum_type(c, value.type) ||
        (value.sum_payload &&
         (!nl_semantic_value_view(c, value.sum_payload, &payload) ||
          !nl_custody_owner_type(c, payload.type) ||
          (value.carrier != NL_CARRIER_ENDED &&
           (payload.carrier != NL_CARRIER_SUM || payload.sum_owner != id)) ||
          !custody_payload(c, value.sum_payload, payload))))
        return false;
    NLSemanticValueView carrier = value;
    carrier.sum_payload = 0;
    if (!unknown_sum(carrier))
        return false;
    const NLTypeEntry *type = &c->types[value.type - 1];
    size_t owned = 0;
    uint64_t other = 0;
    for (size_t i = 0; i < type->view.variant_count; ++i) {
        const NLValueId proof = nl_sem_payload_bounds(&value, i + 1);
        if (nl_sem_absent_variant(&value, i + 1)) {
            if (proof)
                return false;
            continue;
        }
        const NLTypeId item = type->variant_types[i];
        if (value.sum_payload && item == payload.type && !owned && !proof)
            owned = i + 1;
        else if (nl_custody_copy_payload(c, item, proof) &&
                 (!proof || c->values[proof - 1].carrier == NL_CARRIER_ENDED))
            other |= nl_sem_variant_bit(i + 1);
        else
            return false;
    }
    if (!other || (value.sum_payload ? !owned : !(other & (other - 1))))
        return false;
    if (owned_variant)
        *owned_variant = owned;
    if (other_variants)
        *other_variants = other;
    return true;
}

bool nl_custody_conditional_sum(const NLSemanticContext *c, NLValueId id,
                                size_t *owned_variant, size_t *other_variant)
{
    size_t owned;
    uint64_t others;
    if (!nl_custody_sum_cases(c, id, &owned, &others) || !owned ||
        (others & (others - 1)))
        return false;
    if (owned_variant)
        *owned_variant = owned;
    if (other_variant) {
        size_t other = 1;
        while (others != nl_sem_variant_bit(other))
            ++other;
        *other_variant = other;
    }
    return true;
}

/* A transported package keeps exact live member ownership. Ended carriers
 * can still describe historical member IDs in the checked expression. */
static bool ordinary_transport_package(const NLSemanticContext *c,
                                       NLTypeId type, NLValueId id,
                                       size_t depth)
{
    NLSemanticValueView value;
    if (depth >= NL_SEMANTIC_MAX_DEPTH ||
        !nl_semantic_value_view(c, id, &value) || value.type != type)
        return false;
    const bool sum = nl_ordinary_sum_type(c, type);
    const bool pointer = nl_root_pointer_type(c, type);
    const bool domain = type == nl_semantic_domain_type(c);
    const bool span = c->types[type - 1].view.kind == NL_TYPE_SPAN;
    const bool owner = !domain && nl_sum_owner_type(c, type);
    if (!sum && !pointer && !domain && !span && !owner &&
        !nl_ordinary_copy_member_type(c, type))
        return false;
    const NLTypeEntry *entry = &c->types[type - 1];
    if (value.sum_owner) {
        NLSemanticValueView owner;
        if (!nl_semantic_value_view(c, value.sum_owner, &owner) ||
            !nl_ordinary_sum_type(c, owner.type) || owner.sum_payload != id)
            return false;
    }
    if (value.aggregate_owner) {
        NLSemanticValueView owner;
        if (value.sum_owner ||
            !nl_semantic_value_view(c, value.aggregate_owner, &owner) ||
            (!nl_fixed_array_type(c, owner.type) &&
             ((sum && !nl_link_type(c, type)) ||
              !nl_ordinary_copy_product_type(c, owner.type))))
            return false;
        bool owns = false;
        for (size_t i = 0; i < c->types[owner.type - 1].view.field_count; ++i)
            owns |= owner.fields[i] == id;
        if (!owns)
            return false;
    }
    if (pointer)
        return nl_link_pointer_package(c, type, value);
    if (span)
        return nl_span_package(c, value);
    if (owner)
        return custody_payload(c, id, value);
    NLSemanticValueView expected = {
        .type = type,
        .carrier = value.carrier,
        .owner_place = value.owner_place,
        .sum_owner = value.sum_owner,
        .aggregate_owner = value.aggregate_owner,
        .domain = domain ? value.domain : 0,
        .field_count = nl_ordinary_copy_product_type(c, type) ||
                               nl_heap_array_type(c, type)
                           ? entry->view.field_count
                           : 0,
        .variant = sum ? value.variant : 0,
        .sum_payload = sum ? value.sum_payload : 0,
        .scalar_known = !sum && !entry->view.field_count && value.scalar_known,
        .scalar_value =
            !sum && !entry->view.field_count ? value.scalar_value : 0};
    if (nl_heap_array_type(c, type))
        expected.length_value = value.length_value;
    expected.fields = value.fields;
    if ((domain && (!value.domain || value.domain > c->domain_count)) ||
        !nl_node_value_same(value, expected))
        return false;
    for (size_t i = 0; i < expected.field_count; ++i) {
        for (size_t j = 0; j < i; ++j)
            if (value.fields[i] == value.fields[j])
                return false;
        if (!ordinary_transport_package(c, entry->field_types[i],
                                        value.fields[i], depth + 1) ||
            (value.carrier != NL_CARRIER_ENDED &&
             c->values[value.fields[i] - 1].aggregate_owner != id))
            return false;
    }
    if (!sum)
        return true;
    if (!value.variant)
        return nl_ordinary_sum_unknown(c, value);
    if (value.variant > entry->view.variant_count)
        return false;
    const NLTypeId payload_type = entry->variant_types[value.variant - 1];
    if (!payload_type)
        return !value.sum_payload;
    return ordinary_transport_package(c, payload_type, value.sum_payload,
                                      depth + 1) &&
           (value.carrier == NL_CARRIER_ENDED ||
            c->values[value.sum_payload - 1].sum_owner == id);
}

bool nl_ordinary_sum_package(const NLSemanticContext *c, NLTypeId type,
                             NLValueId id)
{
    return nl_ordinary_sum_type(c, type) &&
           ordinary_transport_package(c, type, id, 0);
}

/* Follow the installed payload chain and its ordinary child scopes together.
 * The caller relates the resulting root to its lexical loan or scoped formal.
 */
bool nl_ordinary_sum_loan_origin(const NLSemanticContext *c,
                                 NLReferenceFacts ref, NLReferenceFacts *origin)
{
    NLPlaceId place = ref.place;
    NLScopeId scope = ref.scope;
    for (size_t depth = 0; depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        NLSemanticScopeView current;
        if (!place || place > c->place_count ||
            !nl_semantic_scope_view(c, scope, &current) || !current.active)
            return false;
        const NLSemanticPlaceView p = c->places[place - 1];
        if (!p.live || p.parent_aggregate || p.governing_domain ||
            p.placement.region ||
            (depth == 0 && p.incarnation != ref.incarnation))
            return false;
        if (!p.parent_sum) {
            const bool observed_affine =
                !depth && !ref.writable && nl_ordinary_sum_type(c, p.type);
            if (!p.independent_root ||
                (!nl_ordinary_copy_sum_type(c, p.type) && !observed_affine) ||
                (!depth && ref.occurrence_dependency))
                return false;
            *origin = ref;
            origin->place = place;
            origin->incarnation = p.incarnation;
            origin->scope = scope;
            origin->occurrence_dependency = 0;
            return true;
        }
        if (p.parent_sum > c->place_count || !current.parent ||
            current.parent_authority)
            return false;
        const NLSemanticPlaceView parent = c->places[p.parent_sum - 1];
        const NLOccurrenceId id = parent.payload_occurrence;
        if (!nl_ordinary_copy_sum_type(c, parent.type) || !id ||
            id > c->occurrence_count ||
            (depth == 0 && id != ref.occurrence_dependency))
            return false;
        const NLSemanticOccurrenceView occurrence = c->occurrences[id - 1];
        if (!occurrence.live || occurrence.root != p.parent_sum ||
            occurrence.payload_place != place)
            return false;
        place = p.parent_sum;
        scope = current.parent;
    }
    return false;
}

bool nl_sum_unknown_node_option(const NLSemanticContext *c,
                                NLSemanticValueView v)
{
    if (!v.type || v.type > c->type_count || !unknown_sum(v))
        return false;
    const NLTypeEntry *t = &c->types[v.type - 1];
    const NLTypeId pointer = t->option_target;
    return t->view.kind == NL_TYPE_SUM && t->view.is_copy &&
           t->view.is_discardable && pointer != 0 &&
           c->types[pointer - 1].view.kind == NL_TYPE_PTR &&
           nl_recursive_local_type(c, c->types[pointer - 1].view.target) &&
           c->types[c->types[pointer - 1].view.target - 1].view.field_count ==
               2;
}

NLCheckStatus nl_sum_attach(NLSemanticContext *c, NLPlaceId root)
{
    const NLSemanticPlaceView r = c->places[root - 1];
    if (c->types[r.type - 1].view.kind != NL_TYPE_SUM)
        return NL_CHECK_OK;
    const NLSemanticValueView v = c->values[r.current_value - 1];
    if (v.variant == 0)
        return (nl_sum_unknown_node_option(c, v) ||
                nl_ordinary_sum_unknown(c, v) ||
                (r.independent_root && !r.governing_domain &&
                 !r.placement.region &&
                 nl_custody_sum_cases(c, r.current_value, NULL, NULL)))
                   ? NL_CHECK_OK /* no unconditionally present occurrence */
                   : NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (v.sum_payload == 0)
        return NL_CHECK_OK;
    if (c->occurrence_count >= NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    NLSemanticOccurrenceView *storage =
        realloc(c->occurrences, (c->occurrence_count + 1) * sizeof(*storage));
    if (storage == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    c->occurrences = storage;
    NLCheckStatus status;
    /* Reserve history before child allocation; candidate rollback owns failure.
     */
    const NLOccurrenceId occurrence = ++c->occurrence_count;
    c->occurrences[occurrence - 1] = (NLSemanticOccurrenceView){0};
    NLPlaceId child;
    status = nl_sem_new_place(c, c->values[v.sum_payload - 1].type,
                              r.governing_domain, false, v.sum_payload, &child);
    if (status != NL_CHECK_OK)
        return status;
    c->places[child - 1].parent_sum = root;
    c->places[root - 1].payload_occurrence = occurrence;
    c->occurrences[occurrence - 1] =
        (NLSemanticOccurrenceView){true, root, child, v.variant};
    c->values[v.sum_payload - 1].sum_owner = r.current_value;
    return NL_CHECK_OK;
}

void nl_sum_detach(NLSemanticContext *c, NLPlaceId root)
{
    NLOccurrenceId o = c->places[root - 1].payload_occurrence;
    if (o == 0)
        return;
    NLSemanticOccurrenceView *e = &c->occurrences[o - 1];
    NLPlaceId child = e->payload_place;
    NLValueId payload = c->places[child - 1].current_value;
    nl_sum_detach(c, child);
    nl_fixed_detach(c, child);
    e->live = false;
    c->places[child - 1].live = false;
    c->places[child - 1].current_value = 0;
    c->places[child - 1].current_fact = 0;
    c->values[payload - 1].carrier = NL_CARRIER_SUM;
    c->values[payload - 1].owner_place = 0;
    c->places[root - 1].payload_occurrence = 0;
}

NLCheckStatus nl_sum_payload_changed(NLSemanticContext *c, NLPlaceId child)
{
    NLPlaceId root = c->places[child - 1].parent_sum;
    if (root == 0)
        return NL_CHECK_OK;
    NLValueId old = c->places[root - 1].current_value, next;
    NLCheckStatus status = nl_sem_new_value(c, c->values[old - 1], &next);
    if (status != NL_CHECK_OK)
        return status;
    NLValueFactId fact;
    status = nl_sem_fresh_fact(c, &fact);
    if (status != NL_CHECK_OK)
        return status;
    c->values[next - 1].sum_payload = c->places[child - 1].current_value;
    c->values[next - 1].carrier = NL_CARRIER_PLACE;
    c->values[next - 1].owner_place = root;
    c->values[c->places[child - 1].current_value - 1].sum_owner = next;
    c->values[old - 1].carrier =
        NL_CARRIER_ENDED; /* member is transferred, not ended */
    c->values[old - 1].owner_place = 0;
    c->places[root - 1].current_value = next;
    c->places[root - 1].current_fact = fact;
    return c->places[root - 1].parent_aggregate
               ? nl_fixed_member_changed(c, root, next)
               : nl_sum_payload_changed(c, root);
}

/* Structural ownership/occurrence invariant for committed states. Historical
 * ended packages may retain inspection IDs; only live carriers own members. */
NLCheckStatus nl_sum_validate(const NLSemanticContext *c)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView v = c->values[i];
        const NLTypeEntry *t = &c->types[v.type - 1];
        if (v.carrier == NL_CARRIER_ENDED || t->view.kind != NL_TYPE_SUM)
            continue;
        if (nl_sum_unknown_node_option(c, v) || nl_ordinary_sum_unknown(c, v) ||
            nl_custody_sum_cases(c, i + 1, NULL, NULL))
            continue;
        if (v.variant == 0 || v.variant > t->view.variant_count)
            return NL_CHECK_INTERNAL_ERROR;
        NLTypeId payload_type = t->variant_types[v.variant - 1];
        if ((payload_type == 0) != (v.sum_payload == 0))
            return NL_CHECK_INTERNAL_ERROR;
        if (payload_type != 0) {
            if (v.sum_payload > c->value_count)
                return NL_CHECK_INTERNAL_ERROR;
            const NLSemanticValueView p = c->values[v.sum_payload - 1];
            if (p.type != payload_type || p.sum_owner != i + 1 ||
                (p.carrier != NL_CARRIER_PLACE && p.carrier != NL_CARRIER_SUM))
                return NL_CHECK_INTERNAL_ERROR;
            if (v.carrier == NL_CARRIER_LOOSE && p.carrier != NL_CARRIER_SUM)
                return NL_CHECK_INTERNAL_ERROR;
        }
    }
    for (size_t i = 0; i < c->place_count; ++i) {
        const NLSemanticPlaceView r = c->places[i];
        if (c->types[r.type - 1].view.kind != NL_TYPE_SUM || !r.live)
            continue;
        const NLSemanticValueView v = c->values[r.current_value - 1];
        /* A fixed-field place is a borrowed view of an aggregate-owned sum,
         * not a second package owner. Validate the exact ownership path. */
        const NLSemanticPlaceView *parent =
            r.parent_aggregate && nl_fixed_live(c, i + 1)
                ? &c->places[r.parent_aggregate - 1]
                : NULL;
        const bool field_owned =
            parent &&
            ((nl_recursive_local_type(c, parent->type) &&
              r.parent_field_index + 1 < parent->fixed_field_count) ||
             (nl_ordinary_copy_product_type(c, parent->type) &&
              nl_link_type(c, r.type)) ||
             (nl_fixed_array_type(c, parent->type) &&
              c->types[parent->type - 1].view.target == r.type)) &&
            v.carrier == NL_CARRIER_AGGREGATE && v.owner_place == 0 &&
            v.aggregate_owner && v.aggregate_owner <= c->value_count &&
            v.aggregate_owner == parent->current_value &&
            c->values[v.aggregate_owner - 1].fields[r.parent_field_index] ==
                r.current_value;
        if (v.type != r.type ||
            (!field_owned &&
             (v.carrier != NL_CARRIER_PLACE || v.owner_place != i + 1)))
            return NL_CHECK_INTERNAL_ERROR;
        if ((v.sum_payload == 0) != (r.payload_occurrence == 0) &&
            !(r.independent_root && !r.governing_domain &&
              !r.placement.region && !r.payload_occurrence &&
              nl_custody_sum_cases(c, r.current_value, NULL, NULL)))
            return NL_CHECK_INTERNAL_ERROR;
        if (r.payload_occurrence != 0) {
            if (r.payload_occurrence > c->occurrence_count)
                return NL_CHECK_INTERNAL_ERROR;
            const NLSemanticOccurrenceView o =
                c->occurrences[r.payload_occurrence - 1];
            if (!o.live || o.root != i + 1 || o.variant != v.variant ||
                o.payload_place == 0 || o.payload_place > c->place_count)
                return NL_CHECK_INTERNAL_ERROR;
            const NLSemanticPlaceView p = c->places[o.payload_place - 1];
            if (!p.live || p.independent_root || p.parent_sum != i + 1 ||
                p.current_value != v.sum_payload || p.placement.region != 0 ||
                p.governing_domain != r.governing_domain)
                return NL_CHECK_INTERNAL_ERROR;
        }
    }
    for (size_t i = 0; i < c->occurrence_count; ++i) {
        const NLSemanticOccurrenceView o = c->occurrences[i];
        if (o.live && (o.root == 0 || o.root > c->place_count ||
                       !c->places[o.root - 1].live ||
                       c->places[o.root - 1].payload_occurrence != i + 1))
            return NL_CHECK_INTERNAL_ERROR;
    }
    return NL_CHECK_OK;
}
