/* SPECULATIVE PR533: concrete structural builtins, no user nominal/generic
 * machinery and no value/place/owner issuance in the type registry. */
#include "array4_source_internal.h"
#include "checked_c_target.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "semantic_internal.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Private view of the ordinary checked direct loan and Replace operands. */
const NLCheckedField *
nl_array4_update_change(const NLCheckedFragment *, const NLSemanticContext *,
                        NLCheckedNodeId, NLSymbolId payload,
                        NLSymbolId destination, const NLArray4UpdateSource *);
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

NLCheckStatus nl_array4_registry(NLSemanticContext *c, NLTypeId *out)
{
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    NLTypeId target = 0;
    const NLCheckStatus status = nl_ordinary_option_registry(c, u8, &target);
    return status == NL_CHECK_OK ? nl_fixed_array_registry(c, target, 4, out)
                                 : status;
}
bool nl_array4_type(const NLSemanticContext *c, NLTypeId id)
{
    if (!c || !id || id > c->type_count)
        return false;
    const NLTypeEntry *t = &c->types[id - 1];
    if (t->view.kind != NL_TYPE_ARRAY || t->view.element_count != 4 ||
        t->view.field_count != 4 || !t->view.target ||
        t->view.target > c->type_count)
        return false;
    const NLTypeEntry *o = &c->types[t->view.target - 1];
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    if (t->name || t->incomplete || t->recursive_header ||
        t->view.variant_count || o->name || o->view.kind != NL_TYPE_SUM ||
        o->option_target != u8 || o->view.variant_count != 2 ||
        o->variant_types[0] || o->variant_types[1] != u8 ||
        !o->variant_names[0] || !o->variant_names[1] ||
        strcmp(o->variant_names[0], "None") ||
        strcmp(o->variant_names[1], "Some") ||
        o->view.is_copy != c->types[u8 - 1].view.is_copy ||
        o->view.is_discardable != c->types[u8 - 1].view.is_discardable ||
        t->view.is_copy != o->view.is_copy ||
        t->view.is_discardable != o->view.is_discardable)
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (t->field_types[i] != t->view.target)
            return false;
    return true;
}

#include "newlang/array4.h"
#include "newlang/lexer.h"
static bool describe(const NLCheckedFragment *, NLCheckedNodeId,
                     const NLSemanticContext *, NLArray4Construction *);

size_t nl_checked_array4_count(const NLCheckedFragment *f)
{
    if (!f || !f->array4_world || !f->array4_binding || !f->array4_issued ||
        f->array4_binding != f->array4_issued->binding)
        return 0;
    size_t count = 1;
    for (const NLArray4Capture *p = f->array4_more; p; p = p->next) {
        if (count >= NL_SEMANTIC_MAX_ENTRIES || !p->world || !p->binding ||
            !p->issued || p->issued->binding != p->binding)
            return 0;
        ++count;
    }
    return count;
}

/* Selection is always qualified by the owning actual source fragment and
 * construction ordinal. It never looks up a guessed root in a host world. */
static const NLArray4Construction *record_at(const NLCheckedFragment *f,
                                             size_t index,
                                             const NLSemanticContext **world)
{
    if (!index) {
        *world = f->array4_world;
        return f->array4_issued;
    }
    const NLArray4Capture *p = f->array4_more;
    for (size_t i = 1; p && i < index; ++i)
        p = p->next;
    if (!p)
        return NULL;
    *world = p->world;
    return p->issued;
}

NLCheckStatus nl_array4_capture(NLCheckedFragment *f, NLCheckedNodeId binding,
                                const NLSemanticContext *c)
{
    const size_t count = nl_checked_array4_count(f);
    if ((!count && (f->array4_world || f->array4_binding || f->array4_issued ||
                    f->array4_more)) ||
        count >= NL_SEMANTIC_MAX_ENTRIES)
        return count ? NL_CHECK_RESOURCE_LIMIT : NL_CHECK_INTERNAL_ERROR;
    NLSemanticContext *snapshot = NULL;
    NLCheckStatus status = nl_sem_clone(c, &snapshot);
    if (status != NL_CHECK_OK)
        return status;
    NLArray4Construction description;
    if (!describe(f, binding, snapshot, &description)) {
        nl_semantic_destroy(snapshot);
        return NL_CHECK_INTERNAL_ERROR;
    }
    NLArray4Construction *issued = malloc(sizeof(*issued));
    if (!issued) {
        nl_semantic_destroy(snapshot);
        return NL_CHECK_OUT_OF_MEMORY;
    }
    *issued = description;
    if (!count) {
        f->array4_world = snapshot;
        f->array4_binding = binding;
        f->array4_issued = issued;
    } else {
        NLArray4Capture *event = malloc(sizeof(*event));
        if (!event) {
            free(issued);
            nl_semantic_destroy(snapshot);
            return NL_CHECK_OUT_OF_MEMORY;
        }
        *event = (NLArray4Capture){snapshot, binding, issued, NULL};
        NLArray4Capture **last = &f->array4_more;
        while (*last)
            last = &(*last)->next;
        *last = event;
    }
    return NL_CHECK_OK;
}
static bool token_is(const NLSource *s, NLToken t, const char *word)
{
    NLSourceView bytes;
    return nl_source_view(s, t.span, &bytes) && bytes.length == strlen(word) &&
           memcmp(bytes.bytes, word, bytes.length) == 0;
}

static bool take_token(const NLSource *s, NLLexer *lexer, NLToken *token,
                       const char *word)
{
    return token_is(s, *token, word) &&
           nl_lexer_next(lexer, token) == NL_LEX_TOKEN;
}

static bool decimal_literal(const NLSource *, NLSourceSpan, size_t, size_t);

/* Read actual source tokens, including source-order positions for each
 * constructor. Comments are handled by the existing source lexer, not by
 * deleting arbitrary source bytes. This never grants semantic rights. */
static bool source_vector(const NLCheckedFragment *f,
                          const NLCheckedNodeView *a,
                          const NLCheckedNodeView *elements[4])
{
    static const char *prefix[] = {"Array", "<", "Option", "<", "u8",
                                   ">",     ",", "4",      ">", "{"};
    static const char *option[] = {"Option", "<", "u8", ">", ":", ":"};
    NLLexer lexer;
    if (!nl_lexer_init_source(&lexer, nl_checked_source(f)))
        return false;
    NLToken t;
    NLLexResult status;
    do {
        status = nl_lexer_next(&lexer, &t);
    } while (status == NL_LEX_TOKEN && t.span.start_byte < a->span.start_byte);
    if (status != NL_LEX_TOKEN || t.span.start_byte != a->span.start_byte)
        return false;
    for (size_t i = 0; i < sizeof(prefix) / sizeof(prefix[0]); ++i)
        if (!take_token(f->source, &lexer, &t, prefix[i]))
            return false;
    for (size_t i = 0; i < 4; ++i) {
        if (t.span.start_byte != elements[i]->span.start_byte)
            return false;
        for (size_t j = 0; j < sizeof(option) / sizeof(option[0]); ++j)
            if (!take_token(f->source, &lexer, &t, option[j]))
                return false;
        const char *end = "None";
        if (elements[i]->variant == 2) {
            const NLCheckedNodeView *payload =
                nl_checked_node_view(f, elements[i]->initializer);
            if (!payload || !take_token(f->source, &lexer, &t, "Some") ||
                !take_token(f->source, &lexer, &t, "(") ||
                t.span.start_byte != payload->span.start_byte ||
                !take_token(f->source, &lexer, &t, "u8") ||
                !take_token(f->source, &lexer, &t, "(") ||
                t.kind != NL_TOKEN_DIGITS ||
                !decimal_literal(f->source, t.span, UINT8_MAX,
                                 payload->scalar_result.value) ||
                nl_lexer_next(&lexer, &t) != NL_LEX_TOKEN ||
                t.span.end_byte != payload->span.end_byte ||
                !take_token(f->source, &lexer, &t, ")"))
                return false;
            end = ")";
        }
        if (t.span.end_byte != elements[i]->span.end_byte ||
            !take_token(f->source, &lexer, &t, end))
            return false;
        if ((i < 3 || token_is(f->source, t, ",")) &&
            !take_token(f->source, &lexer, &t, ","))
            return false;
    }
    return token_is(f->source, t, "}") && t.span.end_byte == a->span.end_byte;
}

