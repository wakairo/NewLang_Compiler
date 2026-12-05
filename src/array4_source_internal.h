#ifndef NEWLANG_ARRAY4_SOURCE_INTERNAL_H
#define NEWLANG_ARRAY4_SOURCE_INTERNAL_H

#include "newlang/syntax.h"
#include <string.h>

typedef struct {
    const NLSyntaxNode *read, *projection, *base, *index, *match;
} NLArray4ReadSource;

static inline bool nl_array4_word(const NLSource *source, NLSourceSpan span,
                                  const char *word)
{
    NLSourceView text;
    return nl_source_view(source, span, &text) && text.length == strlen(word) &&
           !memcmp(text.bytes, word, text.length);
}

/* Recognize the candidate structure. Lookup, operand types, bounds and the
 * actual loan/child relation are checked after parsing. */
static inline bool nl_array4_read_source(const NLSource *source,
                                         const NLSyntaxView *loan,
                                         NLArray4ReadSource *out)
{
    if (!loan || loan->kind != NL_SYNTAX_LOCAL_READ_LOAN ||
        loan->data.loan.from_ptr || loan->data.loan.is_exclusive ||
        loan->data.loan.access != NL_ACCESS_READ)
        return false;
    const NLSyntaxView *body = nl_syntax_node_view(loan->data.loan.body);
    if (!body || body->kind != NL_SYNTAX_BLOCK)
        return false;
    const NLSyntaxView *tail = nl_syntax_node_view(body->data.block.tail);
    const NLSyntaxView *item = nl_syntax_node_view(body->data.block.items);
    if (!item || (tail && (tail->kind != NL_SYNTAX_EXPR_NAME ||
                           !nl_array4_word(source, tail->data.name, "unit"))))
        return false;
    const NLSyntaxNode *read, *match = NULL;
    if (body->data.block.item_count == 1 && item->kind == NL_SYNTAX_STATEMENT) {
        read = item->data.statement.expression;
        const NLSyntaxView *m = nl_syntax_node_view(read);
        if (m && m->kind == NL_SYNTAX_MATCH) {
            match = read;
            read = m->data.match.scrutinee;
        }
    } else if (body->data.block.item_count == 2 &&
               item->kind == NL_SYNTAX_BINDING) {
        match = item->data.binding.initializer;
        const NLSyntaxView *m = nl_syntax_node_view(match);
        const NLSyntaxView *statement = nl_syntax_node_view(
            nl_syntax_next_argument(body->data.block.items));
        const NLSyntaxView *use =
            statement && statement->kind == NL_SYNTAX_STATEMENT
                ? nl_syntax_node_view(statement->data.statement.expression)
                : NULL;
        NLSourceView binding, used;
        if (!m || m->kind != NL_SYNTAX_MATCH || !use ||
            use->kind != NL_SYNTAX_EXPR_NAME ||
            !nl_source_view(source, item->data.binding.name, &binding) ||
            !nl_source_view(source, use->data.name, &used) ||
            binding.length != used.length ||
            memcmp(binding.bytes, used.bytes, binding.length))
            return false;
        read = m->data.match.scrutinee;
    } else {
        return false;
    }
    const NLSyntaxView *r = nl_syntax_node_view(read);
    if (!r || r->kind != NL_SYNTAX_EXPR_CALL ||
        r->data.call.argument_count != 1 ||
        !nl_array4_word(source, r->data.call.callee, "read"))
        return false;
    const NLSyntaxNode *projection = r->data.call.arguments;
    const NLSyntaxView *p = nl_syntax_node_view(projection);
    if (!p || p->kind != NL_SYNTAX_EXPR_CALL ||
        p->data.call.argument_count != 2 ||
        !nl_array4_word(source, p->data.call.callee, "array_element"))
        return false;
    const NLSyntaxNode *base = p->data.call.arguments;
    const NLSyntaxNode *index = nl_syntax_next_argument(base);
    if (!base || !index || nl_syntax_next_argument(index) ||
        nl_syntax_next_argument(projection))
        return false;
    if (out)
        *out = (NLArray4ReadSource){read, projection, base, index, match};
    return true;
}

