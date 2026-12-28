#include "semantic_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The number of entries stands before the first one, so a reader can check a
 * count that it does not trust. */
typedef struct NLListBlock {
    struct NLListBlock *next;
    uint64_t hash;
    bool references; /* of NLReferenceFacts rather than of identities */
    bool draft;      /* still written, and never found by its content */
    size_t count;
} NLListBlock;

struct NLValueLists {
    size_t owners;
    NLListBlock **buckets, *drafts;
    size_t bucket_count, block_count;
};

/* Readers can look at the first entries of a list that has none. */
enum {
    LIST_PADDING = NL_SEMANTIC_MAX_FIELDS
};
static const struct {
    NLListBlock header;
    size_t ids[LIST_PADDING];
} no_ids = {.header = {.count = 0}};
static const struct {
    NLListBlock header;
    NLReferenceFacts references[1];
} no_references = {.header = {.references = true}};
_Static_assert(offsetof(__typeof__(no_ids), ids) == sizeof(NLListBlock) &&
                   offsetof(__typeof__(no_references), references) ==
                       sizeof(NLListBlock),
               "a list follows its header");

bool nl_list_holds(const void *list, size_t count)
{
    return !count || (list && ((const NLListBlock *)list - 1)->count == count);
}

size_t nl_sem_payload_count(const NLSemanticValueView *value)
{
    return value->payload_bounds
               ? ((const NLListBlock *)value->payload_bounds - 1)->count
               : 0;
}

NLValueId nl_sem_payload_bounds(const NLSemanticValueView *value,
                                size_t variant)
{
    return variant <= nl_sem_payload_count(value)
               ? value->payload_bounds[variant - 1]
               : 0;
}

NLCheckStatus nl_lists_create(NLSemanticContext *c)
{
    c->lists = calloc(1, sizeof(*c->lists));
    if (!c->lists)
        return NL_CHECK_OUT_OF_MEMORY;
    c->lists->owners = 1;
    return NL_CHECK_OK;
}

NLCheckStatus nl_lists_share(const NLSemanticContext *from,
                             NLSemanticContext *to)
{
    if (from->lists->owners == SIZE_MAX)
        return NL_CHECK_RESOURCE_LIMIT;
    ++from->lists->owners;
    to->lists = from->lists;
    return NL_CHECK_OK;
}

static void free_blocks(NLListBlock *block)
{
    while (block) {
        NLListBlock *const next = block->next;
        free(block);
        block = next;
    }
}

void nl_lists_release(NLSemanticContext *c)
{
    NLValueLists *const lists = c->lists;
    c->lists = NULL;
    if (!lists || --lists->owners)
        return;
    free_blocks(lists->drafts);
    for (size_t i = 0; i < lists->bucket_count; ++i)
        free_blocks(lists->buckets[i]);
    free(lists->buckets);
    free(lists);
}

static uint64_t mix(uint64_t hash, uint64_t word)
{
    hash = (hash ^ word) * UINT64_C(0x9e3779b97f4a7c15);
    return hash ^ (hash >> 29);
}

static uint64_t reference_hash(uint64_t hash, NLReferenceFacts r)
{
    hash = mix(mix(mix(hash, r.place), r.incarnation), r.scope);
    hash = mix(hash, (uint64_t)r.provenance * 4 + r.readable * 2 + r.writable);
    return mix(mix(hash, r.occurrence_dependency), r.assumed);
}

static bool grow(NLValueLists *lists)
{
    if (lists->block_count < lists->bucket_count)
        return true;
    const size_t count = lists->bucket_count ? lists->bucket_count * 2 : 64;
    NLListBlock **const buckets = calloc(count, sizeof(NLListBlock *));
    if (!buckets)
        return false;
    for (size_t i = 0; i < lists->bucket_count; ++i)
        for (NLListBlock *block = lists->buckets[i]; block;) {
            NLListBlock *const next = block->next;
            NLListBlock **const slot = &buckets[block->hash & (count - 1)];
            block->next = *slot;
            *slot = block;
            block = next;
        }
    free(lists->buckets);
    lists->buckets = buckets;
    lists->bucket_count = count;
    return true;
}

static NLListBlock *block_of(size_t stored, size_t size, size_t count)
{
    if (stored > (SIZE_MAX - sizeof(NLListBlock)) / size)
        return NULL;
    NLListBlock *const block = calloc(1, sizeof(NLListBlock) + stored * size);
    if (block)
        block->count = count;
    return block;
}