static bool describe(const NLCheckedFragment *f, NLCheckedNodeId binding,
                     const NLSemanticContext *c, NLArray4Construction *out)
{
    if (!f || !out || !c || !binding)
        return false;
    const NLCheckedNodeView *b = nl_checked_node_view(f, binding);
    if (!b || b->kind != NL_CHECKED_BINDING)
        return false;
    const NLCheckedNodeView *a = nl_checked_node_view(f, b->initializer);
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(f, b->first_argument);
    if (!a || !receiver || b->symbol == 0 || b->symbol > c->binding_count)
        return false;
    const NLPlaceId root = c->bindings[b->symbol - 1].view.place;
    if (!root || root > c->place_count)
        return false;
    const NLSemanticPlaceView p = c->places[root - 1];
    if (!p.type || p.type > c->type_count || p.fixed_field_count != 4)
        return false;
    NLArray4Construction v = {.origin = f,
                              .binding = binding,
                              .constructor = b->initializer,
                              .receiver = b->first_argument,
                              .symbol = b->symbol,
                              .array_type = p.type,
                              .element_type = c->types[p.type - 1].view.target,
                              .root = root,
                              .incarnation = p.incarnation,
                              .fact = p.current_fact,
                              .value = p.current_value};
    NLCheckedNodeId id = a->first_argument;
    for (size_t i = 0; i < 4; ++i) {
        const NLPlaceId child = p.fixed_fields[i];
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        if (!child || child > c->place_count || !n)
            return false;
        const NLSemanticPlaceView e = c->places[child - 1];
        v.elements[i] = (NLArray4Element){
            i, id, child, e.incarnation, e.current_fact, e.current_value};
        id = n->next_argument;
    }
    *out = v;
    return true;
}

bool nl_checked_array4_view_at(const NLCheckedFragment *f, size_t index,
                               NLArray4Construction *out)
{
    if (!out || index >= nl_checked_array4_count(f))
        return false;
    const NLSemanticContext *world;
    const NLArray4Construction *v = record_at(f, index, &world);
    if (!v || !world)
        return false;
    *out = *v;
    return true;
}

const NLSemanticContext *nl_checked_array4_world_at(const NLCheckedFragment *f,
                                                    size_t index)
{
    if (index >= nl_checked_array4_count(f))
        return NULL;
    const NLSemanticContext *world = NULL;
    (void)record_at(f, index, &world);
    return world;
}

bool nl_checked_array4_view(const NLCheckedFragment *f,
                            NLArray4Construction *out)
{
    return nl_checked_array4_count(f) == 1 &&
           nl_checked_array4_view_at(f, 0, out);
}
const NLSemanticContext *nl_checked_array4_world(const NLCheckedFragment *f)
{
    return nl_checked_array4_count(f) == 1 ? nl_checked_array4_world_at(f, 0)
                                           : NULL;
}
static bool same_span(NLSourceSpan a, NLSourceSpan b)
{
    return a.start_byte == b.start_byte && a.end_byte == b.end_byte;
}

static bool unit_entry_tail(const NLCheckedFragment *f, NLCheckedNodeId id,
                            const NLSyntaxView *source)
{
    if (!source)
        return id == 0;
    const NLCheckedNodeView *tail = nl_checked_node_view(f, id);
    return tail && tail->kind == NL_CHECKED_UNIT && tail->type == 1 &&
           !tail->result_count && !tail->terminates &&
           source->kind == NL_SYNTAX_EXPR_NAME &&
           same_span(tail->span, source->span) &&
           token_is(f->source, (NLToken){.span = source->data.name}, "unit");
}

typedef struct {
    NLSymbolId original;
    size_t index;
    bool match;
    size_t none_value;
    struct {
        NLSymbolId destination, copies[2];
        NLTypeId nominal;
        size_t initial[2], field, indices[2];
        bool destination_first;
    } update;
} Array4Operand;

static bool read_graph(const NLCheckedFragment *, size_t, size_t,
                       NLCheckedNodeId, const NLSyntaxNode *, Array4Operand *);
static bool update_graph(const NLCheckedFragment *, const NLCheckedNodeView *,
                         const NLArray4UpdateSource *, Array4Operand *);

/* Authenticate the COMPLETE closed source/checked body, not a selected subset
 * or coincident numeric IDs. Retained immutable AST belongs to the registered
 * body, independently of the destroyed input unit AST/source. */
static bool body_graph(const NLCheckedFragment *f, size_t count,
                       Array4Operand *operand)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    const NLSyntaxView *syntax =
        f->body_owner && f->body_owner->syntax
            ? nl_syntax_node_view(nl_syntax_tree_root(f->body_owner->syntax))
            : NULL;
    const bool read = f->array4_read != 0;
    NLArray4UpdateSource update;
    if (read &&
        nl_array4_update_body(f->source, syntax,
                              NL_ARRAY4_UPDATE_REQUIRE_COVERAGE, &update)) {
        const NLSyntaxView *tail = nl_syntax_node_view(syntax->data.block.tail);
        return count == 1 && root && unit_entry_tail(f, root->tail, tail) &&
               update_graph(f, root, &update, operand);
    }
    if (read != (f->array4_read_world != NULL) || (read && count > 2) ||
        !count || count > (NL_SEMANTIC_MAX_ENTRIES - 2) / 7 || !root ||
        !syntax || syntax->kind != NL_SYNTAX_BLOCK ||
        root->kind != NL_CHECKED_BLOCK || root->terminates || root->type != 1 ||
        root->result_count || root->item_count != count + read ||
        syntax->data.block.item_count != count + read ||
        !same_span(root->span, syntax->span) ||
        nl_control_exits_count(nl_checked_control_exits(f)))
        return false;
    const NLSyntaxView *tail = nl_syntax_node_view(syntax->data.block.tail);
    if (!tail || !unit_entry_tail(f, root->tail, tail))
        return false;
    NLCheckedNodeId next = root->first_item;
    const NLSyntaxNode *item = syntax->data.block.items;
    size_t payload_nodes = 0;
    for (size_t i = 0; i < count; ++i) {
        const NLSemanticContext *world;
        const NLArray4Construction *p = record_at(f, i, &world);
        const NLSyntaxView *s = nl_syntax_node_view(item);
        if (!p || !s || s->kind != NL_SYNTAX_BINDING || p->binding != next)
            return false;
        const NLSyntaxView *a =
            nl_syntax_node_view(s->data.binding.initializer);
        const NLCheckedNodeView *b = nl_checked_node_view(f, next),
                                *r = nl_checked_node_view(f, p->receiver),
                                *constructor =
                                    nl_checked_node_view(f, p->constructor);
        if (!a || a->kind != NL_SYNTAX_ARRAY4_CONSTRUCTOR ||
            a->data.array4.count != 4 || !b || !r || !constructor ||
            b->terminates || b->result_count || !same_span(b->span, s->span) ||
            !same_span(b->name, s->data.binding.name) ||
            !same_span(r->span, s->data.binding.name) ||
            !same_span(constructor->span, a->span))
            return false;
        const NLSyntaxNode *element = a->data.array4.elements;
        for (size_t e = 0; e < 4; ++e) {
            const NLSyntaxView *se = nl_syntax_node_view(element);
            const NLCheckedNodeView *ce =
                nl_checked_node_view(f, p->elements[e].initializer);
            if (!se || !ce || se->kind != NL_SYNTAX_SUM_CONSTRUCTOR ||
                !same_span(ce->span, se->span))
                return false;
            if (ce->variant == 2) {
                const NLSyntaxView *payload =
                    nl_syntax_node_view(se->data.constructor.arguments);
                const NLCheckedNodeView *literal =
                    nl_checked_node_view(f, ce->initializer);
                if (!payload || payload->kind != NL_SYNTAX_U8_LITERAL ||
                    !literal || !same_span(payload->span, literal->span))
                    return false;
                ++payload_nodes;
            }
            element = nl_syntax_next_argument(element);
        }
        if (element)
            return false;
        next = b->next_item;
        item = nl_syntax_next_argument(item);
    }
    const size_t construction_nodes = 7 * count + 2 + payload_nodes;
    return read ? read_graph(f, count, construction_nodes, next, item, operand)
                : next == 0 && item == NULL && !f->arm_count &&
                      nl_checked_node_count(f) == construction_nodes;
}

static bool same_record(const NLArray4Construction *v,
                        const NLArray4Construction *issued)
{
    if (v->origin != issued->origin || v->binding != issued->binding ||
        v->constructor != issued->constructor ||
        v->receiver != issued->receiver || v->symbol != issued->symbol ||
        v->array_type != issued->array_type ||
        v->element_type != issued->element_type || v->root != issued->root ||
        v->incarnation != issued->incarnation || v->fact != issued->fact ||
        v->value != issued->value)
        return false;
    for (size_t i = 0; i < 4; ++i) {
        const NLArray4Element a = v->elements[i], b = issued->elements[i];
        if (a.index != b.index || a.initializer != b.initializer ||
            a.place != b.place || a.incarnation != b.incarnation ||
            a.fact != b.fact || a.value != b.value)
            return false;
    }
    return true;
}
static bool plain_package(NLSemanticValueView v)
{
    return v.dependencies == NL_DEPENDENCY_FREE && !v.value_dependency_count &&
           !v.domain && !v.slot_place && !v.allocation_region &&
           !v.occupancy.region && !v.occupancy.start && !v.occupancy.length &&
           !v.reference_count && !v.reference.place &&
           !v.reference.incarnation && !v.reference.scope &&
           v.reference.provenance == NL_PROVENANCE_UNKNOWN &&
           !v.reference.readable && !v.reference.writable &&
           !v.reference.occurrence_dependency && !v.scalar_known &&
           !v.scalar_value && !v.sum_owner;
}

