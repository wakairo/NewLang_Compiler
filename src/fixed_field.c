#include "fixed_field_internal.h"
#include "ordinary_integer_internal.h"
#include "semantic_internal.h"
#include <stdint.h>
#include <string.h>

/* Exactly the completed §16.3 shape, selected by nominal metadata, not its
 * source name. The committed recursive link is declaration index zero. */
bool nl_recursive_local_type(const NLSemanticContext *c, NLTypeId type)
{
    if (type == 0 || type > c->type_count)
        return false;
    const NLTypeEntry *t = &c->types[type - 1];
    if (!t->recursive_header || t->incomplete ||
        t->view.kind != NL_TYPE_NOMINAL ||
        (t->view.field_count != 2 && t->view.field_count != 4) ||
        !t->view.is_copy || !t->view.is_discardable)
        return false;
    for (size_t i = 0; i < t->view.field_count - 1; ++i) {
        const NLTypeId link = t->field_types[i];
        if (link == 0 || link > c->type_count)
            return false;
        const NLTypeId ptr = c->types[link - 1].option_target;
        if (ptr == 0 || ptr > c->type_count ||
            c->types[link - 1].view.kind != NL_TYPE_SUM ||
            c->types[ptr - 1].view.kind != NL_TYPE_PTR ||
            c->types[ptr - 1].view.target != type)
            return false;
    }
    return t->field_types[t->view.field_count - 1] ==
           nl_semantic_core_type(c, NL_TYPE_U8);
}

bool nl_semantic_recursive_local_type(const NLSemanticContext *c, NLTypeId type)
{
    return c != NULL && nl_recursive_local_type(c, type);
}

bool nl_semantic_recursive_link_types(const NLSemanticContext *c, NLTypeId type,
                                      NLTypeId *pointer)
{
    if (pointer == NULL || !nl_semantic_recursive_local_type(c, type))
        return false;
    *pointer = c->types[c->types[type - 1].field_types[0] - 1].option_target;
    return true;
}

static bool ordinary_copy_scalar(NLSemanticTypeKind kind)
{
    return nl_integer_representation(nl_integer_kind(kind)) ||
           kind == NL_TYPE_BYTE || kind == NL_TYPE_BOOL ||
           kind == NL_TYPE_ADDR || kind == NL_TYPE_UNIT;
}

/* A link is Option<ptr<T>> for an ordinary product T. It carries the identity
 * of its target, never a promise that the target is still alive. */
bool nl_link_pointer_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!type || type > c->type_count ||
        c->types[type - 1].view.kind != NL_TYPE_PTR)
        return false;
    const NLTypeId target = c->types[type - 1].view.target;
    return target && target <= c->type_count &&
           (c->types[target - 1].linked ||
            nl_ordinary_copy_product_type(c, target));
}

/* A pointer that can name an explicit typed root of ordinary Copy data. A
 * link is one that a field may hold. */
bool nl_root_pointer_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_link_pointer_type(c, type) ||
           (type && type <= c->type_count &&
            c->types[type - 1].view.kind == NL_TYPE_PTR &&
            nl_ordinary_copy_member_type(c, c->types[type - 1].view.target));
}
bool nl_link_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_copy_sum_type(c, type) &&
           nl_link_pointer_type(c, c->types[type - 1].option_target);
}

/* A Copy sum that can hold a pointer, in one of its payloads or in a sum among
 * them. Where paths meet, each pointer keeps the originals that it can name. */
bool nl_pointer_sum_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!nl_ordinary_copy_sum_type(c, type))
        return false;
    const NLTypeEntry *t = &c->types[type - 1];
    for (size_t i = 0; i < t->view.variant_count; ++i) {
        const NLTypeId payload = t->variant_types[i];
        if (payload && (nl_root_pointer_type(c, payload) ||
                        nl_pointer_sum_type(c, payload)))
            return true;
    }
    return false;
}

bool nl_link_pointer_package(const NLSemanticContext *c, NLTypeId type,
                             NLSemanticValueView value)
{
    const NLReferenceFacts ref = value.reference;
    NLSemanticValueView expected = {
        .type = type,
        .carrier = value.carrier,
        .owner_place = value.owner_place,
        .sum_owner = value.sum_owner,
        .reference = {.place = ref.place,
                      .incarnation = ref.incarnation,
                      .provenance = ref.provenance,
                      .readable = ref.readable,
                      .writable = ref.writable}};
    if (value.reference_count) {
        if (value.reference_count < 2 ||
            !nl_list_holds(value.references, value.reference_count) ||
            ref.place || ref.incarnation || ref.scope || ref.readable ||
            ref.writable || ref.provenance != NL_PROVENANCE_UNKNOWN ||
            ref.occurrence_dependency)
            return false;
        expected.reference_count = value.reference_count;
        expected.references = value.references;
        for (size_t i = 0; i < value.reference_count; ++i) {
            const NLReferenceFacts fact = value.references[i];
            if (!fact.place || fact.place > c->place_count ||
                !fact.incarnation || fact.scope || !fact.readable ||
                fact.occurrence_dependency ||
                fact.provenance != NL_PROVENANCE_VALID ||
                (i && value.references[i - 1].place >= fact.place))
                return false;
        }
    }
    return nl_root_pointer_type(c, type) && nl_node_value_same(value, expected);
}

