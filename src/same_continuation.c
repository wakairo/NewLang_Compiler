#include "semantic_internal.h"

#include <stdlib.h>

/* Two executions of one expression start from the same entry. What follows
 * cannot tell them apart when every fact of the entry's own objects agrees and
 * nothing else is left. An ID that is newer than the entry has no meaning
 * across the two worlds: it counts as different, except for values and facts,
 * which are paired one to one. An object of the entry is paired with itself.
 * Only what a place holds can go by another ID: a place that one execution
 * wrote again holds the same when all of its content is known and agrees.
 * Whatever is not shown to agree is different. */
typedef struct {
    const NLSemanticContext *entry, *a, *b;
    /* The partner of each value, newer fact, and payload place, or 0. */
    size_t *values[2], *facts[2], *payloads[2];
    size_t depth;
    bool renamed; /* the names that a definition gives differ */
} Pairing;

/* A member that is added to these views has to be compared below. The reading
 * of the unit (ordinary_only, with_bodies, specialized, unentered, promises,
 * definition_trace, summaries, told) is the same in all its worlds. */
_Static_assert(sizeof(size_t) != 8 || (sizeof(NLSemanticValueView) == 336 &&
                                       sizeof(NLSemanticPlaceView) == 152 &&
                                       sizeof(NLBindingEntry) == 48 &&
                                       sizeof(NLReferenceFacts) == 48 &&
                                       sizeof(NLScalarBounds) == 24 &&
                                       sizeof(NLSemanticDomainView) == 16 &&
                                       sizeof(NLSemanticScopeView) == 24 &&
                                       sizeof(NLSemanticOccurrenceView) == 32 &&
                                       sizeof(NLRawInterval) == 24 &&
                                       sizeof(NLRawRegionEntry) == 208 &&
                                       sizeof(NLSemanticContext) == 256),
               "compare the new member of a semantic view");

/* What a definition calls an object of its entry decides nothing here. But the
 * world that goes on has one of the two names. */
static bool named(Pairing *p, size_t a, size_t b)
{
    p->renamed |= a != b;
    return true;
}

static bool same_id(size_t entry, size_t a, size_t b)
{
    return a == b && a <= entry;
}

static bool paired(size_t *const partner[2], size_t a, size_t b)
{
    size_t *const left = &partner[0][a - 1], *const right = &partner[1][b - 1];
    if (*left || *right)
        return *left == b && *right == a;
    *left = b;
    *right = a;
    return true;
}

static bool same_fact(Pairing *p, NLValueFactId a, NLValueFactId b)
{
    const size_t entry = p->entry->last_value_fact;
    return a <= entry || b <= entry ? a == b
                                    : paired(p->facts, a - entry, b - entry);
}

static bool same_reference(Pairing *p, NLReferenceFacts a, NLReferenceFacts b)
{
    return same_id(p->entry->place_count, a.place, b.place) &&
           a.incarnation == b.incarnation &&
           same_id(p->entry->scope_count, a.scope, b.scope) &&
           a.provenance == b.provenance && a.readable == b.readable &&
           a.writable == b.writable && a.assumed == b.assumed &&
           named(p, a.named, b.named) &&
           same_id(p->entry->occurrence_count, a.occurrence_dependency,
                   b.occurrence_dependency);
}

static bool same_bounds(NLScalarBounds a, NLScalarBounds b)
{
    return a.present == b.present && a.excludes_zero == b.excludes_zero &&
           a.excludes_ones == b.excludes_ones && a.unentered == b.unentered &&
           a.from == b.from && a.lower == b.lower && a.upper == b.upper;
}

/* Bounds that leave one number say as much as the number itself. */
static bool same_scalar(const NLSemanticValueView *a,
                        const NLSemanticValueView *b)
{
    const NLScalarBounds bounds = a->scalar_bounds;
    return same_bounds(bounds, b->scalar_bounds) &&
           ((a->scalar_known == b->scalar_known &&
             a->scalar_value == b->scalar_value) ||
            (a->scalar_known != b->scalar_known && bounds.present &&
             !bounds.unentered && bounds.lower == bounds.upper));
}

static bool same_range(const Pairing *p, NLBackingRange a, NLBackingRange b)
{
    return same_id(p->entry->region_count, a.region, b.region) &&
           a.start == b.start && a.length == b.length;
}

