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
#endif