bool nl_ordinary_copy_product_type(const NLSemanticContext *c, NLTypeId type)
{
    if (type == 0 || type > c->type_count)
        return false;
    const NLTypeEntry *t = &c->types[type - 1];
    if (t->incomplete || t->recursive_header || t->allocated_target ||
        t->one_backing_target || t->view.kind != NL_TYPE_NOMINAL ||
        !t->view.field_count || t->view.field_count > NL_SEMANTIC_MAX_FIELDS ||
        !nl_package_type(&t->view))
        return false;
    if (t->nominal_family && !nl_nominal_instance(c, type))
        return false;
    if (!t->view.layout_known) {
        /* Old H+T and the public two-octet type registration remain valid. */
        const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
        if (t->nominal_family || t->view.field_count != 2 ||
            t->field_types[0] != u8 || t->field_types[1] != u8)
            return false;
    }
    for (size_t i = 0; i < t->view.field_count; ++i) {
        const NLTypeId member = t->field_types[i];
        if (!t->field_names[i] || !member || member > c->type_count ||
            (member >= type && !t->linked))
            return false;
        if (nl_link_type(c, member))
            continue;
        const NLTypeEntry *m = &c->types[member - 1];
        if (nl_heap_array_type(c, member))
            continue;
        if (!nl_package_type(&m->view) ||
            !(ordinary_copy_scalar(m->view.kind) ||
              (m->view.kind == NL_TYPE_NOMINAL && m->view.layout_known &&
               m->view.field_count && !m->incomplete && !m->recursive_header)))
            return false;
    }
    return true;
}

bool nl_ordinary_copy_member_type(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView t;
    return nl_semantic_type_view(c, type, &t) && nl_package_type(&t) &&
           (nl_heap_array_type(c, type) || ordinary_copy_scalar(t.kind) ||
            nl_link_type(c, type) ||
            (t.layout_known && nl_ordinary_copy_product_type(c, type)));
}

bool nl_product_owner_member(const NLSemanticContext *c, NLTypeId type)
{
    return type && type <= c->type_count &&
           (type == nl_semantic_domain_type(c) ||
            c->types[type - 1].view.kind == NL_TYPE_ALLOCATION ||
            c->types[type - 1].view.kind == NL_TYPE_STORAGE);
}

/* Which members one product may hold together (section 16.4). A pointer needs
 * a member that owns something beside it. Holding them together states nothing
 * about a common origin: ending and releasing check the actual values. */
bool nl_product_member_type(const NLSemanticContext *c, NLTypeId type,
                            bool owning)
{
    if (!type || type > c->type_count)
        return false;
    if (!owning)
        return nl_ordinary_copy_member_type(c, type);
    return nl_product_owner_member(c, type) ||
           c->types[type - 1].view.kind == NL_TYPE_PTR ||
           (!c->types[type - 1].view.owns_heap &&
            nl_ordinary_copy_member_type(c, type) && !nl_link_type(c, type));
}

bool nl_owner_product_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!type || type > c->type_count)
        return false;
    const NLTypeEntry *t = &c->types[type - 1];
    /* The core grant is this same package of two members (section 3.2a). The
     * fixed recursive node keeps its own transport rules. */
    const bool grant = t->one_backing_target &&
                       !nl_recursive_local_type(c, t->one_backing_target);
    if (t->incomplete || t->recursive_header || t->allocated_target ||
        (t->one_backing_target && !grant) || t->nominal_family ||
        t->view.kind != NL_TYPE_NOMINAL || (!t->view.layout_known && !grant) ||
        t->view.is_copy || t->view.is_discardable || !t->view.field_count ||
        t->view.field_count > NL_SEMANTIC_MAX_FIELDS)
        return false;
    bool owns = false;
    for (size_t i = 0; i < t->view.field_count; ++i) {
        if (!t->field_names[i] ||
            !nl_product_member_type(c, t->field_types[i], true))
            return false;
        owns |= nl_product_owner_member(c, t->field_types[i]);
    }
    return owns;
}

bool nl_selectable_product_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_copy_product_type(c, type) ||
           nl_owner_product_type(c, type);
}

/* An owner that is the payload of a named sum (sections 14.5 and 26.3). Each
 * of its members stays one linear value, in the sum and out of it. */