static bool same_value(Pairing *, NLValueId, NLValueId);
static bool same_content(Pairing *, NLValueId, NLValueId);

/* An ended value that holds the bounds of a payload. One of the entry had
 * ended there already, and nothing changes it after that. */
static bool same_bound(Pairing *p, NLValueId a, NLValueId b)
{
    return same_value(p, a, b) &&
           (!a || a > p->entry->value_count ||
            p->entry->values[a - 1].carrier == NL_CARRIER_ENDED);
}

/* The place that holds a value, or the payload place of a sum. */
static bool same_holder(const Pairing *p, NLPlaceId a, NLPlaceId b)
{
    return same_id(p->entry->place_count, a, b) ||
           (a && b && p->payloads[0][a - 1] == b && p->payloads[1][b - 1] == a);
}

static bool same_value_facts(Pairing *p, const NLSemanticValueView *a,
                             const NLSemanticValueView *b)
{
    if (!same_id(p->entry->type_count, a->type, b->type) ||
        a->carrier != b->carrier ||
        !same_holder(p, a->owner_place, b->owner_place) ||
        a->dependencies != b->dependencies ||
        a->value_dependency_count != b->value_dependency_count ||
        !same_id(p->entry->domain_count, a->domain, b->domain) ||
        !same_reference(p, a->reference, b->reference) ||
        a->reference_count != b->reference_count ||
        a->span_start != b->span_start || a->span_length != b->span_length ||
        !same_id(p->entry->value_count, a->length_value, b->length_value) ||
        a->span_open != b->span_open || a->span_formal != b->span_formal ||
        !same_id(p->entry->place_count, a->slot_place, b->slot_place) ||
        !same_id(p->entry->region_count, a->allocation_region,
                 b->allocation_region) ||
        !same_range(p, a->occupancy, b->occupancy) ||
        a->field_count != b->field_count || a->variant != b->variant ||
        !same_scalar(a, b) || a->absent_variants != b->absent_variants ||
        !named(p, a->entry_name, b->entry_name))
        return false;
    for (size_t i = 0; i < a->value_dependency_count; ++i)
        if (!same_id(p->entry->place_count, a->value_dependencies[i].place,
                     b->value_dependencies[i].place) ||
            !same_fact(p, a->value_dependencies[i].fact,
                       b->value_dependencies[i].fact))
            return false;
    for (size_t i = 0; i < a->reference_count; ++i)
        if (!same_reference(p, a->references[i], b->references[i]))
            return false;
    for (size_t i = 0; i < a->field_count; ++i)
        if (!same_content(p, a->fields[i], b->fields[i]))
            return false;
    /* One of them can have no list. */
    const size_t left = nl_sem_payload_count(a),
                 right = nl_sem_payload_count(b);
    for (size_t i = 0; i < (left > right ? left : right); ++i)
        if (!same_bound(p, nl_sem_payload_bounds(a, i + 1),
                        nl_sem_payload_bounds(b, i + 1)))
            return false;
    return same_value(p, a->aggregate_owner, b->aggregate_owner) &&
           same_content(p, a->sum_payload, b->sum_payload) &&
           same_value(p, a->sum_owner, b->sum_owner);
}

static bool pair_value(Pairing *p, NLValueId a, NLValueId b)
{
    if (p->depth == NL_SEMANTIC_MAX_DEPTH || !paired(p->values, a, b))
        return false;
    ++p->depth;
    const bool same =
        same_value_facts(p, &p->a->values[a - 1], &p->b->values[b - 1]);
    --p->depth;
    return same;
}

/* Values of the entry are compared where the worlds are. */
static bool same_value(Pairing *p, NLValueId a, NLValueId b)
{
    const size_t entry = p->entry->value_count;
    if (!a || !b)
        return a == b;
    if (p->values[0][a - 1] == b && p->values[1][b - 1] == a)
        return true;
    if (a <= entry || b <= entry)
        return a == b && paired(p->values, a, b);
    return pair_value(p, a, b);
}

/* All that can be learned of this value is in its own facts and its parts. */
static bool known_value(const NLSemanticContext *c,
                        const NLSemanticValueView *v)
{
    if (v->dependencies != NL_DEPENDENCY_FREE || v->value_dependency_count ||
        v->reference_count || v->domain || v->slot_place ||
        v->allocation_region || v->occupancy.region)
        return false;
    return v->field_count || v->scalar_known || v->variant ||
           (c->types[v->type - 1].view.kind == NL_TYPE_PTR &&
            v->reference.place &&
            v->reference.provenance == NL_PROVENANCE_VALID);
}