/* The bounded value arms return a literal or the actual bound payload.
 * Variant selection, payload typing and the join belong to ordinary CHECK. */
static inline const NLSyntaxView *nl_array4_match_tail(const NLSource *source,
                                                       const NLSyntaxView *arm,
                                                       size_t variant)
{
    if (!arm || arm->kind != NL_SYNTAX_MATCH_ARM)
        return NULL;
    const NLSyntaxView *body = nl_syntax_node_view(arm->data.arm.body);
    if (!body || body->kind != NL_SYNTAX_BLOCK || body->data.block.item_count)
        return NULL;
    const NLSyntaxView *tail = nl_syntax_node_view(body->data.block.tail);
    if (!tail)
        return NULL;
    if (variant == 1 && !arm->data.arm.payload &&
        nl_array4_word(source, arm->data.arm.variant, "None") &&
        tail->kind == NL_SYNTAX_U8_LITERAL)
        return tail;
    if (variant == 2 && arm->data.arm.payload && !arm->data.arm.wildcard &&
        nl_array4_word(source, arm->data.arm.variant, "Some") &&
        tail->kind == NL_SYNTAX_EXPR_NAME)
        return tail;
    return NULL;
}

typedef struct {
    NLArray4ReadSource read;
    const NLSyntaxNode *array, *destination, *loan, *some, *write, *replace;
    struct {
        const NLSyntaxNode *item, *field, *discard;
    } post[2];
} NLArray4UpdateSource;

typedef enum {
    NL_ARRAY4_UPDATE_DEFER_COVERAGE,
    NL_ARRAY4_UPDATE_REQUIRE_COVERAGE,
} NLArray4UpdateCoverage;

static inline bool nl_array4_source_site(NLSourceSpan span,
                                         const NLSyntaxNode *node)
{
    const NLSyntaxView *view = nl_syntax_node_view(node);
    return view && span.start_byte == view->span.start_byte &&
           span.end_byte == view->span.end_byte;
}

static inline const NLSyntaxView *nl_array4_syntax(const NLSyntaxNode *node,
                                                   NLSyntaxKind kind)
{
    const NLSyntaxView *v = nl_syntax_node_view(node);
    return v && v->kind == kind ? v : NULL;
}

static inline bool nl_array4_same_name(const NLSource *source, NLSourceSpan a,
                                       NLSourceSpan b)
{
    NLSourceView x, y;
    return nl_source_view(source, a, &x) && nl_source_view(source, b, &y) &&
           x.length == y.length && !memcmp(x.bytes, y.bytes, x.length);
}

static inline bool nl_array4_unit_tail(const NLSource *source,
                                       const NLSyntaxView *block)
{
    const NLSyntaxView *tail =
        nl_array4_syntax(block->data.block.tail, NL_SYNTAX_EXPR_NAME);
    return tail && nl_array4_word(source, tail->data.name, "unit");
}