static NLListBlock *new_block(NLValueLists *lists, uint64_t hash, size_t count,
                              size_t stored, size_t size, bool references)
{
    NLListBlock *const block =
        grow(lists) ? block_of(stored, size, count) : NULL;
    if (!block)
        return NULL;
    block->hash = hash;
    block->references = references;
    NLListBlock **const slot =
        &lists->buckets[hash & (lists->bucket_count - 1)];
    block->next = *slot;
    *slot = block;
    ++lists->block_count;
    return block;
}

static NLListBlock *first_block(const NLValueLists *lists, uint64_t hash)
{
    return lists->bucket_count
               ? lists->buckets[hash & (lists->bucket_count - 1)]
               : NULL;
}

NLCheckStatus nl_list_ids(NLSemanticContext *c, const size_t *ids, size_t count,
                          const size_t **out)
{
    if (!count) {
        *out = no_ids.ids;
        return NL_CHECK_OK;
    }
    uint64_t hash = count;
    for (size_t i = 0; i < count; ++i)
        hash = mix(hash, ids[i]);
    NLListBlock *block = first_block(c->lists, hash);
    while (block &&
           (block->hash != hash || block->references || block->count != count ||
            memcmp((block + 1), ids, count * sizeof(*ids)) != 0))
        block = block->next;
    if (!block) {
        block = new_block(c->lists, hash, count,
                          count < LIST_PADDING ? LIST_PADDING : count,
                          sizeof(*ids), false);
        if (!block)
            return NL_CHECK_OUT_OF_MEMORY;
        memcpy((block + 1), ids, count * sizeof(*ids));
    }
    *out = (const size_t *)(block + 1);
    return NL_CHECK_OK;
}

NLCheckStatus nl_list_references(NLSemanticContext *c,
                                 const NLReferenceFacts *references,
                                 size_t count, const NLReferenceFacts **out)
{
    if (!count) {
        *out = no_references.references;
        return NL_CHECK_OK;
    }
    uint64_t hash = mix(count, 1);
    for (size_t i = 0; i < count; ++i)
        hash = reference_hash(hash, references[i]);
    NLListBlock *block = first_block(c->lists, hash);
    for (; block; block = block->next) {
        if (block->hash != hash || !block->references || block->count != count)
            continue;
        const NLReferenceFacts *const known =
            (const NLReferenceFacts *)(block + 1);
        size_t same = 0;
        while (same < count && nl_same_reference(known[same], references[same]))
            ++same;
        if (same == count)
            break;
    }
    if (!block) {
        block =
            new_block(c->lists, hash, count, count, sizeof(*references), true);
        if (!block)
            return NL_CHECK_OUT_OF_MEMORY;
        memcpy((block + 1), references, count * sizeof(*references));
    }
    *out = (const NLReferenceFacts *)(block + 1);
    return NL_CHECK_OK;
}

size_t *nl_list_draft_ids(NLSemanticContext *c, size_t count)
{
    NLListBlock *const block = block_of(
        count < LIST_PADDING ? LIST_PADDING : count, sizeof(size_t), count);
    if (!block)
        return NULL;
    block->draft = true;
    block->next = c->lists->drafts;
    c->lists->drafts = block;
    return (size_t *)(block + 1);
}

NLReferenceFacts *nl_list_draft_references(NLSemanticContext *c, size_t count)
{
    NLListBlock *const block =
        block_of(count ? count : 1, sizeof(NLReferenceFacts), count);
    if (!block)
        return NULL;
    block->references = block->draft = true;
    block->next = c->lists->drafts;
    c->lists->drafts = block;
    return (NLReferenceFacts *)(block + 1);
}

NLReferenceFacts *nl_list_room(NLSemanticContext *c,
                               const NLReferenceFacts *references, size_t count)
{
    const NLListBlock *const block =
        references ? (const NLListBlock *)references - 1 : NULL;
    if (block && block->draft && count < block->count)
        return (NLReferenceFacts *)references;
    NLReferenceFacts *const larger =
        nl_list_draft_references(c, count < 8 ? 16 : count * 2);
    if (larger && count)
        memcpy(larger, references, count * sizeof(*references));
    return larger;
}
