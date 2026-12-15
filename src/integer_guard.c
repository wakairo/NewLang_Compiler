#include "control.h"
#include "integer_guard_internal.h"
#include "ordinary_integer_internal.h"
#include "scalar_comparison_internal.h"

static bool contains(NLSourceSpan outer, NLSourceSpan inner)
{
    return outer.start_byte <= inner.start_byte &&
           inner.end_byte <= outer.end_byte;
}

/* Cross a retained IF or ordinary Result arm on its actual checked edge. */
const NLCheckedFragment *nl_integer_guard_parent(const NLCheckedFragment *arm,
                                                 NLCheckedNodeId *site,
                                                 size_t *index)
{
    const NLCheckedFragment *parent = arm->if_parent;
    if (parent) {
        *site = arm->if_parent_node;
        *index = arm->if_arm_index;
        return nl_checked_if_arm(parent, *site, *index) == arm ? parent : NULL;
    }
    parent = arm->result_match_parent;
    if (!parent)
        return NULL;
    *site = arm->result_match_node;
    *index = arm->result_match_arm_index;
    const NLCheckedNodeView *match = nl_checked_node_view(parent, *site);
    const NLCheckedNodeView *input =
        match ? nl_checked_node_view(parent, match->initializer) : NULL;
    return match && match->kind == NL_CHECKED_MATCH && !match->borrowed_match &&
                   match->item_count == 2 && *index < match->item_count &&
                   input &&
                   nl_ordinary_result_type(parent->context, input->type) &&
                   nl_checked_match_arm(parent, *site, *index) == arm
               ? parent
               : NULL;
}

/* Qualify value IDs by the actual fragment before following Copy origins.
 * Disjoint arms can allocate the same numeric ID. CHECK supplies its current
 * lexical ancestry and replay authenticates each crossing in that ancestry. */
static NLValueId copy_origin(const NLCheckedFragment **owner,
                             const NLSemanticContext *world, NLValueId value,
                             NLTypeId type)
{
    const NLCheckedFragment *f = *owner;
    NLSemanticValueView current;
    if (!nl_guard_scalar_value(world, value, type, &current))
        return 0;
    for (size_t depth = 0; depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedFragment *parent =
            f->if_parent ? f->if_parent : f->result_match_parent;
        if (parent && value <= f->branch_value_prefix) {
            f = parent;
            continue;
        }
        const NLCheckedNodeView *copy = NULL;
        for (size_t i = 0; i < f->count; ++i) {
            const NLCheckedNodeView *n = &f->nodes[i];
            if (n->kind == NL_CHECKED_IDENTIFIER && n->type == type &&
                n->value_use == NL_VALUE_COPIED && n->result_count == 1 &&
                n->results[0].value == value) {
                copy = n;
                break;
            }
        }
        if (!copy) {
            *owner = f;
            return value;
        }
        NLSemanticValueView original;
        if (copy->copied_from >= value ||
            !nl_guard_scalar_value(world, copy->copied_from, type, &original) ||
            original.scalar_known != current.scalar_known ||
            original.scalar_value != current.scalar_value)
            return 0;
        value = copy->copied_from;
    }
    return 0;
}

static const NLCheckedField *field_version(const NLCheckedFragment *f,
                                           NLValueId value)
{
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        if (n->kind == NL_CHECKED_FIELD_READ &&
            n->value_use == NL_VALUE_COPIED && n->result_count == 1 &&
            n->results[0].value == value && n->field.present &&
            n->field.dependency_compatible &&
            n->field.access == NL_ACCESS_READ && n->field.child_fact)
            return &n->field;
    }
    return NULL;
}

static bool same_observation(const NLCheckedFragment *f,
                             const NLSemanticContext *world,
                             const NLCheckedNodeView *operand,
                             const NLCheckedFragment *owner,
                             const NLCheckedNodeView *compared, bool assertion)
{
    const NLTypeId type = compared->type;
    if (operand->type != type || operand->result_count != 1 ||
        operand->results[0].type != type)
        return false;
    const NLValueId a = copy_origin(&f, world, operand->results[0].value, type);
    const NLValueId b =
        copy_origin(&owner, world, compared->results[0].value, type);
    if (!a || !b)
        return false;
    if (a == b && f == owner)
        return true;
    if (!assertion)
        return false;
    const NLCheckedField *x = field_version(f, a);
    const NLCheckedField *y = field_version(owner, b);
    return x && y && x->parent == y->parent && x->child == y->child &&
           x->parent_incarnation == y->parent_incarnation &&
           x->child_incarnation == y->child_incarnation &&
           x->child_fact == y->child_fact && x->old_value == y->old_value;
}

