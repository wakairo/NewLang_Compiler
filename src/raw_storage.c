#include "allocated_node_internal.h"
#include "semantic_internal.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

_Static_assert(CHAR_BIT == 8, "P4 host byte bookkeeping requires octets");

void nl_raw_dispose(NLSemanticContext *c)
{
    for (size_t i = 0; i < c->region_count; ++i) {
        free(c->regions[i].intervals);
    }
    free(c->regions);
}

NLCheckStatus nl_raw_clone(const NLSemanticContext *source,
                           NLSemanticContext *copy)
{
    if (source->region_count == 0) {
        return NL_CHECK_OK;
    }
    copy->regions = malloc(source->region_count * sizeof(*copy->regions));
    if (copy->regions == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    for (size_t i = 0; i < source->region_count; ++i) {
        const NLRawRegionEntry *const old = &source->regions[i];
        copy->regions[i] = (NLRawRegionEntry){
            .view = old->view,
            .definition_allocation = old->definition_allocation,
            .named = old->named,
            .written_count = old->written_count};
        for (size_t j = 0; j < old->written_count; ++j)
            copy->regions[i].written[j] = old->written[j];
        ++copy->region_count;
        if (old->count != 0) {
            copy->regions[i].intervals =
                malloc(old->count * sizeof(*old->intervals));
            if (copy->regions[i].intervals == NULL) {
                return NL_CHECK_OUT_OF_MEMORY;
            }
            for (size_t j = 0; j < old->count; ++j) {
                copy->regions[i].intervals[j] = old->intervals[j];
            }
        }
        copy->regions[i].count = old->count;
    }
    copy->raw_interval_count = source->raw_interval_count;
    return NL_CHECK_OK;
}

bool nl_semantic_backing_view(const NLSemanticContext *c,
                              NLBackingRegionId region,
                              NLSemanticBackingView *out)
{
    if (c == NULL || out == NULL || region == 0 || region > c->region_count) {
        return false;
    }
    *out = c->regions[region - 1].view;
    return true;
}
bool nl_semantic_raw_rep_view(const NLSemanticContext *c,
                              NLBackingRegionId region, size_t offset,
                              NLRawRepView *out)
{
    if (c == NULL || out == NULL || region == 0 || region > c->region_count) {
        return false;
    }
    const NLRawRegionEntry *const r = &c->regions[region - 1];
    if (!r->view.live || offset >= r->view.size) {
        return false;
    }
    for (size_t i = 0; i < r->count; ++i) {
        const NLRawInterval interval = r->intervals[i];
        if (offset >= interval.start &&
            offset - interval.start < interval.length) {
            *out = interval.state;
            return true;
        }
    }
    return false;
}

static bool range_valid(const NLSemanticContext *c, NLBackingRange range)
{
    if (range.region == 0 || range.region > c->region_count ||
        range.length == 0) {
        return false;
    }
    const NLSemanticBackingView r = c->regions[range.region - 1].view;
    return r.live && range.start <= r.size &&
           range.length <= r.size - range.start;
}
static bool overlap(NLBackingRange a, NLBackingRange b)
{
    return a.region == b.region && a.start < b.start + b.length &&
           b.start < a.start + a.length;
}

NLCheckStatus nl_raw_validate(const NLSemanticContext *c)
{
    if (c->region_count == 0) {
        return NL_CHECK_OK;
    }
    const size_t maximum = c->value_count + c->place_count;
    NLBackingRange *const ranges =
        malloc((maximum == 0 ? 1 : maximum) * sizeof(*ranges));
    size_t *const totals = malloc(c->region_count * 2 * sizeof(*totals));
    if (ranges == NULL || totals == NULL) {
        free(ranges);
        free(totals);
        return NL_CHECK_OUT_OF_MEMORY;
    }
    for (size_t i = 0; i < c->region_count * 2; ++i) {
        totals[i] = 0;
    }
    NLCheckStatus status = NL_CHECK_INTERNAL_ERROR;
    size_t count = 0, intervals = 0;
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView v = c->values[i];
        if (v.carrier == NL_CARRIER_ENDED) {
            continue;
        }
        const NLSemanticTypeKind kind = c->types[v.type - 1].view.kind;
        if (i < c->definition_owner_values &&
            ((kind == NL_TYPE_ALLOCATION && !v.allocation_region) ||
             (kind == NL_TYPE_STORAGE && !v.occupancy.region)))
            continue;
        if (kind == NL_TYPE_ALLOCATION) {
            if (v.allocation_region == 0 ||
                v.allocation_region > c->region_count ||
                !c->regions[v.allocation_region - 1].view.live) {
                goto done;
            }
            ++totals[c->region_count + v.allocation_region - 1];
        }
        if (kind == NL_TYPE_STORAGE ||
            (kind == NL_TYPE_SLOT && v.occupancy.region != 0)) {
            if (!range_valid(c, v.occupancy)) {
                goto done;
            }
            ranges[count++] = v.occupancy;
        }
    }
    for (size_t i = 0; i < c->place_count; ++i) {
        const NLSemanticPlaceView p = c->places[i];
        if (p.placement.region == 0) {
            continue;
        }
        if (!p.live || !range_valid(c, p.placement)) {
            goto done;
        }
        const NLSemanticTypeView type = c->types[p.type - 1].view;
        if (!type.layout_known || type.size != p.placement.length) {
            goto done;
        }
        ranges[count++] = p.placement;
    }
    for (size_t i = 0; i < count; ++i) {
        const NLBackingRange range = ranges[i];
        size_t *const total = &totals[range.region - 1];
        if (range.length > c->regions[range.region - 1].view.size - *total) {
            goto done;
        }
        *total += range.length;
        for (size_t j = 0; j < i; ++j) {
            if (overlap(range, ranges[j])) {
                goto done;
            }
        }
    }
    for (size_t i = 0; i < c->region_count; ++i) {
        const NLRawRegionEntry *const r = &c->regions[i];
        if (!r->view.live) {
            if (r->count != 0 || totals[i] != 0 ||
                totals[c->region_count + i] != 0) {
                goto done;
            }
            continue;
        }
        if (totals[i] != r->view.size || totals[c->region_count + i] != 1) {
            goto done;
        }
        size_t end = 0;
        for (size_t j = 0; j < r->count; ++j) {
            const NLRawInterval interval = r->intervals[j];
            if (interval.start != end || interval.length == 0 ||
                interval.length > r->view.size - end) {
                goto done;
            }
            end += interval.length;
        }
        if (end != r->view.size) {
            goto done;
        }
        intervals += r->count;
    }
    if (intervals != c->raw_interval_count) {
        goto done;
    }
    status = NL_CHECK_OK;
done:
    free(ranges);
    free(totals);
    return status;
}