/* Two values in the same position of what a place holds. */
static bool same_content(Pairing *p, NLValueId a, NLValueId b)
{
    const size_t entry = p->entry->value_count;
    if (a == b || !a || !b || (a > entry && b > entry) ||
        (p->values[0][a - 1] == b && p->values[1][b - 1] == a))
        return same_value(p, a, b);
    return known_value(p->a, &p->a->values[a - 1]) &&
           known_value(p->b, &p->b->values[b - 1]) && pair_value(p, a, b);
}

/* No value depends on what this place holds, or, for one that was written
 * again, on the place itself. */
static bool unobserved(const NLSemanticContext *c, NLPlaceId place,
                       bool written)
{
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView *const v = &c->values[i];
        if (v->carrier == NL_CARRIER_ENDED)
            continue;
        for (size_t j = 0; j < v->value_dependency_count; ++j)
            if (v->value_dependencies[j].place == place)
                return false;
        for (size_t j = 0; written && j < nl_sem_ref_count(*v); ++j)
            if (nl_sem_ref_fact(*v, j).place == place)
                return false;
    }
    return true;
}

/* The place of a payload is as new as the sum that was written. What it holds
 * is the payload of that sum. */
static bool same_payload(Pairing *p, NLOccurrenceId left, NLOccurrenceId right)
{
    if (left == right && left <= p->entry->occurrence_count)
        return true;
    if (!left || !right)
        return false;
    const NLSemanticOccurrenceView *const x = &p->a->occurrences[left - 1],
                                          *const y =
                                              &p->b->occurrences[right - 1];
    if (!x->live || !y->live || x->variant != y->variant ||
        !same_id(p->entry->place_count, x->root, y->root))
        return false;
    const NLSemanticPlaceView *const a = &p->a->places[x->payload_place - 1],
                                     *const b =
                                         &p->b->places[y->payload_place - 1];
    return a->live && b->live && !a->unreached && !b->unreached &&
           !a->independent_root && !b->independent_root &&
           named(p, a->named, b->named) &&
           a->implicit_local == b->implicit_local &&
           same_id(p->entry->type_count, a->type, b->type) &&
           same_id(p->entry->domain_count, a->governing_domain,
                   b->governing_domain) &&
           !a->payload_occurrence && !b->payload_occurrence &&
           a->parent_sum == x->root && b->parent_sum == y->root &&
           !a->parent_aggregate && !b->parent_aggregate &&
           !a->fixed_field_count && !b->fixed_field_count &&
           !a->placement.region && !b->placement.region &&
           paired(p->payloads, x->payload_place, y->payload_place) &&
           a->current_value ==
               p->a->values[p->a->places[x->root - 1].current_value - 1]
                   .sum_payload &&
           b->current_value ==
               p->b->values[p->b->places[y->root - 1].current_value - 1]
                   .sum_payload &&
           unobserved(p->a, x->payload_place, true) &&
           unobserved(p->b, y->payload_place, true);
}

static bool same_place(Pairing *p, NLPlaceId id)
{
    const NLSemanticPlaceView *const a = &p->a->places[id - 1],
                                     *const b = &p->b->places[id - 1];
    const size_t places = p->entry->place_count;
    /* A payload that was written again is compared with the sum around it. */
    if (a->live != b->live && p->payloads[a->live ? 0 : 1][id - 1])
        return true;
    if (!same_id(p->entry->type_count, a->type, b->type) ||
        a->live != b->live || a->independent_root != b->independent_root ||
        a->unreached != b->unreached || !named(p, a->named, b->named) ||
        a->implicit_local != b->implicit_local ||
        !same_id(p->entry->domain_count, a->governing_domain,
                 b->governing_domain) ||
        a->incarnation != b->incarnation ||
        !same_content(p, a->current_value, b->current_value) ||
        !same_id(places, a->parent_sum, b->parent_sum) ||
        !same_id(places, a->parent_aggregate, b->parent_aggregate) ||
        a->parent_incarnation != b->parent_incarnation ||
        a->parent_field_index != b->parent_field_index ||
        a->fixed_field_count != b->fixed_field_count ||
        !same_range(p, a->placement, b->placement))
        return false;
    for (size_t i = 0; i < a->fixed_field_count; ++i)
        if (!same_id(places, a->fixed_fields[i], b->fixed_fields[i]))
            return false;
    return (same_fact(p, a->current_fact, b->current_fact) &&
            same_fact(p, nl_sem_contents_fact(p->a, id),
                      nl_sem_contents_fact(p->b, id))) ||
           (unobserved(p->a, id, false) && unobserved(p->b, id, false));
}