/* A Copy of an evaluated Bool can carry its comparison. A call or join with
 * no matching comparison in the lexical graph supplies no such fact. */
static NLCheckedNodeId comparison_for(const NLCheckedFragment **owner,
                                      const NLSemanticContext *world,
                                      NLCheckedNodeId condition)
{
    const NLCheckedNodeView *n = nl_checked_node_view(*owner, condition);
    const NLTypeId boolean = nl_semantic_core_type(world, NL_TYPE_BOOL);
    if (!n || n->type != boolean || n->result_count != 1 ||
        n->results[0].type != boolean)
        return 0;
    const NLValueId value =
        copy_origin(owner, world, n->results[0].value, boolean);
    if (!value)
        return 0;
    for (NLCheckedNodeId i = 1; i <= (*owner)->count; ++i) {
        const NLCheckedNodeView *test = nl_checked_node_view(*owner, i);
        if ((nl_checked_usize_comparison_kind(test->kind) ||
             test->kind == NL_CHECKED_INTEGER_BINARY) &&
            test->result_count == 1 && test->results[0].value == value)
            return i;
    }
    return 0;
}

static const NLScalarComparison opposite[] = {
    [NL_COMPARE_EQUAL] = NL_COMPARE_UNEQUAL,
    [NL_COMPARE_UNEQUAL] = NL_COMPARE_EQUAL,
    [NL_COMPARE_LESS] = NL_COMPARE_GREATER_EQUAL,
    [NL_COMPARE_LESS_EQUAL] = NL_COMPARE_GREATER,
    [NL_COMPARE_GREATER] = NL_COMPARE_LESS_EQUAL,
    [NL_COMPARE_GREATER_EQUAL] = NL_COMPARE_LESS};
static const NLScalarComparison swapped[] = {
    [NL_COMPARE_EQUAL] = NL_COMPARE_EQUAL,
    [NL_COMPARE_UNEQUAL] = NL_COMPARE_UNEQUAL,
    [NL_COMPARE_LESS] = NL_COMPARE_GREATER,
    [NL_COMPARE_LESS_EQUAL] = NL_COMPARE_GREATER_EQUAL,
    [NL_COMPARE_GREATER] = NL_COMPARE_LESS,
    [NL_COMPARE_GREATER_EQUAL] = NL_COMPARE_LESS_EQUAL};

typedef enum {
    FIND_COMPARISON,
    EXCLUDE_VALUE,
    UPPER_BOUND
} GuardQuestion;
typedef struct {
    const NLCheckedFragment *fragment;
    const NLCheckedNodeView *operand;
    GuardQuestion question;
    size_t bound;
} GuardQuery;

