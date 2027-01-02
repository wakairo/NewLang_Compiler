#include "c17_local_field_internal.h"
#include "control.h"
#include "copy_body_internal.h"
#include "division_usize_internal.h"
#include "guarded_usize_internal.h"
#include "h_origin_internal.h"
#include "integer_guard_internal.h"
#include "newlang/checked.h"
#include "newlang/parser.h"
#include "numeric_conversion_internal.h"
#include "scalar_comparison_internal.h"
#include "scalar_view_internal.h"
#include "semantic_internal.h"
#include "syntax_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* One receipt owner, with a public view for each operation. */
typedef enum {
    NL_USIZE_ADD,
    NL_USIZE_SUBTRACT,
    NL_USIZE_DIVIDE,
    NL_USIZE_REMAINDER,
    NL_USIZE_MULTIPLY,
    NL_USIZE_ANY_FIXED_DIVISOR /* Caller matching only. Receipts name one op. */
} NLUsizeOperation;
static const struct {
    NLSyntaxKind syntax;
    NLCheckedKind checked;
    const char *token;
} arithmetic_operation[] = {
    [NL_USIZE_ADD] = {NL_SYNTAX_USIZE_ADDITION, NL_CHECKED_USIZE_ADDITION, "+"},
    [NL_USIZE_SUBTRACT] = {NL_SYNTAX_USIZE_SUBTRACTION,
                           NL_CHECKED_USIZE_SUBTRACTION, "-"},
    [NL_USIZE_DIVIDE] = {NL_SYNTAX_USIZE_DIVISION, NL_CHECKED_USIZE_DIVISION,
                         "/"},
    [NL_USIZE_REMAINDER] = {NL_SYNTAX_USIZE_REMAINDER,
                            NL_CHECKED_USIZE_REMAINDER, "%"},
    [NL_USIZE_MULTIPLY] = {NL_SYNTAX_USIZE_MULTIPLICATION,
                           NL_CHECKED_USIZE_MULTIPLICATION, "*"}};
typedef struct {
    const NLCheckedFragment *origin;
    NLCheckedNodeId node, operands[2];
    NLTypeId type;
    NLValueId values[2], result;
    NLSymbolId symbols[2];
    NLPlaceId places[2];
    NLIncarnationId incarnations[2];
    NLValueFactId facts[2];
    NLSourceSpan span, operator_span, operand_spans[2];
    size_t numbers[2], answer;
} NLUsizeArithmeticView;

/* One small immutable receipt per source operation; no world clone, hidden
 * authority registry, or alternate arithmetic interpreter. */
typedef struct NLUsizeAdditionProof {
    NLUsizeArithmeticView issued;
    NLUsizeOperation operation;
    const NLSyntaxNode *syntax;
    const NLSemanticContext *context;
    NLValueId binding_values[2];
    bool guarded;
    bool numerator_known, result_known;
    bool ordinary_division, divisor_known;
    NLIntegerGuard nonzero;
    const NLCheckedFragment *guard_parent;
    NLCheckedNodeId conditional;
    size_t function, limit, step;
    NLSymbolId formal;
    NLSemanticBindingView guard_binding;
    NLSemanticPlaceView guard_place;
    struct NLUsizeAdditionProof *next;
} NLUsizeAdditionProof;

static bool span_equal(NLSourceSpan a, NLSourceSpan b)
{
    return a.start_byte == b.start_byte && a.end_byte == b.end_byte;
}

static bool quantity(const NLSemanticContext *, NLValueId, NLTypeId);
static bool literal(const NLCheckedFragment *, const NLSemanticContext *,
                    const NLCheckedNodeView *, const NLSyntaxNode *, size_t *);

static bool fixed_divisor(NLUsizeOperation operation)
{
    return operation == NL_USIZE_DIVIDE || operation == NL_USIZE_REMAINDER;
}

static bool arithmetic_fact(const NLSemanticContext *c, NLValueId id,
                            NLTypeId type, bool known, size_t number)
{
    NLSemanticValueView v;
    return quantity(c, id, type) && nl_semantic_value_view(c, id, &v) &&
           v.scalar_known == known && v.scalar_value == number;
}

static bool plain(const NLSemanticContext *c, NLValueId id, NLTypeId type,
                  size_t number)
{
    NLSemanticValueView v;
    return nl_semantic_value_view(c, id, &v) && v.type == type &&
           v.scalar_known && v.scalar_value == number &&
           v.dependencies == NL_DEPENDENCY_FREE && !v.value_dependency_count &&
           !v.domain && !v.reference.place && !v.reference.incarnation &&
           !v.reference.scope &&
           v.reference.provenance == NL_PROVENANCE_UNKNOWN &&
           !v.reference.readable && !v.reference.writable &&
           !v.reference.occurrence_dependency && !v.reference_count &&
           !v.slot_place && !v.allocation_region && !v.occupancy.region &&
           !v.occupancy.start && !v.occupancy.length && !v.aggregate_owner &&
           !v.field_count && !v.sum_owner && !v.sum_payload && !v.variant;
}

static void destroy(NLCheckedFragment *f)
{
    while (f->usize_additions) {
        NLUsizeAdditionProof *p = f->usize_additions;
        f->usize_additions = p->next;
        free(p);
    }
}

