#include "frozen_copy_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct NLFrozenPart {
    NLFrozenPart *next;
    uint64_t hash;
    size_t owners, size;
    unsigned char bytes[];
};
struct NLFrozenParts {
    size_t owners;
    NLFrozenPart **buckets;
    size_t bucket_count, part_count;
};

NLCheckStatus nl_frozen_parts_create(NLFrozenParts **out)
{
    *out = calloc(1, sizeof(**out));
    if (!*out)
        return NL_CHECK_OUT_OF_MEMORY;
    (*out)->owners = 1;
    return NL_CHECK_OK;
}

NLCheckStatus nl_frozen_parts_share(NLFrozenParts *parts)
{
    if (parts->owners == SIZE_MAX)
        return NL_CHECK_RESOURCE_LIMIT;
    ++parts->owners;
    return NL_CHECK_OK;
}

/* Each part belongs to a copy, and each copy owns the parts. */
void nl_frozen_parts_release(NLFrozenParts *parts)
{
    if (!parts || --parts->owners)
        return;
    free(parts->buckets);
    free(parts);
}

static uint64_t hash_of(const unsigned char *bytes, size_t size)
{
    uint64_t hash = size;
    while (size) {
        uint64_t word = 0;
        const size_t taken = size < sizeof(word) ? size : sizeof(word);
        memcpy(&word, bytes, taken);
        hash = (hash ^ word) * UINT64_C(0x9e3779b97f4a7c15);
        hash ^= hash >> 29;
        bytes += taken;
        size -= taken;
    }
    return hash;
}

static NLFrozenPart **bucket_of(const NLFrozenParts *parts, uint64_t hash)
{
    return &parts->buckets[hash & (parts->bucket_count - 1)];
}

static bool grow(NLFrozenParts *parts)
{
    if (parts->part_count < parts->bucket_count)
        return true;
    const size_t count = parts->bucket_count ? 2 * parts->bucket_count : 64;
    NLFrozenPart **const buckets = calloc(count, sizeof(NLFrozenPart *));
    if (!buckets)
        return false;
    NLFrozenPart **const old = parts->buckets;
    const size_t old_count = parts->bucket_count;
    parts->buckets = buckets;
    parts->bucket_count = count;
    for (size_t i = 0; i < old_count; ++i)
        for (NLFrozenPart *part = old[i]; part;) {
            NLFrozenPart *const next = part->next;
            NLFrozenPart **const bucket = bucket_of(parts, part->hash);
            part->next = *bucket;
            *bucket = part;
            part = next;
        }
    free(old);
    return true;
}

static NLFrozenPart *part_of(NLFrozenParts *parts, const void *bytes,
                             size_t size)
{
    if (!grow(parts))
        return NULL;
    const uint64_t hash = hash_of(bytes, size);
    NLFrozenPart **const bucket = bucket_of(parts, hash);
    for (NLFrozenPart *part = *bucket; part; part = part->next)
        if (part->hash == hash && part->size == size &&
            !memcmp(part->bytes, bytes, size)) {
            ++part->owners;
            return part;
        }
    NLFrozenPart *const part =
        size > SIZE_MAX - sizeof(*part) ? NULL : malloc(sizeof(*part) + size);
    if (!part)
        return NULL;
    part->next = *bucket;
    part->hash = hash;
    part->owners = 1;
    part->size = size;
    memcpy(part->bytes, bytes, size);
    *bucket = part;
    ++parts->part_count;
    return part;
}

static void release_part(NLFrozenParts *parts, NLFrozenPart *part)
{
    if (--part->owners)
        return;
    NLFrozenPart **link = bucket_of(parts, part->hash);
    while (*link != part)
        link = &(*link)->next;
    *link = part->next;
    --parts->part_count;
    free(part);
}

NLCheckStatus nl_frozen_begin(NLFrozenCopy *copy, NLFrozenParts *parts)
{
    *copy = (NLFrozenCopy){0};
    const NLCheckStatus status = nl_frozen_parts_share(parts);
    if (status == NL_CHECK_OK)
        copy->parts = parts;
    return status;
}

NLCheckStatus nl_frozen_add(NLFrozenCopy *copy, const void *data, size_t count,
                            size_t width)
{
    if (!count || !width)
        return NL_CHECK_OK;
    if (count > SIZE_MAX / width)
        return NL_CHECK_RESOURCE_LIMIT;
    if (!data)
        return NL_CHECK_INTERNAL_ERROR;
    const size_t each = width < NL_FROZEN_PART ? NL_FROZEN_PART / width : 1;
    for (size_t done = 0; done < count;) {
        if (copy->count == copy->capacity) {
            const size_t capacity = copy->capacity ? 2 * copy->capacity : 16;
            NLFrozenPart **const items =
                realloc(copy->items, capacity * sizeof(NLFrozenPart *));
            if (!items)
                return NL_CHECK_OUT_OF_MEMORY;
            copy->items = items;
            copy->capacity = capacity;
        }
        const size_t taken = count - done < each ? count - done : each;
        NLFrozenPart *const part =
            part_of(copy->parts, (const unsigned char *)data + done * width,
                    taken * width);
        if (!part)
            return NL_CHECK_OUT_OF_MEMORY;
        copy->items[copy->count++] = part;
        done += taken;
    }
    return NL_CHECK_OK;
}

void nl_frozen_release(NLFrozenCopy *copy)
{
    for (size_t i = 0; i < copy->count; ++i)
        release_part(copy->parts, copy->items[i]);
    free(copy->items);
    nl_frozen_parts_release(copy->parts);
    *copy = (NLFrozenCopy){0};
}

/* The rest of the current part, at most `size` bytes of it. */
static const unsigned char *next_bytes(NLFrozenReader *reader, size_t size,
                                       size_t *taken)
{
    if (nl_frozen_at_end(reader))
        return NULL;
    const NLFrozenPart *const part = reader->copy->items[reader->item];
    const unsigned char *const bytes = part->bytes + reader->offset;
    const size_t rest = part->size - reader->offset;
    *taken = size < rest ? size : rest;
    reader->offset += *taken;
    if (reader->offset == part->size) {
        ++reader->item;
        reader->offset = 0;
    }
    return bytes;
}

bool nl_frozen_read(NLFrozenReader *reader, void *out, size_t size)
{
    for (unsigned char *to = out; size;) {
        size_t taken;
        const unsigned char *const bytes = next_bytes(reader, size, &taken);
        if (!bytes)
            return false;
        memcpy(to, bytes, taken);
        to += taken;
        size -= taken;
    }
    return true;
}

bool nl_frozen_match(NLFrozenReader *reader, const void *data, size_t size)
{
    if (size && !data)
        return false;
    for (const unsigned char *from = data; size;) {
        size_t taken;
        const unsigned char *const bytes = next_bytes(reader, size, &taken);
        if (!bytes || memcmp(bytes, from, taken))
            return false;
        from += taken;
        size -= taken;
    }
    return true;
}

bool nl_frozen_at_end(const NLFrozenReader *reader)
{
    return reader->item == reader->copy->count;
}