static bool state_equal(NLRawRepView a, NLRawRepView b)
{
    return a.validity == b.validity && a.value_known == b.value_known &&
           (!a.value_known || a.value == b.value);
}
static void append_interval(NLRawInterval *output, size_t *count,
                            NLRawInterval interval)
{
    if (interval.length == 0) {
        return;
    }
    if (*count != 0 &&
        output[*count - 1].start + output[*count - 1].length ==
            interval.start &&
        state_equal(output[*count - 1].state, interval.state)) {
        output[*count - 1].length += interval.length;
    } else {
        output[(*count)++] = interval;
    }
}

/* Source replacement is an owned/stable snapshot or one stack interval, never
 * an alias into the growable destination partition. Counts/ranges are bounded.
 */
static NLCheckStatus replace_range(NLSemanticContext *c, NLBackingRange range,
                                   const NLRawInterval *replacement,
                                   size_t replacement_count)
{
    if (!range_valid(c, range)) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLRawRegionEntry *const r = &c->regions[range.region - 1];
    const size_t capacity = r->count + replacement_count + 2;
    NLRawInterval *const output = malloc(capacity * sizeof(*output));
    if (output == NULL) {
        return NL_CHECK_OUT_OF_MEMORY;
    }
    size_t count = 0;
    const size_t end = range.start + range.length;
    for (size_t i = 0; i < r->count; ++i) {
        const NLRawInterval old = r->intervals[i];
        if (old.start < range.start) {
            const size_t limit = old.start + old.length < range.start
                                     ? old.start + old.length
                                     : range.start;
            append_interval(
                output, &count,
                (NLRawInterval){old.start, limit - old.start, old.state});
        }
    }
    for (size_t i = 0; i < replacement_count; ++i) {
        NLRawInterval item = replacement[i];
        item.start += range.start;
        append_interval(output, &count, item);
    }
    for (size_t i = 0; i < r->count; ++i) {
        const NLRawInterval old = r->intervals[i];
        if (old.start + old.length > end) {
            const size_t start = old.start > end ? old.start : end;
            append_interval(output, &count,
                            (NLRawInterval){start,
                                            old.start + old.length - start,
                                            old.state});
        }
    }
    const size_t total = c->raw_interval_count - r->count + count;
    if (total > NL_SEMANTIC_MAX_ENTRIES) {
        free(output);
        return NL_CHECK_RESOURCE_LIMIT;
    }
    free(r->intervals);
    r->intervals = output;
    r->count = count;
    c->raw_interval_count = total;
    return NL_CHECK_OK;
}
static NLCheckStatus unspecified(NLSemanticContext *c, NLBackingRange range)
{
    const NLRawInterval state = {
        0, range.length, {NL_RAW_UNSPECIFIED, false, 0}};
    const NLCheckStatus status = replace_range(c, range, &state, 1);
    if (status == NL_CHECK_OK)
        c->regions[range.region - 1].written_count = 0;
    return status;
}

NLCheckStatus nl_raw_start_root(NLSemanticContext *c, NLValueId slot,
                                NLPlaceId place)
{
    const NLBackingRange range = c->values[slot - 1].occupancy;
    if (range.region != 0) {
        const NLCheckStatus status = unspecified(c, range);
        if (status != NL_CHECK_OK) {
            return status;
        }
        c->places[place - 1].placement = range;
    }
    c->values[slot - 1].carrier = NL_CARRIER_ENDED;
    return NL_CHECK_OK;
}
NLCheckStatus nl_raw_end_root(NLSemanticContext *c, NLBackingRange range,
                              NLValueId slot)
{
    if (range.region == 0) {
        return NL_CHECK_OK;
    }
    const NLCheckStatus status = unspecified(c, range);
    if (status != NL_CHECK_OK) {
        return status;
    }
    c->values[slot - 1].occupancy = range;
    return NL_CHECK_OK;
}

void nl_raw_end_region(NLSemanticContext *c, NLBackingRegionId region)
{
    NLRawRegionEntry *const r = &c->regions[region - 1];
    r->view.live = false;
    c->raw_interval_count -= r->count;
    free(r->intervals);
    r->intervals = NULL;
    r->count = r->written_count = 0;
}

bool nl_raw_same_backing(const NLRawRegionEntry *a, const NLRawRegionEntry *b)
{
    const NLSemanticBackingView x = a->view, y = b->view;
    return a->definition_allocation == b->definition_allocation &&
           x.live == y.live && x.size == y.size && x.alignment == y.alignment &&
           x.ordinary_read == y.ordinary_read &&
           x.ordinary_write == y.ordinary_write &&
           x.address_known == y.address_known && x.address == y.address;
}

static bool written_at(const NLRawRegionEntry *r, NLValueId offset)
{
    for (size_t i = 0; offset && i < r->written_count; ++i)
        if (r->written[i] == offset)
            return true;
    return false;
}

static void remember_written(NLRawRegionEntry *r, NLValueId offset)
{
    if (!offset || written_at(r, offset))
        return;
    if (r->written_count == NL_RAW_WRITTEN_OFFSETS) {
        for (size_t i = 1; i < r->written_count; ++i)
            r->written[i - 1] = r->written[i];
        --r->written_count;
    }
    r->written[r->written_count++] = offset;
}

bool nl_raw_same_bytes(const NLRawRegionEntry *a, const NLRawRegionEntry *b)
{
    if (a->count != b->count || a->written_count != b->written_count)
        return false;
    for (size_t i = 0; i < a->count; ++i)
        if (a->intervals[i].start != b->intervals[i].start ||
            a->intervals[i].length != b->intervals[i].length ||
            !state_equal(a->intervals[i].state, b->intervals[i].state))
            return false;
    for (size_t i = 0; i < a->written_count; ++i)
        if (!written_at(b, a->written[i]))
            return false;
    return true;
}