static inline bool nl_array4_write_source(const NLSource *source,
                                          const NLSyntaxView *arm,
                                          NLSourceSpan destination,
                                          NLArray4UpdateSource *shape)
{
    const NLSyntaxView *body =
        nl_array4_syntax(arm->data.arm.body, NL_SYNTAX_BLOCK);
    if (!arm->data.arm.payload || arm->data.arm.wildcard || !body ||
        body->data.block.item_count != 1)
        return false;
    const NLSyntaxView *tail =
        nl_array4_syntax(body->data.block.tail, NL_SYNTAX_EXPR_NAME);
    const NLSyntaxView *item =
        nl_array4_syntax(body->data.block.items, NL_SYNTAX_STATEMENT);
    if (!tail ||
        !nl_array4_same_name(source, tail->data.name, arm->data.arm.binding) ||
        !item)
        return false;
    const NLSyntaxView *write = nl_array4_syntax(
        item->data.statement.expression, NL_SYNTAX_LOCAL_WRITE_LOAN);
    if (!write || write->data.loan.from_ptr || write->data.loan.is_exclusive ||
        write->data.loan.stability ||
        write->data.loan.access != NL_ACCESS_WRITE)
        return false;
    const NLSyntaxView *field =
        nl_array4_syntax(write->data.loan.source, NL_SYNTAX_FIELD_DESIGNATOR);
    const NLSyntaxView *inner =
        nl_array4_syntax(write->data.loan.body, NL_SYNTAX_BLOCK);
    if (!field ||
        !nl_array4_same_name(source, destination,
                             field->data.field_designator.base) ||
        !inner || inner->data.block.item_count != 1 ||
        !nl_array4_unit_tail(source, inner))
        return false;
    const NLSyntaxView *discard =
        nl_array4_syntax(inner->data.block.items, NL_SYNTAX_STATEMENT);
    const NLSyntaxView *replace =
        discard ? nl_array4_syntax(discard->data.statement.expression,
                                   NL_SYNTAX_EXPR_CALL)
                : NULL;
    if (!replace || replace->data.call.argument_count != 2 ||
        !nl_array4_word(source, replace->data.call.callee, "replace"))
        return false;
    const NLSyntaxNode *arg = replace->data.call.arguments;
    const NLSyntaxView *ref = nl_array4_syntax(arg, NL_SYNTAX_EXPR_NAME);
    const NLSyntaxView *value =
        nl_array4_syntax(nl_syntax_next_argument(arg), NL_SYNTAX_EXPR_NAME);
    if (!ref || !value ||
        !nl_array4_same_name(source, ref->data.name,
                             write->data.loan.binding) ||
        !nl_array4_same_name(source, value->data.name, arm->data.arm.binding))
        return false;
    shape->write = item->data.statement.expression;
    shape->replace = discard->data.statement.expression;
    return true;
}

/* A deliberately closed source slice of §17.32.7. This locates the
 * operands only. The ordinary checker resolves every use and diagnoses
 * missing and duplicate arms before checking their bodies. Consumers of
 * checked evidence require the complete source form as well. */