static NLCheckStatus
capture_arithmetic(NLCheckedFragment *f, NLCheckedNodeId id,
                   const NLSyntaxNode *syntax, const NLSemanticContext *working,
                   bool ordinary, const NLIntegerGuard *nonzero)
{
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    const NLSyntaxView *s = nl_syntax_node_view(syntax);
    if (!n || !s)
        return NL_CHECK_INTERNAL_ERROR;
    size_t op = 0;
    const size_t count =
        sizeof(arithmetic_operation) / sizeof(*arithmetic_operation);
    while (op < count && arithmetic_operation[op].checked != n->kind)
        ++op;
    if (op == count || arithmetic_operation[op].syntax != s->kind ||
        (ordinary && op != NL_USIZE_DIVIDE && op != NL_USIZE_REMAINDER))
        return NL_CHECK_INTERNAL_ERROR;
    NLUsizeAdditionProof *p = calloc(1, sizeof(*p));
    if (!p)
        return NL_CHECK_OUT_OF_MEMORY;
    p->operation = (NLUsizeOperation)op;
    p->ordinary_division = ordinary;
    if (nonzero)
        p->nonzero = *nonzero;
    p->result_known = n->scalar_result.known;
    p->syntax = syntax;
    /* f->context is the publication destination; CHECK still operates on its
     * transaction clone. Read current facts from working, qualify saved IDs by
     * the destination that receives those exact tables only on commit. */
    p->context = f->context;
    NLUsizeArithmeticView *v = &p->issued;
    *v = (NLUsizeArithmeticView){.origin = f,
                                 .node = id,
                                 .type = n->type,
                                 .result = n->results[0].value,
                                 .span = n->span,
                                 .operator_span = n->name,
                                 .answer = n->scalar_result.value};
    v->operands[0] = n->first_argument;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *a = nl_checked_node_view(f, v->operands[i]);
        if (!a || a->result_count != 1)
            goto invalid;
        v->values[i] = a->results[0].value;
        v->operand_spans[i] = a->span;
        NLSemanticValueView value;
        if (!nl_semantic_value_view(working, v->values[i], &value))
            goto invalid;
        v->numbers[i] = value.scalar_value;
        if (!i)
            p->numerator_known = value.scalar_known;
        else
            p->divisor_known = value.scalar_known;
        if (a->kind == NL_CHECKED_IDENTIFIER) {
            NLSemanticBindingView b;
            NLSemanticPlaceView place;
            if (a->value_use != NL_VALUE_COPIED ||
                !nl_semantic_binding_view(working, a->symbol, &b) ||
                b.availability != NL_AVAILABLE ||
                !nl_semantic_place_view(working, b.place, &place) ||
                !place.live || !place.current_fact ||
                place.current_value != b.value || place.type != n->type ||
                !(fixed_divisor(p->operation)
                      ? arithmetic_fact(working, b.value, n->type,
                                        value.scalar_known, value.scalar_value)
                      : plain(working, b.value, n->type, value.scalar_value)))
                goto invalid;
            v->symbols[i] = a->symbol;
            v->places[i] = b.place;
            v->incarnations[i] = place.incarnation;
            v->facts[i] = place.current_fact;
            p->binding_values[i] = b.value;
        } else if (a->kind != NL_CHECKED_USIZE_LITERAL && !ordinary)
            goto invalid;
        if (i == 0)
            v->operands[1] = a->next_argument;
    }
    p->next = f->usize_additions;
    f->usize_additions = p;
    f->destroy_usize_additions = destroy;
    return NL_CHECK_OK;
invalid:
    free(p);
    return NL_CHECK_INTERNAL_ERROR;
}

NLCheckStatus nl_usize_arithmetic_capture(NLCheckedFragment *f,
                                          NLCheckedNodeId id,
                                          const NLSyntaxNode *syntax,
                                          const NLSemanticContext *working)
{
    return capture_arithmetic(f, id, syntax, working, false, NULL);
}

NLCheckStatus nl_ordinary_division_capture(NLCheckedFragment *f,
                                           NLCheckedNodeId id,
                                           const NLSyntaxNode *syntax,
                                           const NLSemanticContext *working,
                                           const NLIntegerGuard *nonzero)
{
    return capture_arithmetic(f, id, syntax, working, true, nonzero);
}

static const NLUsizeAdditionProof *find(const NLCheckedFragment *f,
                                        NLCheckedNodeId id)
{
    for (const NLUsizeAdditionProof *p = f ? f->usize_additions : NULL; p;
         p = p->next)
        if (p->issued.node == id)
            return p;
    return NULL;
}

static bool token(const NLSource *s, NLSourceSpan span, const char *text)
{
    NLSourceView bytes;
    return text && nl_source_view(s, span, &bytes) &&
           strlen(text) == bytes.length &&
           memcmp(bytes.bytes, text, bytes.length) == 0;
}

bool nl_usize_product_fits(size_t lhs, size_t rhs)
{
    return lhs == 0 || rhs <= SIZE_MAX / lhs;
}

static bool field_dividend(const NLCheckedFragment *f,
                           const NLSemanticContext *c,
                           const NLCheckedNodeView *node,
                           const NLSyntaxView *source, NLTypeId type)
{
    NLSemanticValueView original;
    return node && source && source->kind == NL_SYNTAX_FIELD_DESIGNATOR &&
           node->kind == NL_CHECKED_FIELD_READ && node->field.present &&
           node->field.dependency_compatible &&
           node->field.access == NL_ACCESS_READ && node->type == type &&
           node->field.type == type && node->symbol == node->field.base &&
           node->value_use == NL_VALUE_COPIED && node->result_count == 1 &&
           node->results[0].type == type &&
           span_equal(source->span, node->span) && node->field.nominal &&
           node->field.nominal <= c->type_count &&
           node->field.index <
               c->types[node->field.nominal - 1].view.field_count &&
           node->field.index < NL_SEMANTIC_MAX_FIELDS &&
           token(f->source, source->data.field_designator.field,
                 c->types[node->field.nominal - 1]
                     .field_names[node->field.index]) &&
           node->symbol && node->symbol <= c->binding_count &&
           token(f->source, source->data.field_designator.base,
                 c->bindings[node->symbol - 1].name) &&
           nl_semantic_value_view(c, node->field.old_value, &original) &&
           original.type == type &&
           arithmetic_fact(c, node->results[0].value, type,
                           original.scalar_known, original.scalar_value);
}

/* Conversion only: no public layout casts, union punning or API migration.
 * Arguments are plain local lvalues. Numeric result fields are deliberately
 * excluded; each wrapper maps .sum OR .difference explicitly. */
#define COPY_METADATA(out, in)                                                 \
    do {                                                                       \
        (out).origin = (in).origin;                                            \
        (out).node = (in).node;                                                \
        (out).type = (in).type;                                                \
        (out).result = (in).result;                                            \
        (out).span = (in).span;                                                \
        (out).operator_span = (in).operator_span;                              \
        for (size_t i = 0; i < 2; ++i) {                                       \
            (out).operands[i] = (in).operands[i];                              \
            (out).values[i] = (in).values[i];                                  \
            (out).symbols[i] = (in).symbols[i];                                \
            (out).places[i] = (in).places[i];                                  \
            (out).incarnations[i] = (in).incarnations[i];                      \
            (out).facts[i] = (in).facts[i];                                    \
            (out).operand_spans[i] = (in).operand_spans[i];                    \
            (out).numbers[i] = (in).numbers[i];                                \
        }                                                                      \
    } while (0)

#undef COPY_METADATA

/* Conditional arithmetic is a private mode of this same source issuer. A
 * bound is not a numeric answer and never enters the public Known views. */