bool nl_sum_owner_type(const NLSemanticContext *c, NLTypeId type)
{
    return type == nl_semantic_domain_type(c) ||
           (nl_owner_product_type(c, type) &&
            !c->types[type - 1].view.owns_heap);
}

/* A concrete carrier for section 18.1c. This is a layout test only. The
 * terminal operations still check the actual pointer and its authorities. */
bool nl_custody_owner_type(const NLSemanticContext *c, NLTypeId type)
{
    size_t fields[3];
    return nl_custody_owner_fields(c, type, fields);
}

/* The places of the pointer, the Allocation and the Domain in the package. A
 * role that no member has gets the number of members. */
static bool package_fields(const NLSemanticContext *c, NLTypeId type,
                           size_t fields[3])
{
    if (!nl_owner_product_type(c, type))
        return false;
    const NLTypeEntry *entry = &c->types[type - 1];
    if (!entry->name || entry->one_backing_target)
        return false;
    for (size_t i = 0; i < 3; ++i)
        fields[i] = entry->view.field_count;
    for (size_t i = 0; i < entry->view.field_count; ++i) {
        const NLTypeId member = entry->field_types[i];
        const NLSemanticTypeKind kind = c->types[member - 1].view.kind;
        size_t role;
        if (nl_root_pointer_type(c, member))
            role = 0;
        else if (kind == NL_TYPE_ALLOCATION)
            role = 1;
        else if (member == nl_semantic_domain_type(c))
            role = 2;
        else {
            if (!nl_ordinary_copy_member_type(c, member))
                return false;
            continue;
        }
        if (fields[role] != entry->view.field_count)
            return false;
        fields[role] = i;
    }
    return fields[0] < entry->view.field_count &&
           fields[1] < entry->view.field_count;
}

bool nl_custody_owner_fields(const NLSemanticContext *c, NLTypeId type,
                             size_t fields[3])
{
    return package_fields(c, type, fields) &&
           fields[2] < c->types[type - 1].view.field_count;
}

bool nl_shared_owner_fields(const NLSemanticContext *c, NLTypeId type,
                            size_t fields[3])
{
    return package_fields(c, type, fields) &&
           fields[2] == c->types[type - 1].view.field_count;
}

/* A result is loose and an installed aggregate names its actual local place.
 * Each resolved member belongs to its actual parent in this same world. */
static bool ordinary_package(const NLSemanticContext *c, NLTypeId type,
                             NLValueId id, NLPlaceId place, NLValueId owner,
                             size_t depth)
{
    NLSemanticValueView value;
    if ((owner && place) || !type || type > c->type_count ||
        depth >= NL_SEMANTIC_MAX_DEPTH ||
        !nl_semantic_value_view(c, id, &value))
        return false;
    if (nl_ordinary_copy_sum_type(c, type))
        return value.carrier == (place   ? NL_CARRIER_PLACE
                                 : owner ? NL_CARRIER_AGGREGATE
                                         : NL_CARRIER_LOOSE) &&
               value.owner_place == place && value.aggregate_owner == owner &&
               !value.sum_owner && nl_ordinary_sum_package(c, type, id);
    const NLTypeEntry *t = &c->types[type - 1];
    const bool aggregate =
        nl_ordinary_copy_product_type(c, type) || nl_fixed_array_type(c, type);
    if (!aggregate && !ordinary_copy_scalar(t->view.kind))
        return false;
    NLSemanticValueView expected = {.type = type,
                                    .carrier = place   ? NL_CARRIER_PLACE
                                               : owner ? NL_CARRIER_AGGREGATE
                                                       : NL_CARRIER_LOOSE,
                                    .owner_place = place,
                                    .aggregate_owner = owner,
                                    .field_count =
                                        aggregate ? t->view.field_count : 0,
                                    .scalar_known = value.scalar_known,
                                    .scalar_value = value.scalar_value};
    if (nl_heap_array_type(c, type))
        expected.length_value = value.length_value;
    expected.fields = value.fields;
    if (!nl_node_value_same(value, expected))
        return false;
    if (!value.scalar_known && value.scalar_value)
        return false;
    if (value.scalar_known) {
        const NLNominalUsizeTarget *target = nl_nominal_usize_target(c);
        const NLIntegerType *integer = nl_integer_kind(t->view.kind);
        if (aggregate || t->view.kind == NL_TYPE_UNIT ||
            (t->view.kind == NL_TYPE_BOOL && value.scalar_value > 1) ||
            (t->view.kind == NL_TYPE_BYTE && value.scalar_value > UINT8_MAX) ||
            (integer && value.scalar_value > nl_integer_mask(integer)) ||
            (t->view.kind == NL_TYPE_USIZE && target &&
             value.scalar_value > target->maximum))
            return false;
    }
    for (size_t i = 0; i < value.field_count; ++i) {
        for (size_t j = 0; j < i; ++j)
            if (value.fields[i] == value.fields[j])
                return false;
        if (!ordinary_package(c, t->field_types[i], value.fields[i], 0, id,
                              depth + 1))
            return false;
    }
    return true;
}