static bool scalar_payload(NLSemanticValueView value, NLTypeId u8,
                           NLValueId sum)
{
    if (value.type != u8 || !value.scalar_known ||
        value.scalar_value > UINT8_MAX || value.aggregate_owner ||
        value.field_count || value.variant || value.sum_payload ||
        value.sum_owner != sum)
        return false;
    value.scalar_known = false;
    value.scalar_value = 0;
    value.sum_owner = 0;
    return plain_package(value);
}

static bool placed_payload(const NLCheckedFragment *f,
                           const NLSemanticContext *world,
                           const NLCheckedNodeView *constructor,
                           NLArray4Element element)
{
    const NLSemanticContext *final = nl_checked_context(f);
    const NLOccurrenceId id =
        world->places[element.place - 1].payload_occurrence;
    if (!id || id > world->occurrence_count || id > final->occurrence_count)
        return false;
    const NLSemanticOccurrenceView occurrence = world->occurrences[id - 1];
    const NLSemanticOccurrenceView later = final->occurrences[id - 1];
    if (!occurrence.live || occurrence.root != element.place ||
        occurrence.variant != 2 || !occurrence.payload_place ||
        occurrence.payload_place > world->place_count || later.live ||
        later.root != occurrence.root ||
        later.payload_place != occurrence.payload_place ||
        later.variant != occurrence.variant)
        return false;
    const NLPlaceId place = occurrence.payload_place;
    const NLSemanticPlaceView child = world->places[place - 1];
    const NLSemanticPlaceView ended = final->places[place - 1];
    const NLTypeId u8 = nl_semantic_core_type(world, NL_TYPE_U8);
    const NLValueId payload = world->values[element.value - 1].sum_payload;
    if (!u8 || !payload || payload > world->value_count || !child.live ||
        child.type != u8 || child.independent_root || child.implicit_local ||
        child.parent_sum != element.place || child.parent_aggregate ||
        child.governing_domain || child.placement.region ||
        child.placement.start || child.placement.length ||
        child.fixed_field_count || child.payload_occurrence ||
        !child.incarnation || !child.current_fact ||
        child.current_value != payload || ended.live || ended.type != u8 ||
        ended.parent_sum != element.place ||
        ended.incarnation != child.incarnation ||
        final->values[payload - 1].carrier != NL_CARRIER_ENDED)
        return false;
    const NLSemanticValueView value = world->values[payload - 1];
    const NLCheckedNodeView *literal =
        nl_checked_node_view(f, constructor->initializer);
    return value.carrier == NL_CARRIER_PLACE && value.owner_place == place &&
           scalar_payload(value, u8, element.value) && literal &&
           literal->kind == NL_CHECKED_U8_LITERAL && !literal->terminates &&
           literal->type == u8 && literal->result_count == 1 &&
           literal->results[0].type == u8 &&
           literal->results[0].value == payload && literal->has_scalar_result &&
           literal->scalar_result.known && literal->scalar_result.type == u8 &&
           literal->scalar_result.value == value.scalar_value;
}

static bool event_valid(const NLCheckedFragment *f,
                        const NLArray4Construction *v,
                        const NLSemanticContext *c, bool in_loan)
{
    const NLSemanticContext *final = nl_checked_context(f);
    if (v->origin != f || !v->incarnation || !v->fact || !final || !c ||
        !final->functions || !c->functions ||
        final->place_count < c->place_count ||
        final->value_count < c->value_count ||
        final->binding_count < c->binding_count)
        return false;
    bool registered = false;
    for (size_t i = 0; i < final->function_count && i < c->function_count;
         ++i) {
        const NLFunctionEntry a = final->functions[i], b = c->functions[i];
        if (a.body == f->body_owner && b.body == f->body_owner &&
            a.kind == NL_CHECKED_REGISTERED_CALL && b.kind == a.kind &&
            a.result == 1 && b.result == 1 && a.count == 0 && b.count == 0 &&
            !a.caller_effects && !a.hidden_dependencies)
            registered = true;
    }
    if (!registered)
        return false;
    const NLCheckedNodeView *b = nl_checked_node_view(f, v->binding),
                            *a = nl_checked_node_view(f, v->constructor),
                            *r = nl_checked_node_view(f, v->receiver);
    if (!b || !a || !r || b->kind != NL_CHECKED_BINDING || b->type != 1 ||
        b->argument_count != 1 || b->initializer != v->constructor ||
        b->first_argument != v->receiver || b->symbol != v->symbol ||
        a->kind != NL_CHECKED_ARRAY4_CONSTRUCTOR || a->argument_count != 4 ||
        a->result_count != 1 || a->terminates || a->type != v->array_type ||
        a->results[0].type != v->array_type ||
        a->results[0].value != v->value || r->kind != NL_CHECKED_RECEIVER ||
        r->symbol != v->symbol || r->type != v->array_type ||
        r->value_use != NL_VALUE_RECEIVED || r->next_argument ||
        !nl_array4_type(c, v->array_type) ||
        !nl_array4_type(final, v->array_type) ||
        c->types[v->array_type - 1].view.target != v->element_type ||
        final->types[v->array_type - 1].view.target != v->element_type ||
        !c->types[v->array_type - 1].view.is_copy ||
        !c->types[v->array_type - 1].view.is_discardable || v->symbol == 0 ||
        v->symbol > c->binding_count || !v->root || v->root > c->place_count ||
        !v->value || v->value > c->value_count)
        return false;
    const NLSemanticBindingView binding = c->bindings[v->symbol - 1].view;
    const NLSemanticPlaceView root = c->places[v->root - 1];
    const NLSemanticValueView value = c->values[v->value - 1];
    if (binding.place != v->root || binding.value != v->value ||
        binding.type != v->array_type || binding.availability != NL_AVAILABLE ||
        !root.live || !root.implicit_local || !root.independent_root ||
        root.parent_sum || root.parent_aggregate ||
        root.type != v->array_type || root.incarnation != v->incarnation ||
        root.current_fact != v->fact || root.current_value != v->value ||
        root.fixed_field_count != 4 || root.governing_domain ||
        root.placement.region || root.placement.start ||
        root.placement.length || value.type != v->array_type ||
        value.field_count != 4 || value.carrier != NL_CARRIER_PLACE ||
        value.owner_place != v->root || value.aggregate_owner || value.domain ||
        value.allocation_region || value.dependencies != NL_DEPENDENCY_FREE ||
        value.value_dependency_count || !plain_package(value) ||
        value.variant || value.sum_payload || root.payload_occurrence ||
        c->region_count || c->domain_count || (!in_loan && c->scope_count) ||
        final->place_count < c->place_count ||
        final->places[v->root - 1].incarnation != root.incarnation ||
        final->places[v->root - 1].live ||
        final->places[v->root - 1].type != v->array_type ||
        final->bindings[v->symbol - 1].view.place != v->root ||
        final->bindings[v->symbol - 1].view.availability != NL_CONSUMED)
        return false;
    const NLCheckedNodeView *elements[4];
    NLCheckedNodeId next = a->first_argument;
    bool has_some = false;
    for (size_t i = 0; i < 4; ++i) {
        const NLArray4Element e = v->elements[i];
        const NLCheckedNodeView *n = nl_checked_node_view(f, e.initializer);
        if (!n || e.index != i || e.initializer != next ||
            e.place != root.fixed_fields[i] || !e.place ||
            e.place > c->place_count || !e.value || e.value > c->value_count ||
            n->kind != NL_CHECKED_SUM_CONSTRUCTOR ||
            n->type != v->element_type ||
            (n->variant != 1 && n->variant != 2) || n->argument_count ||
            n->result_count != 1 || n->results[0].type != v->element_type ||
            n->results[0].value != e.value || n->terminates)
            return false;
        const NLSemanticPlaceView p = c->places[e.place - 1];
        const NLSemanticValueView x = c->values[e.value - 1];
        if (!p.live || p.independent_root || p.type != v->element_type ||
            p.parent_aggregate != v->root ||
            p.parent_incarnation != v->incarnation ||
            p.parent_field_index != i || p.incarnation != e.incarnation ||
            p.current_fact != e.fact || p.current_value != e.value ||
            p.parent_sum || p.governing_domain || x.type != v->element_type ||
            x.variant != n->variant || x.carrier != NL_CARRIER_AGGREGATE ||
            x.aggregate_owner != v->value || x.owner_place ||
            value.fields[i] != e.value || x.domain || x.allocation_region ||
            x.dependencies != NL_DEPENDENCY_FREE || x.value_dependency_count ||
            !plain_package(x) || x.field_count || p.fixed_field_count ||
            !e.fact || !e.incarnation || p.implicit_local ||
            p.placement.region || p.placement.start || p.placement.length ||
            final->places[e.place - 1].live ||
            final->places[e.place - 1].type != v->element_type ||
            final->places[e.place - 1].parent_aggregate != v->root ||
            final->places[e.place - 1].parent_incarnation != v->incarnation ||
            final->places[e.place - 1].incarnation != e.incarnation)
            return false;
        if (x.variant == 2) {
            if (has_some || !placed_payload(f, c, n, e))
                return false;
            has_some = true;
        } else if (n->initializer || p.payload_occurrence || x.sum_payload) {
            return false;
        }
        for (size_t j = 0; j < i; ++j)
            if (v->elements[j].place == e.place ||
                v->elements[j].value == e.value ||
                v->elements[j].initializer == e.initializer)
                return false;
        elements[i] = n;
        next = n->next_argument;
    }
    return next == 0 && source_vector(f, a, elements);
}