static bool quantity(const NLSemanticContext *c, NLValueId id, NLTypeId type)
{
    return nl_guard_scalar_value(c, id, type, NULL);
}
static const NLFunctionEntry *
quantity_source_function(const NLSemanticContext *c, size_t id, size_t count,
                         NLSemanticTypeKind result)
{
    if (!c || !c->functions || !id || id > c->function_count ||
        count > NL_QUANTITY_MAX_ARGUMENTS)
        return NULL;
    const NLFunctionEntry *fn = &c->functions[id - 1];
    const NLTypeId type = nl_semantic_core_type(c, result);
    if (fn->kind != NL_CHECKED_REGISTERED_CALL || fn->count != count ||
        fn->result != type || !fn->body || !fn->body->syntax ||
        !fn->body->source || fn->body->count != count || fn->caller_effects ||
        fn->hidden_dependencies)
        return NULL;
    return fn;
}

const NLFunctionEntry *nl_quantity_usize_function(const NLSemanticContext *c,
                                                  size_t id, size_t count)
{
    const NLFunctionEntry *fn =
        quantity_source_function(c, id, count, NL_TYPE_USIZE);
    if (!fn)
        return NULL;
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    bool has_boolean = false;
    for (size_t i = 0; i < count; ++i) {
        if (!fn->parameters || !fn->body->parameter_names[i])
            return NULL;
        if (fn->parameters[i] == type)
            continue;
        if (count != NL_QUANTITY_MAX_ARGUMENTS || has_boolean ||
            fn->parameters[i] != boolean)
            return NULL;
        has_boolean = true;
    }
    return fn;
}

static const NLSyntaxNode *source_node(const NLFunctionBody *body,
                                       NLSyntaxKind kind, NLSourceSpan span)
{
    size_t count = 0;
    for (const NLSyntaxNode *s = body->syntax->nodes; s; s = s->owned_next) {
        if (++count > body->syntax->node_count)
            return NULL;
        const NLSyntaxView *v = nl_syntax_node_view(s);
        if (v && v->kind == kind && span_equal(v->span, span))
            return s;
    }
    return NULL;
}
static bool literal(const NLCheckedFragment *f, const NLSemanticContext *c,
                    const NLCheckedNodeView *n, const NLSyntaxNode *syntax,
                    size_t *number)
{
    const NLSyntaxView *s = nl_syntax_node_view(syntax);
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    NLSourceView text;
    if (!n || !s || s->kind != NL_SYNTAX_USIZE_LITERAL ||
        n->kind != NL_CHECKED_USIZE_LITERAL || n->type != type ||
        n->terminates || n->result_count != 1 || n->results[0].type != type ||
        !n->has_scalar_result || !n->scalar_result.known ||
        n->scalar_result.type != type || !span_equal(n->span, s->span) ||
        !plain(c, n->results[0].value, type, n->scalar_result.value) ||
        !nl_source_view(f->source, s->data.usize_digits, &text) || !text.length)
        return false;
    size_t parsed = 0;
    for (size_t i = 0; i < text.length; ++i) {
        const unsigned char ch = text.bytes[i];
        if (ch < '0' || ch > '9' || parsed > (SIZE_MAX - (ch - '0')) / 10)
            return false;
        parsed = parsed * 10 + ch - '0';
    }
    if (parsed != n->scalar_result.value)
        return false;
    *number = parsed;
    return true;
}
static bool same_binding(NLSemanticBindingView a, NLSemanticBindingView b)
{
    return a.type == b.type && a.place == b.place && a.value == b.value &&
           a.availability == b.availability;
}
static bool same_operand_place(NLSemanticPlaceView a, NLSemanticPlaceView b)
{
    return a.type == b.type && a.live && b.live &&
           a.incarnation == b.incarnation &&
           a.current_value == b.current_value && a.current_fact &&
           a.current_fact == b.current_fact && !a.governing_domain &&
           !b.governing_domain && !a.parent_aggregate && !b.parent_aggregate &&
           !a.parent_sum && !b.parent_sum;
}

bool nl_guarded_usize_same_current(const NLSemanticContext *entry,
                                   const NLSemanticContext *c,
                                   NLSymbolId formal)
{
    NLSemanticBindingView before, now;
    NLSemanticPlaceView a, b;
    return entry && entry != c &&
           nl_semantic_binding_view(entry, formal, &before) &&
           nl_semantic_binding_view(c, formal, &now) &&
           same_binding(before, now) &&
           nl_semantic_place_view(entry, before.place, &a) &&
           nl_semantic_place_view(c, now.place, &b) && same_operand_place(a, b);
}

static bool guard_current_copies(const NLSemanticContext *c, NLSymbolId formal,
                                 const NLCheckedNodeView *compared,
                                 const NLCheckedNodeView *used)
{
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    NLSemanticBindingView binding;
    NLSemanticPlaceView place;
    if (!nl_semantic_binding_view(c, formal, &binding) ||
        binding.type != type || binding.availability != NL_AVAILABLE ||
        !nl_semantic_place_view(c, binding.place, &place) || !place.live ||
        !place.current_fact || place.current_value != binding.value ||
        !quantity(c, binding.value, type) ||
        !quantity(c, compared->results[0].value, type) ||
        !quantity(c, used->results[0].value, type))
        return false;
    const NLSemanticValueView original = c->values[binding.value - 1];
    const NLSemanticValueView copies[] = {
        c->values[compared->results[0].value - 1],
        c->values[used->results[0].value - 1]};
    for (size_t i = 0; i < 2; ++i)
        if (copies[i].scalar_known != original.scalar_known ||
            copies[i].scalar_value != original.scalar_value)
            return false;
    return true;
}

bool nl_guarded_u8_operand(const NLCheckedFragment *f,
                           const NLSemanticContext *c, NLSymbolId formal,
                           NLCheckedNodeId operand)
{
    if (!f || !c || !formal || !f->if_parent || f->if_arm_index != 0 ||
        f->source != f->if_parent->source)
        return false;
    const NLCheckedFragment *parent = f->if_parent;
    const NLCheckedNodeView *choice =
        nl_checked_node_view(parent, f->if_parent_node);
    const NLCheckedNodeView *test =
        choice ? nl_checked_node_view(parent, choice->initializer) : NULL;
    const NLCheckedNodeView *left =
        test ? nl_checked_node_view(parent, test->first_argument) : NULL;
    const NLCheckedNodeView *bound =
        left ? nl_checked_node_view(parent, left->next_argument) : NULL;
    const NLCheckedNodeView *used = nl_checked_node_view(f, operand);
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    return choice && choice->kind == NL_CHECKED_IF &&
           choice->initializer < f->if_parent_node && test &&
           test->kind == NL_CHECKED_USIZE_LESS_THAN &&
           test->argument_count == 2 &&
           token(parent->source, test->name, "<") && left &&
           left->kind == NL_CHECKED_IDENTIFIER && left->symbol == formal &&
           left->value_use == NL_VALUE_COPIED && left->type == type &&
           left->result_count == 1 && left->results[0].type == type &&
           left->results[0].value <= f->branch_value_prefix && bound &&
           bound->kind == NL_CHECKED_USIZE_LITERAL && bound->type == type &&
           bound->result_count == 1 && bound->results[0].type == type &&
           !bound->next_argument &&
           bound->results[0].value <= f->branch_value_prefix &&
           bound->has_scalar_result && bound->scalar_result.known &&
           bound->scalar_result.type == type &&
           bound->scalar_result.value > 0 &&
           bound->scalar_result.value - 1 <= UINT8_MAX &&
           plain(c, bound->results[0].value, type,
                 bound->scalar_result.value) &&
           used && used->kind == NL_CHECKED_IDENTIFIER &&
           used->symbol == formal && used->value_use == NL_VALUE_COPIED &&
           used->type == type && used->result_count == 1 &&
           used->results[0].type == type && !used->next_argument &&
           guard_current_copies(c, formal, left, used);
}