static bool comparison_answers(const NLCheckedFragment *owner,
                               const NLSemanticContext *world,
                               NLCheckedNodeId site, size_t arm,
                               const GuardQuery *query)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(owner, site);
    const bool assertion = choice->kind == NL_CHECKED_ASSERT;
    if (assertion) {
        NLSourceView name;
        if (arm || choice->type != nl_semantic_unit_type(world) ||
            choice->terminates || choice->result_count ||
            choice->argument_count ||
            !nl_source_view(owner->source, choice->name, &name) ||
            name.length != sizeof("assert") - 1 ||
            memcmp(name.bytes, "assert", sizeof("assert") - 1))
            return false;
    }
    if (arm > 1 || choice->initializer >= site ||
        (query->question == UPPER_BOUND && !assertion))
        return false;
    const NLCheckedNodeId comparison =
        comparison_for(&owner, world, choice->initializer);
    const NLCheckedNodeView *test = nl_checked_node_view(owner, comparison);
    if (!test)
        return false;
    const NLScalarComparison op =
        test->kind == NL_CHECKED_INTEGER_BINARY
            ? nl_comparison_read(owner->source, test->name)
            : nl_checked_usize_comparison(owner->source, test);
    const NLCheckedNodeView *left =
        nl_checked_node_view(owner, test->first_argument);
    const NLTypeId type = left ? left->type : 0;
    const NLTypeId boolean = nl_semantic_core_type(world, NL_TYPE_BOOL);
    NLSemanticTypeView t;
    NLCheckedUsizeOperands operands;
    if (!nl_semantic_type_view(world, type, &t) ||
        !nl_checked_usize_operands(owner, comparison, test, type, &operands) ||
        op == NL_COMPARE_INVALID || test->results[0].type != boolean ||
        (nl_checked_usize_comparison_kind(test->kind) &&
         t.kind != NL_TYPE_USIZE))
        return false;
    const NLIntegerType *integer = nl_integer_kind(t.kind);
    if (!nl_integer_representation(integer) ||
        (integer->family == NL_INTEGER_MODULAR && op != NL_COMPARE_EQUAL &&
         op != NL_COMPARE_UNEQUAL) ||
        (query->question == UPPER_BOUND && t.kind != NL_TYPE_USIZE))
        return false;
    const NLCheckedNodeView *nodes[] = {operands.left, operands.right};
    NLSemanticValueView values[2], result;
    const uint64_t mask = nl_integer_mask(integer);
    const size_t sign = (size_t)nl_integer_sign(integer);
    for (size_t i = 0; i < 2; ++i) {
        if (nodes[i]->result_count != 1 || nodes[i]->results[0].type != type ||
            !nl_guard_scalar_value(world, nodes[i]->results[0].value, type,
                                   &values[i]) ||
            values[i].scalar_value > mask)
            return false;
        /* The sign-bit transform orders width-bit signed values by their
         * mathematical value without performing signed arithmetic. */
        values[i].scalar_value ^= sign;
    }
    if (!nl_guard_scalar_value(world, test->results[0].value, boolean,
                               &result) ||
        !nl_checked_comparison_result(op, test, operands, boolean, &values[0],
                                      &values[1], &result))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLSemanticValueView bound = values[1 - i];
        if (!bound.scalar_known ||
            (query->operand &&
             !same_observation(query->fragment, world, query->operand, owner,
                               nodes[i], assertion)))
            continue;
        if (query->question == FIND_COMPARISON)
            return true;
        const NLScalarComparison edge_op = arm ? opposite[op] : op;
        const NLScalarComparison relation = i ? swapped[edge_op] : edge_op;
        if (query->question == EXCLUDE_VALUE) {
            if (query->bound <= mask &&
                !nl_comparison_truth(relation, query->bound ^ sign,
                                     bound.scalar_value))
                return true;
        } else if ((relation == NL_COMPARE_LESS &&
                    (!bound.scalar_value ||
                     bound.scalar_value - 1 <= query->bound)) ||
                   ((relation == NL_COMPARE_LESS_EQUAL ||
                     relation == NL_COMPARE_EQUAL) &&
                    bound.scalar_value <= query->bound)) {
            return true;
        }
    }
    return false;
}

/* Return the expression evaluated by an ordinary block item. */
static NLCheckedNodeId item_input(const NLCheckedFragment *f,
                                  NLCheckedNodeId id)
{
    const NLCheckedNodeView *item = nl_checked_node_view(f, id);
    if (!item || item->terminates)
        return 0;
    if (item->kind == NL_CHECKED_BLOCK)
        return id;
    if ((item->kind == NL_CHECKED_STATEMENT ||
         item->kind == NL_CHECKED_BINDING) &&
        item->initializer < id)
        return item->initializer;
    return 0;
}

static bool guard_answers(const NLCheckedFragment *owner,
                          const NLSemanticContext *world, NLCheckedNodeId site,
                          size_t arm, const GuardQuery *query, size_t depth);

static bool normal_assertions(const NLCheckedFragment *f,
                              const NLSemanticContext *world,
                              NLCheckedNodeId site, const GuardQuery *query,
                              size_t depth)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, site);
    return node &&
           (node->kind == NL_CHECKED_ASSERT ||
            node->kind == NL_CHECKED_BLOCK) &&
           guard_answers(f, world, site, 0, query, depth);
}

