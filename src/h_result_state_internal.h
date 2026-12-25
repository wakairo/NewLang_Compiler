#ifndef NEWLANG_H_RESULT_STATE_INTERNAL_H
#define NEWLANG_H_RESULT_STATE_INTERNAL_H
#include "newlang/array4.h"
#include "source_internal.h"
#include "syntax_internal.h"

/* The existing custody result seal also freezes the CHECK-issued storage
 * consumed by a ptr IF. This is byte authentication, not another semantic
 * checker, world, graph, or authority issuer. Verify all array headers before
 * following their original pointed storage. No mutable string is strlen'd
 * during validation. Shared plan reference counts are deliberately excluded. */
typedef struct {
    unsigned char *bytes;
    size_t size, used;
    bool compare;
} HResultBytes;

static bool result_bytes(HResultBytes *s, const void *data, size_t size)
{
    if (size > SIZE_MAX - s->used)
        return false;
    if (s->bytes) {
        if (s->used > s->size || size > s->size - s->used || (size && !data))
            return false;
        if (size) {
            if (s->compare) {
                if (memcmp(s->bytes + s->used, data, size))
                    return false;
            } else {
                memcpy(s->bytes + s->used, data, size);
            }
        }
    }
    s->used += size;
    return true;
}

static bool result_array(HResultBytes *s, const void *data, size_t count,
                         size_t width)
{
    return (!count || width <= SIZE_MAX / count) &&
           result_bytes(s, data, count * width);
}

static bool result_string(HResultBytes *s, const char *text)
{
    size_t size = 0;
    if (s->compare) {
        if (s->used > s->size || sizeof(size) > s->size - s->used)
            return false;
        memcpy(&size, s->bytes + s->used, sizeof(size));
        s->used += sizeof(size);
        if ((size == 0) != (text == NULL))
            return false;
    } else {
        if (text)
            size = strlen(text) + 1;
        if (!result_bytes(s, &size, sizeof(size)))
            return false;
    }
    return result_bytes(s, text, size);
}

static bool result_source(HResultBytes *s, const NLSource *source)
{
    if (!result_bytes(s, &source, sizeof(source)))
        return false;
    if (!source)
        return true;
    const NLSourceView storage = nl_source_storage_view(source);
    /* Allocation base/extent precede all reads of source bytes. */
    return result_bytes(s, &storage, sizeof(storage)) &&
           result_array(s, storage.bytes, storage.length, 1);
}
static bool result_syntax(HResultBytes *s, const NLSyntaxTree *tree)
{
    if (!result_bytes(s, &tree, sizeof(tree)))
        return false;
    if (!tree)
        return true;
    if (!result_bytes(s, tree, sizeof(*tree)))
        return false;
    const NLSyntaxNode *n = tree->nodes;
    for (size_t i = 0; i < tree->node_count; ++i) {
        if (!n || !result_bytes(s, n, sizeof(*n)))
            return false;
        n = n->owned_next; /* preceding authenticated header owns this edge */
    }
    return n == NULL;
}