static NLUsizeOperation guarded_operation(const NLSyntaxNode *syntax)
{
    const NLSyntaxView *source = nl_syntax_node_view(syntax);
    return source && source->kind == NL_SYNTAX_USIZE_MULTIPLICATION
               ? NL_USIZE_MULTIPLY
               : NL_USIZE_ADD;
}

/* One body-tail IF, one product on its true tail, and a literal fallback. */
static bool guarded_product_source(const NLFunctionEntry *fn,
                                   const NLSyntaxNode *choice,
                                   const NLSyntaxView *branch,
                                   const NLSyntaxNode *product)
{
    const NLSyntaxView *body =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    if (!body || body->kind != NL_SYNTAX_BLOCK || body->data.block.items ||
        body->data.block.tail != choice)
        return false;
    const NLSyntaxView *yes =
        nl_syntax_node_view(branch->data.conditional.then_block);
    const NLSyntaxView *no =
        nl_syntax_node_view(branch->data.conditional.else_block);
    if (!yes || yes->kind != NL_SYNTAX_BLOCK || yes->data.block.items ||
        yes->data.block.tail != product || !no || no->kind != NL_SYNTAX_BLOCK ||
        no->data.block.items)
        return false;
    const NLSyntaxView *fallback = nl_syntax_node_view(no->data.block.tail);
    return fallback && fallback->kind == NL_SYNTAX_USIZE_LITERAL;
}

static bool guard_shape(const NLCheckedFragment *f, const NLSemanticContext *c,
                        size_t function, NLSymbolId formal,
                        NLUsizeOperation operation, const NLSyntaxNode *syntax,
                        NLCheckedNodeId left, NLCheckedNodeId right,
                        size_t *limit, size_t *step)
{
    const NLFunctionEntry *fn = nl_quantity_usize_function(c, function, 1);
    const NLCheckedFragment *parent = f ? f->if_parent : NULL;
    const NLCheckedNodeView *choice =
        parent ? nl_checked_node_view(parent, f->if_parent_node) : NULL;
    const NLCheckedNodeView *test =
        choice ? nl_checked_node_view(parent, choice->initializer) : NULL;
    const NLCheckedNodeView *a =
        test ? nl_checked_node_view(parent, test->first_argument) : NULL;
    const NLCheckedNodeView *bound =
        a ? nl_checked_node_view(parent, a->next_argument) : NULL;
    const NLCheckedNodeView *x = f ? nl_checked_node_view(f, left) : NULL;
    const NLCheckedNodeView *k = f ? nl_checked_node_view(f, right) : NULL;
    const NLSyntaxView *arithmetic = nl_syntax_node_view(syntax);
    if (!fn || !f || !parent || !choice || !test || !a || !bound || !x || !k ||
        f->if_arm_index != 0 || f->source != parent->source ||
        f->source != fn->body->source || choice->kind != NL_CHECKED_IF ||
        test->kind != NL_CHECKED_USIZE_LESS_THAN ||
        choice->initializer >= f->if_parent_node || !arithmetic ||
        arithmetic->kind != arithmetic_operation[operation].syntax ||
        source_node(fn->body, arithmetic->kind, arithmetic->span) != syntax ||
        !formal || formal > c->binding_count ||
        a->kind != NL_CHECKED_IDENTIFIER || a->symbol != formal ||
        a->value_use != NL_VALUE_COPIED || a->result_count != 1 ||
        a->results[0].value > f->branch_value_prefix ||
        x->kind != NL_CHECKED_IDENTIFIER || x->symbol != formal ||
        x->value_use != NL_VALUE_COPIED || x->result_count != 1 ||
        !span_equal(
            x->span,
            nl_syntax_node_view(arithmetic->data.equality.left)->span) ||
        !token(f->source, x->name, fn->body->parameter_names[0]) ||
        !token(parent->source, a->name, fn->body->parameter_names[0]) ||
        !c->bindings[formal - 1].name ||
        strcmp(c->bindings[formal - 1].name, fn->body->parameter_names[0]) ||
        bound->next_argument || k->next_argument)
        return false;
    const NLSyntaxNode *if_source =
        source_node(fn->body, NL_SYNTAX_IF, choice->span);
    const NLSyntaxView *branch = nl_syntax_node_view(if_source);
    const NLSyntaxView *guard =
        branch ? nl_syntax_node_view(branch->data.conditional.condition) : NULL;
    if (!guard || guard->kind != NL_SYNTAX_USIZE_LESS_THAN ||
        !span_equal(guard->span, test->span) ||
        !span_equal(test->name, guard->data.equality.operator_span) ||
        !token(f->source, test->name, "<") ||
        !span_equal(a->span,
                    nl_syntax_node_view(guard->data.equality.left)->span) ||
        !literal(f, c, bound, guard->data.equality.right, limit) ||
        !literal(f, c, k, arithmetic->data.equality.right, step) || !*limit ||
        (operation == NL_USIZE_MULTIPLY
             ? !guarded_product_source(fn, if_source, branch, syntax) ||
                   !nl_usize_product_fits(*limit - 1, *step)
             : *step > SIZE_MAX - (*limit - 1)))
        return false;
    return guard_current_copies(c, formal, a, x);
}
bool nl_guarded_usize_permitted(const NLCheckedFragment *f,
                                const NLSemanticContext *c,
                                const NLSemanticContext *entry, size_t function,
                                NLSymbolId formal, const NLSyntaxNode *syntax,
                                NLCheckedNodeId left, NLCheckedNodeId right)
{
    size_t limit, step;
    return entry && entry != c &&
           guard_shape(f, c, function, formal, guarded_operation(syntax),
                       syntax, left, right, &limit, &step) &&
           nl_guarded_usize_same_current(entry, c, formal);
}
NLCheckStatus nl_guarded_usize_capture(NLCheckedFragment *f, NLCheckedNodeId id,
                                       const NLSyntaxNode *syntax,
                                       const NLSemanticContext *c,
                                       const NLSemanticContext *entry,
                                       size_t function, NLSymbolId formal)
{
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    const NLCheckedNodeView *left =
        n ? nl_checked_node_view(f, n->first_argument) : NULL;
    const NLUsizeOperation operation = guarded_operation(syntax);
    if (!n || !left || n->kind != arithmetic_operation[operation].checked ||
        !nl_guarded_usize_permitted(f, c, entry, function, formal, syntax,
                                    n->first_argument, left->next_argument))
        return NL_CHECK_INTERNAL_ERROR;
    NLUsizeAdditionProof *p = calloc(1, sizeof(*p));
    if (!p)
        return NL_CHECK_OUT_OF_MEMORY;
    p->guarded = true;
    p->operation = operation;
    p->syntax = syntax;
    p->context = f->context;
    p->guard_parent = f->if_parent;
    p->conditional = f->if_parent_node;
    p->function = function;
    p->formal = formal;
    p->guard_binding = c->bindings[formal - 1].view;
    p->guard_place = c->places[p->guard_binding.place - 1];
    (void)guard_shape(f, c, function, formal, operation, syntax,
                      n->first_argument, left->next_argument, &p->limit,
                      &p->step);
    const NLCheckedNodeView *right =
        nl_checked_node_view(f, left->next_argument);
    p->issued = (NLUsizeArithmeticView){
        .origin = f,
        .node = id,
        .type = n->type,
        .result = n->results[0].value,
        .span = n->span,
        .operator_span = n->name,
        .values = {left->results[0].value, right->results[0].value},
        .operands = {n->first_argument, left->next_argument}};
    p->next = f->usize_additions;
    f->usize_additions = p;
    f->destroy_usize_additions = destroy;
    return NL_CHECK_OK;
}
bool nl_usize_guarded_arithmetic(const NLCheckedFragment *f, NLCheckedNodeId id)
{
    const NLUsizeAdditionProof *p = find(f, id);
    return p && p->guarded;
}