static bool guard_answers(const NLCheckedFragment *owner,
                          const NLSemanticContext *world, NLCheckedNodeId site,
                          size_t arm, const GuardQuery *query, size_t depth)
{
    const NLCheckedNodeView *n = nl_checked_node_view(owner, site);
    if (!n || depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    if (n->kind == NL_CHECKED_IF || n->kind == NL_CHECKED_ASSERT)
        return comparison_answers(owner, world, site, arm, query);
    if (n->kind != NL_CHECKED_BLOCK || n->terminates || arm)
        return false;
    /* Every sequenced item preceding normal completion was executed. Do not
     * descend through a branch, a call, or the arguments of another operation.
     */
    NLCheckedNodeId item = n->first_item;
    for (size_t i = 0; item && i < n->item_count; ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(owner, item);
        if (!v || item <= site || (v->next_item && v->next_item <= item))
            return false;
        if (normal_assertions(owner, world, item_input(owner, item), query,
                              depth + 1))
            return true;
        item = v->next_item;
    }
    return n->tail > site &&
           normal_assertions(owner, world, n->tail, query, depth + 1);
}

bool nl_integer_guard_at(const NLCheckedFragment *f, const NLSemanticContext *c,
                         NLCheckedNodeId site, size_t arm, NLIntegerGuard *out)
{
    const GuardQuery query = {.question = FIND_COMPARISON};
    if (!guard_answers(f, c, site, arm, &query, 0))
        return false;
    *out = (NLIntegerGuard){.owner = f, .site = site, .arm = arm};
    return true;
}

bool nl_integer_guard_excludes(const NLIntegerGuard *g,
                               const NLCheckedFragment *f,
                               const NLSemanticContext *c,
                               const NLCheckedNodeView *operand,
                               size_t excluded)
{
    const GuardQuery query = {f, operand, EXCLUDE_VALUE, excluded};
    return operand && guard_answers(g->owner, c, g->site, g->arm, &query, 0);
}

bool nl_integer_guard_upper(const NLIntegerGuard *g, const NLCheckedFragment *f,
                            const NLSemanticContext *c,
                            const NLCheckedNodeView *operand, size_t upper)
{
    const GuardQuery query = {f, operand, UPPER_BOUND, upper};
    return guard_answers(g->owner, c, g->site, g->arm, &query, 0);
}

static bool later_item(const NLCheckedFragment *f, NLCheckedNodeId block_id,
                       NLCheckedNodeId guard, NLCheckedNodeId site)
{
    const NLCheckedNodeView *block = nl_checked_node_view(f, block_id);
    const NLCheckedNodeView *use = nl_checked_node_view(f, site);
    if (!block || block->kind != NL_CHECKED_BLOCK || !use ||
        !contains(block->span, use->span))
        return false;
    bool after = false;
    NLCheckedNodeId item = block->first_item;
    for (size_t i = 0; item && i < block->item_count; ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, item);
        if (!n || (n->next_item && n->next_item <= item))
            return false;
        if (after && contains(n->span, use->span))
            return true;
        after |= item_input(f, item) == guard;
        item = n->next_item;
    }
    const NLCheckedNodeView *tail = nl_checked_node_view(f, block->tail);
    return after && tail && contains(tail->span, use->span);
}

static bool other_arm_returns(const NLCheckedFragment *f, NLCheckedNodeId site,
                              size_t arm, const NLCheckedFragment *body)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(f, site);
    if (!body || arm > 1 || !choice || choice->normal_arms != 1)
        return false;
    const NLCheckedFragment *normal = nl_checked_if_arm(f, site, arm);
    const NLCheckedFragment *other = nl_checked_if_arm(f, site, 1 - arm);
    const NLCheckedNodeView *live =
        normal ? nl_checked_node_view(normal, normal->root) : NULL;
    const NLCheckedNodeView *ended =
        other ? nl_checked_node_view(other, other->root) : NULL;
    return live && !live->terminates && ended && ended->terminates &&
           nl_control_exits_only_return(other->exits, body->function_target);
}

