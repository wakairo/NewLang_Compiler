#ifndef NEWLANG_ARRAY4_SOURCE_INTERNAL_H
#define NEWLANG_ARRAY4_SOURCE_INTERNAL_H

#include "newlang/syntax.h"
#include <string.h>

typedef struct {
    const NLSyntaxNode *read, *projection, *base, *index;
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
static inline bool nl_array4_discard_source(const NLSource *source,
                                            const NLSyntaxView *loan,
                                            NLArray4ReadSource *out)
{
    if (!loan || loan->kind != NL_SYNTAX_LOCAL_READ_LOAN ||
        loan->data.loan.from_ptr || loan->data.loan.is_exclusive ||
        loan->data.loan.access != NL_ACCESS_READ)
        return false;
    const NLSyntaxView *body = nl_syntax_node_view(loan->data.loan.body);
    if (!body || body->kind != NL_SYNTAX_BLOCK ||
        body->data.block.item_count != 1)
        return false;
    const NLSyntaxView *tail = nl_syntax_node_view(body->data.block.tail);
    const NLSyntaxView *item = nl_syntax_node_view(body->data.block.items);
    if (!tail || tail->kind != NL_SYNTAX_EXPR_NAME ||
        !nl_array4_word(source, tail->data.name, "unit") || !item ||
        item->kind != NL_SYNTAX_STATEMENT)
        return false;
    const NLSyntaxNode *read = item->data.statement.expression;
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
        *out = (NLArray4ReadSource){read, projection, base, index};
    return true;
}
#endif