static inline bool nl_array4_update_body(const NLSource *source,
                                         const NLSyntaxView *body,
                                         NLArray4UpdateCoverage coverage,
                                         NLArray4UpdateSource *out)
{
    if (!body || body->kind != NL_SYNTAX_BLOCK ||
        body->data.block.item_count < 5 || body->data.block.item_count > 7 ||
        (body->data.block.tail && !nl_array4_unit_tail(source, body)))
        return false;
    const NLSyntaxNode *first = body->data.block.items;
    const NLSyntaxNode *second = nl_syntax_next_argument(first);
    const NLSyntaxView *a = nl_array4_syntax(first, NL_SYNTAX_BINDING);
    const NLSyntaxView *b = nl_array4_syntax(second, NL_SYNTAX_BINDING);
    if (!a || !b)
        return false;
    const bool array_first = nl_array4_syntax(a->data.binding.initializer,
                                              NL_SYNTAX_ARRAY4_CONSTRUCTOR);
    const NLSyntaxView *array = array_first ? a : b;
    const NLSyntaxView *dst = array_first ? b : a;
    if (!nl_array4_syntax(array->data.binding.initializer,
                          NL_SYNTAX_ARRAY4_CONSTRUCTOR))
        return false;
    NLArray4UpdateSource shape = {.array = array_first ? first : second,
                                  .destination = array_first ? second : first};
    const NLSyntaxView *aggregate =
        nl_array4_syntax(dst->data.binding.initializer, NL_SYNTAX_AGGREGATE);
    if (!aggregate || aggregate->data.aggregate.count != 2)
        return false;
    for (const NLSyntaxNode *n = aggregate->data.aggregate.fields; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *field = nl_array4_syntax(n, NL_SYNTAX_FIELD);
        if (!field || !nl_array4_syntax(field->data.binding.initializer,
                                        NL_SYNTAX_U8_LITERAL))
            return false;
    }
    const NLSyntaxNode *statement = nl_syntax_next_argument(second);
    const NLSyntaxView *stmt = nl_array4_syntax(statement, NL_SYNTAX_STATEMENT);
    if (!stmt)
        return false;
    shape.loan = stmt->data.statement.expression;
    const NLSyntaxView *loan = nl_syntax_node_view(shape.loan);
    if (!nl_array4_read_source(source, loan, &shape.read) ||
        !shape.read.match || loan->data.loan.stability)
        return false;
    const NLSyntaxView *operand =
        nl_array4_syntax(loan->data.loan.source, NL_SYNTAX_EXPR_NAME);
    if (!operand || !nl_array4_same_name(source, array->data.binding.name,
                                         operand->data.name))
        return false;
    const NLSyntaxView *match = nl_syntax_node_view(shape.read.match);
    size_t some_count = 0;
    for (const NLSyntaxNode *n = match->data.match.arms; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *arm = nl_array4_syntax(n, NL_SYNTAX_MATCH_ARM);
        if (!arm)
            return false;
        if (nl_array4_word(source, arm->data.arm.variant, "Some")) {
            if (!nl_array4_write_source(source, arm, dst->data.binding.name,
                                        &shape))
                return false;
            shape.some = n;
            ++some_count;
        } else if (!nl_array4_match_tail(source, arm, 1)) {
            return false;
        }
    }
    if (coverage == NL_ARRAY4_UPDATE_REQUIRE_COVERAGE &&
        (match->data.match.arm_count != 2 || some_count != 1))
        return false;
    const NLSyntaxNode *n = nl_syntax_next_argument(statement);
    const NLSyntaxView *fields[2];
    const NLSyntaxView *bindings[2] = {NULL};
    for (size_t i = 0; i < 2; ++i, n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *post = nl_syntax_node_view(n);
        if (!post)
            return false;
        shape.post[i].item = n;
        if (post->kind == NL_SYNTAX_BINDING) {
            bindings[i] = post;
            shape.post[i].field = post->data.binding.initializer;
        } else if (post->kind == NL_SYNTAX_STATEMENT) {
            shape.post[i].field = post->data.statement.expression;
        } else {
            return false;
        }
        fields[i] =
            nl_array4_syntax(shape.post[i].field, NL_SYNTAX_FIELD_DESIGNATOR);
        if (!fields[i] ||
            !nl_array4_same_name(source, dst->data.binding.name,
                                 fields[i]->data.field_designator.base))
            return false;
    }
    if (nl_array4_same_name(source, fields[0]->data.field_designator.field,
                            fields[1]->data.field_designator.field))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        if (!bindings[i])
            continue;
        const NLSyntaxView *drop = nl_array4_syntax(n, NL_SYNTAX_STATEMENT);
        const NLSyntaxView *use =
            drop ? nl_array4_syntax(drop->data.statement.expression,
                                    NL_SYNTAX_EXPR_NAME)
                 : NULL;
        if (!use || !nl_array4_same_name(source, use->data.name,
                                         bindings[i]->data.binding.name))
            return false;
        shape.post[i].discard = n;
        n = nl_syntax_next_argument(n);
    }
    if (n)
        return false;
    if (out)
        *out = shape;
    return true;
}

static inline bool nl_array4_update_unit(const NLSource *source,
                                         const NLSyntaxView *unit)
{
    if (unit->kind != NL_SYNTAX_FUNCTION_UNIT ||
        unit->data.function_unit.count != 2)
        return false;
    const NLSyntaxNode *first = unit->data.function_unit.declarations;
    const NLSyntaxView *decl = nl_array4_syntax(first, NL_SYNTAX_AVS_STRUCT);
    const NLSyntaxView *fn =
        nl_array4_syntax(nl_syntax_next_argument(first), NL_SYNTAX_FUNCTION);
    const NLSyntaxView *result =
        fn ? nl_array4_syntax(fn->data.function.result, NL_SYNTAX_TYPE_NAME)
           : NULL;
    return decl && decl->data.avs_struct.count == 2 && fn &&
           !fn->data.function.count && result &&
           nl_array4_word(source, result->data.name, "unit") &&
           nl_array4_update_body(source,
                                 nl_syntax_node_view(fn->data.function.body),
                                 NL_ARRAY4_UPDATE_DEFER_COVERAGE, NULL);
}
#endif