static bool current_usize_copy(const NLSemanticContext *c,
                               const NLCheckedNodeView *node,
                               NLSemanticBindingView *binding,
                               NLSemanticPlaceView *place)
{
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    NLSemanticValueView value;
    if (!node || node->kind != NL_CHECKED_IDENTIFIER ||
        node->value_use != NL_VALUE_COPIED || node->type != type ||
        node->result_count != 1 || node->results[0].type != type ||
        !nl_semantic_binding_view(c, node->symbol, binding) ||
        binding->type != type || binding->availability != NL_AVAILABLE ||
        !nl_semantic_place_view(c, binding->place, place) || !place->live ||
        !place->current_fact || place->current_value != binding->value ||
        place->type != type || !quantity(c, binding->value, type) ||
        !nl_semantic_value_view(c, binding->value, &value))
        return false;
    return arithmetic_fact(c, node->results[0].value, type, value.scalar_known,
                           value.scalar_value);
}

static bool division_name(const NLCheckedFragment *f,
                          const NLSemanticContext *c,
                          const NLCheckedNodeView *node,
                          const NLSyntaxView *source)
{
    NLSemanticBindingView binding;
    NLSemanticPlaceView place;
    return source && source->kind == NL_SYNTAX_EXPR_NAME &&
           current_usize_copy(c, node, &binding, &place) &&
           token(f->source, source->data.name,
                 c->bindings[node->symbol - 1].name) &&
           span_equal(node->span, source->span) &&
           span_equal(node->name, source->data.name);
}

static bool ordinary_division_operand(const NLCheckedFragment *f,
                                      const NLSemanticContext *c,
                                      const NLCheckedNodeView *node,
                                      const NLSyntaxView *source, NLTypeId type)
{
    if (!node || !source || node->terminates || node->type != type ||
        node->result_count != 1 || node->results[0].type != type ||
        !span_equal(node->span, source->span))
        return false;
    if (source->kind == NL_SYNTAX_FIELD_DESIGNATOR)
        return field_dividend(f, c, node, source, type);
    if (source->kind == NL_SYNTAX_EXPR_NAME)
        return division_name(f, c, node, source);
    return quantity(c, node->results[0].value, type);
}

static bool division_operands(const NLCheckedFragment *f,
                              const NLSemanticContext *c,
                              const NLSyntaxNode *syntax, NLSyntaxKind kind,
                              NLCheckedNodeId left, NLCheckedNodeId right,
                              bool ordinary)
{
    const NLSyntaxView *s = nl_syntax_node_view(syntax);
    if (!s || s->kind != kind)
        return false;
    const NLSyntaxNode *a = s->data.equality.left, *b = s->data.equality.right;
    const NLCheckedNodeView *x = nl_checked_node_view(f, left);
    const NLCheckedNodeView *y = nl_checked_node_view(f, right);
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (ordinary)
        return ordinary_division_operand(f, c, x, nl_syntax_node_view(a),
                                         type) &&
               ordinary_division_operand(f, c, y, nl_syntax_node_view(b), type);
    size_t number;
    return (literal(f, c, x, a, &number) ||
            division_name(f, c, x, nl_syntax_node_view(a))) &&
           literal(f, c, y, b, &number);
}

bool nl_usize_division_operands(const NLCheckedFragment *f,
                                const NLSemanticContext *c,
                                const NLSyntaxNode *syntax,
                                NLCheckedNodeId left, NLCheckedNodeId right)
{
    return division_operands(f, c, syntax, NL_SYNTAX_USIZE_DIVISION, left,
                             right, false);
}

bool nl_ordinary_division_operands(const NLCheckedFragment *f,
                                   const NLSemanticContext *c,
                                   const NLSyntaxNode *syntax,
                                   NLCheckedNodeId left, NLCheckedNodeId right)
{
    const NLSyntaxView *source = nl_syntax_node_view(syntax);
    if (!source || (source->kind != NL_SYNTAX_USIZE_DIVISION &&
                    source->kind != NL_SYNTAX_USIZE_REMAINDER))
        return false;
    return division_operands(f, c, syntax, source->kind, left, right, true);
}