static bool result_world(HResultBytes *s, const NLSemanticContext *c)
{
    if (!c || !result_bytes(s, c, sizeof(*c)))
        return false;
#define ARRAY(member, count)                                                   \
    do {                                                                       \
        if (!result_array(s, c->member, c->count, sizeof(*c->member)))         \
            return false;                                                      \
    } while (0)
    /* Their bases/counts are authenticated by the context header above.
     * All pointed-element headers must match before the nested reads below. */
    ARRAY(types, type_count);
    ARRAY(bindings, binding_count);
    ARRAY(values, value_count);
    ARRAY(places, place_count);
    ARRAY(domains, domain_count);
    ARRAY(scopes, scope_count);
    ARRAY(functions, function_count);
    ARRAY(regions, region_count);
    ARRAY(occurrences, occurrence_count);
#undef ARRAY
    if (c->nominal_family) {
        const NLNominalFamily *family = c->nominal_family;
        const size_t start = offsetof(NLNominalFamily, name);
        if (!result_bytes(s, (const unsigned char *)family + start,
                          sizeof(*family) - start) ||
            !result_string(s, family->name) ||
            !result_string(s, family->formal))
            return false;
        for (size_t i = 0; i < NL_SEMANTIC_MAX_FIELDS; ++i)
            if (!result_string(s, family->fields[i].name))
                return false;
    }
    for (size_t i = 0; i < c->region_count; ++i)
        if (!result_array(s, c->regions[i].intervals, c->regions[i].count,
                          sizeof(*c->regions[i].intervals)))
            return false;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLTypeEntry *t = &c->types[i];
        if (!result_string(s, t->name))
            return false;
        for (size_t j = 0; j < NL_SEMANTIC_MAX_FIELDS; ++j)
            if (!result_string(s, t->field_names[j]))
                return false;
        for (size_t j = 0; j < NL_SEMANTIC_MAX_VARIANTS; ++j)
            if (!result_string(s, t->variant_names[j]))
                return false;
    }
    for (size_t i = 0; i < c->binding_count; ++i)
        if (!result_string(s, c->bindings[i].name))
            return false;
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *fn = &c->functions[i];
        if (!result_string(s, fn->name) ||
            (fn->parameters && !result_array(s, fn->parameters, fn->count,
                                             sizeof(*fn->parameters))))
            return false;
        if (fn->body) {
            const NLFunctionBody *body = fn->body;
            const size_t start = offsetof(NLFunctionBody, source);
            if (!result_bytes(s, (const unsigned char *)body + start,
                              sizeof(*body) - start))
                return false;
            if (!result_source(s, body->source) ||
                !result_syntax(s, body->syntax))
                return false;
            for (size_t j = 0; j < NL_SEMANTIC_MAX_PARAMETERS; ++j)
                if (!result_string(s, body->parameter_names[j]))
                    return false;
        }
    }
    return true;
}

/* A whole-value result also uses the existing owned producer worlds and
 * the actual exit, where present. Compare owner pointers before reading
 * their storage, just as for an allocation arm or the main world. */
static bool result_transport_state(HResultBytes *s, const NLCheckedFragment *f,
                                   const NLSemanticContext *c)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    const NLTypeId type =
        root ? (root->terminates ? root->returned.type : root->type) : 0;
    if (!f->producer_entry && !f->producer_return &&
        !nl_transport_target(c, type))
        return true;
    if (!result_bytes(s, &f->producer_entry, sizeof(f->producer_entry)) ||
        !result_bytes(s, &f->producer_return, sizeof(f->producer_return)) ||
        !result_bytes(s, &f->function_target, sizeof(f->function_target)) ||
        !result_bytes(s, &f->exits, sizeof(f->exits)))
        return false;
    if ((f->producer_entry && !result_world(s, f->producer_entry)) ||
        (f->producer_return && !result_world(s, f->producer_return)))
        return false;
    const size_t count = nl_control_exits_count(f->exits);
    if (!result_bytes(s, &count, sizeof(count)))
        return false;
    for (size_t i = 0; i < count; ++i) {
        const NLControlExitView *exit = nl_control_exit_view(f->exits, i);
        if (!exit || !result_bytes(s, exit, sizeof(*exit)))
            return false;
        const NLSemanticContext *world =
            nl_control_state_context((NLControlState *)exit->state);
        if (!result_bytes(s, &world, sizeof(world)) || !result_world(s, world))
            return false;
    }
    return true;
}

static bool result_state(HResultBytes *s, const NLCheckedFragment *f,
                         const NLSemanticContext *c)
{
#define PART(x)                                                                \
    do {                                                                       \
        if (!result_bytes(s, &(x), sizeof(x)))                                 \
            return false;                                                      \
    } while (0)
    PART(f->if_parent);
    PART(f->if_parent_node);
    PART(f->if_arm_index);
    PART(f->result_match_parent);
    PART(f->result_match_node);
    PART(f->result_match_arm_index);
    PART(f->result_match_payload);
    PART(f->result_match_variant);
    PART(f->grant_parent);
    PART(f->branch_value_prefix);
    PART(f->branch_fact_prefix);
    /* The Array read's retained pre-arm world and original capture belong
     * to this same body. Authenticate their storage before following it. */
    PART(f->array4_binding);
    PART(f->array4_issued);
    PART(f->array4_world);
    PART(f->array4_more);
    PART(f->array4_read);
    PART(f->array4_read_world);
#undef PART
    return result_source(s, f->source) && result_world(s, c) &&
           result_transport_state(s, f, c) &&
           (!f->array4_issued ||
            result_bytes(s, f->array4_issued, sizeof(*f->array4_issued))) &&
           (!f->array4_world || result_world(s, f->array4_world)) &&
           (!f->array4_read_world || result_world(s, f->array4_read_world));
}
#endif