static bool matches(const NLCheckedNodeView *node, NLCheckedKind kind,
                    const NLSyntaxView *syntax)
{
    return node && syntax && node->kind == kind &&
           same_span(node->span, syntax->span);
}

static bool normal_unit(const NLCheckedNodeView *node)
{
    return node->type == 1 && !node->terminates && !node->result_count;
}

static const NLSemanticValueView *result_value(const NLSemanticContext *world,
                                               const NLCheckedNodeView *node)
{
    const NLValueId id = node->results[0].value;
    if (node->result_count != 1 || !id || id > world->value_count ||
        node->results[0].type != node->type ||
        world->values[id - 1].type != node->type)
        return NULL;
    return &world->values[id - 1];
}

static bool decimal_literal(const NLSource *source, NLSourceSpan span,
                            size_t limit, size_t expected)
{
    NLSourceView digits;
    if (expected > limit || !nl_source_view(source, span, &digits) ||
        !digits.length)
        return false;
    size_t value = 0;
    for (size_t i = 0; i < digits.length; ++i) {
        const unsigned char digit = digits.bytes[i];
        if (digit < '0' || digit > '9')
            return false;
        const size_t number = digit - '0';
        if (number > limit || value > (limit - number) / 10)
            return false;
        value = value * 10 + number;
    }
    return value == expected;
}

static bool read_ref_facts(NLReferenceFacts ref, NLPlaceId place,
                           NLIncarnationId incarnation, NLScopeId scope)
{
    return ref.place == place && ref.incarnation == incarnation &&
           ref.scope == scope && ref.provenance == NL_PROVENANCE_VALID &&
           ref.readable && !ref.writable && !ref.occurrence_dependency;
}

static bool read_ref(const NLSemanticContext *world,
                     const NLSemanticValueView *value, NLTypeId target,
                     NLPlaceId place, NLIncarnationId incarnation,
                     NLScopeId scope)
{
    if (!value || !value->type || value->type > world->type_count ||
        value->reference_count || value->dependencies != NL_DEPENDENCY_FREE ||
        value->value_dependency_count)
        return false;
    const NLSemanticTypeView type = world->types[value->type - 1].view;
    return type.kind == NL_TYPE_REF && type.target == target &&
           type.access == NL_ACCESS_READ && !type.is_exclusive &&
           read_ref_facts(value->reference, place, incarnation, scope);
}

static bool selected_child(NLCheckedField field, const NLArray4Construction *p,
                           const NLArray4Element *child, NLSymbolId ref)
{
    return field.present && field.dependency_compatible && field.base == ref &&
           field.nominal == p->array_type && field.type == p->element_type &&
           field.index == child->index && field.parent == p->root &&
           field.child == child->place &&
           field.parent_incarnation == p->incarnation &&
           field.child_incarnation == child->incarnation &&
           field.parent_fact == p->fact && field.child_fact == child->fact &&
           field.access == NL_ACCESS_READ && field.old_value == child->value &&
           !field.new_value && !field.parent_post_fact &&
           !field.child_post_fact && !field.payload_occurrence &&
           !field.post_payload_occurrence;
}

static bool closed_scalar_copy(const NLSource *source,
                               const NLSemanticContext *world,
                               const NLCheckedNodeView *use,
                               const NLSyntaxView *syntax, NLSymbolId symbol,
                               NLSourceSpan name, NLTypeId type, NLValueId id,
                               const NLSemanticValueView *expected)
{
    if (!matches(use, NL_CHECKED_IDENTIFIER, syntax) ||
        syntax->kind != NL_SYNTAX_EXPR_NAME || use->terminates ||
        use->symbol != symbol || use->type != type ||
        use->value_use != NL_VALUE_COPIED || !symbol ||
        symbol > world->binding_count || !id || id > world->value_count)
        return false;
    const NLBindingEntry *binding = &world->bindings[symbol - 1];
    const NLSemanticValueView *copy = result_value(world, use);
    if (!binding->name || !binding->hidden ||
        binding->view.availability != NL_CONSUMED ||
        binding->view.type != type || binding->view.value != id ||
        !binding->view.place || binding->view.place > world->place_count ||
        world->places[binding->view.place - 1].live ||
        !nl_array4_word(source, name, binding->name) ||
        !nl_array4_word(source, syntax->data.name, binding->name) || !copy ||
        use->results[0].value == id)
        return false;
    NLSemanticValueView original = world->values[id - 1];
    if (original.carrier != NL_CARRIER_ENDED || original.type != type ||
        original.owner_place || original.aggregate_owner ||
        original.field_count || original.variant || original.sum_payload)
        return false;
    if (expected) {
        NLSemanticValueView ended = *expected;
        ended.carrier = NL_CARRIER_ENDED;
        ended.sum_owner = 0;
        if (!scalar_payload(original, type, 0) ||
            !nl_node_value_same(original, ended))
            return false;
    } else if (!plain_package(original)) {
        return false;
    }
    original.carrier = copy->carrier;
    return nl_node_value_same(original, *copy);
}

static bool match_arm_value(const NLCheckedFragment *arm,
                            const NLSyntaxView *syntax,
                            const NLSemanticContext *entry, NLValueId input,
                            NLTypeId u8, Array4Operand *operand)
{
    const NLSemanticContext *world = nl_checked_context(arm);
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    if (!world || world == entry ||
        !matches(root, NL_CHECKED_MATCH_ARM, syntax) || root->type != u8 ||
        nl_checked_node_count(arm) != 3 || arm->arm_count ||
        nl_control_exits_count(nl_checked_control_exits(arm)) ||
        nl_control_exits_count(arm->loop_returns))
        return false;
    const NLSyntaxView *tail_syntax =
        nl_array4_match_tail(arm->source, syntax, root->variant);
    if (!tail_syntax)
        return false;
    const NLCheckedNodeView *block =
        nl_checked_node_view(arm, root->initializer);
    if (!matches(block, NL_CHECKED_BLOCK,
                 nl_syntax_node_view(syntax->data.arm.body)) ||
        block->type != u8 || block->terminates || block->item_count ||
        block->first_item || block->result_count != 1)
        return false;
    const NLCheckedNodeView *tail = nl_checked_node_view(arm, block->tail);
    const NLValueId result = block->results[0].value;
    if (!tail || tail->type != u8 || tail->terminates ||
        tail->result_count != 1 || tail->results[0].value != result ||
        root->results[0].value != result ||
        !nl_scalar_copy_arm_frame(entry, world, input, root) ||
        world->values[input - 1].carrier != NL_CARRIER_ENDED)
        return false;
    if (root->variant == 2) {
        const NLValueId actual = entry->values[input - 1].sum_payload;
        const NLSemanticValueView *payload =
            actual ? &entry->values[actual - 1] : NULL;
        return root->symbol == entry->binding_count + 1 &&
               closed_scalar_copy(arm->source, world, tail, tail_syntax,
                                  root->symbol, syntax->data.arm.binding, u8,
                                  actual ? actual : entry->value_count + 1,
                                  payload);
    }
    const NLSemanticValueView *value = result_value(world, tail);
    if (root->symbol || !matches(tail, NL_CHECKED_U8_LITERAL, tail_syntax) ||
        !value || !value->scalar_known || !tail->has_scalar_result ||
        !tail->scalar_result.known || tail->scalar_result.type != u8 ||
        tail->scalar_result.value != value->scalar_value ||
        !decimal_literal(arm->source, tail_syntax->data.u8_digits, 255,
                         value->scalar_value))
        return false;
    operand->none_value = value->scalar_value;
    return true;
}