bool nl_ordinary_copy_package(const NLSemanticContext *c, NLTypeId type,
                              NLValueId id, NLPlaceId place, NLValueId owner)
{
    return ordinary_package(c, type, id, place, owner, 0);
}

bool nl_selectable_package(const NLSemanticContext *c, NLTypeId type,
                           NLValueId id, NLPlaceId place)
{
    if (!nl_owner_product_type(c, type))
        return ordinary_package(c, type, id, place, 0, 0);
    NLSemanticValueView value;
    if (!nl_semantic_value_view(c, id, &value) || value.type != type ||
        value.carrier != NL_CARRIER_PLACE || value.owner_place != place ||
        value.field_count != c->types[type - 1].view.field_count)
        return false;
    for (size_t i = 0; i < value.field_count; ++i) {
        const NLTypeId member = c->types[type - 1].field_types[i];
        NLSemanticValueView held;
        if (nl_ordinary_copy_member_type(c, member)
                ? !ordinary_package(c, member, value.fields[i], 0, id, 1)
                : !nl_semantic_value_view(c, value.fields[i], &held) ||
                      held.type != member ||
                      held.carrier != NL_CARRIER_AGGREGATE ||
                      held.aggregate_owner != id)
            return false;
    }
    return true;
}

bool nl_ordinary_copy_loose_product(const NLSemanticContext *c, NLTypeId type,
                                    NLValueId id)
{
    return (nl_ordinary_copy_product_type(c, type) ||
            nl_fixed_array_type(c, type)) &&
           nl_ordinary_copy_package(c, type, id, 0, 0);
}

bool nl_fixed_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_recursive_local_type(c, type) || nl_fixed_array_type(c, type) ||
           nl_selectable_product_type(c, type);
}

/* A definition knows nothing of a struct that owns something and that only a
 * pointer names. */
static bool unknown_owner(const NLSemanticContext *c, NLTypeId type,
                          NLValueId held)
{
    return held && held <= c->value_count && !c->values[held - 1].field_count &&
           c->values[held - 1].type == type && nl_owner_product_type(c, type);
}

static NLCheckStatus attach_fixed(NLSemanticContext *c, NLPlaceId root,
                                  size_t depth)
{
    const NLSemanticPlaceView p = c->places[root - 1];
    if (!nl_fixed_type(c, p.type) && !nl_nominal_instance(c, p.type))
        return NL_CHECK_OK;
    if (depth == NL_SEMANTIC_MAX_DEPTH)
        return NL_CHECK_RESOURCE_LIMIT;
    if (!p.current_value || p.current_value > c->value_count)
        return NL_CHECK_INTERNAL_ERROR;
    const NLSemanticValueView v = c->values[p.current_value - 1];
    if (unknown_owner(c, p.type, p.current_value))
        return NL_CHECK_OK;
    if (v.type != p.type ||
        v.field_count != c->types[p.type - 1].view.field_count ||
        !nl_list_holds(v.fields, v.field_count) || p.fixed_field_count != 0)
        return NL_CHECK_INTERNAL_ERROR;
    size_t *const parts = nl_list_draft_ids(c, v.field_count);
    if (!parts)
        return NL_CHECK_OUT_OF_MEMORY;
    for (size_t i = 0; i < v.field_count; ++i) {
        const NLTypeId type = c->types[p.type - 1].field_types[i];
        const NLValueId value = v.fields[i];
        if (!value || value > c->value_count)
            return NL_CHECK_INTERNAL_ERROR;
        const NLSemanticValueView member = c->values[value - 1];
        if (member.type != type || member.carrier != NL_CARRIER_AGGREGATE ||
            member.aggregate_owner != p.current_value || member.owner_place)
            return NL_CHECK_INTERNAL_ERROR;
        NLPlaceId child;
        NLCheckStatus s =
            nl_sem_new_place(c, type, p.governing_domain, false, 0, &child);
        if (s != NL_CHECK_OK)
            return s;
        if (c->last_incarnation == SIZE_MAX)
            return NL_CHECK_RESOURCE_LIMIT;
        NLValueFactId fact;
        s = nl_sem_fresh_fact(c, &fact);
        if (s != NL_CHECK_OK)
            return s;
        c->places[child - 1] =
            (NLSemanticPlaceView){.type = type,
                                  .live = true,
                                  .governing_domain = p.governing_domain,
                                  .incarnation = ++c->last_incarnation,
                                  .current_fact = fact,
                                  .current_value = value,
                                  .parent_aggregate = root,
                                  .parent_incarnation = p.incarnation,
                                  .parent_field_index = i};
        s = nl_list_ids(c, NULL, 0, &c->places[child - 1].fixed_fields);
        if (s != NL_CHECK_OK)
            return s;
        parts[i] = child;
        s = (nl_ordinary_copy_product_type(c, type) ||
             nl_fixed_array_type(c, type))
                ? attach_fixed(c, child, depth + 1)
                : nl_sum_attach(c, child);
        if (s != NL_CHECK_OK)
            return s;
    }
    c->places[root - 1].fixed_field_count = v.field_count;
    return nl_list_ids(c, parts, v.field_count,
                       &c->places[root - 1].fixed_fields);
}

