#ifndef NEWLANG_TEST_OWNER_CALL_H
#define NEWLANG_TEST_OWNER_CALL_H
#include "newlang/checked.h"
/* What a call of a receiver `(ptr<T>, Allocation, LifetimeDomain) -> unit` did,
 * read from the public evidence of its checked body. A formal is the
 * first binding after the actual that has the same value. */
typedef struct {
    bool present; /* such a call, whose body ended the root it was given */
    NLValueId inputs[3];
    NLSymbolId donor[3], parameters[3];
    NLPlaceId root;
    NLIncarnationId incarnation;
    NLBackingRegionId region;
    NLDomainId domain;
    size_t root_reads; /* references that the body made from the pointer */
} OwnerCall;

static inline OwnerCall owner_call(const NLCheckedFragment *f,
                                   NLCheckedNodeId id)
{
    const OwnerCall none = {0};
    OwnerCall o = {0};
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    const NLCheckedFragment *body = nl_checked_call_body(f, id);
    NLSemanticSnapshot s;
    if (!n || n->kind != NL_CHECKED_REGISTERED_CALL || !n->body_backed ||
        n->argument_count != 3 || n->result_count || !body ||
        nl_checked_context(body) != c || !nl_semantic_snapshot(c, &s))
        return none;
    NLSemanticValueView values[3];
    NLCheckedNodeId argument = n->first_argument;
    for (size_t i = 0; i < 3; ++i) {
        const NLCheckedNodeView *arg = nl_checked_node_view(f, argument);
        NLSemanticTypeView type;
        if (!arg || arg->kind != NL_CHECKED_IDENTIFIER ||
            arg->result_count != 1 ||
            !nl_semantic_type_view(c, arg->type, &type) ||
            (i == 2 ? arg->type != nl_semantic_domain_type(c)
                    : type.kind != (i ? NL_TYPE_ALLOCATION : NL_TYPE_PTR)) ||
            !nl_semantic_value_view(c, arg->results[0].value, &values[i]))
            return none;
        o.inputs[i] = arg->results[0].value;
        o.donor[i] = arg->symbol;
        for (size_t b = s.bindings; b > arg->symbol; --b) {
            NLSemanticBindingView formal;
            if (nl_semantic_binding_view(c, b, &formal) &&
                formal.value == o.inputs[i])
                o.parameters[i] = b;
        }
        argument = arg->next_argument;
    }
    if (argument || !o.parameters[0] || !o.parameters[1] || !o.parameters[2])
        return none;
    o.root = values[0].reference.place;
    o.incarnation = values[0].reference.incarnation;
    o.region = values[1].allocation_region;
    o.domain = values[2].domain;
    for (size_t i = 1; i <= nl_checked_node_count(body); ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(body, i);
        o.present |= v->kind == NL_CHECKED_DESTROY &&
                     v->lifetime_place == o.root &&
                     v->lifetime_incarnation == o.incarnation;
        o.root_reads +=
            v->kind == NL_CHECKED_REF_FROM_PTR && v->lifetime_place == o.root;
    }
    return o.present ? o : none;
}
#endif