bool nl_usize_remainder_operands(const NLCheckedFragment *f,
                                 const NLSemanticContext *c,
                                 const NLSyntaxNode *syntax,
                                 NLCheckedNodeId left, NLCheckedNodeId right)
{
    return division_operands(f, c, syntax, NL_SYNTAX_USIZE_REMAINDER, left,
                             right, false);
}

static const NLFunctionEntry *
guarded_byte_source_call(const NLSource *source, const NLSemanticContext *c,
                         const NLSyntaxView *call, NLTypeId input,
                         NLTypeId result)
{
    if (!call || call->kind != NL_SYNTAX_EXPR_CALL ||
        !call->data.call.arguments ||
        nl_syntax_next_argument(call->data.call.arguments))
        return NULL;
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *fn = &c->functions[i];
        if (fn->kind == NL_CHECKED_REGISTERED_CALL && fn->count == 1 &&
            fn->parameters && fn->parameters[0] == input &&
            fn->result == result &&
            token(source, call->data.call.callee, fn->name))
            return fn;
    }
    return NULL;
}

static bool source_spans_match(const NLSource *source, NLSourceSpan a,
                               NLSourceSpan b)
{
    NLSourceView first, second;
    return nl_source_view(source, a, &first) &&
           nl_source_view(source, b, &second) &&
           first.length == second.length &&
           !memcmp(first.bytes, second.bytes, first.length);
}

static bool guarded_byte_source_name(const NLSource *source,
                                     const NLSyntaxNode *syntax,
                                     NLSourceSpan name)
{
    const NLSyntaxView *use = nl_syntax_node_view(syntax);
    return use && use->kind == NL_SYNTAX_EXPR_NAME &&
           source_spans_match(source, name, use->data.name);
}

/* Recognize the same one-Change body before checking the selector. The
 * checked entry still validates the actual scoped call and replays its Change.
 */
static bool guarded_byte_named_writer_source(const NLSource *source,
                                             const NLSemanticContext *c,
                                             NLSourceSpan callee, NLTypeId u8)
{
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *fn = &c->functions[i];
        if (!token(source, callee, fn->name))
            continue;
        if (fn->kind != NL_CHECKED_REGISTERED_CALL || !fn->body ||
            fn->count != 2 || !fn->parameters || fn->parameters[1] != u8 ||
            fn->result != u8 ||
            !nl_c17_scalar_ref(c, fn->parameters[0], u8, NL_ACCESS_WRITE) ||
            fn->caller_effects || fn->hidden_dependencies)
            return false;

        const NLFunctionBody *writer = fn->body;
        const NLSyntaxView *block =
            nl_syntax_node_view(nl_syntax_tree_root(writer->syntax));
        if (!block || block->kind != NL_SYNTAX_BLOCK)
            return false;
        const NLSyntaxNode *operation = block->data.block.tail;
        const NLSyntaxNode *item = block->data.block.items;
        if (item) {
            const NLSyntaxView *local = nl_syntax_node_view(item);
            if (!local || local->kind != NL_SYNTAX_BINDING ||
                nl_syntax_next_argument(item) ||
                !guarded_byte_source_name(writer->source, operation,
                                          local->data.binding.name))
                return false;
            operation = local->data.binding.initializer;
        }
        const NLSyntaxView *replace = nl_syntax_node_view(operation);
        if (!replace || replace->kind != NL_SYNTAX_EXPR_CALL ||
            replace->data.call.argument_count != 2 ||
            !token(writer->source, replace->data.call.callee, "replace"))
            return false;
        const NLSyntaxNode *first = replace->data.call.arguments;
        const NLSyntaxView *slot = nl_syntax_node_view(first);
        const NLSyntaxView *value =
            nl_syntax_node_view(nl_syntax_next_argument(first));
        return slot && slot->kind == NL_SYNTAX_EXPR_NAME && value &&
               value->kind == NL_SYNTAX_EXPR_NAME &&
               token(writer->source, slot->data.name,
                     writer->parameter_names[0]) &&
               token(writer->source, value->data.name,
                     writer->parameter_names[1]);
    }
    return false;
}

static const NLSyntaxView *guarded_byte_source_copy(const NLSource *source,
                                                    const NLSyntaxNode *item,
                                                    NLSourceSpan from)
{
    const NLSyntaxView *binding = nl_syntax_node_view(item);
    return binding && binding->kind == NL_SYNTAX_BINDING &&
                   guarded_byte_source_name(
                       source, binding->data.binding.initializer, from)
               ? binding
               : NULL;
}

static bool guarded_byte_source_unit(const NLSource *source,
                                     const NLSyntaxNode *syntax)
{
    const NLSyntaxView *unit = nl_syntax_node_view(syntax);
    return unit && unit->kind == NL_SYNTAX_EXPR_NAME &&
           token(source, unit->data.name, "unit");
}

static bool guarded_byte_source_return(const NLSource *source,
                                       const NLSyntaxNode *item,
                                       const NLSyntaxNode *tail)
{
    const NLSyntaxView *end = nl_syntax_node_view(item);
    return end && end->kind == NL_SYNTAX_RETURN && !tail &&
           !nl_syntax_next_argument(item) &&
           guarded_byte_source_unit(source, end->data.statement.expression);
}

/* The source walk locates the continuation for the pending selector. The
 * complete checked entry still proves every actual, formal and Copy. */
static const NLSyntaxNode *guarded_byte_readonly_end(const NLSource *source,
                                                     const NLSemanticContext *c,
                                                     const NLSyntaxNode *item,
                                                     NLSourceSpan field,
                                                     NLSourceSpan *result_copy)
{
    const NLSyntaxView *copy = guarded_byte_source_copy(source, item, field);
    const NLSourceSpan supplied = copy ? copy->data.binding.name : field;
    if (copy)
        item = nl_syntax_next_argument(item);
    const NLSyntaxView *use = nl_syntax_node_view(item);
    if (!use || (use->kind != NL_SYNTAX_BINDING &&
                 (result_copy || use->kind != NL_SYNTAX_STATEMENT)))
        return NULL;
    const bool scalar = use->kind == NL_SYNTAX_BINDING;
    const NLSyntaxView *call =
        nl_syntax_node_view(scalar ? use->data.binding.initializer
                                   : use->data.statement.expression);
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    const NLFunctionEntry *fn = guarded_byte_source_call(
        source, c, call, u8, scalar ? u8 : nl_semantic_unit_type(c));
    if (!fn || !fn->body || !fn->body->syntax || fn->caller_effects ||
        fn->hidden_dependencies ||
        !guarded_byte_source_name(source, call->data.call.arguments, supplied))
        return NULL;
    item = nl_syntax_next_argument(item);
    if (scalar) {
        const NLSyntaxView *result =
            guarded_byte_source_copy(source, item, use->data.binding.name);
        if (!result)
            return NULL;
        if (result_copy)
            *result_copy = result->data.binding.name;
        item = nl_syntax_next_argument(item);
    }
    return item;
}