/* What two byte states both say. */
static NLRawRepView shared_state(NLRawRepView a, NLRawRepView b)
{
    if (a.validity != NL_RAW_DEFINED || b.validity != NL_RAW_DEFINED)
        return (NLRawRepView){NL_RAW_UNSPECIFIED, false, 0};
    return state_equal(a, b) ? a : (NLRawRepView){NL_RAW_DEFINED, false, 0};
}

/* Both partitions cover one region. The result has at most the cuts of both. */
static size_t shared_intervals(const NLRawRegionEntry *a,
                               const NLRawRegionEntry *b, NLRawInterval *output)
{
    size_t count = 0, at = 0;
    for (size_t i = 0, j = 0; i < a->count && j < b->count;) {
        const NLRawInterval x = a->intervals[i], y = b->intervals[j];
        const size_t left = x.start + x.length, right = y.start + y.length;
        const size_t end = left < right ? left : right;
        append_interval(
            output, &count,
            (NLRawInterval){at, end - at, shared_state(x.state, y.state)});
        at = end;
        i += left == end;
        j += right == end;
    }
    return count;
}

bool nl_raw_includes(const NLSemanticContext *assumed,
                     const NLSemanticContext *supplied)
{
    if (assumed->region_count > supplied->region_count)
        return false;
    for (size_t i = 0; i < assumed->region_count; ++i) {
        const NLRawRegionEntry *const a = &assumed->regions[i];
        const NLRawRegionEntry *const b = &supplied->regions[i];
        if (!nl_raw_same_backing(a, b))
            return false;
        for (size_t j = 0; j < a->written_count; ++j)
            if (!written_at(b, a->written[j]))
                return false;
        for (size_t j = 0, k = 0; j < a->count && k < b->count;) {
            const NLRawInterval x = a->intervals[j], y = b->intervals[k];
            const size_t left = x.start + x.length, right = y.start + y.length;
            if (!state_equal(shared_state(x.state, y.state), x.state))
                return false;
            j += left <= right;
            k += right <= left;
        }
    }
    return true;
}

NLCheckStatus nl_raw_join(NLSemanticContext *c,
                          const NLSemanticContext *const *post, size_t count,
                          size_t shared_values)
{
    for (size_t i = 0; count && i < c->region_count; ++i) {
        NLRawRegionEntry *const r = &c->regions[i];
        if (!r->view.live)
            continue;
        for (size_t edge = 0; edge < count; ++edge)
            if (post[edge]->region_count <= i ||
                !nl_raw_same_backing(r, &post[edge]->regions[i]))
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        const NLRawRegionEntry *const first = &post[0]->regions[i];
        NLRawRegionEntry joined = *r;
        joined.intervals = NULL;
        joined.count = joined.written_count = 0;
        for (size_t j = 0; j < first->written_count; ++j) {
            size_t edge = 0;
            while (edge < count &&
                   written_at(&post[edge]->regions[i], first->written[j]))
                ++edge;
            if (edge == count && first->written[j] <= shared_values)
                joined.written[joined.written_count++] = first->written[j];
        }
        for (size_t edge = 0; edge < count; ++edge) {
            const NLRawRegionEntry *const from = &post[edge]->regions[i];
            const NLRawRegionEntry *const with = edge ? &joined : from;
            NLRawInterval *const output =
                malloc((from->count + with->count) * sizeof(*output));
            if (output == NULL) {
                free(joined.intervals);
                return NL_CHECK_OUT_OF_MEMORY;
            }
            const size_t cuts = shared_intervals(from, with, output);
            free(joined.intervals);
            joined.intervals = output;
            joined.count = cuts;
        }
        const size_t total = c->raw_interval_count - r->count + joined.count;
        if (total > NL_SEMANTIC_MAX_ENTRIES) {
            free(joined.intervals);
            return NL_CHECK_RESOURCE_LIMIT;
        }
        free(r->intervals);
        *r = joined;
        c->raw_interval_count = total;
    }
    return NL_CHECK_OK;
}

static bool defined_range(const NLSemanticContext *c, NLBackingRange range)
{
    const NLRawRegionEntry *const r = &c->regions[range.region - 1];
    for (size_t i = 0; i < r->count; ++i) {
        const NLRawInterval at = r->intervals[i];
        if (at.start < range.start + range.length &&
            range.start < at.start + at.length &&
            at.state.validity != NL_RAW_DEFINED)
            return false;
    }
    return true;
}

bool nl_raw_defined_at(const NLSemanticContext *c, NLBackingRange claim,
                       NLRawSelection offset)
{
    /* A written offset counts from the start of the region. */
    return (claim.start == 0 &&
            written_at(&c->regions[claim.region - 1], offset.origin)) ||
           defined_range(c, (NLBackingRange){claim.region,
                                             claim.start + offset.lower,
                                             offset.upper - offset.lower + 1});
}

/* One of these bytes may have changed to a Defined one, but no one knows
 * which. */