static bool same_region(Pairing *p, const NLRawRegionEntry *a,
                        const NLRawRegionEntry *b)
{
    if (!same_value(p, a->definition_allocation, b->definition_allocation) ||
        !named(p, a->named, b->named) || a->view.live != b->view.live ||
        a->view.size != b->view.size ||
        a->view.alignment != b->view.alignment ||
        a->view.ordinary_read != b->view.ordinary_read ||
        a->view.ordinary_write != b->view.ordinary_write ||
        a->view.address_known != b->view.address_known ||
        a->view.address != b->view.address || a->count != b->count ||
        a->written_count != b->written_count)
        return false;
    for (size_t i = 0; i < a->written_count; ++i)
        if (!same_value(p, a->written[i], b->written[i]))
            return false;
    for (size_t i = 0; i < a->count; ++i) {
        const NLRawInterval *const x = &a->intervals[i], *y = &b->intervals[i];
        if (x->start != y->start || x->length != y->length ||
            x->state.validity != y->state.validity ||
            x->state.value_known != y->state.value_known ||
            x->state.value != y->state.value)
            return false;
    }
    return true;
}

static bool same_binding(Pairing *p, const NLBindingEntry *a,
                         const NLBindingEntry *b)
{
    return a->hidden == b->hidden &&
           a->view.availability == b->view.availability &&
           same_id(p->entry->type_count, a->view.type, b->view.type) &&
           same_id(p->entry->place_count, a->view.place, b->view.place) &&
           same_value(p, a->view.value, b->view.value);
}

/* What the expression made for itself is over. */
static bool newer_ended(const NLSemanticContext *entry,
                        const NLSemanticContext *c, const size_t *values,
                        const size_t *payloads)
{
    for (size_t i = entry->place_count; i < c->place_count; ++i)
        if (c->places[i].live && !payloads[i])
            return false;
    for (size_t i = entry->domain_count; i < c->domain_count; ++i)
        if (c->domains[i].live)
            return false;
    for (size_t i = entry->region_count; i < c->region_count; ++i)
        if (c->regions[i].view.live)
            return false;
    for (size_t i = entry->scope_count; i < c->scope_count; ++i)
        if (c->scopes[i].active)
            return false;
    for (size_t i = entry->occurrence_count; i < c->occurrence_count; ++i)
        if (c->occurrences[i].live &&
            !payloads[c->occurrences[i].payload_place - 1])
            return false;
    for (size_t i = entry->binding_count; i < c->binding_count; ++i)
        if (!c->bindings[i].hidden)
            return false;
    /* An unused result can stay behind when nothing depends on it. */
    for (size_t i = entry->value_count; i < c->value_count; ++i) {
        const NLSemanticValueView *const v = &c->values[i];
        const NLSemanticTypeView *const type = &c->types[v->type - 1].view;
        if (v->carrier != NL_CARRIER_ENDED && !values[i] &&
            (!type->is_discardable || type->kind == NL_TYPE_REF ||
             v->dependencies != NL_DEPENDENCY_FREE))
            return false;
    }
    return true;
}

static bool same_entry_value(Pairing *p, NLValueId id)
{
    const NLSemanticValueView *const a = &p->a->values[id - 1],
                                     *const b = &p->b->values[id - 1];
    const bool ended[] = {a->carrier == NL_CARRIER_ENDED,
                          b->carrier == NL_CARRIER_ENDED};
    if (ended[0] && ended[1])
        return true;
    /* Where it has not ended, a place holds it for one that was written. */
    if (ended[0] || ended[1])
        return p->values[ended[0]][id - 1] != 0 &&
               p->values[ended[0]][id - 1] != id;
    return same_value(p, id, id) && same_value_facts(p, a, b);
}