NLCheckStatus nl_fixed_attach(NLSemanticContext *c, NLPlaceId root)
{
    return attach_fixed(c, root, 0);
}

void nl_fixed_detach(NLSemanticContext *c, NLPlaceId root)
{
    for (size_t i = 0; i < c->places[root - 1].fixed_field_count; ++i) {
        const NLPlaceId id = c->places[root - 1].fixed_fields[i];
        if (c->places[id - 1].fixed_field_count)
            nl_fixed_detach(c, id);
        nl_sum_detach(c, id);
        c->places[id - 1].live = false;
        c->places[id - 1].current_value = 0;
        c->places[id - 1].current_fact = 0;
    }
    c->places[root - 1].fixed_field_count = 0;
    (void)nl_list_ids(c, NULL, 0, &c->places[root - 1].fixed_fields);
}

static NLPlaceId parent(const NLSemanticContext *c, NLPlaceId id)
{
    const NLSemanticPlaceView p = c->places[id - 1];
    return p.parent_aggregate != 0 ? p.parent_aggregate : p.parent_sum;
}
bool nl_fixed_contains(const NLSemanticContext *c, NLPlaceId root, NLPlaceId id)
{
    for (size_t n = 0; id != 0 && id <= c->place_count && n <= c->place_count;
         ++n) {
        if (id == root)
            return true;
        id = parent(c, id);
    }
    return false;
}
bool nl_fixed_overlap(const NLSemanticContext *c, NLPlaceId a, NLPlaceId b)
{
    if (a == 0 || b == 0 || a > c->place_count || b > c->place_count)
        return true; /* unknown never establishes disjointness */
    return nl_fixed_contains(c, a, b) || nl_fixed_contains(c, b, a);
}
bool nl_fixed_live(const NLSemanticContext *c, NLPlaceId id)
{
    for (size_t depth = 0; depth <= NL_SEMANTIC_MAX_DEPTH; ++depth) {
        if (!id || id > c->place_count || !c->places[id - 1].live)
            return false;
        const NLSemanticPlaceView *p = &c->places[id - 1];
        const NLPlaceId owner = p->parent_aggregate;
        if (!owner)
            return true;
        if (owner > c->place_count ||
            !nl_list_holds(c->places[owner - 1].fixed_fields,
                           c->places[owner - 1].fixed_field_count))
            return false;
        const NLSemanticPlaceView *r = &c->places[owner - 1];
        if (r->incarnation != p->parent_incarnation ||
            p->parent_field_index >= r->fixed_field_count ||
            r->fixed_fields[p->parent_field_index] != id)
            return false;
        id = owner;
    }
    return false;
}

NLCheckStatus nl_fixed_dependencies(const NLSemanticContext *c)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        if (c->values[i].carrier == NL_CARRIER_ENDED)
            continue;
        const NLSemanticValueView v = c->values[i];
        if (v.dependencies == NL_HIDDEN_DEPENDENCIES ||
            v.dependencies == NL_DEPENDENCIES_UNKNOWN)
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        if (v.dependencies == NL_DEPENDENCY_FREE) {
            if (v.value_dependency_count != 0)
                return NL_CHECK_INTERNAL_ERROR;
            continue;
        }
        if (v.dependencies != NL_EXACT_VALUE_DEPENDENCIES ||
            v.value_dependency_count == 0)
            return NL_CHECK_INTERNAL_ERROR;
        if (v.value_dependency_count > NL_SEMANTIC_MAX_VALUE_DEPENDENCIES)
            return NL_CHECK_RESOURCE_LIMIT;
        for (size_t j = 0; j < v.value_dependency_count; ++j) {
            NLValueDependency d = v.value_dependencies[j];
            if (!nl_fixed_live(c, d.place) || d.fact == 0 ||
                c->places[d.place - 1].current_fact != d.fact)
                return NL_CHECK_SEMANTIC_ERROR;
        }
    }
    return NL_CHECK_OK;
}

