/* SPECULATIVE PR533: concrete structural builtins, no user nominal/generic
 * machinery and no value/place/owner issuance in the type registry. */
#include "checked_c_target.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "semantic_internal.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool array_element_layout(const NLSemanticContext *c, NLTypeId element,
                                 NLNominalLayout *layout)
{
    return element && element <= c->type_count &&
           !c->types[element - 1].view.owns_heap &&
           (nl_ordinary_copy_member_type(c, element) ||
            nl_ordinary_copy_sum_type(c, element) ||
            (element && element <= c->type_count &&
             c->types[element - 1].view.kind == NL_TYPE_ARRAY &&
             c->types[element - 1].view.is_copy)) &&
           nl_nominal_layout(c, &element, 1, layout);
}

bool nl_array_element_type(const NLSemanticContext *c, NLTypeId element)
{
    NLNominalLayout layout;
    return array_element_layout(c, element, &layout);
}

/* What C17 stores in a heap array: its elements stay where they are. */
typedef struct {
    void *data;
    size_t length;
} HeapArrayCarrier;

bool nl_heap_array_type(const NLSemanticContext *c, NLTypeId type)
{
    return type && type <= c->type_count &&
           c->types[type - 1].view.kind == NL_TYPE_ARRAY &&
           c->types[type - 1].view.owns_heap;
}

bool nl_fixed_array_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!type || type > c->type_count)
        return false;
    const NLTypeEntry *entry = &c->types[type - 1];
    const NLSemanticTypeView t = entry->view;
    if (t.kind != NL_TYPE_ARRAY || entry->name || entry->incomplete ||
        !t.target || t.target >= type || !nl_package_type(&t) ||
        !t.layout_known || t.element_count != t.field_count ||
        !nl_list_holds(entry->field_types, t.element_count))
        return false;
    NLNominalLayout layout;
    if (!array_element_layout(c, t.target, &layout) ||
        (t.owns_heap
             ? !t.unknown_extent || t.is_copy || t.is_discardable ||
                   t.size != sizeof(HeapArrayCarrier) ||
                   t.alignment != _Alignof(HeapArrayCarrier)
             : (t.element_count && layout.size > SIZE_MAX / t.element_count) ||
                   t.size !=
                       (t.element_count ? layout.size * t.element_count : 1) ||
                   t.alignment != (t.element_count ? layout.alignment : 1)))
        return false;
    for (size_t i = 0; i < t.element_count; ++i)
        if (entry->field_types[i] != t.target)
            return false;
    return true;
}

static NLCheckStatus array_registry(NLSemanticContext *c, NLTypeId target,
                                    size_t extent, bool unknown, bool heap,
                                    NLTypeId *out)
{
    NLNominalLayout layout;
    if (!array_element_layout(c, target, &layout))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    /* No value of the type could be issued with more elements. */
    if (extent > NL_SEMANTIC_MAX_ENTRIES ||
        (extent && layout.size > SIZE_MAX / extent))
        return NL_CHECK_RESOURCE_LIMIT;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].view.kind == NL_TYPE_ARRAY &&
            c->types[i].view.target == target &&
            c->types[i].view.element_count == extent &&
            c->types[i].view.unknown_extent == unknown &&
            c->types[i].view.owns_heap == heap) {
            if (!nl_fixed_array_type(c, i + 1))
                return NL_CHECK_INTERNAL_ERROR;
            *out = i + 1;
            return NL_CHECK_OK;
        }
    if (c->type_count >= NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    NLTypeEntry t = {.view = {.kind = NL_TYPE_ARRAY,
                              .is_copy = !heap,
                              .is_discardable = !heap,
                              .target = target,
                              .layout_known = true,
                              .size = heap     ? sizeof(HeapArrayCarrier)
                                      : extent ? layout.size * extent
                                               : 1,
                              .alignment = heap     ? _Alignof(HeapArrayCarrier)
                                           : extent ? layout.alignment
                                                    : 1,
                              .owns_heap = heap,
                              .field_count = extent,
                              .element_count = extent,
                              .unknown_extent = unknown}};
    NLTypeId *const members = nl_list_draft_ids(c, extent);
    if (!members)
        return NL_CHECK_OUT_OF_MEMORY;
    for (size_t i = 0; i < extent; ++i)
        members[i] = target;
    const NLCheckStatus status =
        nl_list_ids(c, members, extent, &t.field_types);
    if (status != NL_CHECK_OK)
        return status;
    NLTypeEntry *table =
        realloc(c->types, (c->type_count + 1) * sizeof(*table));
    if (!table)
        return NL_CHECK_OUT_OF_MEMORY;
    c->types = table;
    c->types[c->type_count++] = t;
    *out = c->type_count;
    return NL_CHECK_OK;
}

NLCheckStatus nl_fixed_array_registry(NLSemanticContext *c, NLTypeId target,
                                      size_t extent, NLTypeId *out)
{
    return array_registry(c, target, extent, false, false, out);
}

NLCheckStatus nl_unknown_array_registry(NLSemanticContext *c, NLTypeId target,
                                        NLTypeId *out)
{
    return array_registry(c, target, 2, true, false, out);
}

NLCheckStatus nl_heap_array_registry(NLSemanticContext *c, NLTypeId target,
                                     NLTypeId *out)
{
    return array_registry(c, target, 2, true, true, out);
}

/* An empty part of an Array selects no element at all. The whole Array then
 * stands for what the body could reach behind its own length check. */
void nl_formal_span(const NLSemanticContext *c, NLSemanticValueView *span)
{
    if (!span->span_length) {
        const NLTypeId array = c->places[span->reference.place - 1].type;
        span->span_start = 0;
        span->span_length = c->types[array - 1].view.element_count;
    }
    span->length_value = 0;
    span->span_open = true;
    span->span_formal = true;
}

/* One part of one current Array, under the scope of its loan. */
bool nl_span_package(const NLSemanticContext *c, NLSemanticValueView span)
{
    const NLReferenceFacts ref = span.reference;
    return span.type && span.type <= c->type_count &&
           c->types[span.type - 1].view.kind == NL_TYPE_SPAN &&
           !span.reference_count && ref.place && ref.place <= c->place_count &&
           nl_fixed_array_type(c, c->places[ref.place - 1].type) &&
           c->types[c->places[ref.place - 1].type - 1].view.target ==
               c->types[span.type - 1].view.target &&
           ref.scope && ref.incarnation && ref.readable &&
           ref.provenance == NL_PROVENANCE_VALID && !span.sum_payload &&
           !span.field_count && !span.scalar_known && !span.domain;
}

bool nl_span_option_type(const NLSemanticContext *c, NLTypeId type)
{
    if (!nl_ordinary_sum_type(c, type))
        return false;
    const NLTypeId payload = c->types[type - 1].option_target;
    return payload && c->types[payload - 1].view.kind == NL_TYPE_SPAN;
}

/* What the arm of Some receives, also when this world has None. */
NLValueId nl_span_option_payload(NLSemanticValueView option)
{
    return option.variant == 2 ? option.sum_payload
                               : nl_sem_payload_bounds(&option, 2);
}