static bool same_occurrence(const Pairing *p, NLOccurrenceId id)
{
    const NLSemanticOccurrenceView *const a = &p->a->occurrences[id - 1],
                                          *const b = &p->b->occurrences[id - 1];
    if (a->live != b->live)
        return p->payloads[a->live ? 0 : 1]
                          [(a->live ? a : b)->payload_place - 1] != 0;
    return a->root == b->root && a->payload_place == b->payload_place &&
           a->variant == b->variant;
}

static bool same_world(Pairing *p, NLValueId left, NLValueId right)
{
    const NLSemanticContext *const entry = p->entry, *const a = p->a,
                                   *const b = p->b;
    if (a->function_count != b->function_count ||
        a->nominal_family != b->nominal_family ||
        a->definition_owner_values != b->definition_owner_values ||
        a->unreached_return != b->unreached_return)
        return false;
    /* What a place holds comes first: it is what gives a value or a payload
     * place of the entry another partner than itself. */
    for (size_t i = 0; i < entry->place_count; ++i)
        if (!same_payload(p, a->places[i].payload_occurrence,
                          b->places[i].payload_occurrence))
            return false;
    for (size_t i = 0; i < entry->place_count; ++i)
        if (!same_place(p, i + 1))
            return false;
    if (!same_value(p, left, right))
        return false;
    for (size_t i = 0; i < entry->value_count; ++i)
        if (!same_entry_value(p, i + 1))
            return false;
    for (size_t i = 0; i < entry->binding_count; ++i)
        if (!same_binding(p, &a->bindings[i], &b->bindings[i]))
            return false;
    for (size_t i = 0; i < entry->domain_count; ++i)
        if (a->domains[i].live != b->domains[i].live ||
            !named(p, a->domains[i].entry_name, b->domains[i].entry_name) ||
            !same_value(p, a->domains[i].value, b->domains[i].value))
            return false;
    for (size_t i = 0; i < entry->scope_count; ++i)
        if (a->scopes[i].active != b->scopes[i].active ||
            !same_id(entry->scope_count, a->scopes[i].parent,
                     b->scopes[i].parent) ||
            !same_value(p, a->scopes[i].parent_authority,
                        b->scopes[i].parent_authority))
            return false;
    for (size_t i = 0; i < entry->region_count; ++i)
        if (!same_region(p, &a->regions[i], &b->regions[i]))
            return false;
    for (size_t i = 0; i < entry->occurrence_count; ++i)
        if (!same_occurrence(p, i + 1))
            return false;
    return newer_ended(entry, a, p->values[0], p->payloads[0]) &&
           newer_ended(entry, b, p->values[1], p->payloads[1]);
}

NLCheckStatus nl_sem_same_continuation(
    const NLSemanticContext *entry, const NLSemanticContext *a, NLValueId left,
    const NLSemanticContext *b, NLValueId right, bool *same, bool *renamed)
{
    *same = false;
    const NLSemanticContext *const worlds[] = {a, b};
    Pairing p = {.entry = entry, .a = a, .b = b};
    NLCheckStatus status = NL_CHECK_OK;
    for (size_t i = 0; i < 2; ++i) {
        const NLSemanticContext *const c = worlds[i];
        if (c->type_count < entry->type_count ||
            c->value_count < entry->value_count ||
            c->place_count < entry->place_count ||
            c->binding_count < entry->binding_count ||
            c->domain_count < entry->domain_count ||
            c->scope_count < entry->scope_count ||
            c->region_count < entry->region_count ||
            c->occurrence_count < entry->occurrence_count ||
            c->last_value_fact < entry->last_value_fact) {
            status = NL_CHECK_INTERNAL_ERROR;
            goto done;
        }
        p.values[i] = calloc(c->value_count + 1, sizeof(*p.values[i]));
        p.payloads[i] = calloc(c->place_count + 1, sizeof(*p.payloads[i]));
        p.facts[i] = calloc(c->last_value_fact - entry->last_value_fact + 1,
                            sizeof(*p.facts[i]));
        if (!p.values[i] || !p.facts[i] || !p.payloads[i]) {
            status = NL_CHECK_OUT_OF_MEMORY;
            goto done;
        }
    }
    *same = same_world(&p, left, right);
    *renamed |= *same && p.renamed;
done:
    for (size_t i = 0; i < 2; ++i) {
        free(p.values[i]);
        free(p.facts[i]);
        free(p.payloads[i]);
    }
    return status;
}
