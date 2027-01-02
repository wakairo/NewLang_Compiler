#ifndef NL_C17_GRANT_INTERNAL_H
#define NL_C17_GRANT_INTERNAL_H
#include "allocated_node_internal.h"
#include "checked_c_target.h"
#include "control.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "integer_guard_internal.h"
#include "numeric_conversion_internal.h"
#include <ctype.h>
#include <stdarg.h>

/* A release names one allocation twice: by its Allocation and by its Storage.
 * The generated C needs only the first, so nothing later could notice that the
 * checked evidence joins two different ones. */
static bool c17_release_region(const NLSemanticContext *c,
                               const NLCheckedNodeView *allocation,
                               const NLCheckedNodeView *storage)
{
    NLSemanticValueView owner, bytes;
    return allocation->result_count == 1 && storage->result_count == 1 &&
           nl_semantic_value_view(c, allocation->results[0].value, &owner) &&
           nl_semantic_value_view(c, storage->results[0].value, &bytes) &&
           owner.allocation_region &&
           owner.allocation_region <= c->region_count &&
           bytes.occupancy.region == owner.allocation_region &&
           bytes.occupancy.start == 0 &&
           bytes.occupancy.length ==
               c->regions[owner.allocation_region - 1].view.size;
}

/* The ordinary caller and the grant body use the same sum carrier. */
static bool c17_sum_member_name(const NLTypeEntry *sum, size_t index,
                                char *name, size_t capacity)
{
    int size;
    if (sum->name) {
        size = snprintf(name, capacity, "variant_%zu", index + 1);
    } else {
        const char *label = sum->variant_names[index];
        if (!label || !*label)
            return false;
        size = snprintf(name, capacity, "%c%s", tolower((unsigned char)*label),
                        label + 1);
    }
    return size >= 0 && (size_t)size < capacity;
}

#endif