static bool guarded_byte_source_final_copy(const NLSource *source,
                                           const NLSyntaxNode *item,
                                           const NLSyntaxNode *tail,
                                           NLSourceSpan from)
{
    return guarded_byte_source_copy(source, item, from) &&
           guarded_byte_source_return(source, nl_syntax_next_argument(item),
                                      tail);
}

static const NLSyntaxView *
guarded_byte_binding_initializer(const NLSyntaxView *binding)
{
    return binding && binding->kind == NL_SYNTAX_BINDING
               ? nl_syntax_node_view(binding->data.binding.initializer)
               : NULL;
}

static const NLSyntaxView *guarded_byte_choice_copy_source(
    const NLSource *source, const NLSyntaxNode *item, NLSourceSpan condition,
    NLSourceSpan from, const NLSourceSpan *displaced)
{
    const NLSyntaxView *picked = nl_syntax_node_view(item);
    const NLSyntaxView *choice = guarded_byte_binding_initializer(picked);
    if (!choice || choice->kind != NL_SYNTAX_IF ||
        !guarded_byte_source_name(source, choice->data.conditional.condition,
                                  condition))
        return NULL;
    const NLSyntaxView *yes =
        nl_syntax_node_view(choice->data.conditional.then_block);
    const NLSyntaxView *no =
        nl_syntax_node_view(choice->data.conditional.else_block);
    if (!yes || yes->kind != NL_SYNTAX_BLOCK || yes->data.block.items || !no ||
        no->kind != NL_SYNTAX_BLOCK || no->data.block.items ||
        !guarded_byte_source_name(source, yes->data.block.tail, from))
        return NULL;
    const NLSyntaxView *fallback = nl_syntax_node_view(no->data.block.tail);
    if (!fallback ||
        (fallback->kind != NL_SYNTAX_U8_LITERAL &&
         (!displaced ||
          !guarded_byte_source_name(source, no->data.block.tail, *displaced))))
        return NULL;
    return guarded_byte_source_copy(source, nl_syntax_next_argument(item),
                                    picked->data.binding.name);
}

/* Qualify the existing numeric conversion in the actual caller. All of the
 * resulting Copy, comparison and arm evidence is checked again in the plan. */
static const NLSyntaxView *guarded_byte_result_use_source(
    const NLSource *source, const NLSemanticContext *c,
    const NLSyntaxNode *item, const NLSyntaxNode *tail, NLSourceSpan copied,
    NLSourceSpan displaced, bool *retained_report)
{
    const NLSyntaxView *binding = nl_syntax_node_view(item);
    const NLSyntaxView *widen = guarded_byte_binding_initializer(binding);
    if (!widen || widen->kind != NL_SYNTAX_EXPR_CALL ||
        widen->data.call.argument_count != 1 ||
        !token(source, widen->data.call.callee, "usize") ||
        !guarded_byte_source_name(source, widen->data.call.arguments, copied))
        return NULL;
    item = nl_syntax_next_argument(item);
    const NLSourceSpan amount = binding->data.binding.name;
    if (guarded_byte_source_final_copy(source, item, tail, amount))
        return widen;

    const NLSyntaxView *verdict = nl_syntax_node_view(item);
    const NLSyntaxView *test = guarded_byte_binding_initializer(verdict);
    if (!test ||
        (test->kind != NL_SYNTAX_USIZE_LESS_THAN &&
         test->kind != NL_SYNTAX_USIZE_EQUALITY) ||
        !guarded_byte_source_name(source, test->data.equality.left, amount))
        return NULL;
    const NLSyntaxView *limit = nl_syntax_node_view(test->data.equality.right);
    if (!limit || limit->kind != NL_SYNTAX_USIZE_LITERAL)
        return NULL;
    item = nl_syntax_next_argument(item);
    const NLSourceSpan condition = verdict->data.binding.name;
    if (guarded_byte_source_final_copy(source, item, tail, condition))
        return widen;

    const NLSyntaxView *retained =
        guarded_byte_source_copy(source, item, condition);
    if (retained)
        item = nl_syntax_next_argument(item);
    const NLSyntaxView *selected = guarded_byte_choice_copy_source(
        source, item, condition, copied, &displaced);
    if (!selected)
        return NULL;
    item = nl_syntax_next_argument(nl_syntax_next_argument(item));
    if (!retained && guarded_byte_source_return(source, item, tail))
        return widen;
    NLSourceSpan consumed;
    item = guarded_byte_readonly_end(source, c, item,
                                     selected->data.binding.name, &consumed);
    if (retained) {
        if (!item ||
            !guarded_byte_choice_copy_source(
                source, item, retained->data.binding.name, consumed, NULL))
            return NULL;
        item = nl_syntax_next_argument(nl_syntax_next_argument(item));
        if (!guarded_byte_source_return(source, item, tail))
            return NULL;
        *retained_report = true;
        return widen;
    }
    return guarded_byte_source_return(source, item, tail) ? widen : NULL;
}

typedef struct {
    size_t entry;
    const NLSyntaxView *count_binding;
    const NLSyntaxView *product;
    const NLSyntaxView *selector;
    const NLFunctionEntry *selector_function;
    const NLSyntaxView *widening;
    bool retained_report;
} GuardedByteWriterSource;

static bool guarded_byte_writer_source(const NLSemanticContext *,
                                       GuardedByteWriterSource *);

/* Match the retained source for the two pending calls. The complete entry
 * still validates the numeric guard, the actual loan, Change and Copies. */