NLCheckStatus nl_fixed_change_dependencies(const NLSemanticContext *c,
                                           NLPlaceId place, NLValueId discarded)
{
    NLCheckStatus status = nl_fixed_dependencies(c);
    if (status != NL_CHECK_OK)
        return status;
    for (size_t i = 0; i < c->value_count; ++i) {
        if (c->values[i].carrier == NL_CARRIER_ENDED || i + 1 == discarded)
            continue;
        const NLSemanticValueView v = c->values[i];
        for (size_t j = 0; j < v.value_dependency_count; ++j)
            if (nl_fixed_overlap(c, place, v.value_dependencies[j].place))
                return NL_CHECK_SEMANTIC_ERROR;
    }
    return NL_CHECK_OK;
}

NLCheckStatus nl_fixed_end_dependencies(const NLSemanticContext *c,
                                        NLPlaceId place, size_t floor)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        if (c->values[i].carrier == NL_CARRIER_ENDED ||
            !c->values[i].value_dependency_count)
            continue;
        const NLSemanticValueView v = c->values[i];
        NLValueId owner = i + 1;
        for (size_t n = 0;
             c->values[owner - 1].aggregate_owner != 0 && n < c->value_count;
             ++n)
            owner = c->values[owner - 1].aggregate_owner;
        const NLPlaceId p = c->values[owner - 1].owner_place;
        if (p != 0 && nl_fixed_contains(c, place, p))
            continue; /* package is unconditionally ended with root */
        bool ending = false;
        for (size_t b = floor; b < c->binding_count; ++b)
            if (p != 0 && c->bindings[b].view.place == p &&
                c->types[c->bindings[b].view.type - 1].view.is_discardable)
                ending = true;
        if (ending)
            continue;
        for (size_t j = 0; j < v.value_dependency_count; ++j)
            if (nl_fixed_contains(c, place, v.value_dependencies[j].place))
                return NL_CHECK_SEMANTIC_ERROR;
    }
    return NL_CHECK_OK;
}

/* The occurrence belongs to the old link, whose package the caller has already
 * returned or ended. The new link gets its own. */
static NLCheckStatus refresh_link(NLSemanticContext *c, NLPlaceId place)
{
    const NLOccurrenceId old = c->places[place - 1].payload_occurrence;
    if (old) {
        const NLPlaceId held = c->occurrences[old - 1].payload_place;
        const NLValueId payload = c->places[held - 1].current_value;
        const NLValueCarrier carrier = c->values[payload - 1].carrier;
        nl_sum_detach(c, place);
        if (carrier == NL_CARRIER_ENDED)
            c->values[payload - 1].carrier = NL_CARRIER_ENDED;
    }
    return nl_sum_attach(c, place);
}

/* A product replacement changes all fixed descendants of its target. The
 * places and incarnations belong to the destination, the packages to the
 * incoming value. The caller owns the transaction if a fact cannot be issued.
 */
static NLCheckStatus refresh_fixed_descendants(NLSemanticContext *c,
                                               NLPlaceId root)
{
    const NLSemanticPlaceView *p = &c->places[root - 1];
    if (!p->live || !p->current_value || p->current_value > c->value_count ||
        !nl_list_holds(p->fixed_fields, p->fixed_field_count))
        return NL_CHECK_INTERNAL_ERROR;
    const NLSemanticValueView *v = &c->values[p->current_value - 1];
    if (v->type != p->type || v->field_count != p->fixed_field_count)
        return NL_CHECK_INTERNAL_ERROR;
    for (size_t i = 0; i < v->field_count; ++i) {
        const NLPlaceId child = p->fixed_fields[i];
        const NLValueId value = v->fields[i];
        if (!child || child > c->place_count || !value ||
            value > c->value_count)
            return NL_CHECK_INTERNAL_ERROR;
        NLSemanticPlaceView *member = &c->places[child - 1];
        if (!member->live || member->parent_aggregate != root ||
            member->parent_incarnation != p->incarnation ||
            member->parent_field_index != i ||
            c->values[value - 1].type != member->type)
            return NL_CHECK_INTERNAL_ERROR;
        NLCheckStatus s = nl_sem_fresh_fact(c, &member->current_fact);
        if (s != NL_CHECK_OK)
            return s;
        member->current_value = value;
        if (nl_ordinary_copy_sum_type(c, member->type)) {
            s = refresh_link(c, child);
        } else if (member->fixed_field_count) {
            s = refresh_fixed_descendants(c, child);
        }
        if (s != NL_CHECK_OK)
            return s;
        /* A new payload place can move the place table. */
        p = &c->places[root - 1];
    }
    return NL_CHECK_OK;
}