static NLCheckStatus forget_values(NLSemanticContext *c, NLBackingRange range)
{
    const NLRawRegionEntry *const r = &c->regions[range.region - 1];
    NLRawInterval *const kept = malloc(r->count * sizeof(*kept));
    if (kept == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    const size_t end = range.start + range.length;
    size_t count = 0;
    for (size_t i = 0; i < r->count; ++i) {
        const NLRawInterval old = r->intervals[i];
        const size_t lo = old.start > range.start ? old.start : range.start;
        const size_t hi =
            old.start + old.length < end ? old.start + old.length : end;
        if (lo < hi)
            kept[count++] = (NLRawInterval){
                lo - range.start, hi - lo, {old.state.validity, false, 0}};
    }
    const NLCheckStatus status = replace_range(c, range, kept, count);
    free(kept);
    return status;
}

NLCheckStatus nl_raw_write_at(NLSemanticContext *c, NLBackingRange claim,
                              NLRawSelection offset, NLRawRepView state)
{
    const NLBackingRange range = {claim.region, claim.start + offset.lower,
                                  offset.upper - offset.lower + 1};
    if (offset.lower == offset.upper) {
        const NLRawInterval byte = {0, 1, state};
        return replace_range(c, range, &byte, 1);
    }
    const NLCheckStatus status = forget_values(c, range);
    if (status == NL_CHECK_OK && claim.start == 0)
        remember_written(&c->regions[claim.region - 1], offset.origin);
    return status;
}

/* The first and the last byte that some selected transfer can touch. */
static NLBackingRange reached(NLBackingRange claim, NLRawSelection offset,
                              size_t count)
{
    const size_t rest = claim.length - offset.lower;
    const size_t slack = offset.upper - offset.lower;
    return (NLBackingRange){
        claim.region, claim.start + offset.lower,
        count > rest || slack > rest - count ? rest : slack + count};
}

NLCheckStatus nl_raw_copy_at(NLSemanticContext *c, NLBackingRange destination,
                             NLRawSelection to, NLBackingRange source,
                             NLRawSelection from, NLRawSelection count)
{
    if (count.upper == 0)
        return NL_CHECK_OK;
    if (to.lower == to.upper && from.lower == from.upper &&
        count.lower == count.upper) {
        const NLRawRegionEntry *const r = &c->regions[source.region - 1];
        const size_t start = source.start + from.lower;
        const size_t end = start + count.lower;
        NLRawInterval *const snapshot = calloc(r->count, sizeof(*snapshot));
        if (snapshot == NULL)
            return NL_CHECK_OUT_OF_MEMORY;
        size_t length = 0;
        bool defined = true;
        for (size_t i = 0; i < r->count; ++i) {
            const NLRawInterval old = r->intervals[i];
            const size_t lo = old.start > start ? old.start : start;
            const size_t hi =
                old.start + old.length < end ? old.start + old.length : end;
            if (lo < hi) {
                snapshot[length++] =
                    (NLRawInterval){lo - start, hi - lo, old.state};
                defined &= old.state.validity == NL_RAW_DEFINED;
            }
        }
        const NLCheckStatus status = replace_range(
            c,
            (NLBackingRange){destination.region, destination.start + to.lower,
                             count.lower},
            snapshot, length);
        free(snapshot);
        if (status == NL_CHECK_OK && !defined)
            c->regions[destination.region - 1].written_count = 0;
        return status;
    }
    const NLBackingRange changed = reached(destination, to, count.upper);
    const NLBackingRange read = reached(source, from, count.upper);
    if (changed.length == 0)
        return NL_CHECK_OK;
    if (!defined_range(c, read))
        return unspecified(c, changed);
    const NLCheckStatus status = forget_values(c, changed);
    /* Every selected transfer writes the bytes between its last start and its
     * first end. */
    const size_t slack = to.upper - to.lower;
    if (status != NL_CHECK_OK || slack >= count.lower ||
        count.lower > destination.length - to.lower)
        return status;
    const NLBackingRange filled = {
        destination.region, destination.start + to.upper, count.lower - slack};
    const NLRawInterval state = {0, filled.length, {NL_RAW_DEFINED, false, 0}};
    return replace_range(c, filled, &state, 1);
}

static void end_value(NLSemanticContext *c, NLValueId value)
{
    c->values[value - 1].carrier = NL_CARRIER_ENDED;
    c->values[value - 1].owner_place = 0;
}

static bool model_backing_available(const NLSemanticContext *c)
{
    return c->region_count < NL_SEMANTIC_MAX_ENTRIES &&
           c->raw_interval_count < NL_SEMANTIC_MAX_ENTRIES;
}

/* This stands for a backing in an isolated definition or an unreachable arm,
 * or for the one that an IF selected. None of these uses makes an allocator
 * event or a source-issued grant. */
static NLCheckStatus model_backing(NLSemanticContext *c, size_t size,
                                   size_t alignment, NLBackingRange *range,
                                   NLValueId *allocation)
{
    NLRawRegionEntry *const regions =
        realloc(c->regions, (c->region_count + 1) * sizeof(*regions));
    if (regions == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    c->regions = regions;
    NLRawInterval *const interval = malloc(sizeof(*interval));
    if (interval == NULL)
        return NL_CHECK_OUT_OF_MEMORY;
    *interval = (NLRawInterval){0, size, {NL_RAW_UNSPECIFIED, false, 0}};
    c->regions[c->region_count++] = (NLRawRegionEntry){
        .view = {true, size, alignment, true, true, false, 0},
        .intervals = interval,
        .count = 1};
    ++c->raw_interval_count;
    *range = (NLBackingRange){c->region_count, 0, size};
    return nl_sem_new_value(
        c,
        (NLSemanticValueView){.type =
                                  nl_semantic_core_type(c, NL_TYPE_ALLOCATION),
                              .allocation_region = c->region_count},
        allocation);
}

static NLCheckStatus model_root_backing(NLSemanticContext *c, NLPlaceId place,
                                        NLValueId *allocation)
{
    const NLSemanticTypeView layout =
        c->types[c->places[place - 1].type - 1].view;
    return model_backing(c, layout.size, layout.alignment,
                         &c->places[place - 1].placement, allocation);
}

NLCheckStatus nl_raw_assume_root(NLSemanticContext *c, NLValueId value,
                                 NLDomainId domain, NLPlaceId *out)
{
    if (!model_backing_available(c))
        return NL_CHECK_RESOURCE_LIMIT;
    NLPlaceId place;
    const NLTypeId type = c->values[value - 1].type;
    NLCheckStatus status =
        nl_sem_new_place(c, type, domain, true, value, &place);
    if (status != NL_CHECK_OK)
        return status;
    c->places[place - 1].unreached = true;
    NLValueId allocation;
    status = model_root_backing(c, place, &allocation);
    if (status == NL_CHECK_OK)
        *out = place;
    return status;
}

NLCheckStatus nl_raw_issue_selected_root(NLSemanticContext *c, NLValueId value,
                                         NLDomainId domain, NLPlaceId *place,
                                         NLValueId *allocation)
{
    if (!model_backing_available(c))
        return NL_CHECK_RESOURCE_LIMIT;
    const NLCheckStatus status = nl_sem_new_place(c, c->values[value - 1].type,
                                                  domain, true, value, place);
    return status == NL_CHECK_OK ? model_root_backing(c, *place, allocation)
                                 : status;
}

NLCheckStatus nl_raw_model_definition_root(NLSemanticContext *c,
                                           NLPlaceId place)
{
    if (!nl_allocated_copy_type(c, c->places[place - 1].type))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    if (!model_backing_available(c))
        return NL_CHECK_RESOURCE_LIMIT;
    NLValueId allocation;
    const NLCheckStatus status = model_root_backing(c, place, &allocation);
    if (status == NL_CHECK_OK)
        c->regions[c->region_count - 1].definition_allocation = allocation;
    if (status == NL_CHECK_OK)
        c->regions[c->region_count - 1].named = c->places[place - 1].named;
    return status;
}

NLCheckStatus nl_raw_model_definition_storage(NLSemanticContext *c,
                                              NLValueId storage, size_t size,
                                              size_t alignment)
{
    if (!model_backing_available(c))
        return NL_CHECK_RESOURCE_LIMIT;
    NLBackingRange range;
    NLValueId allocation;
    const NLCheckStatus status =
        model_backing(c, size, alignment, &range, &allocation);
    if (status != NL_CHECK_OK)
        return status;
    c->values[storage - 1].occupancy = range;
    c->regions[c->region_count - 1].definition_allocation = allocation;
    return NL_CHECK_OK;
}

/* Take a root that `from` still has, with its contents and its backing. Both
 * worlds have the same one under this number, and `from` loses it. */
void nl_raw_restore_root(NLSemanticContext *c, NLSemanticContext *from,
                         NLPlaceId place)
{
    const NLBackingRegionId region = from->places[place - 1].placement.region;
    for (size_t i = 0; i < from->place_count; ++i)
        if (nl_fixed_contains(from, place, i + 1))
            c->places[i] = from->places[i];
    for (size_t i = 0; i < from->occurrence_count; ++i)
        if (nl_fixed_contains(from, place, from->occurrences[i].root))
            c->occurrences[i] = from->occurrences[i];
    for (size_t i = 0; i < from->value_count; ++i) {
        NLSemanticValueView holder = from->values[i];
        while (holder.sum_owner || holder.aggregate_owner)
            holder = from->values[(holder.sum_owner ? holder.sum_owner
                                                    : holder.aggregate_owner) -
                                  1];
        if (holder.owner_place &&
            nl_fixed_contains(from, place, holder.owner_place))
            c->values[i] = from->values[i];
    }
    if (!region)
        return;
    const NLValueId model = from->regions[region - 1].definition_allocation;
    if (model)
        c->values[model - 1] = from->values[model - 1];
    c->regions[region - 1] = from->regions[region - 1];
    c->raw_interval_count += from->regions[region - 1].count;
    from->raw_interval_count -= from->regions[region - 1].count;
    from->regions[region - 1].intervals = NULL;
    from->regions[region - 1].count = 0;
}

/* Everything that this world has had since `entry` is over, and everything
 * from before is as `entry` has it. The numbers of this world stay in use, so
 * what was checked in it keeps its meaning. `entry` loses its backings. */
void nl_raw_return_to_entry(NLSemanticContext *c, NLSemanticContext *entry)
{
    for (size_t i = 0; i < c->value_count; ++i)
        if (i < entry->value_count)
            c->values[i] = entry->values[i];
        else
            end_value(c, i + 1);
    for (size_t i = 0; i < c->place_count; ++i)
        if (i < entry->place_count) {
            c->places[i] = entry->places[i];
        } else {
            NLSemanticPlaceView *const place = &c->places[i];
            place->live = false;
            place->placement = (NLBackingRange){0};
            place->current_value = 0;
            place->current_fact = 0;
            place->governing_domain = 0;
        }
    for (size_t i = 0; i < c->occurrence_count; ++i)
        if (i < entry->occurrence_count)
            c->occurrences[i] = entry->occurrences[i];
        else
            c->occurrences[i].live = false;
    for (size_t i = 0; i < c->domain_count; ++i)
        if (i < entry->domain_count)
            c->domains[i] = entry->domains[i];
        else
            c->domains[i].live = false;
    for (size_t i = 0; i < c->scope_count; ++i)
        if (i < entry->scope_count)
            c->scopes[i] = entry->scopes[i];
        else
            c->scopes[i].active = false;
    for (size_t i = 0; i < c->binding_count; ++i)
        if (i < entry->binding_count) {
            c->bindings[i].view = entry->bindings[i].view;
            c->bindings[i].hidden = entry->bindings[i].hidden;
        } else {
            c->bindings[i].hidden = true;
            c->bindings[i].view.availability = NL_CONSUMED;
        }
    for (size_t i = 0; i < c->region_count; ++i) {
        nl_raw_end_region(c, i + 1);
        if (i >= entry->region_count)
            continue;
        NLRawRegionEntry *const from = &entry->regions[i];
        c->regions[i] = *from;
        c->raw_interval_count += from->count;
        entry->raw_interval_count -= from->count;
        from->intervals = NULL;
        from->count = 0;
    }
}

void nl_raw_forget_root(NLSemanticContext *c, NLPlaceId place)
{
    NLSemanticPlaceView *const root = &c->places[place - 1];
    if (!root->live)
        return;
    const NLBackingRegionId region = root->placement.region;
    const NLValueId value = root->current_value;
    nl_sum_detach(c, place);
    nl_fixed_detach(c, place);
    nl_sem_end_value(c, value);
    root->live = false;
    root->placement = (NLBackingRange){0};
    root->current_value = 0;
    root->current_fact = 0;
    root->governing_domain = 0;
    root->named = 0; /* it did not end */
    if (!region)
        return;
    for (size_t i = 0; i < c->value_count; ++i)
        if (c->values[i].allocation_region == region)
            end_value(c, i + 1);
    nl_raw_end_region(c, region);
}

typedef struct {
    NLSemanticContext *context;
    const NLRawOperation *operation;
    NLCheckDiagnostic *diagnostic;
} Raw;
static NLCheckStatus reject(Raw *raw, NLCheckStatus status, NLSourceSpan span,
                            const char *code, const char *message)
{
    const char *category =
        status == NL_CHECK_ANALYSIS_PRECISION_LIMIT ? "precision"
        : status == NL_CHECK_SEMANTIC_UNSUPPORTED   ? "unsupported"
        : status == NL_CHECK_OUT_OF_MEMORY || status == NL_CHECK_RESOURCE_LIMIT
            ? "host"
        : status == NL_CHECK_INTERNAL_ERROR ? "internal"
                                            : "semantic";
    if (raw->diagnostic != NULL) {
        *raw->diagnostic =
            (NLCheckDiagnostic){.diagnostic = {NL_DIAG_ERROR, category, code,
                                               message, NULL, NULL, 0},
                                .span = span};
    }
    return status;
}
static NLCheckStatus checked_host(Raw *raw, NLCheckStatus status)
{
    if (status == NL_CHECK_OK) {
        return status;
    }
    return reject(raw, status, raw->operation->span,
                  status == NL_CHECK_OUT_OF_MEMORY    ? "P4-OUT-OF-MEMORY"
                  : status == NL_CHECK_RESOURCE_LIMIT ? "P4-RESOURCE-LIMIT"
                                                      : "P4-INTERNAL",
                  "raw semantic host allocation/budget or invariant failure");
}
static NLCheckStatus quantity(Raw *raw, NLRawQuantity q, size_t *out)
{
    if (!q.known) {
        return reject(
            raw, NL_CHECK_ANALYSIS_PRECISION_LIMIT, raw->operation->span,
            "P4-DYNAMIC-PRECISION",
            "constant bounds/layout proof is required by the P4 slice");
    }
    *out = q.value;
    return NL_CHECK_OK;
}
static NLCheckStatus new_result(Raw *raw, NLCheckedNodeView *result,
                                NLSemanticValueView value)
{
    NLValueId id = 0;
    const NLCheckStatus status = nl_sem_new_value(raw->context, value, &id);
    if (status != NL_CHECK_OK) {
        return checked_host(raw, status);
    }
    result->results[result->result_count++] = (NLCheckedResult){value.type, id};
    if (result->result_count == 1) {
        result->type = value.type;
    }
    return NL_CHECK_OK;
}
static NLCheckStatus raw_claim(Raw *raw, NLValueId id, size_t argument,
                               NLBackingRange *out)
{
    const NLSemanticValueView v = raw->context->values[id - 1];
    if (raw->context->types[v.type - 1].view.kind != NL_TYPE_STORAGE ||
        !range_valid(raw->context, v.occupancy)) {
        return reject(raw, NL_CHECK_SEMANTIC_ERROR,
                      raw->operation->operands[argument].span,
                      "P4-STORAGE-REQUIRED",
                      "operation requires a live raw Storage responsibility");
    }
    *out = v.occupancy;
    return NL_CHECK_OK;
}
static NLCheckStatus observed_claim(Raw *raw, NLValueId ref, size_t argument,
                                    NLBackingRange *out)
{
    const NLSemanticValueView v = raw->context->values[ref - 1];
    if (v.reference_count != 0)
        return reject(raw, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
                      raw->operation->operands[argument].span,
                      "P7-SINGULAR-REF-PRECISION",
                      "raw observation needs a concrete ref");
    const NLValueId current =
        raw->context->places[v.reference.place - 1].current_value;
    return raw_claim(raw, current, argument, out);
}
static NLCheckStatus access_check(Raw *raw, NLBackingRange range, bool write,
                                  size_t argument)
{
    const NLSemanticBackingView view =
        raw->context->regions[range.region - 1].view;
    if (!(write ? view.ordinary_write : view.ordinary_read)) {
        return reject(
            raw, NL_CHECK_SEMANTIC_ERROR,
            raw->operation->operands[argument].span, "P4-BACKING-ACCESS",
            "backing does not permit the requested ordinary raw access");
    }
    return NL_CHECK_OK;
}
static NLCheckStatus bounds(Raw *raw, NLBackingRange claim, size_t offset,
                            size_t count, size_t argument)
{
    if (offset > claim.length || count > claim.length - offset) {
        return reject(raw, NL_CHECK_SEMANTIC_ERROR,
                      raw->operation->operands[argument].span, "P4-RAW-BOUNDS",
                      "selection is outside the current Storage range");
    }
    return NL_CHECK_OK;
}
static NLCheckStatus scalar_check(Raw *raw, NLScalarValue value,
                                  NLSemanticTypeKind expected)
{
    if (value.type != nl_semantic_core_type(raw->context, expected)) {
        return reject(raw, NL_CHECK_SEMANTIC_ERROR, raw->operation->span,
                      "P4-SCALAR-TYPE",
                      "scalar type differs from the selected raw operation");
    }
    if (value.known && value.value > 255) {
        return reject(raw, NL_CHECK_SEMANTIC_ERROR, raw->operation->span,
                      "P4-OCTET-DOMAIN",
                      "byte/u8 scalar must be in its 256-value domain");
    }
    return NL_CHECK_OK;
}

NLCheckStatus nl_raw_apply(NLSemanticContext *c, const NLRawOperation *op,
                           const NLValueId inputs[2], NLCheckedNodeView *result,
                           NLCheckDiagnostic *diagnostic)
{
    Raw raw = {c, op, diagnostic};
    NLCheckStatus status = NL_CHECK_OK;
    const NLTypeId storage_type = nl_semantic_core_type(c, NL_TYPE_STORAGE);
    result->type = nl_semantic_unit_type(c);
    if (op->kind == NL_RAW_ALLOCATE) {
        size_t size, alignment;
        if ((status = quantity(&raw, op->data.allocate.size, &size)) !=
                NL_CHECK_OK ||
            (status = quantity(&raw, op->data.allocate.alignment,
                               &alignment)) != NL_CHECK_OK) {
            return status;
        }
        if (size == 0) {
            return reject(&raw, NL_CHECK_SEMANTIC_UNSUPPORTED, op->span,
                          "P4-EMPTY-ALLOCATION-DEFERRED",
                          "empty allocation responsibility is outside the "
                          "closed P4 subset");
        }
        if (alignment == 0 ||
            (op->data.allocate.address_known &&
             (op->data.allocate.address % alignment != 0 ||
              size - 1 > SIZE_MAX - op->data.allocate.address))) {
            return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->span,
                          "P4-ALLOCATION-PROFILE",
                          "allocator alignment/address facts do not satisfy "
                          "the ordinary profile");
        }
        if (c->region_count >= NL_SEMANTIC_MAX_ENTRIES ||
            c->raw_interval_count >= NL_SEMANTIC_MAX_ENTRIES) {
            return checked_host(&raw, NL_CHECK_RESOURCE_LIMIT);
        }
        NLRawInterval *const initial = malloc(sizeof(*initial));
        if (initial == NULL) {
            return checked_host(&raw, NL_CHECK_OUT_OF_MEMORY);
        }
        *initial = (NLRawInterval){0, size, {NL_RAW_UNSPECIFIED, false, 0}};
        NLRawRegionEntry *const regions =
            realloc(c->regions, (c->region_count + 1) * sizeof(*regions));
        if (regions == NULL) {
            free(initial);
            return checked_host(&raw, NL_CHECK_OUT_OF_MEMORY);
        }
        c->regions = regions;
        c->regions[c->region_count++] = (NLRawRegionEntry){
            .view = {true, size, alignment, op->data.allocate.ordinary_read,
                     op->data.allocate.ordinary_write,
                     op->data.allocate.address_known,
                     op->data.allocate.address_known ? op->data.allocate.address
                                                     : 0},
            .intervals = initial,
            .count = 1};
        ++c->raw_interval_count;
        status =
            new_result(&raw, result,
                       (NLSemanticValueView){
                           .type = nl_semantic_core_type(c, NL_TYPE_ALLOCATION),
                           .allocation_region = c->region_count});
        if (status != NL_CHECK_OK) {
            return status;
        }
        return new_result(
            &raw, result,
            (NLSemanticValueView){.type = storage_type,
                                  .occupancy = {c->region_count, 0, size}});
    }
    if (op->kind == NL_RAW_BYTE_TO_U8 || op->kind == NL_RAW_U8_TO_BYTE) {
        const bool to_byte = op->kind == NL_RAW_U8_TO_BYTE;
        status = scalar_check(&raw, op->data.conversion,
                              to_byte ? NL_TYPE_U8 : NL_TYPE_BYTE);
        if (status != NL_CHECK_OK) {
            return status;
        }
        result->type =
            nl_semantic_core_type(c, to_byte ? NL_TYPE_BYTE : NL_TYPE_U8);
        result->has_scalar_result = true;
        result->scalar_result = (NLScalarValue){
            result->type, op->data.conversion.known,
            op->data.conversion.known ? op->data.conversion.value : 0};
        return NL_CHECK_OK;
    }
    if (op->kind == NL_RAW_ERASE_SLOT) {
        const NLSemanticValueView slot = c->values[inputs[0] - 1];
        if (c->types[slot.type - 1].view.kind == NL_TYPE_SLOT &&
            slot.occupancy.region == 0) {
            return reject(
                &raw, NL_CHECK_SEMANTIC_UNSUPPORTED, op->operands[0].span,
                "P4-ABSTRACT-SLOT-UNSUPPORTED",
                "legacy fixture slot lacks explicit backing range facts");
        }
        if (c->types[slot.type - 1].view.kind != NL_TYPE_SLOT ||
            !range_valid(c, slot.occupancy) || slot.slot_place == 0 ||
            c->places[slot.slot_place - 1].live) {
            return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->operands[0].span,
                          "P4-EMPTY-SLOT-REQUIRED",
                          "erase_slot requires a live-backed definitely-empty "
                          "slot responsibility");
        }
        end_value(c, inputs[0]);
        return new_result(&raw, result,
                          (NLSemanticValueView){.type = storage_type,
                                                .occupancy = slot.occupancy});
    }
    if (op->kind == NL_RAW_DEALLOCATE) {
        const NLSemanticValueView allocation = c->values[inputs[0] - 1];
        NLBackingRange range;
        if ((status = raw_claim(&raw, inputs[1], 1, &range)) != NL_CHECK_OK) {
            return status;
        }
        if (allocation.allocation_region != range.region) {
            return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->operands[0].span,
                          "P4-ALLOCATION-MISMATCH",
                          "Allocation and Storage have different BackingRegion "
                          "identities");
        }
        NLRawRegionEntry *const r = &c->regions[range.region - 1];
        if (range.start != 0 || range.length != r->view.size) {
            return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->operands[1].span,
                          "P4-FULL-RANGE-REQUIRED",
                          "deallocation requires full-range raw Storage");
        }
        end_value(c, inputs[0]);
        end_value(c, inputs[1]);
        nl_raw_end_region(c, range.region);
        return NL_CHECK_OK;
    }
    if (op->kind == NL_RAW_SPLIT || op->kind == NL_RAW_MERGE ||
        op->kind == NL_RAW_INTO_SLOT) {
        NLBackingRange first;
        if ((status = raw_claim(&raw, inputs[0], 0, &first)) != NL_CHECK_OK) {
            return status;
        }
        if (op->kind == NL_RAW_SPLIT) {
            size_t cut;
            if ((status = quantity(&raw, op->data.split_at, &cut)) !=
                NL_CHECK_OK) {
                return status;
            }
            if (cut > first.length) {
                return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->span,
                              "P4-SPLIT-BOUNDS",
                              "split cut exceeds Storage length");
            }
            if (cut == 0 || cut == first.length) {
                return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->span,
                              "P4-SPLIT-ENDPOINT",
                              "split cut must be strictly inside non-empty "
                              "Storage range");
            }
            end_value(c, inputs[0]);
            status =
                new_result(&raw, result,
                           (NLSemanticValueView){
                               .type = storage_type,
                               .occupancy = {first.region, first.start, cut}});
            if (status != NL_CHECK_OK) {
                return status;
            }
            return new_result(&raw, result,
                              (NLSemanticValueView){
                                  .type = storage_type,
                                  .occupancy = {first.region, first.start + cut,
                                                first.length - cut}});
        }
        if (op->kind == NL_RAW_MERGE) {
            NLBackingRange second;
            if ((status = raw_claim(&raw, inputs[1], 1, &second)) !=
                NL_CHECK_OK) {
                return status;
            }
            if (first.region != second.region) {
                return reject(&raw, NL_CHECK_SEMANTIC_ERROR,
                              op->operands[1].span, "P4-REGION-MISMATCH",
                              "merge requires the same BackingRegion identity, "
                              "not equal addresses");
            }
            if (overlap(first, second) ||
                (first.start + first.length != second.start &&
                 second.start + second.length != first.start)) {
                return reject(&raw, NL_CHECK_SEMANTIC_ERROR,
                              op->operands[1].span, "P4-NONADJACENT-MERGE",
                              "merge requires disjoint adjacent ranges with a "
                              "contiguous union");
            }
            const size_t start =
                first.start < second.start ? first.start : second.start;
            const size_t length =
                first.length +
                second.length; /* disjoint ranges within one bounded region */
            end_value(c, inputs[0]);
            end_value(c, inputs[1]);
            return new_result(&raw, result,
                              (NLSemanticValueView){
                                  .type = storage_type,
                                  .occupancy = {first.region, start, length}});
        }
        if (op->data.slot_target == 0 || op->data.slot_target > c->type_count) {
            return checked_host(&raw, NL_CHECK_INTERNAL_ERROR);
        }
        const NLSemanticTypeView target =
            c->types[op->data.slot_target - 1].view;
        if (!target.layout_known) {
            return reject(&raw, NL_CHECK_ANALYSIS_PRECISION_LIMIT, op->span,
                          "P4-LAYOUT-PRECISION",
                          "into_slot requires compiler-provided concrete "
                          "size/alignment facts");
        }
        if (target.size != first.length) {
            return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->operands[0].span,
                          "P4-SLOT-SIZE",
                          "Storage length must exactly equal sizeof(T); no "
                          "implicit tail split");
        }
        const NLSemanticBackingView r = c->regions[first.region - 1].view;
        if (r.address_known) {
            if ((r.address + first.start) % target.alignment != 0) {
                return reject(&raw, NL_CHECK_SEMANTIC_ERROR,
                              op->operands[0].span, "P4-SLOT-ALIGNMENT",
                              "Storage start does not satisfy alignof(T)");
            }
        } else if (r.alignment % target.alignment != 0 ||
                   first.start % target.alignment != 0) {
            return reject(&raw, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
                          op->operands[0].span, "P4-ALIGNMENT-PRECISION",
                          "known backing alignment cannot prove this typed "
                          "start alignment");
        }
        NLTypeId type;
        NLPlaceId place;
        if ((status = nl_sem_compound(c, NL_TYPE_SLOT, op->data.slot_target,
                                      NL_ACCESS_READ, false, &type)) !=
                NL_CHECK_OK ||
            (status = nl_sem_new_place(c, op->data.slot_target, 0, true, 0,
                                       &place)) != NL_CHECK_OK) {
            return checked_host(&raw, status);
        }
        end_value(c, inputs[0]);
        return new_result(&raw, result,
                          (NLSemanticValueView){.type = type,
                                                .slot_place = place,
                                                .occupancy = first});
    }
    NLBackingRange first;
    if ((status = observed_claim(&raw, inputs[0], 0, &first)) != NL_CHECK_OK) {
        return status;
    }
    if (op->kind == NL_RAW_STORAGE_LEN || op->kind == NL_RAW_STORAGE_ADDR) {
        const bool address = op->kind == NL_RAW_STORAGE_ADDR;
        const NLSemanticBackingView r = c->regions[first.region - 1].view;
        result->type =
            nl_semantic_core_type(c, address ? NL_TYPE_ADDR : NL_TYPE_USIZE);
        result->has_scalar_result = true;
        result->scalar_result = (NLScalarValue){
            result->type, !address || r.address_known,
            address ? (r.address_known ? r.address + first.start : 0)
                    : first.length};
        return NL_CHECK_OK;
    }
    if (op->kind == NL_RAW_COPY_BYTES) {
        NLBackingRange source;
        size_t dst_offset, src_offset, count;
        if ((status = observed_claim(&raw, inputs[1], 1, &source)) !=
                NL_CHECK_OK ||
            (status = quantity(&raw, op->data.copy.dst_offset, &dst_offset)) !=
                NL_CHECK_OK ||
            (status = quantity(&raw, op->data.copy.src_offset, &src_offset)) !=
                NL_CHECK_OK ||
            (status = quantity(&raw, op->data.copy.count, &count)) !=
                NL_CHECK_OK ||
            (status = bounds(&raw, first, dst_offset, count, 0)) !=
                NL_CHECK_OK ||
            (status = bounds(&raw, source, src_offset, count, 1)) !=
                NL_CHECK_OK ||
            (status = access_check(&raw, first, true, 0)) != NL_CHECK_OK ||
            (status = access_check(&raw, source, false, 1)) != NL_CHECK_OK) {
            return status;
        }
        result->raw_offsets[0] = dst_offset;
        result->raw_offsets[1] = src_offset;
        result->raw_count = count;
        return checked_host(
            &raw, nl_raw_copy_at(
                      c, first, (NLRawSelection){dst_offset, dst_offset, 0},
                      source, (NLRawSelection){src_offset, src_offset, 0},
                      (NLRawSelection){count, count, 0}));
    }
    const bool write = op->kind == NL_RAW_STORAGE_WRITE_BYTE;
    size_t offset;
    if ((status = quantity(&raw,
                           write ? op->data.write.offset : op->data.byte_offset,
                           &offset)) != NL_CHECK_OK ||
        (status = bounds(&raw, first, offset, 1, 0)) != NL_CHECK_OK ||
        (status = access_check(&raw, first, write, 0)) != NL_CHECK_OK) {
        return status;
    }
    result->raw_offsets[0] = offset;
    result->raw_count = 1;
    if (write) {
        if ((status = scalar_check(&raw, op->data.write.value, NL_TYPE_BYTE)) !=
            NL_CHECK_OK) {
            return status;
        }
        const NLRawRepView state = {
            NL_RAW_DEFINED, op->data.write.value.known,
            op->data.write.value.known
                ? (unsigned char)op->data.write.value.value
                : 0};
        return checked_host(
            &raw, nl_raw_write_at(c, first, (NLRawSelection){offset, offset, 0},
                                  state));
    }
    NLRawRepView representation;
    if (!nl_semantic_raw_rep_view(c, first.region, first.start + offset,
                                  &representation)) {
        return checked_host(&raw, NL_CHECK_INTERNAL_ERROR);
    }
    if (representation.validity != NL_RAW_DEFINED) {
        return reject(&raw, NL_CHECK_SEMANTIC_ERROR, op->operands[0].span,
                      "P4-UNSPECIFIED-READ",
                      "Unspecified representation cannot be interpreted as a "
                      "semantic byte");
    }
    result->type = nl_semantic_core_type(c, NL_TYPE_BYTE);
    result->has_scalar_result = true;
    result->scalar_result =
        (NLScalarValue){result->type, representation.value_known,
                        representation.value_known ? representation.value : 0};
    return NL_CHECK_OK;
}