static bool guarded_byte_writer_source(const NLSemanticContext *c,
                                       GuardedByteWriterSource *out)
{
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    NLTypeId descriptor = 0;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLTypeEntry *type = &c->types[i];
        if (!type->view.field_count)
            continue;
        if (descriptor || !nl_c17_pair_type(c, i + 1, u8))
            return false;
        descriptor = i + 1;
    }
    if (!descriptor)
        return false;
    size_t main = 0;
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *fn = &c->functions[i];
        if (fn->kind == NL_CHECKED_REGISTERED_CALL && fn->body && !fn->count &&
            fn->result == nl_semantic_unit_type(c) && !fn->caller_effects &&
            !fn->hidden_dependencies && !strcmp(fn->name, "main")) {
            main = i + 1;
            break;
        }
    }
    if (!main)
        return false;
    const NLFunctionBody *body = c->functions[main - 1].body;
    const NLSource *source = body->source;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(body->syntax));
    if (!root || root->kind != NL_SYNTAX_BLOCK)
        return false;
    const NLSyntaxNode *item = root->data.block.items;
    const NLSyntaxView *leading = nl_syntax_node_view(item);
    const NLSyntaxView *leading_value =
        leading && leading->kind == NL_SYNTAX_BINDING
            ? nl_syntax_node_view(leading->data.binding.initializer)
            : NULL;
    const bool early =
        leading_value && leading_value->kind == NL_SYNTAX_AGGREGATE;
    if (early)
        item = nl_syntax_next_argument(item);
    const NLSyntaxView *second =
        nl_syntax_node_view(nl_syntax_next_argument(item));
    const NLSyntaxView *second_value =
        second && second->kind == NL_SYNTAX_BINDING
            ? nl_syntax_node_view(second->data.binding.initializer)
            : NULL;
    const bool direct =
        second_value && second_value->kind == NL_SYNTAX_EXPR_CALL;
    if (early && !direct)
        return false;
    const NLSyntaxKind shape[] = {
        NL_SYNTAX_USIZE_LITERAL,
        direct ? NL_SYNTAX_USIZE_LITERAL : NL_SYNTAX_IF,
        NL_SYNTAX_EXPR_CALL,
        NL_SYNTAX_EXPR_CALL,
        NL_SYNTAX_AGGREGATE,
        NL_SYNTAX_LOCAL_WRITE_LOAN,
        NL_SYNTAX_FIELD_DESIGNATOR,
        NL_SYNTAX_FIELD_DESIGNATOR,
        NL_SYNTAX_EXPR_NAME};
    const NLSyntaxView *binding[sizeof(shape) / sizeof(shape[0])];
    const NLSyntaxView *init[sizeof(shape) / sizeof(shape[0])];
    if (early) {
        binding[4] = leading;
        init[4] = leading_value;
    }
    for (size_t i = direct ? 1 : 0; i < sizeof(shape) / sizeof(shape[0]); ++i) {
        if (early && i == 4)
            continue;
        binding[i] = nl_syntax_node_view(item);
        if (!binding[i] || binding[i]->kind != NL_SYNTAX_BINDING)
            return false;
        init[i] = nl_syntax_node_view(binding[i]->data.binding.initializer);
        if (!init[i] || init[i]->kind != shape[i])
            return false;
        item = nl_syntax_next_argument(item);
    }
    const NLFunctionEntry *product =
        guarded_byte_source_call(source, c, init[2], usize, usize);
    const NLFunctionEntry *selector =
        guarded_byte_source_call(source, c, init[3], usize, u8);
    if (init[4]->data.aggregate.count != 2 ||
        !token(source, init[4]->data.aggregate.type_name,
               c->types[descriptor - 1].name) ||
        !product || !product->body || product->caller_effects ||
        product->hidden_dependencies || !selector ||
        !guarded_byte_source_name(source, init[2]->data.call.arguments,
                                  binding[1]->data.binding.name) ||
        !guarded_byte_source_name(source, init[3]->data.call.arguments,
                                  binding[2]->data.binding.name))
        return false;

    const NLSourceSpan original = binding[4]->data.binding.name;
    const NLSyntaxView *loan = init[5];
    const NLSyntaxView *field = nl_syntax_node_view(loan->data.loan.source);
    const NLSyntaxView *block = nl_syntax_node_view(loan->data.loan.body);
    const NLSyntaxView *update =
        block && block->kind == NL_SYNTAX_BLOCK && !block->data.block.items
            ? nl_syntax_node_view(block->data.block.tail)
            : NULL;
    if (loan->data.loan.from_ptr || loan->data.loan.is_exclusive ||
        loan->data.loan.stability || !field ||
        field->kind != NL_SYNTAX_FIELD_DESIGNATOR || !update ||
        update->kind != NL_SYNTAX_EXPR_CALL ||
        update->data.call.argument_count != 2)
        return false;
    const bool inline_update =
        token(source, update->data.call.callee, "replace");
    if (!inline_update &&
        (direct || !guarded_byte_named_writer_source(
                       source, c, update->data.call.callee, u8)))
        return false;
    const NLSyntaxNode *writer = update->data.call.arguments;
    if (!guarded_byte_source_name(source, writer, loan->data.loan.binding) ||
        !guarded_byte_source_name(source, nl_syntax_next_argument(writer),
                                  binding[3]->data.binding.name) ||
        !source_spans_match(source, original,
                            field->data.field_designator.base) ||
        !source_spans_match(source, original,
                            init[6]->data.field_designator.base) ||
        !source_spans_match(source, original,
                            init[7]->data.field_designator.base) ||
        !source_spans_match(source, field->data.field_designator.field,
                            init[6]->data.field_designator.field) ||
        source_spans_match(source, field->data.field_designator.field,
                           init[7]->data.field_designator.field) ||
        !guarded_byte_source_name(source, binding[8]->data.binding.initializer,
                                  binding[5]->data.binding.name))
        return false;
    const NLSyntaxNode *tail = root->data.block.tail;
    const NLSyntaxView *widening = NULL;
    bool retained_report = false;
    if (!guarded_byte_source_return(source, item, tail)) {
        bool observed = false;
        for (size_t i = 6; i <= 8; ++i) {
            NLSourceSpan copied;
            const NLSyntaxNode *end = guarded_byte_readonly_end(
                source, c, item, binding[i]->data.binding.name, &copied);
            if (!end)
                continue;
            if (!guarded_byte_source_return(source, end, tail)) {
                widening = guarded_byte_result_use_source(
                    source, c, end, tail, copied, binding[8]->data.binding.name,
                    &retained_report);
                if (!widening)
                    continue;
            }
            observed = true;
            break;
        }
        if (!observed)
            return false;
    }
    *out = (GuardedByteWriterSource){.entry = main,
                                     .count_binding = binding[1],
                                     .product = init[2],
                                     .selector = init[3],
                                     .selector_function = selector,
                                     .widening = widening,
                                     .retained_report = retained_report};
    return true;
}

bool nl_guarded_byte_descriptor_source(const NLSemanticContext *c,
                                       size_t selector, size_t *entry,
                                       NLSourceSpan *site)
{
    GuardedByteWriterSource writer;
    if (!selector || selector > c->function_count ||
        !guarded_byte_writer_source(c, &writer) ||
        writer.selector_function != &c->functions[selector - 1])
        return false;
    *entry = writer.entry;
    *site = writer.selector->span;
    return true;
}