NLCheckStatus nl_fixed_refresh_product(NLSemanticContext *c, NLPlaceId place)
{
    if (!place || place > c->place_count)
        return NL_CHECK_INTERNAL_ERROR;
    const NLCheckStatus status = refresh_fixed_descendants(c, place);
    return status == NL_CHECK_OK ? nl_fixed_validate(c) : status;
}

/* The place holds a new package with one other member. The old package has
 * given away its members and ends. */
static NLCheckStatus replace_member(NLSemanticContext *c, NLPlaceId place,
                                    size_t index, NLValueId incoming,
                                    NLValueId *package)
{
    const NLValueId old = c->places[place - 1].current_value;
    NLSemanticValueView next = c->values[old - 1];
    NLValueId *const members = nl_list_draft_ids(c, next.field_count);
    if (!members)
        return NL_CHECK_OUT_OF_MEMORY;
    memcpy(members, next.fields, next.field_count * sizeof(*members));
    members[index] = incoming;
    next.fields = members;
    NLValueId id;
    NLCheckStatus s = nl_sem_new_value(c, next, &id);
    if (s != NL_CHECK_OK ||
        (s = nl_sem_fresh_fact(c, &c->places[place - 1].current_fact)) !=
            NL_CHECK_OK)
        return s;
    c->values[id - 1].carrier = NL_CARRIER_PLACE;
    c->values[id - 1].aggregate_owner = 0;
    c->values[id - 1].owner_place = place;
    for (size_t i = 0; i < next.field_count; ++i) {
        const NLValueId member = c->values[id - 1].fields[i];
        c->values[member - 1].carrier = NL_CARRIER_AGGREGATE;
        c->values[member - 1].aggregate_owner = id;
        c->values[member - 1].owner_place = 0;
    }
    c->values[old - 1].carrier =
        NL_CARRIER_ENDED; /* transfer, not recursive end */
    c->values[old - 1].aggregate_owner = 0;
    c->values[old - 1].owner_place = 0;
    c->places[place - 1].current_value = id;
    *package = id;
    return NL_CHECK_OK;
}

/* Issue every package around a member again, and then the sum whose payload
 * the outermost one is. */
NLCheckStatus nl_fixed_member_changed(NLSemanticContext *c, NLPlaceId at,
                                      NLValueId value)
{
    size_t depth = 0;
    for (NLPlaceId whole; (whole = c->places[at - 1].parent_aggregate);
         at = whole) {
        if (++depth > NL_SEMANTIC_MAX_DEPTH)
            return NL_CHECK_RESOURCE_LIMIT;
        const NLCheckStatus s = replace_member(
            c, whole, c->places[at - 1].parent_field_index, value, &value);
        if (s != NL_CHECK_OK)
            return s;
    }
    return nl_sum_payload_changed(c, at);
}

NLCheckStatus nl_fixed_change(NLSemanticContext *c, NLPlaceId child,
                              NLValueId incoming, bool discard)
{
    if (!nl_fixed_live(c, child))
        return NL_CHECK_INTERNAL_ERROR;
    const NLSemanticPlaceView p = c->places[child - 1];
    const NLPlaceId root = p.parent_aggregate;
    if (!root || !incoming || incoming > c->value_count ||
        c->values[incoming - 1].carrier != NL_CARRIER_LOOSE ||
        c->values[incoming - 1].type != p.type)
        return NL_CHECK_INTERNAL_ERROR;
    const bool product = nl_ordinary_copy_product_type(c, p.type) ||
                         nl_fixed_array_type(c, p.type);
    if (product) {
        const NLCheckStatus status = nl_fixed_validate(c);
        if (status != NL_CHECK_OK)
            return status;
    }
    NLValueFactId fact;
    NLCheckStatus s = nl_sem_fresh_fact(c, &fact);
    if (s != NL_CHECK_OK)
        return s;
    /* The aggregate remains the sole owner of the Option package. Its fixed
     * child hosts a conditional occurrence, which whole-Option Change ends. */
    nl_sum_detach(c, child);
    s = nl_fixed_member_changed(c, child, incoming);
    if (s != NL_CHECK_OK)
        return s;
    c->values[p.current_value - 1].carrier =
        discard ? NL_CARRIER_ENDED : NL_CARRIER_LOOSE;
    c->values[p.current_value - 1].aggregate_owner = 0;
    c->values[p.current_value - 1].owner_place = 0;
    if (discard)
        nl_sem_end_value(c, p.current_value);
    c->places[child - 1].current_value = incoming;
    c->places[child - 1].current_fact = fact;
    return product ? nl_fixed_refresh_product(c, child)
                   : nl_sum_attach(c, child);
}