static bool match_graph(const NLCheckedFragment *f,
                        const NLSyntaxView *source_body,
                        const NLSyntaxNode *source_match,
                        const NLCheckedNodeView *body,
                        const NLSemanticContext *world,
                        const NLCheckedNodeView *read, Array4Operand *operand)
{
    const NLSemanticContext *final = nl_checked_context(f);
    const NLTypeId u8 = nl_semantic_core_type(world, NL_TYPE_U8);
    const NLSyntaxNode *source_first = source_body->data.block.items;
    const NLSyntaxView *item = nl_syntax_node_view(source_first);
    const bool named = source_body->data.block.item_count == 2;
    const NLCheckedNodeView *first = nl_checked_node_view(f, body->first_item);
    if (!matches(first, named ? NL_CHECKED_BINDING : NL_CHECKED_STATEMENT,
                 item) ||
        !normal_unit(first))
        return false;
    const NLSyntaxView *ms = nl_syntax_node_view(source_match);
    const NLCheckedNodeId id = first->initializer;
    const NLCheckedNodeView *match = nl_checked_node_view(f, id);
    if (!matches(match, NL_CHECKED_MATCH, ms) || match->type != u8 ||
        match->terminates || match->borrowed_match ||
        match->initializer != f->array4_read ||
        !match->normal_frame_unchanged || match->normal_arms != 2 ||
        match->item_count != 2 || ms->data.match.arm_count != 2 ||
        match->match_binding_prefix != world->binding_count)
        return false;
    const NLSemanticValueView *joined = result_value(final, match);
    const NLValueId result = match->results[0].value;
    if (!joined || result != world->value_count + 1 ||
        joined->carrier != NL_CARRIER_ENDED)
        return false;
    if (named) {
        const NLCheckedNodeView *receiver =
            nl_checked_node_view(f, first->first_argument);
        const NLSyntaxView *statement =
            nl_syntax_node_view(nl_syntax_next_argument(source_first));
        const NLCheckedNodeView *discard =
            nl_checked_node_view(f, first->next_item);
        if (first->argument_count != 1 ||
            first->symbol != world->binding_count + 1 ||
            !same_span(first->name, item->data.binding.name) || !receiver ||
            receiver->kind != NL_CHECKED_RECEIVER ||
            receiver->value_use != NL_VALUE_RECEIVED || receiver->type != u8 ||
            receiver->symbol != first->symbol || receiver->next_argument ||
            !same_span(receiver->span, first->name) ||
            !matches(discard, NL_CHECKED_STATEMENT, statement) ||
            discard->next_item || !normal_unit(discard))
            return false;
        const NLCheckedNodeView *use =
            nl_checked_node_view(f, discard->initializer);
        if (!closed_scalar_copy(
                f->source, final, use,
                nl_syntax_node_view(statement->data.statement.expression),
                first->symbol, first->name, u8, result, NULL) ||
            use->results[0].value != result + 1 ||
            final->values[result].carrier != NL_CARRIER_ENDED)
            return false;
    } else if (first->next_item ||
               final->binding_count != world->binding_count ||
               final->place_count != world->place_count ||
               final->value_count != result || !plain_package(*joined) ||
               joined->owner_place || joined->aggregate_owner ||
               joined->field_count || joined->variant || joined->sum_payload) {
        /* The statement must discard the real join result in this loan.
         * It creates no receiver or additional local place. */
        return false;
    }
    const NLSyntaxNode *source_arm = ms->data.match.arms;
    size_t none_arms = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(f, id, i);
        const NLSyntaxView *syntax_arm = nl_syntax_node_view(source_arm);
        if (!arm || arm->source != f->source ||
            !match_arm_value(arm, syntax_arm, world, read->results[0].value, u8,
                             operand))
            return false;
        none_arms +=
            nl_array4_word(f->source, syntax_arm->data.arm.variant, "None");
        source_arm = nl_syntax_next_argument(source_arm);
    }
    return none_arms == 1 && !source_arm &&
           nl_sem_validate(final) == NL_CHECK_OK;
}

static bool same_occurrence(const NLSemanticContext *captured,
                            const NLSemanticContext *world, NLPlaceId child)
{
    if (child > captured->place_count)
        return false;
    const NLOccurrenceId id = world->places[child - 1].payload_occurrence;
    if (id != captured->places[child - 1].payload_occurrence)
        return false;
    if (!id)
        return true;
    if (id > captured->occurrence_count)
        return false;
    const NLSemanticOccurrenceView a = captured->occurrences[id - 1];
    const NLSemanticOccurrenceView b = world->occurrences[id - 1];
    if (!a.live || a.root != child || a.variant != b.variant ||
        a.payload_place != b.payload_place ||
        a.payload_place > captured->place_count)
        return false;
    const NLSemanticPlaceView old = captured->places[a.payload_place - 1];
    const NLSemanticPlaceView live = world->places[b.payload_place - 1];
    return old.live && old.parent_sum == child &&
           old.incarnation == live.incarnation &&
           old.current_value == live.current_value &&
           old.current_fact == live.current_fact;
}

/* After the loan, each selected field is copied exactly once. A field
 * statement discards that result directly. A binding receives the same
 * result and its later statement discards a Copy from that actual local. */
static bool update_post_copies(const NLCheckedFragment *f,
                               const NLArray4UpdateSource *shape,
                               NLCheckedNodeId next, NLPlaceId parent,
                               const NLSemanticPlaceView *target,
                               Array4Operand *operand)
{
    const NLSemanticContext *final = nl_checked_context(f);
    const NLTypeId u8 = nl_semantic_core_type(final, NL_TYPE_U8);
    const NLCheckedNodeView *bindings[2] = {NULL};
    NLValueId values[2] = {0};
    for (size_t i = 0; i < 2; ++i) {
        const bool named = shape->post[i].discard != NULL;
        const NLCheckedNodeView *post = nl_checked_node_view(f, next);
        if (!matches(post, named ? NL_CHECKED_BINDING : NL_CHECKED_STATEMENT,
                     nl_syntax_node_view(shape->post[i].item)) ||
            !normal_unit(post))
            return false;
        const NLCheckedNodeView *field =
            nl_checked_node_view(f, post->initializer);
        if (!matches(field, NL_CHECKED_FIELD_READ,
                     nl_syntax_node_view(shape->post[i].field)) ||
            field->type != u8 || field->value_use != NL_VALUE_COPIED ||
            !field->field.present || field->field.access != NL_ACCESS_READ ||
            field->field.base != operand->update.destination ||
            field->field.parent != parent ||
            field->field.parent_incarnation != target->incarnation ||
            field->field.index >= 2 ||
            field->field.child != target->fixed_fields[field->field.index])
            return false;
        const NLSemanticValueView *copy = result_value(final, field);
        if (!copy || copy->carrier != NL_CARRIER_ENDED ||
            field->results[0].value == field->field.old_value ||
            !scalar_payload(*copy, u8, 0))
            return false;
        if (named) {
            bindings[i] = post;
            values[i] = field->results[0].value;
            operand->update.copies[i] = post->symbol;
        }
        operand->update.indices[i] = field->field.index;
        next = post->next_item;
    }
    if (operand->update.indices[0] == operand->update.indices[1])
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *binding = bindings[i];
        if (!binding)
            continue;
        const NLSyntaxView *source =
            nl_syntax_node_view(shape->post[i].discard);
        const NLCheckedNodeView *drop = nl_checked_node_view(f, next);
        if (!matches(drop, NL_CHECKED_STATEMENT, source) || !normal_unit(drop))
            return false;
        const NLCheckedNodeView *use =
            nl_checked_node_view(f, drop->initializer);
        if (!closed_scalar_copy(
                f->source, final, use,
                nl_syntax_node_view(source->data.statement.expression),
                binding->symbol, binding->name, u8, values[i],
                &final->values[values[i] - 1]) ||
            final->values[use->results[0].value - 1].carrier !=
                NL_CARRIER_ENDED)
            return false;
        next = drop->next_item;
    }
    return next == 0;
}

