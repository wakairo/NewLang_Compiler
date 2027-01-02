#ifndef NEWLANG_PURE_U8_INTERNAL_H
#define NEWLANG_PURE_U8_INTERNAL_H

#include "guarded_usize_internal.h"
#include "h_origin_internal.h"
#include "integer_guard_internal.h"
#include "newlang/parser.h"
#include "numeric_conversion_internal.h"
#include "scalar_view_internal.h"

static bool predicate_value_at(const NLSemanticContext *c,
                               const NLCheckedNodeView *n,
                               NLSemanticValueView *v)
{
    return n && !n->terminates && n->result_count == 1 &&
           n->results[0].type == n->type &&
           nl_semantic_value_view(c, n->results[0].value, v) &&
           copy_if_plain(*v, n->type) &&
           (!n->has_scalar_result ||
            (n->scalar_result.type == n->type &&
             n->scalar_result.known == v->scalar_known &&
             n->scalar_result.value == v->scalar_value));
}

static inline bool predicate_value(const NLCheckedFragment *f,
                                   const NLCheckedNodeView *n,
                                   NLSemanticValueView *v)
{
    return predicate_value_at(nl_checked_context(f), n, v);
}

static bool predicate_name(const NLCheckedFragment *f, NLSourceSpan span,
                           const char *name)
{
    NLSourceView text;
    return name && nl_source_view(nl_checked_source(f), span, &text) &&
           text.length && text.length == strlen(name) &&
           !memcmp(text.bytes, name, text.length);
}

static bool predicate_return_exit(const NLCheckedFragment *owner,
                                  const NLCheckedNodeView *ret,
                                  const NLCheckedNodeView *value,
                                  size_t ordinal, const NLControlTarget *target)
{
    const NLControlExitView *x = nl_control_exit_view(owner->exits, ordinal);
    return ret && value && ret->kind == NL_CHECKED_RETURN && ret->terminates &&
           !ret->result_count && !ret->next_item &&
           ret->returned.type == value->type &&
           ret->returned.value == value->results[0].value && x &&
           x->kind == NL_EXIT_RETURN && x->target == target && x->count == 1 &&
           !x->source_owner && !x->source_node && !x->source_target &&
           x->values[0].type == ret->returned.type &&
           x->values[0].value == ret->returned.value;
}

#endif