bool nl_integer_guard_dominates(const NLIntegerGuard *g,
                                const NLCheckedFragment *f,
                                NLCheckedNodeId site,
                                const NLCheckedFragment *body)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(g->owner, g->site);
    if (!choice || g->arm > 1)
        return false;
    const NLCheckedNodeView *use = nl_checked_node_view(f, site);
    size_t index = 2;
    for (size_t depth = 0; f != g->owner; ++depth) {
        if (depth >= NL_SEMANTIC_MAX_DEPTH || f == body)
            return false;
        f = nl_integer_guard_parent(f, &site, &index);
        if (!f)
            return false;
    }
    if (g->continuation_block)
        return (choice->kind != NL_CHECKED_IF ||
                other_arm_returns(f, g->site, g->arm, body)) &&
               later_item(f, g->continuation_block, g->site, site);
    if (choice->kind != NL_CHECKED_IF)
        return false;
    if (site == g->site && index == g->arm)
        return true;
    /* A sole-normal replay in the owner represents the same original arm. */
    const NLCheckedNodeView *replay = nl_checked_node_view(f, choice->tail);
    const NLCheckedFragment *normal = nl_checked_if_arm(f, g->site, g->arm);
    const NLCheckedNodeView *root =
        normal ? nl_checked_node_view(normal, normal->root) : NULL;
    return choice->normal_arms == 1 && root && !root->terminates && replay &&
           replay->kind == NL_CHECKED_BLOCK && use &&
           root->span.start_byte == replay->span.start_byte &&
           root->span.end_byte == replay->span.end_byte &&
           contains(replay->span, use->span);
}

static bool prior_guard(const NLCheckedFragment *edge, NLCheckedNodeId site,
                        const NLCheckedFragment *body, const GuardQuery *query)
{
    const NLSemanticContext *world = edge->context;
    size_t arm = 2;
    for (size_t depth = 0; edge && depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedNodeView *use = nl_checked_node_view(edge, site);
        if (!use)
            return false;
        if (arm < 2 && use->kind == NL_CHECKED_IF &&
            guard_answers(edge, world, site, arm, query, 0))
            return true;
        for (NLCheckedNodeId b = 1; b <= edge->count; ++b) {
            const NLCheckedNodeView *block = nl_checked_node_view(edge, b);
            if (block->kind != NL_CHECKED_BLOCK ||
                !contains(block->span, use->span))
                continue;
            NLCheckedNodeId item = block->first_item;
            for (size_t i = 0; item && i < block->item_count; ++i) {
                const NLCheckedNodeView *n = nl_checked_node_view(edge, item);
                if (!n || (n->next_item && n->next_item <= item) ||
                    n->span.start_byte >= use->span.start_byte)
                    break;
                const NLCheckedNodeId init = item_input(edge, item);
                const NLCheckedNodeView *expression =
                    nl_checked_node_view(edge, init);
                if (expression && later_item(edge, b, init, site)) {
                    if (expression->kind == NL_CHECKED_IF) {
                        for (size_t j = 0; j < 2; ++j)
                            if (other_arm_returns(edge, init, j, body) &&
                                guard_answers(edge, world, init, j, query, 0))
                                return true;
                    } else if (guard_answers(edge, world, init, 0, query, 0)) {
                        return true;
                    }
                }
                item = n->next_item;
            }
        }
        if (edge == body)
            break;
        edge = nl_integer_guard_parent(edge, &site, &arm);
    }
    return false;
}

bool nl_integer_replay_excludes(const NLCheckedFragment *f, NLCheckedNodeId id,
                                const NLCheckedFragment *body,
                                const NLCheckedNodeView *operand,
                                size_t excluded)
{
    const GuardQuery query = {f, operand, EXCLUDE_VALUE, excluded};
    return operand && prior_guard(f, id, body, &query);
}

bool nl_integer_replay_upper(const NLCheckedFragment *f, NLCheckedNodeId id,
                             const NLCheckedNodeView *operand, size_t upper)
{
    const GuardQuery query = {f, operand, UPPER_BOUND, upper};
    return operand && prior_guard(f, id, NULL, &query);
}