static bool update_graph(const NLCheckedFragment *f,
                         const NLCheckedNodeView *root,
                         const NLArray4UpdateSource *shape, Array4Operand *out)
{
    const NLSemanticContext *final = nl_checked_context(f);
    NLCheckedNodeId call = 0;
    const NLCheckedFragment *entry = nl_h_custody_body_caller(f, final, &call);
    /* The existing result seal authenticates the actual registered call,
     * both arm graphs and worlds, and the original/read checkpoints. */
    if (!entry || call != nl_checked_root(entry) ||
        !nl_h_custody_result_world_present(entry, call) || !root ||
        root->kind != NL_CHECKED_BLOCK || !normal_unit(root))
        return false;
    const NLSemanticContext *origin;
    const NLArray4Construction *array = record_at(f, 0, &origin);
    const NLSemanticContext *before = f->array4_read_world;
    if (!array || !origin || !before || !event_valid(f, array, before, true))
        return false;
    for (size_t i = 0; i < 4; ++i)
        if (!same_occurrence(origin, before, array->elements[i].place))
            return false;

    const bool destination_first =
        nl_syntax_next_argument(shape->destination) == shape->array;
    const NLCheckedNodeView *first = nl_checked_node_view(f, root->first_item);
    const NLCheckedNodeView *second =
        first ? nl_checked_node_view(f, first->next_item) : NULL;
    const NLCheckedNodeView *dst = destination_first ? first : second;
    if (!second ||
        array->binding !=
            (destination_first ? first->next_item : root->first_item) ||
        !matches(destination_first ? second : first, NL_CHECKED_BINDING,
                 nl_syntax_node_view(shape->array)) ||
        !matches(dst, NL_CHECKED_BINDING,
                 nl_syntax_node_view(shape->destination)) ||
        !dst->symbol || dst->symbol > before->binding_count)
        return false;
    const NLSemanticBindingView received =
        before->bindings[dst->symbol - 1].view;
    const NLCheckedNodeView *init = nl_checked_node_view(f, dst->initializer);
    const NLSemanticValueView *record =
        init ? result_value(before, init) : NULL;
    if (!record || init->kind != NL_CHECKED_AGGREGATE ||
        record->field_count != 2 || received.availability != NL_AVAILABLE ||
        init->results[0].value != received.value ||
        received.type != init->type || !received.place ||
        received.place > before->place_count || received.place == array->root)
        return false;
    const NLSemanticPlaceView target = before->places[received.place - 1];
    if (!target.live || !target.independent_root || !target.implicit_local ||
        target.fixed_field_count != 2 || target.current_value != received.value)
        return false;

    const NLCheckedNodeView *item = nl_checked_node_view(f, second->next_item);
    const NLCheckedNodeView *loan =
        item ? nl_checked_node_view(f, item->initializer) : NULL;
    if (!matches(loan, NL_CHECKED_LOAN_HEADER,
                 nl_syntax_node_view(shape->loan)) ||
        !normal_unit(loan) || loan->loan.source != array->symbol ||
        loan->loan.place != array->root || loan->loan.scope != 1 ||
        before->scope_count != 1 || !before->scopes[0].active ||
        !final->scope_count || final->scopes[0].active)
        return false;
    const NLCheckedNodeView *block = nl_checked_node_view(f, loan->initializer);
    const NLCheckedNodeView *display =
        block ? nl_checked_node_view(f, block->first_item) : NULL;
    const NLCheckedNodeId id = display ? display->initializer : 0;
    const NLCheckedNodeView *match = nl_checked_node_view(f, id);
    const NLCheckedNodeView *read = nl_checked_node_view(f, f->array4_read);
    if (!matches(read, NL_CHECKED_LINK_READ,
                 nl_syntax_node_view(shape->read.read)) ||
        read->field.index >= 4 || read->value_use != NL_VALUE_COPIED ||
        !matches(match, NL_CHECKED_MATCH,
                 nl_syntax_node_view(shape->read.match)) ||
        match->initializer != f->array4_read || match->normal_arms != 2 ||
        f->arm_count != 2)
        return false;
    const NLArray4Element *child = &array->elements[read->field.index];
    const NLCheckedNodeView *projection =
        nl_checked_node_view(f, read->first_argument);
    const NLSemanticValueView *copy = result_value(before, read);
    if (!matches(projection, NL_CHECKED_FIELD_REF,
                 nl_syntax_node_view(shape->read.projection)) ||
        !selected_child(read->field, array, child, loan->loan.ref_symbol) ||
        !selected_child(projection->field, array, child,
                        loan->loan.ref_symbol) ||
        !copy || copy->variant != match->variant ||
        copy->type != array->element_type || copy->variant < 1 ||
        copy->variant > 2)
        return false;

    Array4Operand operand = {
        .original = array->symbol, .index = child->index, .match = true};
    operand.update.destination = dst->symbol;
    operand.update.nominal = init->type;
    operand.update.destination_first = destination_first;
    const NLCheckedField *effect = NULL;
    bool none = false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm = nl_checked_match_arm(f, id, i);
        const NLCheckedNodeView *arm_root =
            nl_checked_node_view(arm, nl_checked_root(arm));
        if (!arm_root)
            return false;
        if (arm_root->variant == 2) {
            effect = nl_array4_update_change(
                arm, nl_checked_context(arm), arm_root->initializer,
                arm_root->symbol, dst->symbol, shape);
        } else if (arm_root->variant == 1) {
            const NLCheckedNodeView *arm_body =
                nl_checked_node_view(arm, arm_root->initializer);
            const NLCheckedNodeView *tail =
                arm_body ? nl_checked_node_view(arm, arm_body->tail) : NULL;
            if (!tail || tail->kind != NL_CHECKED_U8_LITERAL ||
                !tail->has_scalar_result || !tail->scalar_result.known)
                return false;
            none = true;
            operand.none_value = tail->scalar_result.value;
        }
    }
    if (!none || !effect || effect->parent != received.place ||
        effect->index >= 2 ||
        target.fixed_fields[effect->index] != effect->child ||
        (match->variant == 2 &&
         (!match->field.present || match->field.child != effect->child)) ||
        (match->variant == 1 && match->field.present))
        return false;
    operand.update.field = effect->index;
    const NLTypeId u8 = nl_semantic_core_type(before, NL_TYPE_U8);
    for (size_t i = 0; i < 2; ++i) {
        if (!record->fields[i] || record->fields[i] > before->value_count)
            return false;
        NLSemanticValueView initial = before->values[record->fields[i] - 1];
        if (initial.carrier != NL_CARRIER_AGGREGATE ||
            initial.aggregate_owner != received.value || initial.owner_place)
            return false;
        initial.aggregate_owner = 0;
        if (!scalar_payload(initial, u8, 0))
            return false;
        operand.update.initial[i] = initial.scalar_value;
    }
    if (!update_post_copies(f, shape, item->next_item, received.place, &target,
                            &operand))
        return false;
    if (out)
        *out = operand;
    return true;
}

