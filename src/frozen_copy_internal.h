#ifndef NEWLANG_FROZEN_COPY_INTERNAL_H
#define NEWLANG_FROZEN_COPY_INTERNAL_H

#include "newlang/semantic.h"

#include <stdbool.h>
#include <stddef.h>

/* A frozen copy holds what some arrays held at one moment, to be compared
 * with later. The worlds of one CHECK are nearly the same, so the copies keep
 * each part that they have in common once. A world and its clones share the
 * parts, and a copy can outlive them. */
typedef struct NLFrozenParts NLFrozenParts;
typedef struct NLFrozenPart NLFrozenPart;
typedef struct {
    NLFrozenParts *parts;
    NLFrozenPart **items;
    size_t count, capacity;
} NLFrozenCopy;
typedef struct {
    const NLFrozenCopy *copy;
    size_t item, offset;
} NLFrozenReader;

enum {
    NL_FROZEN_PART = 4096 /* the usual size in bytes */
};

NLCheckStatus nl_frozen_parts_create(NLFrozenParts **);
NLCheckStatus nl_frozen_parts_share(NLFrozenParts *);
void nl_frozen_parts_release(NLFrozenParts *);

/* Begins an empty copy. nl_frozen_release ends it, also after a failure. */
NLCheckStatus nl_frozen_begin(NLFrozenCopy *, NLFrozenParts *);
/* An array is divided between its elements, so that a difference in one leaves
 * the parts of the others in common. */
NLCheckStatus nl_frozen_add(NLFrozenCopy *, const void *, size_t count,
                            size_t width);
void nl_frozen_release(NLFrozenCopy *);

/* Both take the next bytes, in the order in which they were added. */
bool nl_frozen_read(NLFrozenReader *, void *, size_t size);
bool nl_frozen_match(NLFrozenReader *, const void *, size_t size);
bool nl_frozen_at_end(const NLFrozenReader *);

#endif