NLCheckStatus nl_fixed_validate(const NLSemanticContext *c)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView a = c->values[i];
        if (a.carrier == NL_CARRIER_ENDED || a.field_count == 0)
            continue;
        if (a.type == 0 || a.type > c->type_count ||
            !nl_list_holds(a.fields, a.field_count) ||
            a.field_count != c->types[a.type - 1].view.field_count)
            return NL_CHECK_INTERNAL_ERROR;
        NLValueId largest = 0;
        for (size_t f = 0; f < a.field_count; ++f) {
            if (a.fields[f] == 0 || a.fields[f] > c->value_count)
                return NL_CHECK_INTERNAL_ERROR;
            const NLSemanticValueView m = c->values[a.fields[f] - 1];
            if (m.carrier != NL_CARRIER_AGGREGATE ||
                m.aggregate_owner != i + 1 || m.owner_place != 0 ||
                m.type != c->types[a.type - 1].field_types[f])
                return NL_CHECK_INTERNAL_ERROR;
            /* Members mostly come in the order in which they were issued. */
            for (size_t j = 0; a.fields[f] <= largest && j < f; ++j)
                if (a.fields[j] == a.fields[f])
                    return NL_CHECK_INTERNAL_ERROR;
            if (a.fields[f] > largest)
                largest = a.fields[f];
        }
    }
    for (size_t i = 0; i < c->place_count; ++i) {
        const NLSemanticPlaceView p = c->places[i];
        if (!p.live)
            continue;
        if (p.type == 0 || p.type > c->type_count ||
            !nl_list_holds(p.fixed_fields, p.fixed_field_count))
            return NL_CHECK_INTERNAL_ERROR;
        if ((nl_fixed_type(c, p.type) || nl_nominal_instance(c, p.type)) &&
            p.fixed_field_count != c->types[p.type - 1].view.field_count &&
            !unknown_owner(c, p.type, p.current_value))
            return NL_CHECK_INTERNAL_ERROR;
        for (size_t f = 0; f < p.fixed_field_count; ++f) {
            const NLPlaceId id = p.fixed_fields[f];
            if (!id || id > c->place_count || !c->places[id - 1].live ||
                c->places[id - 1].parent_aggregate != i + 1 ||
                c->places[id - 1].parent_field_index != f)
                return NL_CHECK_INTERNAL_ERROR;
        }
        if (p.parent_aggregate == 0)
            continue;
        if (p.parent_aggregate > c->place_count || p.independent_root ||
            p.parent_sum != 0)
            return NL_CHECK_INTERNAL_ERROR;
        const NLSemanticPlaceView r = c->places[p.parent_aggregate - 1];
        /* Hostile proof worlds must fail before either values[] lookup or
         * nl_fixed_live's fixed_fields[] lookup. Counts/owning arrays belong
         * to the genuine context; these record IDs are not trusted. */
        if (r.type == 0 || r.type > c->type_count || r.current_value == 0 ||
            r.current_value > c->value_count || p.current_value == 0 ||
            p.current_value > c->value_count ||
            !nl_list_holds(r.fixed_fields, r.fixed_field_count) ||
            p.parent_field_index >= r.fixed_field_count ||
            p.parent_field_index >= c->types[r.type - 1].view.field_count ||
            !nl_fixed_live(c, i + 1))
            return NL_CHECK_INTERNAL_ERROR;
        const NLSemanticValueView a = c->values[r.current_value - 1];
        if (a.type != r.type || a.field_count != r.fixed_field_count ||
            p.type != c->types[r.type - 1].field_types[p.parent_field_index] ||
            p.current_value != a.fields[p.parent_field_index] ||
            !p.current_fact || !r.current_fact ||
            p.governing_domain != r.governing_domain)
            return NL_CHECK_INTERNAL_ERROR;
        /* A nested parent is itself a fixed child. The same iteration checks
         * that its aggregate carrier belongs to the outer current package. */
        if (r.parent_aggregate) {
            if ((!nl_ordinary_copy_product_type(c, r.type) &&
                 !nl_fixed_array_type(c, r.type)) ||
                a.carrier != NL_CARRIER_AGGREGATE || a.owner_place != 0)
                return NL_CHECK_INTERNAL_ERROR;
        } else if (a.carrier != NL_CARRIER_PLACE ||
                   a.owner_place != p.parent_aggregate) {
            return NL_CHECK_INTERNAL_ERROR;
        }
        const NLSemanticValueView m = c->values[p.current_value - 1];
        if (m.carrier != NL_CARRIER_AGGREGATE ||
            m.aggregate_owner != r.current_value || m.owner_place != 0 ||
            m.type != p.type)
            return NL_CHECK_INTERNAL_ERROR;
    }
    return nl_fixed_dependencies(c);
}
NLCheckStatus nl_sem_validate(const NLSemanticContext *c)
{
    NLCheckStatus status = nl_fixed_validate(c);
    return status == NL_CHECK_OK ? nl_sum_validate(c) : status;
}