static bool read_graph(const NLCheckedFragment *f, size_t count,
                       size_t construction_nodes, NLCheckedNodeId next,
                       const NLSyntaxNode *item, Array4Operand *out)
{
    const NLSyntaxView *source_item = nl_syntax_node_view(item);
    const NLCheckedNodeView *statement = nl_checked_node_view(f, next);
    if (!matches(statement, NL_CHECKED_STATEMENT, source_item) ||
        source_item->kind != NL_SYNTAX_STATEMENT || statement->next_item ||
        nl_syntax_next_argument(item) || !normal_unit(statement))
        return false;
    const NLSyntaxView *source_loan =
        nl_syntax_node_view(source_item->data.statement.expression);
    NLArray4ReadSource shape;
    const NLCheckedNodeView *header =
        nl_checked_node_view(f, statement->initializer);
    if (!nl_array4_read_source(f->source, source_loan, &shape) ||
        !matches(header, NL_CHECKED_LOAN_HEADER, source_loan) ||
        !normal_unit(header))
        return false;

    const NLSyntaxView *source_body =
        nl_syntax_node_view(source_loan->data.loan.body);
    const NLCheckedNodeView *body =
        nl_checked_node_view(f, header->initializer);
    const bool match = shape.match != NULL;
    const bool named = source_body->data.block.item_count == 2;
    const NLSyntaxView *source_tail =
        nl_syntax_node_view(source_body->data.block.tail);
    /* A read statement contributes eight loan nodes. A match adds one;
     * receiving it by name also adds the binding, receiver and Copy use. */
    const size_t loan_nodes = 8 + (source_tail != NULL) + match + 3 * named;
    if (!matches(body, NL_CHECKED_BLOCK, source_body) ||
        body->item_count != source_body->data.block.item_count ||
        f->arm_count != (match ? 2 : 0) ||
        nl_checked_node_count(f) != construction_nodes + loan_nodes ||
        !normal_unit(body))
        return false;
    if (source_tail) {
        const NLCheckedNodeView *tail = nl_checked_node_view(f, body->tail);
        if (!matches(tail, NL_CHECKED_UNIT, source_tail) || !normal_unit(tail))
            return false;
    } else if (body->tail) {
        return false;
    }
    const NLCheckedNodeView *discard =
        nl_checked_node_view(f, body->first_item);
    if (!match &&
        (!matches(discard, NL_CHECKED_STATEMENT,
                  nl_syntax_node_view(source_body->data.block.items)) ||
         discard->next_item || !normal_unit(discard) ||
         discard->initializer != f->array4_read))
        return false;

    const NLCheckedNodeView *read = nl_checked_node_view(f, f->array4_read);
    if (!matches(read, NL_CHECKED_LINK_READ, nl_syntax_node_view(shape.read)) ||
        read->terminates || read->argument_count != 1 ||
        read->value_use != NL_VALUE_COPIED)
        return false;
    const NLCheckedNodeView *projection =
        nl_checked_node_view(f, read->first_argument);
    if (!matches(projection, NL_CHECKED_FIELD_REF,
                 nl_syntax_node_view(shape.projection)) ||
        projection->terminates || projection->argument_count != 2 ||
        projection->next_argument || !projection->has_reference_result)
        return false;
    const NLSyntaxView *source_base = nl_syntax_node_view(shape.base);
    const NLSyntaxView *source_index = nl_syntax_node_view(shape.index);
    const NLCheckedNodeView *base =
        nl_checked_node_view(f, projection->first_argument);
    if (!matches(base, NL_CHECKED_IDENTIFIER, source_base) ||
        source_base->kind != NL_SYNTAX_EXPR_NAME || base->terminates ||
        base->value_use != NL_VALUE_COPIED)
        return false;
    const NLCheckedNodeView *index =
        nl_checked_node_view(f, base->next_argument);
    if (!matches(index, NL_CHECKED_USIZE_LITERAL, source_index) ||
        index->terminates || index->next_argument || !index->has_scalar_result)
        return false;

    const NLSemanticContext *world = f->array4_read_world;
    const NLSemanticContext *final = nl_checked_context(f);
    const NLCheckedLoanPlan plan = header->loan;
    if (!final || plan.scope != 1 || world->scope_count != 1 ||
        final->scope_count != 1 || !world->scopes[0].active ||
        world->scopes[0].parent || world->scopes[0].parent_authority ||
        final->scopes[0].active || !plan.implicit_local ||
        !plan.prevent_lifetime_end || !plan.body_nonescape_proved ||
        !plan.normal_result_forwarded || plan.from_ptr || plan.is_exclusive ||
        plan.access != NL_ACCESS_READ || !plan.ref_symbol ||
        plan.ref_symbol > world->binding_count ||
        base->symbol != plan.ref_symbol ||
        projection->symbol != plan.ref_symbol)
        return false;
    const NLArray4Construction *original = NULL;
    for (size_t i = 0; i < count; ++i) {
        const NLSemanticContext *captured;
        const NLArray4Construction *p = record_at(f, i, &captured);
        if (!p || !captured || !event_valid(f, p, world, true))
            return false;
        for (size_t e = 0; e < 4; ++e)
            if (!same_occurrence(captured, world, p->elements[e].place))
                return false;
        if (p->symbol == plan.source)
            original = p;
    }
    const NLSyntaxView *source_root =
        nl_syntax_node_view(source_loan->data.loan.source);
    if (!original || plan.place != original->root ||
        plan.incarnation != original->incarnation || !source_root ||
        source_root->kind != NL_SYNTAX_EXPR_NAME ||
        !nl_array4_word(f->source, source_root->data.name,
                        world->bindings[original->symbol - 1].name))
        return false;

    const NLTypeId usize = nl_semantic_core_type(world, NL_TYPE_USIZE);
    const NLSemanticValueView *number = result_value(world, index);
    if (!number || index->type != usize || !number->scalar_known ||
        !index->scalar_result.known || index->scalar_result.type != usize ||
        index->scalar_result.value != number->scalar_value ||
        source_index->kind != NL_SYNTAX_USIZE_LITERAL ||
        !decimal_literal(f->source, source_index->data.usize_digits, 3,
                         number->scalar_value))
        return false;
    const NLArray4Element *child = &original->elements[number->scalar_value];
    if (!selected_child(projection->field, original, child, plan.ref_symbol) ||
        !selected_child(read->field, original, child, plan.ref_symbol) ||
        projection->lifetime_place != original->root ||
        projection->lifetime_incarnation != original->incarnation ||
        projection->lifetime_domain || projection->lifetime_range.region ||
        projection->lifetime_range.start || projection->lifetime_range.length)
        return false;
    const NLBindingEntry *binder = &world->bindings[plan.ref_symbol - 1];
    const NLValueId binding_value = binder->view.value;
    if (binder->view.availability != NL_AVAILABLE ||
        binder->view.type != base->type || !binding_value ||
        binding_value > world->value_count ||
        !nl_array4_word(f->source, source_loan->data.loan.binding,
                        binder->name) ||
        !nl_array4_word(f->source, source_base->data.name, binder->name) ||
        !read_ref(world, &world->values[binding_value - 1],
                  original->array_type, original->root, original->incarnation,
                  plan.scope) ||
        !read_ref(world, result_value(world, base), original->array_type,
                  original->root, original->incarnation, plan.scope) ||
        !read_ref(world, result_value(world, projection),
                  original->element_type, child->place, child->incarnation,
                  plan.scope) ||
        !read_ref_facts(projection->reference_result, child->place,
                        child->incarnation, plan.scope))
        return false;

    const NLSemanticValueView *copy = result_value(world, read);
    const NLValueId result = read->results[0].value;
    const NLSemanticValueView current = world->values[child->value - 1];
    if (!copy || copy->type != original->element_type ||
        result == child->value || copy->carrier != NL_CARRIER_LOOSE ||
        copy->owner_place || copy->aggregate_owner || copy->field_count ||
        copy->variant != current.variant || !plain_package(*copy) ||
        result > final->value_count ||
        final->values[result - 1].carrier != NL_CARRIER_ENDED)
        return false;
    if (current.variant == 2) {
        const NLValueId id = copy->sum_payload;
        if (!id || id == current.sum_payload || id > world->value_count ||
            id > final->value_count ||
            final->values[id - 1].carrier != NL_CARRIER_ENDED)
            return false;
        NLSemanticValueView expected = world->values[current.sum_payload - 1];
        expected.carrier = NL_CARRIER_SUM;
        expected.owner_place = 0;
        expected.sum_owner = result;
        if (!nl_node_value_same(world->values[id - 1], expected))
            return false;
    } else if (copy->sum_payload) {
        return false;
    }
    if (nl_sem_validate(world) != NL_CHECK_OK)
        return false;
    Array4Operand operand = {
        .original = original->symbol, .index = child->index, .match = match};
    if (match &&
        !match_graph(f, source_body, shape.match, body, world, read, &operand))
        return false;
    if (out)
        *out = operand;
    return true;
}

/* A destination declared first is already part of the Array snapshot.
 * Cover only that checked binding and its two live fixed children. The
 * later read world must still identify the same current destination. */
static bool cover_destination(const NLCheckedFragment *f,
                              const NLSemanticContext *capture,
                              NLSymbolId symbol, bool *bindings, bool *places,
                              bool *values)
{
    const NLSemanticContext *before = f->array4_read_world;
    NLSemanticBindingView binding, later;
    NLSemanticPlaceView root, later_root;
    if (!nl_semantic_binding_view(capture, symbol, &binding) ||
        !nl_semantic_binding_view(before, symbol, &later) ||
        binding.availability != NL_AVAILABLE ||
        later.availability != NL_AVAILABLE || binding.type != later.type ||
        binding.place != later.place || binding.value != later.value ||
        !nl_semantic_place_view(capture, binding.place, &root) ||
        !nl_semantic_place_view(before, binding.place, &later_root) ||
        !root.live || !root.independent_root || !root.implicit_local ||
        root.parent_aggregate || root.parent_sum || !root.incarnation ||
        !root.current_fact || root.incarnation != later_root.incarnation ||
        root.current_fact != later_root.current_fact ||
        root.type != binding.type || root.current_value != binding.value ||
        root.fixed_field_count != 2 || !binding.value ||
        binding.value > capture->value_count ||
        binding.value > before->value_count)
        return false;
    const NLSemanticValueView aggregate = capture->values[binding.value - 1];
    if (aggregate.type != binding.type ||
        aggregate.carrier != NL_CARRIER_PLACE ||
        aggregate.owner_place != binding.place || aggregate.field_count != 2 ||
        !nl_node_value_same(aggregate, before->values[binding.value - 1]))
        return false;
    bindings[symbol] = places[binding.place] = values[binding.value] = true;
    for (size_t i = 0; i < 2; ++i) {
        const NLPlaceId child = root.fixed_fields[i];
        const NLValueId value = aggregate.fields[i];
        if (child != later_root.fixed_fields[i] ||
            !nl_fixed_live(capture, child) ||
            capture->places[child - 1].parent_aggregate != binding.place ||
            capture->places[child - 1].current_value != value || !value ||
            value > capture->value_count || value > before->value_count ||
            places[child] || values[value] ||
            !nl_node_value_same(capture->values[value - 1],
                                before->values[value - 1]))
            return false;
        places[child] = values[value] = true;
    }
    return true;
}

bool nl_checked_array4_valid_at(const NLCheckedFragment *f, size_t index,
                                const NLArray4Construction *v)
{
    const size_t count = nl_checked_array4_count(f);
    if (!f || !v || index >= count || v->origin != f || !f->body_owner ||
        f->source != f->body_owner->source)
        return false;
    const NLSemanticContext *c;
    const NLArray4Construction *issued = record_at(f, index, &c);
    Array4Operand operand = {0};
    if (!issued || !c || !same_record(v, issued) ||
        !body_graph(f, count, &operand) ||
        c->binding_count != index + 1 + operand.update.destination_first ||
        c->place_count > NL_SEMANTIC_MAX_ENTRIES ||
        c->value_count > NL_SEMANTIC_MAX_ENTRIES ||
        c->occurrence_count > NL_SEMANTIC_MAX_ENTRIES || c->region_count ||
        c->domain_count || c->scope_count || c->raw_interval_count)
        return false;
    bool places[NL_SEMANTIC_MAX_ENTRIES + 1] = {false};
    bool values[NL_SEMANTIC_MAX_ENTRIES + 1] = {false};
    bool bindings[NL_SEMANTIC_MAX_ENTRIES + 1] = {false};
    bool occurrences[NL_SEMANTIC_MAX_ENTRIES + 1] = {false};
    if (operand.update.destination_first &&
        !cover_destination(f, c, operand.update.destination, bindings, places,
                           values))
        return false;
    size_t payloads = 0;
    /* Revalidate EVERY earlier source-issued original in the selected actual
     * checkpoint. Unique coverage + exact counts closes its whole frame
     * before the invariant kernel can index any other place/package. */
    for (size_t i = 0; i <= index; ++i) {
        const NLSemanticContext *origin;
        const NLArray4Construction *p = record_at(f, i, &origin);
        if (!p || !event_valid(f, p, c, false) || bindings[p->symbol] ||
            places[p->root] || values[p->value])
            return false;
        bindings[p->symbol] = places[p->root] = values[p->value] = true;
        for (size_t e = 0; e < 4; ++e) {
            const NLArray4Element child = p->elements[e];
            if (places[child.place] || values[child.value])
                return false;
            places[child.place] = values[child.value] = true;
            const NLOccurrenceId id =
                c->places[child.place - 1].payload_occurrence;
            if (id) {
                /* event_valid already tied these exact IDs to the child. */
                const NLPlaceId place = c->occurrences[id - 1].payload_place;
                const NLValueId value = c->places[place - 1].current_value;
                if (occurrences[id] || places[place] || values[value])
                    return false;
                occurrences[id] = places[place] = values[value] = true;
                ++payloads;
            }
        }
    }
    const size_t entries =
        5 * (index + 1) + payloads + 3 * operand.update.destination_first;
    return c->place_count == entries && c->value_count == entries &&
           c->occurrence_count == payloads && nl_sem_validate(c) == NL_CHECK_OK;
}
bool nl_checked_array4_valid(const NLCheckedFragment *f,
                             const NLArray4Construction *v)
{
    return nl_checked_array4_count(f) == 1 &&
           nl_checked_array4_valid_at(f, 0, v);
}

/* Two passes over an authenticated source body: first size, then one staged
 * allocation. No guest array or authority is constructed by this host helper.
 */
static bool c_text(const NLCheckedFragment *f, size_t count, size_t function,
                   Array4Operand operand, char *text, size_t capacity,
                   size_t *written)
{
    const NLSemanticContext *world;
    const NLArray4Construction *first = record_at(f, 0, &world);
    size_t used = 0;
#define WRITE(...)                                                             \
    do {                                                                       \
        const int n = snprintf(text ? text + used : NULL,                      \
                               text ? capacity - used : 0, __VA_ARGS__);       \
        if (n < 0 || (size_t)n > SIZE_MAX - used ||                            \
            (text && (size_t)n >= capacity - used))                            \
            return false;                                                      \
        used += (size_t)n;                                                     \
    } while (0)
    WRITE(NL_C17_GCC_VERSION_GUARD
          "/* SPECULATIVE PR533 original Array4, checked source only. */\n"
          "#include <stdint.h>\n" NL_C17_U8_TARGET_GUARD
          "enum { NL_ARRAY4_NONE = 37 };\n"
          "typedef struct { uint8_t tag; uint8_t payload; } nl_option_%zu;\n"
          "typedef nl_option_%zu nl_array_%zu[4];\n",
          first->element_type, first->element_type, first->array_type);
    if (operand.update.destination)
        WRITE("typedef struct { uint8_t f0; uint8_t f1; } nl_type_%zu;\n",
              operand.update.nominal);
    WRITE("static void nl_fn_%zu(void)\n{\n", function);
    const bool has_destination = operand.update.destination != 0;
    const size_t destination_step =
        operand.update.destination_first ? 0 : count;
    for (size_t step = 0, i = 0; step < count + has_destination; ++step) {
        if (has_destination && step == destination_step) {
            WRITE("    nl_type_%zu nl_local_%zu = { .f0 = %zu, .f1 = %zu };\n",
                  operand.update.nominal, operand.update.destination,
                  operand.update.initial[0], operand.update.initial[1]);
            continue;
        }
        const NLArray4Construction *p = record_at(f, i++, &world);
        WRITE("    nl_array_%zu nl_local_%zu = {\n", p->array_type, p->symbol);
        for (size_t e = 0; e < 4; ++e) {
            const NLSemanticValueView value =
                world->values[p->elements[e].value - 1];
            const char *comma = e < 3 ? "," : "";
            if (value.variant == 1)
                WRITE("        { .tag = NL_ARRAY4_NONE }%s\n", comma);
            else
                WRITE(
                    "        { .tag = NL_ARRAY4_NONE + 1, .payload = %zu }%s\n",
                    world->values[value.sum_payload - 1].scalar_value, comma);
        }
        WRITE("    };\n"
              "    (void)nl_local_%zu;\n",
              p->symbol);
    }
    if (operand.original) {
        WRITE("    {\n"
              "        const nl_option_%zu *const nl_array4_loan = "
              "nl_local_%zu;\n"
              "        const nl_option_%zu nl_array4_copy = "
              "nl_array4_loan[%zu];\n",
              first->element_type, operand.original, first->element_type,
              operand.index);
        if (operand.update.destination)
            WRITE("        uint8_t nl_array4_match;\n"
                  "        if (nl_array4_copy.tag == NL_ARRAY4_NONE) {\n"
                  "            nl_array4_match = (uint8_t)%zu;\n"
                  "        } else {\n"
                  "            const uint8_t nl_array4_incoming = "
                  "nl_array4_copy.payload;\n"
                  "            {\n"
                  "                uint8_t *const nl_array4_writer = "
                  "&nl_local_%zu.f%zu;\n"
                  "                const uint8_t nl_array4_old = "
                  "*nl_array4_writer;\n"
                  "                *nl_array4_writer = nl_array4_incoming;\n"
                  "                (void)nl_array4_old;\n"
                  "            }\n"
                  "            nl_array4_match = nl_array4_incoming;\n"
                  "        }\n"
                  "        (void)nl_array4_match;\n",
                  operand.none_value, operand.update.destination,
                  operand.update.field);
        else if (operand.match)
            WRITE("        const uint8_t nl_array4_match =\n"
                  "            nl_array4_copy.tag == NL_ARRAY4_NONE\n"
                  "                ? (uint8_t)%zu : nl_array4_copy.payload;\n"
                  "        (void)nl_array4_match;\n",
                  operand.none_value);
        else
            WRITE("        (void)nl_array4_copy;\n");
        WRITE("    }\n");
    }
    if (operand.update.destination) {
        for (size_t i = 0; i < 2; ++i) {
            if (operand.update.copies[i])
                WRITE("    const uint8_t nl_local_%zu = nl_local_%zu.f%zu;\n"
                      "    (void)nl_local_%zu;\n",
                      operand.update.copies[i], operand.update.destination,
                      operand.update.indices[i], operand.update.copies[i]);
            else
                WRITE("    (void)nl_local_%zu.f%zu;\n",
                      operand.update.destination, operand.update.indices[i]);
        }
    }
    WRITE("}\nint main(void) { nl_fn_%zu(); return 0; }\n", function);
#undef WRITE
    *written = used;
    return true;
}

NLCheckStatus nl_checked_array4_c17(const NLCheckedFragment *entry, char **out,
                                    size_t *length)
{
    if (!entry || !out || !length || *out)
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    const NLCheckedNodeView *call =
        nl_checked_node_view(entry, nl_checked_root(entry));
    const NLCheckedFragment *f =
        nl_checked_call_body(entry, nl_checked_root(entry));
    if (!call || call->kind != NL_CHECKED_REGISTERED_CALL ||
        !call->body_backed || call->argument_count || call->result_count ||
        call->type != 1 || call->terminates || !f ||
        nl_checked_context(entry) != nl_checked_context(f) ||
        (f->arm_count && !nl_h_custody_validate(entry)))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    const NLSemanticContext *c = nl_checked_context(f);
    if (!c || !c->functions || !call->function ||
        call->function > c->function_count)
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    const NLFunctionEntry fn = c->functions[call->function - 1];
    if (fn.body != f->body_owner || fn.kind != NL_CHECKED_REGISTERED_CALL ||
        fn.count || fn.result != 1 || fn.caller_effects ||
        fn.hidden_dependencies || fn.owner_receiver || fn.owner_producer ||
        fn.custody_recipient)
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    const size_t count = nl_checked_array4_count(f);
    if (!count)
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    NLArray4Construction first, p;
    if (!nl_checked_array4_view_at(f, 0, &first))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    for (size_t i = 0; i < count; ++i)
        if (!nl_checked_array4_view_at(f, i, &p) ||
            p.array_type != first.array_type ||
            p.element_type != first.element_type ||
            !nl_checked_array4_valid_at(f, i, &p))
            return NL_CHECK_SEMANTIC_UNSUPPORTED;
    Array4Operand operand = {0};
    if (f->array4_read && !body_graph(f, count, &operand))
        return NL_CHECK_SEMANTIC_UNSUPPORTED;
    size_t n = 0, actual = 0;
    if (!c_text(f, count, call->function, operand, NULL, 0, &n) ||
        n == SIZE_MAX)
        return NL_CHECK_RESOURCE_LIMIT;
    char *text = malloc(n + 1);
    if (!text)
        return NL_CHECK_OUT_OF_MEMORY;
    if (!c_text(f, count, call->function, operand, text, n + 1, &actual) ||
        actual != n) {
        free(text);
        return NL_CHECK_INTERNAL_ERROR;
    }
    *out = text;
    *length = n;
    return NL_CHECK_OK;
}
