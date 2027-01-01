#include "control.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "integer_guard_internal.h"
#include "linear_facts.h"
#include "numeric_conversion_internal.h"
#include "ordinary_integer_internal.h"
#include "scalar_comparison_internal.h"

#include <stdlib.h>

struct NLIntegerSpanBounds {
    const NLCheckedNodeView *loan, *source;
    const NLSemanticValueView *span;
    bool direct_point, nested;
    NLIntegerRangeRefine refine;
    void *path;
};

/* The world of a fragment. While the outermost one is checked, the world that
 * it shares with the functions that it calls is still another one. */
const NLSemanticContext *nl_fragment_world(const NLCheckedFragment *f)
{
    const NLCheckedFragment *root = f;
    while (root->value_caller && root->value_caller->context == f->context)
        root = root->value_caller;
    return root->unfinished ? root->unfinished : f->context;
}

static bool contains(NLSourceSpan outer, NLSourceSpan inner)
{
    return outer.start_byte <= inner.start_byte &&
           inner.end_byte <= outer.end_byte;
}

/* Cross a retained IF, ordinary Copy sum arm, or exact loop entry on its
 * actual checked edge. An entry edge adds no predicate of its own. */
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
    if (!parent) {
        parent = arm->scalar_loop_owner;
        if (!parent)
            return nl_h_origin_copy_parent(arm, site, index);
        NLScalarLoopView loop;
        if (!nl_control_scalar_loop(parent, arm->scalar_loop_site, &loop) ||
            loop.body != arm)
            return NULL;
        *site = loop.site;
        *index = NL_INTEGER_GUARD_JOIN;
        return parent;
    }
    *site = arm->result_match_node;
    *index = arm->result_match_arm_index;
    const NLCheckedNodeView *match = nl_checked_node_view(parent, *site);
    const NLCheckedNodeView *input =
        match ? nl_checked_node_view(parent, match->initializer) : NULL;
    NLTypeId sum = input ? input->type : 0;
    NLSemanticTypeView ref;
    if (sum && match->borrowed_match)
        sum = nl_semantic_type_view(nl_fragment_world(parent), sum, &ref) &&
                      ref.kind == NL_TYPE_REF && !ref.is_exclusive
                  ? ref.target
                  : 0;
    return match && match->kind == NL_CHECKED_MATCH &&
                   *index < match->item_count &&
                   nl_ordinary_sum_type(nl_fragment_world(parent), sum) &&
                   nl_checked_match_arm(parent, *site, *index) == arm
               ? parent
               : NULL;
}

const NLCheckedFragment *nl_logical_right_arm(const NLCheckedFragment *f,
                                              NLCheckedNodeId id,
                                              size_t *decisive,
                                              NLCheckedNodeId *right)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    if (!choice || choice->kind != NL_CHECKED_IF || choice->normal_arms != 2 ||
        choice->terminates || choice->result_count != 1)
        return NULL;
    const size_t stop = nl_logical_decisive_arm(f->source, choice->name);
    if (stop >= 2)
        return NULL;
    const NLTypeId boolean =
        nl_semantic_core_type(nl_fragment_world(f), NL_TYPE_BOOL);
    const NLCheckedNodeView *condition =
        nl_checked_node_view(f, choice->initializer);
    if (!condition || choice->initializer >= id || choice->type != boolean ||
        condition->type != boolean || condition->result_count != 1 ||
        condition->span.end_byte > choice->name.start_byte)
        return NULL;

    const NLCheckedFragment *arms[2];
    NLCheckedNodeId tails[2];
    for (size_t i = 0; i < 2; ++i) {
        arms[i] = nl_checked_if_arm(f, id, i);
        const NLCheckedNodeView *root =
            arms[i] ? nl_checked_node_view(arms[i], arms[i]->root) : NULL;
        const NLCheckedNodeView *block =
            root ? nl_checked_node_view(arms[i], root->initializer) : NULL;
        const NLCheckedNodeView *tail =
            block ? nl_checked_node_view(arms[i], block->tail) : NULL;
        if (!root || root->kind != NL_CHECKED_IF_ARM || root->terminates ||
            !block || block->kind != NL_CHECKED_BLOCK || block->first_item ||
            block->item_count || !tail || tail->type != boolean ||
            tail->terminates || tail->result_count != 1)
            return NULL;
        if (i == stop) {
            NLSemanticValueView v;
            if (tail->kind != NL_CHECKED_SHORT_CIRCUIT_BOOL ||
                tail->span.start_byte != choice->name.start_byte ||
                tail->span.end_byte != choice->name.end_byte ||
                !nl_guard_scalar_value(arms[i]->context, tail->results[0].value,
                                       boolean, &v) ||
                !v.scalar_known || v.scalar_value != (stop == 0))
                return NULL;
        } else if (tail->span.start_byte < choice->name.end_byte ||
                   tail->span.end_byte != choice->span.end_byte)
            return NULL;
        tails[i] = block->tail;
    }
    *decisive = stop;
    *right = tails[1 - stop];
    return arms[1 - stop];
}

static const NLCheckedFragment *range_parent(const NLCheckedFragment *f)
{
    if (f->if_parent)
        return f->if_parent;
    if (f->result_match_parent)
        return f->result_match_parent;
    if (f->grant_parent)
        return f->grant_parent;
    return f->scalar_loop_owner;
}

static const NLCheckedFragment *function_fragment(const NLCheckedFragment *f)
{
    const NLCheckedFragment *parent = f;
    for (size_t i = 0; parent && i < NL_SEMANTIC_MAX_DEPTH; ++i) {
        f = parent;
        parent = range_parent(f);
    }
    return f;
}

/* What was proved of this body holds for this call of it only. */
void nl_asked_caller(const NLCheckedFragment *f)
{
    for (size_t i = 0; f && !f->value_caller && i < NL_SEMANTIC_MAX_DEPTH; ++i)
        f = range_parent(f);
    if (f)
        ((NLCheckedFragment *)f)->asked_caller = true;
}

/* The body of this call when it issued the result of the call. */
static const NLCheckedFragment *
value_callee(const NLCheckedFragment *f, NLCheckedNodeId call, NLValueId value)
{
    for (size_t i = 0; i < f->body_count; ++i)
        if (f->body_calls[i] == call)
            return f->bodies[i]->value_caller == f &&
                           !f->bodies[i]->paths_closed &&
                           value > f->bodies[i]->caller_values
                       ? f->bodies[i]
                       : NULL;
    return NULL;
}

/* The package that this evaluation copied. A place that changes gets another
 * package, so two reads of one package found the same contents. */
static NLValueId copy_source(const NLCheckedNodeView *n)
{
    if (n->value_use != NL_VALUE_COPIED || n->result_count != 1)
        return 0;
    return n->kind == NL_CHECKED_IDENTIFIER || n->kind == NL_CHECKED_LINK_READ
               ? n->copied_from
           : n->kind == NL_CHECKED_FIELD_READ && n->field.present
               ? n->field.old_value
               : 0;
}

/* Qualify value IDs by the actual fragment before following Copy origins.
 * Disjoint arms can allocate the same numeric ID. CHECK supplies its current
 * lexical ancestry and replay authenticates each crossing in that ancestry.
 * A result can come from a callee and be a Copy of one of its actuals. The
 * formals of the home function itself stay opaque, for every actual. */
/* A Copy carries a scalar, or the variant of an ordinary sum. */
static bool carried_value(const NLSemanticContext *world, NLValueId value,
                          NLTypeId type, NLSemanticValueView *out)
{
    return nl_ordinary_copy_sum_type(world, type)
               ? nl_semantic_value_view(world, value, out) && out->type == type
               : nl_guard_scalar_value(world, value, type, out);
}

/* The package owns its part. The number in it is the same. */
static bool carried_part(const NLSemanticContext *world, NLValueId value,
                         NLTypeId type, NLSemanticValueView *out)
{
    if (nl_ordinary_copy_sum_type(world, type))
        return carried_value(world, value, type, out);
    if (!nl_semantic_value_view(world, value, out))
        return false;
    out->aggregate_owner = out->sum_owner = 0;
    return nl_plain_scalar(*out, type);
}

/* It issues an integer of its own, and does not pass one on. */
static bool integer_operation(NLCheckedKind kind)
{
    switch (kind) {
    case NL_CHECKED_NUMERIC_CONVERSION:
    case NL_CHECKED_SPAN_LENGTH:
    case NL_CHECKED_STORAGE_LEN:
    case NL_CHECKED_INTEGER_LITERAL:
    case NL_CHECKED_USIZE_LITERAL:
    case NL_CHECKED_U8_LITERAL:
    case NL_CHECKED_U16_LITERAL:
    case NL_CHECKED_INTEGER_BINARY:
    case NL_CHECKED_INTEGER_NEGATION:
    case NL_CHECKED_USIZE_ADDITION:
    case NL_CHECKED_USIZE_SUBTRACTION:
    case NL_CHECKED_USIZE_MULTIPLICATION:
    case NL_CHECKED_USIZE_DIVISION:
    case NL_CHECKED_USIZE_REMAINDER:
        return true;
    default:
        return false;
    }
}

/* A Copy of a package issues its parts right after itself. A part has the
 * value of the same part of the package that was copied. */
static NLValueId copied_part(const NLCheckedFragment *f,
                             const NLSemanticContext *world, NLValueId value,
                             NLTypeId type)
{
    const NLCheckedNodeView *package = NULL;
    /* The later nodes have most of the newer values. */
    for (NLCheckedNodeId id = nl_checked_package_copy(f, 0); id;
         id = nl_checked_package_copy(f, id)) {
        const NLCheckedNodeView *const n = &f->nodes[id - 1];
        if (n->results[0].value < value && n->type != type &&
            (!package || n->results[0].value > package->results[0].value) &&
            copy_source(n) &&
            (nl_ordinary_copy_product_type(world, n->type) ||
             nl_ordinary_copy_sum_type(world, n->type)))
            package = n;
    }
    return package && copy_source(package) < package->results[0].value
               ? nl_sem_copied_part(world, copy_source(package),
                                    value - package->results[0].value)
               : 0;
}

/* What a question finds depends on the order and the number of the facts and
 * the relations that are tried. So a search that knows more can still miss what
 * a plainer one finds. A function is therefore checked with the plain search
 * first. Only if that does not accept it, it is checked once more from the
 * beginning, and then the wide search answers every question of it and of the
 * functions that it calls. The proof of a relation asks as its function does.
 */
static bool searches_wide(const NLCheckedFragment *f)
{
    return function_fragment(f)->wide;
}

/* The place of a value in a package of members, from the outside in. */
enum {
    PART_DEPTH = 4
};
#define HEAP_LENGTH_PART SIZE_MAX
typedef struct {
    size_t depth, fields[PART_DEPTH];
} ValuePart;

static bool find_part(const NLSemanticContext *world, NLValueId package,
                      NLValueId value, ValuePart *part)
{
    NLSemanticValueView v;
    if (part->depth == PART_DEPTH ||
        !nl_semantic_value_view(world, package, &v))
        return false;
    if (nl_heap_array_type(world, v.type) && v.length_value == value) {
        part->fields[part->depth++] = HEAP_LENGTH_PART;
        return true;
    }
    if (!nl_ordinary_copy_product_type(world, v.type) &&
        !(v.field_count && world->types[v.type - 1].view.owns_heap))
        return false;
    const size_t at = part->depth++;
    for (size_t i = 0; i < v.field_count; ++i) {
        part->fields[at] = i;
        if (v.fields[i] == value ||
            (v.fields[i] && find_part(world, v.fields[i], value, part)))
            return true;
    }
    part->depth = at;
    return false;
}

/* The body gave a package with this value in it to its caller. */
static bool returned_part(const NLCheckedFragment *body,
                          const NLSemanticContext *world, NLValueId value)
{
    const NLCheckedNodeView *const root =
        nl_checked_node_view(body, body->root);
    const NLValueId result = !root                     ? 0
                             : root->terminates        ? root->returned.value
                             : root->result_count == 1 ? root->results[0].value
                                                       : 0;
    ValuePart part = {0};
    return result && find_part(world, result, value, &part);
}

/* The body of a call that left this Copy in a place of its caller, or gave this
 * part of its result. */
static const NLCheckedFragment *storing_callee(const NLCheckedFragment *f,
                                               const NLSemanticContext *world,
                                               NLValueId value, NLTypeId type)
{
    for (size_t i = f->body_count; i-- > 0;) {
        const NLCheckedFragment *const body = f->bodies[i];
        if (body->value_caller != f || value <= body->caller_values)
            continue;
        if (body->paths_closed)
            return NULL;
        for (size_t j = 0; j < body->count; ++j) {
            const NLCheckedNodeView *const n = &body->nodes[j];
            if (n->type == type && n->results[0].value == value &&
                copy_source(n))
                return body;
        }
        return copied_part(body, world, value, type) ||
                       returned_part(body, world, value) ||
                       storing_callee(body, world, value, type)
                   ? body
                   : NULL;
    }
    return NULL;
}

static NLValueId copy_origin_from(const NLCheckedFragment *home,
                                  const NLCheckedFragment **owner,
                                  const NLSemanticContext *world,
                                  NLValueId value, NLTypeId type)
{
    const NLCheckedFragment *f = *owner;
    NLSemanticValueView current;
    if (!carried_part(world, value, type, &current))
        return 0;
    for (size_t depth = 0; depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedFragment *parent = range_parent(f);
        if (parent && value <= f->branch_value_prefix) {
            f = parent;
            continue;
        }
        if (f->value_caller && f != home && value <= f->caller_values) {
            nl_asked_caller(f);
            f = f->value_caller;
            continue;
        }
        const NLCheckedNodeView *copy = NULL;
        const NLCheckedFragment *callee = NULL;
        NLValueId part = 0;
        bool issued = false;
        for (NLCheckedNodeId id = nl_checked_issued(f, value, 0);
             id && !copy && !callee && !part;
             id = nl_checked_issued(f, value, id)) {
            const NLCheckedNodeView *n = &f->nodes[id - 1];
            if (n->type != type || n->result_count != 1)
                continue;
            issued |= integer_operation(n->kind);
            if (n->kind == NL_CHECKED_IDENTIFIER &&
                n->value_use == NL_VALUE_COPIED)
                copy = n;
            else if (n->kind == NL_CHECKED_REGISTERED_CALL)
                callee = value_callee(f, id, value);
            else
                part = copy_source(n);
        }
        if (!copy && !callee && !part && !issued)
            callee = storing_callee(f, world, value, type);
        if (callee) {
            f = callee;
            continue;
        }
        NLSemanticValueView original;
        if (!copy) {
            /* A read copied the part that the place then held. */
            if (!part && !issued)
                part = copied_part(f, world, value, type);
            if (part && part < value &&
                carried_part(world, part, type, &original) &&
                original.variant == current.variant &&
                original.scalar_known == current.scalar_known &&
                original.scalar_value == current.scalar_value) {
                value = part;
                continue;
            }
            *owner = f;
            return value;
        }
        if (copy->copied_from >= value ||
            !carried_value(world, copy->copied_from, type, &original) ||
            original.variant != current.variant ||
            original.scalar_known != current.scalar_known ||
            original.scalar_value != current.scalar_value)
            return 0;
        value = copy->copied_from;
    }
    return 0;
}

static NLValueId copy_origin(const NLCheckedFragment **owner,
                             const NLSemanticContext *world, NLValueId value,
                             NLTypeId type)
{
    return copy_origin_from(function_fragment(*owner), owner, world, value,
                            type);
}

bool nl_integer_same_origin(const NLCheckedFragment *f,
                            const NLSemanticContext *world, NLValueId a,
                            NLValueId b)
{
    if (a == b)
        return true;
    const NLTypeId type = world->values[a - 1].type;
    const NLCheckedFragment *left = f, *right = f;
    const NLValueId origin = world->values[b - 1].type == type
                                 ? copy_origin(&left, world, a, type)
                                 : 0;
    return origin && origin == copy_origin(&right, world, b, type) &&
           left == right;
}

bool nl_integer_arithmetic_range_fits(const NLIntegerType *type, NLIntegerOp op,
                                      NLIntegerRange left, NLIntegerRange right)
{
    /* A positive divisor also rules out the quotient of the least value by
     * minus one. */
    if (nl_integer_divrem(op))
        return !nl_integer_range_empty(right) &&
               right.lower > nl_integer_sign(type);
    return nl_integer_range_fits(type, op, left, right);
}

static const NLCheckedField *field_version(const NLCheckedFragment *f,
                                           NLValueId value)
{
    for (NLCheckedNodeId id = nl_checked_issued(f, value, 0); id;
         id = nl_checked_issued(f, value, id)) {
        const NLCheckedNodeView *n = &f->nodes[id - 1];
        if (n->kind == NL_CHECKED_FIELD_READ &&
            n->value_use == NL_VALUE_COPIED && n->result_count == 1 &&
            n->field.present && n->field.dependency_compatible &&
            n->field.access == NL_ACCESS_READ && n->field.child_fact)
            return &n->field;
    }
    return NULL;
}

static bool same_field_version(const NLCheckedField *x, const NLCheckedField *y)
{
    return x->parent == y->parent && x->child == y->child &&
           x->parent_incarnation == y->parent_incarnation &&
           x->child_incarnation == y->child_incarnation &&
           x->child_fact == y->child_fact && x->old_value == y->old_value;
}

static const NLCheckedFragment *field_version_owner(const NLCheckedFragment *f,
                                                    NLValueFactId version)
{
    for (size_t depth = 0; depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedFragment *parent = f->if_parent ? f->if_parent
                                          : f->result_match_parent
                                              ? f->result_match_parent
                                              : f->grant_parent;
        if (!parent || version > f->branch_fact_prefix)
            return f;
        f = parent;
    }
    return NULL;
}

/* A span keeps its length, so every len of it is the same integer. */
static bool same_length(const NLCheckedFragment *f,
                        const NLSemanticContext *use_world, NLValueId a,
                        const NLCheckedFragment *owner,
                        const NLSemanticContext *guard_world, NLValueId b,
                        NLTypeId type);

static bool same_observation(const NLCheckedFragment *f,
                             const NLSemanticContext *use_world,
                             const NLCheckedNodeView *operand,
                             const NLCheckedFragment *owner,
                             const NLSemanticContext *guard_world,
                             const NLCheckedNodeView *compared, bool versions)
{
    const NLTypeId type = compared->type;
    if (operand->type != type || operand->result_count != 1 ||
        operand->results[0].type != type)
        return false;
    const NLCheckedFragment *const home = function_fragment(f);
    const NLValueId a =
        copy_origin(&f, use_world, operand->results[0].value, type);
    const NLValueId b = copy_origin_from(home, &owner, guard_world,
                                         compared->results[0].value, type);
    if (!a || !b)
        return false;
    if (a == b && f == owner)
        return true;
    if (!versions)
        return false;
    if (type == nl_semantic_core_type(use_world, NL_TYPE_USIZE) &&
        same_length(f, use_world, a, owner, guard_world, b, type))
        return true;
    const NLCheckedField *x = field_version(f, a);
    const NLCheckedField *y = field_version(owner, b);
    const NLCheckedFragment *version_owner =
        x ? field_version_owner(f, x->child_fact) : NULL;
    return x && y && same_field_version(x, y) && version_owner &&
           version_owner == field_version_owner(owner, y->child_fact);
}

/* A Copy of an evaluated Bool can carry its comparison. A call or join with
 * no matching comparison in the lexical graph supplies no such fact. */
static NLCheckedNodeId predicate_of(const NLCheckedFragment **owner,
                                    const NLSemanticContext *world,
                                    NLValueId value)
{
    value = copy_origin(owner, world, value,
                        nl_semantic_core_type(world, NL_TYPE_BOOL));
    if (!value)
        return 0;
    for (NLCheckedNodeId i = nl_checked_issued(*owner, value, 0); i;
         i = nl_checked_issued(*owner, value, i)) {
        const NLCheckedNodeView *test = nl_checked_node_view(*owner, i);
        if ((nl_checked_usize_comparison_kind(test->kind) ||
             test->kind == NL_CHECKED_INTEGER_BINARY ||
             test->kind == NL_CHECKED_BOOL_NEGATION ||
             ((test->kind == NL_CHECKED_IF || test->kind == NL_CHECKED_MATCH) &&
              test->normal_arms > 1)) &&
            test->result_count == 1)
            return i;
    }
    return 0;
}

static NLCheckedNodeId predicate_for(const NLCheckedFragment **owner,
                                     const NLSemanticContext *world,
                                     NLCheckedNodeId condition)
{
    const NLCheckedNodeView *n = nl_checked_node_view(*owner, condition);
    const NLTypeId boolean = nl_semantic_core_type(world, NL_TYPE_BOOL);
    return n && n->type == boolean && n->result_count == 1 &&
                   n->results[0].type == boolean
               ? predicate_of(owner, world, n->results[0].value)
               : 0;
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
    INTEGER_RANGE,
    INTEGER_ORDER,
    LINEAR_FACTS,
    UNENTERED
} GuardQuestion;
typedef struct PredicateMemo PredicateMemo;

typedef struct {
    const NLCheckedFragment *fragment;
    const NLSemanticContext *world;
    const NLCheckedNodeView *operand;
    const NLCheckedNodeView *upper_operand;
    GuardQuestion question;
    size_t bound;
    size_t upper_bound;  /* EXCLUDE_VALUE: or the upper operand is not this */
    bool lexical_bounds; /* ignore caller scalar values */
    bool copies_only;    /* an IF qualifies its own Copy, not a later read */
    bool type_bounds;    /* ignore how the other operand was made */
    const NLIntegerSpanBounds *span_bounds;
    bool strict;
    NLIntegerLinear *linear; /* collects what the edge establishes */
    size_t joined;           /* the atom of the IF whose arms are joined */
    NLCheckedNodeId joined_site;
    PredicateMemo *memo;
} GuardQuery;

typedef struct {
    bool proved;
    NLIntegerRange range;
    const NLLinearFact *facts;
} GuardAnswer;

static const GuardAnswer no_fact = {0}, proved = {.proved = true};

/* Linear facts of an edge are lists in the workspace of one inquiry. */
static GuardAnswer linear_answer(const NLLinearFact *facts)
{
    return (GuardAnswer){.proved = facts != NULL, .facts = facts};
}
static const NLLinearFact *linear_meet(NLIntegerLinear *, const NLLinearFact *,
                                       const NLLinearFact *);
static const NLLinearFact *linear_join(NLIntegerLinear *, const NLLinearFact *,
                                       const NLLinearFact *);
static const NLLinearFact *linear_comparison(NLIntegerLinear *,
                                             const NLCheckedFragment *,
                                             const NLSemanticContext *,
                                             NLScalarComparison,
                                             const NLCheckedNodeId operands[2]);
static const NLLinearFact *linear_choice(NLIntegerLinear *, size_t atom,
                                         const NLCheckedFragment *edge,
                                         const NLCheckedFragment *owner,
                                         NLCheckedNodeId given,
                                         const NLLinearFact *);
static const NLLinearFact *linear_known(NLIntegerLinear *,
                                        const NLCheckedFragment *,
                                        const NLSemanticContext *,
                                        NLCheckedNodeId condition, bool truth);
enum {
    LINEAR_REACHED = 256
};

static const NLLinearFact *linear_edge(NLIntegerLinear *,
                                       const NLCheckedFragment *edge,
                                       const NLLinearFact *);
static const NLLinearFact *linear_entered(NLIntegerLinear *,
                                          const NLCheckedFragment *arm,
                                          const NLLinearFact *);

typedef struct {
    const NLCheckedFragment *owner;
    const NLSemanticContext *world;
    NLCheckedNodeId node;
    size_t arm, depth;
    bool assertion;
} PredicateKey;

typedef struct {
    const NLCheckedFragment *owner;
    NLCheckedNodeId node;
} PredicateOrigin;

typedef struct {
    PredicateKey key;
    union {
        PredicateOrigin origin;
        GuardAnswer answer;
    } value;
} PredicateEntry;

/* A reference can be resolved before an outcome is requested. The other
 * memo entries describe one of the two actual outcomes (arm 0 or 1). */
enum {
    PREDICATE_RESOLUTION = 2
};

struct PredicateMemo {
    PredicateEntry *entries;
    size_t count, capacity;
    bool failed;
};

static PredicateEntry *predicate_slot(PredicateEntry *entries, size_t capacity,
                                      PredicateKey key)
{
    size_t hash = (size_t)((uintptr_t)key.owner >> 3);
    hash = hash * 31 + (size_t)((uintptr_t)key.world >> 3);
    hash = hash * 31 + key.node;
    hash = hash * 31 + key.depth;
    hash = hash * 31 + key.arm * 2 + key.assertion;
    size_t i = hash & (capacity - 1);
    for (;;) {
        const PredicateKey slot = entries[i].key;
        if (!slot.owner ||
            (slot.owner == key.owner && slot.world == key.world &&
             slot.node == key.node && slot.arm == key.arm &&
             slot.depth == key.depth && slot.assertion == key.assertion))
            return &entries[i];
        i = (i + 1) & (capacity - 1);
    }
}

static bool grow_predicate_memo(PredicateMemo *memo)
{
    if (memo->capacity > SIZE_MAX / sizeof(PredicateEntry) / 2)
        return false;
    const size_t capacity = memo->capacity ? memo->capacity * 2 : 16;
    PredicateEntry *entries = calloc(capacity, sizeof(*entries));
    if (!entries)
        return false;
    for (size_t i = 0; i < memo->capacity; ++i) {
        const PredicateEntry entry = memo->entries[i];
        if (entry.key.owner)
            *predicate_slot(entries, capacity, entry.key) = entry;
    }
    free(memo->entries);
    memo->entries = entries;
    memo->capacity = capacity;
    return true;
}

static bool remember_predicate(PredicateMemo *memo, PredicateEntry entry)
{
    if (memo->count == memo->capacity / 2 && !grow_predicate_memo(memo)) {
        memo->failed = true;
        return false;
    }
    *predicate_slot(memo->entries, memo->capacity, entry.key) = entry;
    ++memo->count;
    return true;
}

static PredicateOrigin resolve_predicate(PredicateMemo *memo,
                                         const NLCheckedFragment *owner,
                                         const NLSemanticContext *world,
                                         NLCheckedNodeId condition)
{
    const PredicateKey key = {.owner = owner,
                              .world = world,
                              .node = condition,
                              .arm = PREDICATE_RESOLUTION};
    if (memo && memo->capacity) {
        const PredicateEntry *entry =
            predicate_slot(memo->entries, memo->capacity, key);
        if (entry->key.owner)
            return entry->value.origin;
    }
    const NLCheckedNodeId comparison = predicate_for(&owner, world, condition);
    const PredicateOrigin origin = {owner, comparison};
    if (memo && memo->capacity &&
        !remember_predicate(memo, (PredicateEntry){key, {.origin = origin}}))
        return (PredicateOrigin){0};
    return origin;
}

/* Sequenced facts intersect. Alternative execution paths keep their hull. */
static GuardAnswer meet_facts(const GuardQuery *query, GuardAnswer a,
                              GuardAnswer b)
{
    if (!a.proved)
        return b;
    if (!b.proved)
        return a;
    if (query->question == LINEAR_FACTS)
        return linear_answer(linear_meet(query->linear, a.facts, b.facts));
    return (GuardAnswer){.proved = true,
                         .range = nl_integer_range_intersect(a.range, b.range)};
}

static GuardAnswer join_facts(const GuardQuery *query, GuardAnswer a,
                              GuardAnswer b)
{
    if (!a.proved || !b.proved)
        return no_fact;
    if (query->question == LINEAR_FACTS)
        return linear_answer(linear_join(query->linear, a.facts, b.facts));
    return (GuardAnswer){.proved = true,
                         .range = nl_integer_range_hull(a.range, b.range)};
}

/* An edge also knows how the values that were evaluated on it were made. */
static GuardAnswer edge_answers(const GuardQuery *query,
                                const NLCheckedFragment *edge,
                                GuardAnswer answer)
{
    return query->question == LINEAR_FACTS
               ? linear_answer(linear_edge(query->linear, edge, answer.facts))
               : answer;
}

static bool answered(const GuardQuery *query, GuardAnswer answer)
{
    return answer.proved && query->question != INTEGER_RANGE &&
           query->question != LINEAR_FACTS;
}

static NLIntegerRange comparison_range(NLScalarComparison relation,
                                       uint64_t value, uint64_t mask)
{
    const NLIntegerRange empty = {1, 0};
    switch (relation) {
    case NL_COMPARE_LESS:
        return value ? (NLIntegerRange){0, value - 1} : empty;
    case NL_COMPARE_LESS_EQUAL:
        return (NLIntegerRange){0, value};
    case NL_COMPARE_GREATER:
        return value < mask ? (NLIntegerRange){value + 1, mask} : empty;
    case NL_COMPARE_GREATER_EQUAL:
        return (NLIntegerRange){value, mask};
    case NL_COMPARE_EQUAL:
        return (NLIntegerRange){value, value};
    case NL_COMPARE_UNEQUAL:
        return (NLIntegerRange){value == 0, mask - (value == mask)};
    default:
        return (NLIntegerRange){0, mask};
    }
}

/* The values that have this relation to at least one value of a range. */
static NLIntegerRange comparison_bounds(NLScalarComparison relation,
                                        NLIntegerRange other, uint64_t mask)
{
    if (nl_integer_range_empty(other) || relation == NL_COMPARE_EQUAL)
        return other;
    if (relation == NL_COMPARE_UNEQUAL && other.lower != other.upper)
        return (NLIntegerRange){0, mask};
    const bool below =
        relation == NL_COMPARE_LESS || relation == NL_COMPARE_LESS_EQUAL;
    return comparison_range(relation, below ? other.upper : other.lower, mask);
}

static bool too_deep(const GuardQuery *, size_t depth);

static GuardAnswer predicate_answers(const NLCheckedFragment *owner,
                                     const NLSemanticContext *world,
                                     NLCheckedNodeId condition, size_t arm,
                                     const GuardQuery *query, bool assertion,
                                     size_t depth);

static bool lexical_expression_range(const NLCheckedFragment *,
                                     const NLSemanticContext *, NLCheckedNodeId,
                                     const NLIntegerType *,
                                     const NLIntegerSpanBounds *,
                                     NLIntegerRange *);

static bool exact_span_length(const NLCheckedFragment *,
                              const NLSemanticContext *, NLCheckedNodeId,
                              const NLIntegerType *,
                              const NLIntegerSpanBounds *);

static bool span_comparison_bound(const NLCheckedFragment *,
                                  const NLSemanticContext *, NLCheckedNodeId,
                                  const NLIntegerType *,
                                  const NLIntegerSpanBounds *,
                                  NLIntegerRange *);

static GuardAnswer comparison_answers(const NLCheckedFragment *,
                                      const NLSemanticContext *,
                                      NLCheckedNodeId site, size_t arm,
                                      const GuardQuery *);
static GuardAnswer normal_facts(const NLCheckedFragment *,
                                const NLSemanticContext *, NLCheckedNodeId,
                                const GuardQuery *, size_t depth);

/* One arm of a choice between Copy results, and how it is entered. */
static const NLCheckedFragment *choice_arm(const NLCheckedFragment *owner,
                                           NLCheckedNodeId site, size_t index,
                                           const NLCheckedNodeView **root,
                                           size_t *entry)
{
    const NLCheckedNodeView *const choice = nl_checked_node_view(owner, site);
    const bool match = choice->kind == NL_CHECKED_MATCH;
    const NLCheckedFragment *const arm =
        match ? nl_checked_match_arm(owner, site, index)
              : nl_checked_if_arm(owner, site, index);
    *root = arm ? nl_checked_node_view(arm, arm->root) : NULL;
    if (!*root ||
        (*root)->kind != (match ? NL_CHECKED_MATCH_ARM : NL_CHECKED_IF_ARM) ||
        (match &&
         (arm->result_match_parent != owner || arm->result_match_node != site)))
        return NULL;
    *entry = match ? (*root)->variant : index;
    return arm;
}

static GuardAnswer variant_answers(const NLCheckedFragment *,
                                   const NLSemanticContext *, NLCheckedNodeId,
                                   size_t variant, const GuardQuery *,
                                   size_t depth);

/* How this arm was entered. */
static GuardAnswer entry_answers(const NLCheckedFragment *owner,
                                 const NLSemanticContext *world,
                                 NLCheckedNodeId site, size_t entry,
                                 const GuardQuery *query, size_t depth)
{
    const NLCheckedNodeView *const choice = nl_checked_node_view(owner, site);
    return choice->kind != NL_CHECKED_MATCH
               ? comparison_answers(owner, world, site, entry, query)
           : choice->initializer < site
               ? variant_answers(owner, world, choice->initializer, entry,
                                 query, depth)
               : no_fact;
}

/* A literal or a constructor in the tail fixes the result of its arm. The
 * node that does so is named with its fragment. */
static bool fixed_value(const NLCheckedFragment *f,
                        const NLSemanticContext *world, NLValueId value,
                        NLTypeId type, size_t *result, PredicateOrigin *origin)
{
    value = copy_origin(&f, world, value, type);
    for (size_t i = 0; value && i < f->count; ++i) {
        const NLCheckedNodeView *const from = &f->nodes[i];
        if (from->result_count != 1 || from->results[0].value != value)
            continue;
        if (from->kind == NL_CHECKED_BOOL_LITERAL && from->scalar_result.known)
            *result = !from->scalar_result.value;
        else if (from->kind == NL_CHECKED_SUM_CONSTRUCTOR && from->variant)
            *result = from->variant;
        else
            continue;
        *origin = (PredicateOrigin){f, i + 1};
        return true;
    }
    return false;
}

static bool fixed_result(const NLCheckedFragment *f,
                         const NLSemanticContext *world, NLCheckedNodeId id,
                         size_t *result, PredicateOrigin *origin)
{
    const NLCheckedNodeView *const n = nl_checked_node_view(f, id);
    return n && n->result_count == 1 &&
           fixed_value(f, world, n->results[0].value, n->type, result, origin);
}

/* The choice between several arms that issued this sum, or zero. */
static NLCheckedNodeId sum_choice(const NLCheckedFragment **owner,
                                  const NLSemanticContext *world,
                                  NLCheckedNodeId id)
{
    const NLCheckedNodeView *const n = nl_checked_node_view(*owner, id);
    if (!n || n->result_count != 1 ||
        !nl_ordinary_copy_sum_type(world, n->type))
        return 0;
    const NLValueId value =
        copy_origin(owner, world, n->results[0].value, n->type);
    for (NLCheckedNodeId i = 1; value && i <= (*owner)->count; ++i) {
        const NLCheckedNodeView *const choice = nl_checked_node_view(*owner, i);
        if ((choice->kind == NL_CHECKED_IF ||
             choice->kind == NL_CHECKED_MATCH) &&
            choice->normal_arms > 1 && choice->result_count == 1 &&
            choice->results[0].value == value)
            return i;
    }
    return 0;
}

/* What an evaluated choice says once its result is known. Each arm that can
 * give the result contributes its entry, its own checks and its tail. The
 * result is the arm of a Bool, or a variant. When the inquiry joins the
 * payload of this variant, each arm also says which value it gave. */
static GuardAnswer chosen_answers(const NLCheckedFragment *owner,
                                  const NLSemanticContext *world,
                                  NLCheckedNodeId site, size_t variant,
                                  size_t truth, const GuardQuery *query,
                                  bool assertion, size_t depth)
{
    const NLCheckedNodeView *const choice = nl_checked_node_view(owner, site);
    GuardAnswer joined = no_fact;
    size_t possible = 0;
    const bool payload = variant && query->question == LINEAR_FACTS &&
                         query->joined_site == site && query->fragment == owner;
    if (too_deep(query, depth))
        return no_fact;
    for (size_t i = 0; i < choice->item_count; ++i) {
        const NLCheckedNodeView *root;
        size_t entry, result;
        const NLCheckedFragment *arm =
            choice_arm(owner, site, i, &root, &entry);
        if (!arm)
            return no_fact;
        PredicateOrigin from;
        const bool fixed = fixed_result(arm, nl_fragment_world(arm), arm->root,
                                        &result, &from);
        /* A Return in the arm gives the choice no result at all. */
        if (root->terminates ||
            (fixed && result != (variant ? variant : truth)))
            continue;
        GuardAnswer answer =
            entry_answers(owner, world, site, entry, query, depth + 1);
        if (!answered(query, answer))
            answer =
                meet_facts(query, answer,
                           normal_facts(arm, nl_fragment_world(arm),
                                        root->initializer, query, depth + 1));
        if (!fixed && !answered(query, answer)) {
            GuardQuery inner = *query;
            if (payload) {
                inner.fragment = arm;
                inner.joined_site = sum_choice(
                    &inner.fragment, nl_fragment_world(arm), arm->root);
            }
            answer = meet_facts(
                query, answer,
                variant
                    ? variant_answers(arm, nl_fragment_world(arm), arm->root,
                                      variant, &inner, depth + 1)
                    : predicate_answers(arm, nl_fragment_world(arm), arm->root,
                                        truth, query, assertion, depth + 1));
        }
        answer =
            fixed && payload
                ? linear_answer(linear_choice(
                      query->linear, query->joined, arm, from.owner,
                      nl_checked_node_view(from.owner, from.node)->initializer,
                      answer.facts))
                : edge_answers(query, arm, answer);
        joined = possible++ ? join_facts(query, joined, answer) : answer;
    }
    return joined;
}

/* A sum keeps no predicate of its own. The choice that built it does. */
static GuardAnswer variant_answers(const NLCheckedFragment *owner,
                                   const NLSemanticContext *world,
                                   NLCheckedNodeId id, size_t variant,
                                   const GuardQuery *query, size_t depth)
{
    const NLCheckedNodeId choice =
        query->question == UNENTERED ? 0 : sum_choice(&owner, world, id);
    return choice ? chosen_answers(owner, world, choice, variant, 0, query,
                                   false, depth)
                  : no_fact;
}

static GuardAnswer checked_predicate_answers(const NLCheckedNodeView *test,
                                             PredicateKey key,
                                             const GuardQuery *query)
{
    const NLCheckedFragment *owner = key.owner;
    const NLSemanticContext *world = key.world;
    const NLCheckedNodeId comparison = key.node;
    const size_t arm = key.arm, depth = key.depth;
    const bool assertion = key.assertion;
    /* Two reads of one field version observe the same integer. */
    const bool versions = assertion || !query->copies_only;
    if (test->kind == NL_CHECKED_BOOL_NEGATION)
        return test->first_argument < comparison
                   ? predicate_answers(owner, world, test->first_argument,
                                       1 - arm, query, assertion, depth + 1)
                   : no_fact;
    if (test->kind == NL_CHECKED_MATCH)
        return chosen_answers(owner, world, comparison, 0, arm, query,
                              assertion, depth);
    if (test->kind == NL_CHECKED_IF) {
        NLCheckedNodeId right;
        size_t decisive;
        const NLCheckedFragment *evaluated =
            nl_logical_right_arm(owner, comparison, &decisive, &right);
        if (!evaluated)
            return chosen_answers(owner, world, comparison, 0, arm, query,
                                  assertion, depth);
        /* On the non-decisive result, the left and right terms both had
         * that truth value. On the decisive result, both ways of reaching it
         * must establish the queried fact. */
        const size_t entered = 1 - decisive;
        GuardAnswer skipped = no_fact;
        if (arm == decisive) {
            skipped = predicate_answers(owner, world, test->initializer,
                                        decisive, query, assertion, depth + 1);
            if (!skipped.proved)
                return no_fact;
        }
        GuardAnswer executed =
            predicate_answers(owner, world, test->initializer, entered, query,
                              assertion, depth + 1);
        if (!answered(query, executed)) {
            executed = meet_facts(
                query, executed,
                edge_answers(query, evaluated,
                             predicate_answers(
                                 evaluated, nl_fragment_world(evaluated), right,
                                 arm, query, assertion, depth + 1)));
            if (query->question == LINEAR_FACTS)
                executed = linear_answer(
                    linear_entered(query->linear, evaluated, executed.facts));
        }
        return arm == decisive ? join_facts(query, skipped, executed)
                               : executed;
    }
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
        return no_fact;
    const NLIntegerType *integer = nl_integer_kind(t.kind);
    if (!nl_integer_representation(integer) ||
        (integer->family == NL_INTEGER_MODULAR && op != NL_COMPARE_EQUAL &&
         op != NL_COMPARE_UNEQUAL))
        return no_fact;
    const NLCheckedNodeView *nodes[] = {operands.left, operands.right};
    NLSemanticValueView values[2], result;
    const uint64_t mask = nl_integer_mask(integer);
    const size_t sign = (size_t)nl_integer_sign(integer);
    for (size_t i = 0; i < 2; ++i) {
        if (nodes[i]->result_count != 1 || nodes[i]->results[0].type != type ||
            !nl_guard_scalar_value(world, nodes[i]->results[0].value, type,
                                   &values[i]) ||
            values[i].scalar_value > mask)
            return no_fact;
        /* The sign-bit transform orders width-bit signed values by their
         * mathematical value without performing signed arithmetic. */
        values[i].scalar_value ^= sign;
    }
    if (!nl_guard_scalar_value(world, test->results[0].value, boolean,
                               &result) ||
        !nl_checked_comparison_result(op, test, operands, boolean, &values[0],
                                      &values[1], &result))
        return no_fact;
    if (query->question == FIND_COMPARISON)
        return proved;

    const NLScalarComparison edge_op = arm ? opposite[op] : op;
    if (query->question == INTEGER_ORDER) {
        for (size_t i = 0; i < 2; ++i) {
            const NLScalarComparison relation = i ? swapped[edge_op] : edge_op;
            const bool implies =
                relation == NL_COMPARE_LESS ||
                (!query->strict && (relation == NL_COMPARE_LESS_EQUAL ||
                                    relation == NL_COMPARE_EQUAL));
            if (implies &&
                same_observation(query->fragment, query->world, query->operand,
                                 owner, world, nodes[i], versions) &&
                same_observation(query->fragment, query->world,
                                 query->upper_operand, owner, world,
                                 nodes[1 - i], versions))
                return proved;
        }
        return no_fact;
    }

    const NLCheckedNodeId ids[] = {test->first_argument, left->next_argument};
    if (query->question == LINEAR_FACTS)
        return linear_answer(
            integer->family != NL_INTEGER_MODULAR
                ? linear_comparison(query->linear, owner, world, edge_op, ids)
                : NULL);
    if (query->question == EXCLUDE_VALUE) {
        const NLCheckedNodeView *const operands_asked[] = {
            query->operand, query->upper_operand};
        const size_t excluded[] = {query->bound, query->upper_bound};
        for (size_t i = 0; i < 4; ++i) {
            const NLCheckedNodeView *const asked = operands_asked[i / 2];
            const size_t side = i % 2;
            const NLSemanticValueView other = values[1 - side];
            if (asked && excluded[i / 2] <= mask && other.scalar_known &&
                !nl_comparison_truth(side ? swapped[edge_op] : edge_op,
                                     excluded[i / 2] ^ sign,
                                     other.scalar_value) &&
                same_observation(query->fragment, query->world, asked, owner,
                                 world, nodes[side], versions))
                return proved;
        }
        return no_fact;
    }
    if (query->span_bounds && query->span_bounds->direct_point) {
        const NLIntegerSpanBounds *bounds = query->span_bounds;
        for (size_t i = 0; i < 2; ++i) {
            const NLScalarComparison relation = i ? swapped[edge_op] : edge_op;
            if (relation == NL_COMPARE_LESS && query->operand &&
                same_observation(query->fragment, query->world, query->operand,
                                 owner, world, nodes[i], versions) &&
                exact_span_length(owner, world, ids[1 - i], integer, bounds))
                return (GuardAnswer){
                    .proved = true,
                    .range = comparison_range(relation,
                                              bounds->span->span_length, mask)};
        }
        return no_fact;
    }
    bool lexical_constant[2] = {false, false};
    if (query->lexical_bounds) {
        for (size_t i = 0; i < 2; ++i) {
            if (!values[i].scalar_known)
                continue;
            NLIntegerRange bound = nl_integer_type_range(integer);
            if (!lexical_expression_range(owner, world, ids[i], integer,
                                          query->span_bounds, &bound)) {
                query->memo->failed = true;
                return no_fact;
            }
            lexical_constant[i] = bound.lower == values[i].scalar_value &&
                                  bound.upper == values[i].scalar_value;
        }
        if (lexical_constant[0] && lexical_constant[1] &&
            !nl_comparison_truth(arm ? opposite[op] : op,
                                 values[0].scalar_value,
                                 values[1].scalar_value))
            return (GuardAnswer){.proved = true, .range = {1, 0}};
    }
    GuardAnswer answer = no_fact;
    for (size_t i = 0; i < 2; ++i) {
        const NLSemanticValueView bound = values[1 - i];
        const bool bound_known =
            bound.scalar_known &&
            (!query->lexical_bounds || lexical_constant[1 - i]);
        const NLScalarComparison relation = i ? swapped[edge_op] : edge_op;
        /* An operand without a known value still has the bounds that its
         * expression and its type give it. */
        const bool ranged = query->question == INTEGER_RANGE;
        const bool span_bound =
            !bound_known && query->span_bounds && !query->span_bounds->nested &&
            query->span_bounds->refine && integer->kind == NL_TYPE_USIZE &&
            (relation == NL_COMPARE_LESS || relation == NL_COMPARE_LESS_EQUAL);
        if ((!bound_known && !ranged && !span_bound) ||
            (query->operand &&
             !same_observation(query->fragment, query->world, query->operand,
                               owner, world, nodes[i], versions)))
            continue;
        if (query->bound > mask)
            return no_fact;
        if (span_bound) {
            NLIntegerRange upper = nl_integer_type_range(integer);
            if (!span_comparison_bound(owner, world, ids[1 - i], integer,
                                       query->span_bounds, &upper)) {
                query->memo->failed = true;
                return no_fact;
            }
            if (!nl_integer_range_empty(upper) &&
                upper.upper <= query->span_bounds->span->span_length) {
                answer =
                    meet_facts(query, answer,
                               (GuardAnswer){.proved = true,
                                             .range = comparison_range(
                                                 relation, upper.upper, mask)});
                continue;
            }
            if (!ranged)
                continue;
        }
        if (ranged) {
            GuardAnswer found = {.proved = true};
            if (bound_known)
                found.range =
                    comparison_range(relation, bound.scalar_value, mask);
            /* A particular caller can skip this edge, e.g. count(0). Use the
             * bounds of the expression if the known limit only comes from
             * specialization. Keep contradictions from source literals. */
            if (!bound_known || (!query->lexical_bounds &&
                                 nl_integer_range_empty(found.range))) {
                NLIntegerRange lexical = nl_integer_type_range(integer);
                if (!query->type_bounds &&
                    !lexical_expression_range(owner, world, ids[1 - i], integer,
                                              NULL, &lexical)) {
                    query->memo->failed = true;
                    return no_fact;
                }
                found.range = comparison_bounds(relation, lexical, mask);
            }
            answer = meet_facts(query, answer, found);
            continue;
        }
    }
    return answer;
}

static GuardAnswer predicate_answers(const NLCheckedFragment *owner,
                                     const NLSemanticContext *world,
                                     NLCheckedNodeId condition, size_t arm,
                                     const GuardQuery *query, bool assertion,
                                     size_t depth)
{
    PredicateMemo *memo = query->memo;
    if (too_deep(query, depth) || (memo && memo->failed))
        return no_fact;
    const PredicateOrigin origin =
        resolve_predicate(memo, owner, world, condition);
    /* The wide search can relate a bool that no condition here gave. */
    if (!origin.node)
        return query->question == FIND_COMPARISON && searches_wide(owner)
                   ? proved
               : query->question == LINEAR_FACTS
                   ? linear_answer(linear_known(query->linear, owner, world,
                                                condition, !arm))
                   : no_fact;
    const PredicateKey key = {origin.owner, world, origin.node,
                              arm,          depth, assertion};
    if (memo && memo->capacity) {
        const PredicateEntry *entry =
            predicate_slot(memo->entries, memo->capacity, key);
        if (entry->key.owner)
            return entry->value.answer;
    }
    const NLCheckedNodeView *test =
        nl_checked_node_view(origin.owner, origin.node);
    if (!test)
        return no_fact;
    if (!memo || (!memo->capacity && test->kind != NL_CHECKED_IF))
        return checked_predicate_answers(test, key, query);
    if (!memo->capacity && !grow_predicate_memo(memo)) {
        memo->failed = true;
        return no_fact;
    }
    const GuardAnswer answer = checked_predicate_answers(test, key, query);
    if (memo->failed)
        return no_fact;
    /* Reference entries preserve the original Copy checks within one
     * read-only inquiry; outcome entries also retain the depth limit. */
    return remember_predicate(memo, (PredicateEntry){key, {.answer = answer}})
               ? answer
               : no_fact;
}

static GuardAnswer comparison_answers(const NLCheckedFragment *owner,
                                      const NLSemanticContext *world,
                                      NLCheckedNodeId site, size_t arm,
                                      const GuardQuery *query)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(owner, site);
    const bool assertion = choice->kind == NL_CHECKED_ASSERT;
    if (arm > 1 || choice->initializer >= site)
        return no_fact;
    if (!assertion) {
        const size_t stop =
            nl_logical_decisive_arm(owner->source, choice->name);
        const bool enters_right = stop < 2 && arm != stop;
        const NLTypeId boolean = nl_semantic_core_type(world, NL_TYPE_BOOL);
        const NLCheckedNodeView *left =
            nl_checked_node_view(owner, choice->initializer);
        NLSemanticValueView v;
        /* The RHS of a short circuit can have no execution on this edge.
         * Its static type and scope checks still run. The empty range proves
         * nothing, so the retry with Copies alone looks past it. */
        if (!query->lexical_bounds && !query->copies_only && enters_right &&
            left && left->type == boolean && left->result_count == 1 &&
            nl_guard_scalar_value(world, left->results[0].value, boolean, &v) &&
            v.scalar_known && v.scalar_value == (stop == 0) &&
            query->question != LINEAR_FACTS)
            return query->question == INTEGER_RANGE
                       ? (GuardAnswer){.proved = true, .range = {1, 0}}
                       : proved;
    }
    if (query->question == UNENTERED)
        return no_fact;
    if (assertion) {
        NLSourceView name;
        if (arm || choice->type != nl_semantic_unit_type(world) ||
            choice->terminates || choice->result_count ||
            choice->argument_count ||
            !nl_source_view(owner->source, choice->name, &name) ||
            name.length != sizeof("assert") - 1 ||
            memcmp(name.bytes, "assert", sizeof("assert") - 1))
            return no_fact;
    }
    return predicate_answers(owner, world, choice->initializer, arm, query,
                             assertion, 0);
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

static GuardAnswer guard_answers(const NLCheckedFragment *owner,
                                 const NLSemanticContext *world,
                                 NLCheckedNodeId site, size_t arm,
                                 const GuardQuery *query, size_t depth);

static GuardAnswer normal_facts(const NLCheckedFragment *f,
                                const NLSemanticContext *world,
                                NLCheckedNodeId site, const GuardQuery *query,
                                size_t depth)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, site);
    if (node && (node->kind == NL_CHECKED_IF || node->kind == NL_CHECKED_MATCH))
        return guard_answers(f, world, site, NL_INTEGER_GUARD_JOIN, query,
                             depth);
    if (node &&
        (node->kind == NL_CHECKED_ASSERT || node->kind == NL_CHECKED_BLOCK))
        return guard_answers(f, world, site, 0, query, depth);
    return no_fact;
}

static const NLControlTarget *
enclosing_return_target(const NLCheckedFragment *f)
{
    for (size_t i = 0; f && i < NL_SEMANTIC_MAX_DEPTH; ++i) {
        if (f->function_target)
            return f->function_target;
        f = range_parent(f);
    }
    return NULL;
}

static GuardAnswer joined_guard_answers(const NLCheckedFragment *f,
                                        const NLSemanticContext *world,
                                        NLCheckedNodeId site,
                                        const GuardQuery *query, size_t depth)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(f, site);
    if (!choice || !choice->normal_arms || choice->terminates)
        return no_fact;
    bool has_arm_fact = false;
    size_t normal = 0;
    GuardAnswer joined = no_fact;
    for (size_t i = 0; i < choice->item_count; ++i) {
        const NLCheckedNodeView *root;
        size_t entry;
        const NLCheckedFragment *arm = choice_arm(f, site, i, &root, &entry);
        if (!arm)
            return no_fact;
        if (root->terminates) {
            const NLControlTarget *target = enclosing_return_target(f);
            if (!target || !nl_control_exits_only_return(arm->exits, target))
                return no_fact;
            continue;
        }
        GuardAnswer answer = normal_facts(arm, nl_fragment_world(arm),
                                          root->initializer, query, depth + 1);
        has_arm_fact |= answer.proved;
        if (!answered(query, answer))
            answer = meet_facts(
                query, answer,
                entry_answers(f, world, site, entry, query, depth + 1));
        if (query->question == LINEAR_FACTS && query->joined_site == site &&
            query->fragment == f)
            answer =
                linear_answer(linear_choice(query->linear, query->joined, arm,
                                            arm, arm->root, answer.facts));
        if (!answer.proved)
            return no_fact;
        joined = normal ? join_facts(query, joined, answer) : answer;
        ++normal;
    }
    /* A sole normal arm can carry its condition once the other arm's
     * Return is verified. Two normal arms need a fact from an arm body. */
    if (normal != choice->normal_arms ||
        (query->question == FIND_COMPARISON && normal > 1 && !has_arm_fact))
        return no_fact;
    return joined;
}

static GuardAnswer guard_answers(const NLCheckedFragment *owner,
                                 const NLSemanticContext *world,
                                 NLCheckedNodeId site, size_t arm,
                                 const GuardQuery *query, size_t depth)
{
    const NLCheckedNodeView *n = nl_checked_node_view(owner, site);
    if (!n || too_deep(query, depth))
        return no_fact;
    if (n->kind == NL_CHECKED_IF || n->kind == NL_CHECKED_MATCH)
        return arm == NL_INTEGER_GUARD_JOIN
                   ? joined_guard_answers(owner, world, site, query, depth)
                   : entry_answers(owner, world, site, arm, query, depth);
    if (n->kind == NL_CHECKED_ASSERT)
        return comparison_answers(owner, world, site, arm, query);
    if (n->kind != NL_CHECKED_BLOCK || n->terminates || arm)
        return no_fact;
    /* Every sequenced item preceding normal completion was executed. Do not
     * descend through a branch, a call, or the arguments of another operation.
     */
    NLCheckedNodeId item = n->first_item;
    GuardAnswer answer = no_fact;
    for (size_t i = 0; item && i < n->item_count; ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(owner, item);
        if (!v || item <= site || (v->next_item && v->next_item <= item))
            return no_fact;
        answer = meet_facts(query, answer,
                            normal_facts(owner, world, item_input(owner, item),
                                         query, depth + 1));
        if (answered(query, answer))
            return answer;
        item = v->next_item;
    }
    if (n->tail > site)
        answer =
            meet_facts(query, answer,
                       normal_facts(owner, world, n->tail, query, depth + 1));
    return answer;
}

bool nl_integer_guard_at(const NLCheckedFragment *f, const NLSemanticContext *c,
                         NLCheckedNodeId site, size_t arm, NLIntegerGuard *out)
{
    const GuardQuery query = {.question = FIND_COMPARISON};
    if (!guard_answers(f, c, site, arm, &query, 0).proved)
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
    const GuardQuery query = {.fragment = f,
                              .world = c,
                              .operand = operand,
                              .question = EXCLUDE_VALUE,
                              .bound = excluded};
    return operand &&
           guard_answers(g->owner, c, g->site, g->arm, &query, 0).proved;
}

/* The least value by minus one is the only quotient that does not fit. One
 * test of both operands can leave open which of them it rules out. */
static GuardQuery quotient_query(const NLCheckedFragment *f,
                                 const NLSemanticContext *c,
                                 const NLIntegerType *type,
                                 const NLCheckedNodeView *dividend,
                                 const NLCheckedNodeView *divisor)
{
    return (GuardQuery){.fragment = f,
                        .world = c,
                        .operand = dividend,
                        .upper_operand = divisor,
                        .question = EXCLUDE_VALUE,
                        .bound = (size_t)nl_integer_sign(type),
                        .upper_bound = (size_t)nl_integer_mask(type)};
}

bool nl_integer_guard_quotient(const NLIntegerGuard *g,
                               const NLCheckedFragment *f,
                               const NLSemanticContext *c,
                               const NLIntegerType *type,
                               const NLCheckedNodeView *dividend,
                               const NLCheckedNodeView *divisor)
{
    const GuardQuery query = quotient_query(f, c, type, dividend, divisor);
    return dividend && divisor &&
           guard_answers(g->owner, c, g->site, g->arm, &query, 0).proved;
}

static bool finish_range_query(PredicateMemo *memo, GuardAnswer answer,
                               NLIntegerRange *current)
{
    free(memo->entries);
    if (memo->failed)
        return false;
    if (answer.proved)
        *current = nl_integer_range_intersect(*current, answer.range);
    return true;
}

bool nl_integer_guard_range(const NLIntegerGuard *g, const NLCheckedFragment *f,
                            const NLSemanticContext *c,
                            const NLCheckedNodeView *operand,
                            NLIntegerRange *current)
{
    return nl_integer_guard_span_range(g, c, f, c, operand, NL_RANGE_EVERY_FACT,
                                       NULL, current);
}

bool nl_integer_guard_span_range(
    const NLIntegerGuard *g, const NLSemanticContext *guard_world,
    const NLCheckedFragment *f, const NLSemanticContext *c,
    const NLCheckedNodeView *operand, NLRangeAttempt attempt,
    const NLIntegerSpanBounds *span_bounds, NLIntegerRange *current)
{
    if (!operand)
        return true;
    PredicateMemo memo = {0};
    const GuardQuery query = {.fragment = f,
                              .world = c,
                              .operand = operand,
                              .question = INTEGER_RANGE,
                              .lexical_bounds = span_bounds != NULL,
                              .copies_only = attempt >= NL_RANGE_COPIES,
                              .type_bounds =
                                  attempt == NL_RANGE_TYPE_BOUNDS ||
                                  attempt == NL_RANGE_COPIES_TYPE_BOUNDS,
                              .span_bounds = span_bounds,
                              .memo = &memo};
    const GuardAnswer answer =
        guard_answers(g->owner, guard_world, g->site, g->arm, &query, 0);
    return finish_range_query(&memo, answer, current);
}

bool nl_integer_guard_order(const NLIntegerGuard *g, const NLCheckedFragment *f,
                            const NLSemanticContext *c,
                            const NLCheckedNodeView *lower,
                            const NLCheckedNodeView *upper, bool strict,
                            bool *found)
{
    PredicateMemo memo = {0};
    const GuardQuery query = {.fragment = f,
                              .world = c,
                              .operand = lower,
                              .upper_operand = upper,
                              .question = INTEGER_ORDER,
                              .strict = strict,
                              .memo = &memo};
    *found = guard_answers(g->owner, c, g->site, g->arm, &query, 0).proved;
    free(memo.entries);
    return !memo.failed;
}

bool nl_integer_guard_unentered(const NLIntegerGuard *g,
                                const NLSemanticContext *c)
{
    const GuardQuery query = {.question = UNENTERED};
    return guard_answers(g->owner, c, g->site, g->arm, &query, 0).proved;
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

/* The use follows this many items at the front of the block, as `later_item`
 * tells for each of them. It can follow the item after them too. */
static size_t items_before(const NLCheckedFragment *f,
                           const NLCheckedNodeView *block,
                           const NLCheckedNodeView *use)
{
    size_t before = 0;
    NLCheckedNodeId item = block->first_item;
    for (size_t i = 0; item && i < block->item_count; ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, item);
        if (!n || (n->next_item && n->next_item <= item))
            return before;
        if (contains(n->span, use->span))
            before = i;
        item = n->next_item;
    }
    const NLCheckedNodeView *tail = nl_checked_node_view(f, block->tail);
    return tail && contains(tail->span, use->span) ? block->item_count : before;
}

/* The other arm leaves the block, so that only this one goes on after it. */
static bool other_arm_ends(const NLCheckedFragment *f, NLCheckedNodeId site,
                           size_t arm)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(f, site);
    if (arm > 1 || !choice || choice->normal_arms != 1)
        return false;
    const NLCheckedFragment *normal = nl_checked_if_arm(f, site, arm);
    const NLCheckedFragment *other = nl_checked_if_arm(f, site, 1 - arm);
    const NLCheckedNodeView *live =
        normal ? nl_checked_node_view(normal, normal->root) : NULL;
    const NLCheckedNodeView *ended =
        other ? nl_checked_node_view(other, other->root) : NULL;
    return live && !live->terminates && ended && ended->terminates;
}

static size_t entered_variant(const NLCheckedFragment *arm)
{
    const NLCheckedNodeView *const root = nl_checked_node_view(arm, arm->root);
    return root && root->kind == NL_CHECKED_MATCH_ARM ? root->variant : 0;
}

bool nl_integer_guard_dominates(const NLIntegerGuard *g,
                                const NLCheckedFragment *f,
                                NLCheckedNodeId site,
                                const NLCheckedFragment *body)
{
    const NLCheckedNodeView *choice = nl_checked_node_view(g->owner, g->site);
    if (!choice || g->arm > NL_INTEGER_GUARD_JOIN)
        return false;
    const NLCheckedNodeView *use = nl_checked_node_view(f, site);
    size_t index = NL_INTEGER_GUARD_JOIN;
    const NLCheckedFragment *arm = NULL;
    for (size_t depth = 0; f != g->owner; ++depth) {
        if (depth >= NL_SEMANTIC_MAX_DEPTH || f == body)
            return false;
        arm = f;
        f = nl_integer_guard_parent(f, &site, &index);
        if (!f)
            return false;
    }
    if (g->continuation_block)
        return ((choice->kind != NL_CHECKED_IF &&
                 choice->kind != NL_CHECKED_MATCH) ||
                g->arm == NL_INTEGER_GUARD_JOIN ||
                other_arm_ends(f, g->site, g->arm)) &&
               later_item(f, g->continuation_block, g->site, site);
    if (choice->kind == NL_CHECKED_MATCH)
        return arm && site == g->site && entered_variant(arm) == g->arm;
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

static GuardAnswer prior_guard(const NLCheckedFragment *edge,
                               NLCheckedNodeId site,
                               const NLCheckedFragment *body,
                               const GuardQuery *query)
{
    /* Replay inherited predicates in the use-site world, which retains
     * the branch input values. Qualify their origins by fragment. */
    const NLSemanticContext *world = nl_fragment_world(edge);
    size_t arm = NL_INTEGER_GUARD_JOIN;
    const NLCheckedFragment *entered = NULL;
    GuardAnswer answer = no_fact;
    for (size_t depth = 0; edge && depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedNodeView *use = nl_checked_node_view(edge, site);
        if (!use)
            return no_fact;
        if (entered && use->kind == NL_CHECKED_MATCH)
            arm = entered_variant(entered);
        if ((arm < 2 && use->kind == NL_CHECKED_IF) ||
            (entered && arm && use->kind == NL_CHECKED_MATCH)) {
            answer = meet_facts(
                query, answer, guard_answers(edge, world, site, arm, query, 0));
            if (answered(query, answer))
                return answer;
        }
        for (NLCheckedNodeId b = 1; b <= edge->count; ++b) {
            const NLCheckedNodeView *block = nl_checked_node_view(edge, b);
            if (block->kind != NL_CHECKED_BLOCK ||
                !contains(block->span, use->span))
                continue;
            const size_t before = items_before(edge, block, use);
            NLCheckedNodeId item = block->first_item;
            for (size_t i = 0; item && i < block->item_count; ++i) {
                const NLCheckedNodeView *n = nl_checked_node_view(edge, item);
                if (!n || (n->next_item && n->next_item <= item) ||
                    n->span.start_byte >= use->span.start_byte)
                    break;
                const NLCheckedNodeId init = item_input(edge, item);
                const NLCheckedNodeView *expression =
                    nl_checked_node_view(edge, init);
                if (expression &&
                    (i < before || later_item(edge, b, init, site))) {
                    GuardAnswer found;
                    if (expression->kind == NL_CHECKED_IF ||
                        expression->kind == NL_CHECKED_MATCH) {
                        found =
                            guard_answers(edge, nl_fragment_world(edge), init,
                                          NL_INTEGER_GUARD_JOIN, query, 0);
                        if (!found.proved)
                            for (size_t j = 0; j < 2; ++j)
                                if (other_arm_ends(edge, init, j))
                                    found = guard_answers(edge, world, init, j,
                                                          query, 0);
                    } else {
                        found = guard_answers(edge, world, init, 0, query, 0);
                    }
                    answer = meet_facts(query, answer, found);
                    if (answered(query, answer))
                        return answer;
                }
                item = n->next_item;
            }
        }
        if (edge == body)
            break;
        entered = edge;
        edge = nl_integer_guard_parent(edge, &site, &arm);
    }
    return answer;
}

bool nl_integer_replay_excludes(const NLCheckedFragment *f, NLCheckedNodeId id,
                                const NLCheckedFragment *body,
                                const NLCheckedNodeView *operand,
                                size_t excluded)
{
    const GuardQuery query = {.fragment = f,
                              .world = nl_fragment_world(f),
                              .operand = operand,
                              .question = EXCLUDE_VALUE,
                              .bound = excluded};
    return operand && prior_guard(f, id, body, &query).proved;
}

bool nl_integer_replay_quotient(const NLCheckedFragment *f, NLCheckedNodeId id,
                                const NLCheckedFragment *body,
                                const NLIntegerType *type,
                                const NLCheckedNodeView *dividend,
                                const NLCheckedNodeView *divisor)
{
    const GuardQuery query =
        quotient_query(f, nl_fragment_world(f), type, dividend, divisor);
    return dividend && divisor && prior_guard(f, id, body, &query).proved;
}

static bool replay_range(const NLCheckedFragment *f, NLCheckedNodeId id,
                         const NLCheckedFragment *body,
                         const NLCheckedFragment *operand_owner,
                         const NLSemanticContext *operand_world,
                         const NLCheckedNodeView *operand,
                         const NLIntegerSpanBounds *span_bounds,
                         NLIntegerRange *current)
{
    if (!operand)
        return true;
    /* As in CHECK, contradictory facts leave the evaluated Copy alone. */
    const NLIntegerRange before = *current;
    for (NLRangeAttempt attempt = NL_RANGE_EVERY_FACT;
         attempt < NL_RANGE_ATTEMPTS; ++attempt) {
        PredicateMemo memo = {0};
        const GuardQuery query = {.fragment = operand_owner,
                                  .world = operand_world,
                                  .operand = operand,
                                  .question = INTEGER_RANGE,
                                  .lexical_bounds = span_bounds != NULL,
                                  .copies_only = attempt >= NL_RANGE_COPIES,
                                  .type_bounds =
                                      attempt == NL_RANGE_TYPE_BOUNDS ||
                                      attempt == NL_RANGE_COPIES_TYPE_BOUNDS,
                                  .span_bounds = span_bounds,
                                  .memo = &memo};
        *current = before;
        if (!finish_range_query(&memo, prior_guard(f, id, body, &query),
                                current))
            return false;
        if (!nl_integer_range_empty(*current))
            break;
    }
    return true;
}

bool nl_integer_replay_range(const NLCheckedFragment *f, NLCheckedNodeId id,
                             const NLCheckedFragment *body,
                             const NLCheckedNodeView *operand,
                             NLIntegerRange *current)
{
    return replay_range(f, id, body, f, nl_fragment_world(f), operand, NULL,
                        current);
}

bool nl_integer_replay_order(const NLCheckedFragment *f, NLCheckedNodeId id,
                             const NLCheckedFragment *body,
                             const NLCheckedNodeView *lower,
                             const NLCheckedNodeView *upper, bool strict,
                             bool *found)
{
    PredicateMemo memo = {0};
    const GuardQuery query = {.fragment = f,
                              .world = nl_fragment_world(f),
                              .operand = lower,
                              .upper_operand = upper,
                              .question = INTEGER_ORDER,
                              .strict = strict,
                              .memo = &memo};
    *found = prior_guard(f, id, body, &query).proved;
    free(memo.entries);
    return !memo.failed;
}

bool nl_integer_replay_unentered(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 const NLCheckedFragment *body)
{
    const GuardQuery query = {.question = UNENTERED};
    return prior_guard(f, id, body, &query).proved;
}

static NLIntegerOp range_operation(const NLCheckedFragment *f,
                                   const NLCheckedNodeView *node,
                                   const NLIntegerType *type)
{
    const NLIntegerOp op = nl_integer_read_op(f->source, node->name);
    if (!nl_integer_arithmetic(op) && !nl_integer_shift(op))
        return NL_INTEGER_INVALID;
    if (node->kind == NL_CHECKED_INTEGER_BINARY)
        return op;
    if (type->kind == NL_TYPE_USIZE &&
        ((node->kind == NL_CHECKED_USIZE_ADDITION && op == NL_INTEGER_ADD) ||
         (node->kind == NL_CHECKED_USIZE_SUBTRACTION && op == NL_INTEGER_SUB) ||
         (node->kind == NL_CHECKED_USIZE_MULTIPLICATION &&
          op == NL_INTEGER_MUL) ||
         (node->kind == NL_CHECKED_USIZE_DIVISION && op == NL_INTEGER_DIV) ||
         (node->kind == NL_CHECKED_USIZE_REMAINDER && op == NL_INTEGER_REM)))
        return op;
    return NL_INTEGER_INVALID;
}

static bool range_literal(const NLCheckedNodeView *node,
                          const NLIntegerType *type)
{
    switch (node->kind) {
    case NL_CHECKED_U8_LITERAL:
        return type->kind == NL_TYPE_U8;
    case NL_CHECKED_U16_LITERAL:
        return type->kind == NL_TYPE_U16;
    case NL_CHECKED_USIZE_LITERAL:
    case NL_CHECKED_STORAGE_LEN: /* the size of the allocated type */
        return type->kind == NL_TYPE_USIZE;
    case NL_CHECKED_INTEGER_LITERAL:
        return true;
    default:
        return false;
    }
}

/* Numeric place and scope IDs may repeat in disjoint IF forks. Qualify a
 * length by the actual enclosing lexical loan header in the owning graph.
 * A formal has no header here. Its reference facts then name the one loan of
 * the caller that every projection in this body derives from. */
static const NLCheckedNodeView *
span_loan(const NLCheckedFragment *f, NLSourceSpan use, NLReferenceFacts ref)
{
    for (size_t depth = 0; f && depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        for (size_t i = 0; i < f->count; ++i) {
            const NLCheckedNodeView *n = &f->nodes[i];
            if (n->kind == NL_CHECKED_LOAN_HEADER && n->loan.implicit_local &&
                n->loan.scope == ref.scope && n->loan.place == ref.place &&
                n->loan.incarnation == ref.incarnation &&
                contains(n->span, use))
                return n;
        }
        f = range_parent(f);
    }
    return NULL;
}

static bool same_reference_copy(NLSemanticValueView a, NLSemanticValueView b)
{
    b.carrier = a.carrier;
    b.owner_place = a.owner_place;
    return nl_node_value_same(a, b);
}

/* A projection can be bound and copied. Cross only the original prefix of a
 * fork and authenticate each Copy before using the issuing operation. What no
 * operation of the function issued is the package of a parameter. */
static const NLCheckedNodeView *span_original(const NLCheckedFragment **owner,
                                              const NLSemanticContext *world,
                                              NLCheckedNodeId before,
                                              NLValueId *original,
                                              NLSemanticValueView input)
{
    const NLCheckedFragment *f = *owner;
    NLValueId value = *original;
    *original = 0;
    for (size_t depth = 0; f && depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedFragment *parent = range_parent(f);
        if (parent && value <= f->branch_value_prefix) {
            f = parent;
            before = f->count + 1;
            continue;
        }
        const NLCheckedNodeView *copy = NULL, *source = NULL;
        for (NLCheckedNodeId id = 1; id < before; ++id) {
            const NLCheckedNodeView *node = nl_checked_node_view(f, id);
            if (!node || node->type != input.type || node->result_count != 1 ||
                node->results[0].type != input.type ||
                node->results[0].value != value)
                continue;
            if (node->kind == NL_CHECKED_IDENTIFIER &&
                node->value_use == NL_VALUE_COPIED)
                copy = node;
            if (node->kind == NL_CHECKED_ARRAY_SPAN ||
                node->kind == NL_CHECKED_SUBSPAN ||
                node->kind == NL_CHECKED_SPAN_ELEMENT ||
                node->kind == NL_CHECKED_FIELD_REF)
                source = node;
        }
        if (copy) {
            NLSemanticValueView prior;
            if (!copy->copied_from || copy->copied_from >= value ||
                !nl_semantic_value_view(world, copy->copied_from, &prior) ||
                !same_reference_copy(prior, input))
                return NULL;
            value = copy->copied_from;
            input = prior;
            before = (NLCheckedNodeId)(copy - f->nodes) + 1;
            continue;
        }
        *owner = f;
        *original = value;
        return source;
    }
    return NULL;
}

static const NLCheckedNodeView *
span_reference_source(const NLCheckedFragment **owner,
                      const NLSemanticContext *world, NLCheckedNodeId before,
                      NLValueId value, NLSemanticValueView input)
{
    const NLCheckedFragment *f = *owner;
    const NLCheckedNodeView *const source =
        span_original(&f, world, before, &value, input);
    if (source)
        *owner = f;
    return source;
}

/* A ref to one element, or to a field at any depth inside one. */
typedef struct {
    const NLCheckedFragment *owner;
    const NLCheckedNodeView *element; /* the operation that selected it */
    NLValueId base;                   /* its ref, or that of a parameter */
    size_t depth;
    size_t fields[NL_SEMANTIC_MAX_DEPTH]; /* from the inside out */
} ElementPath;

static bool element_path(const NLCheckedFragment *f,
                         const NLSemanticContext *world, NLCheckedNodeId id,
                         ElementPath *out)
{
    out->depth = 0;
    while (out->depth < NL_SEMANTIC_MAX_DEPTH) {
        const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
        NLSemanticValueView ref;
        if (!node || node->result_count != 1 ||
            !nl_semantic_value_view(world, node->results[0].value, &ref))
            return false;
        NLValueId base = node->results[0].value;
        const NLCheckedNodeView *const source =
            span_original(&f, world, id + 1, &base, ref);
        if (!base)
            return false;
        if (!source || source->kind != NL_CHECKED_FIELD_REF) {
            out->owner = f;
            out->element = source;
            out->base = base;
            return true;
        }
        out->fields[out->depth++] = source->field.index;
        id = source->first_argument;
    }
    return false;
}

/* The same index into the same span selects the same element. */
static bool same_element(const NLSemanticContext *world, const ElementPath *a,
                         const ElementPath *b)
{
    if (a->owner == b->owner && a->base == b->base)
        return true;
    if (!a->element || !b->element ||
        a->element->kind != NL_CHECKED_SPAN_ELEMENT ||
        b->element->kind != NL_CHECKED_SPAN_ELEMENT)
        return false;
    ElementPath spans[2];
    const NLCheckedNodeView *index[2];
    NLSemanticValueView number[2];
    for (size_t i = 0; i < 2; ++i) {
        const ElementPath *const path = i ? b : a;
        const NLCheckedNodeId span = path->element->first_argument;
        if (!element_path(path->owner, world, span, &spans[i]))
            return false;
        index[i] = nl_checked_node_view(
            path->owner,
            nl_checked_node_view(path->owner, span)->next_argument);
        if (!index[i] || index[i]->result_count != 1 ||
            !nl_semantic_value_view(world, index[i]->results[0].value,
                                    &number[i]))
            return false;
    }
    return spans[0].owner == spans[1].owner && spans[0].base == spans[1].base &&
           ((number[0].scalar_known && number[1].scalar_known &&
             number[0].scalar_value == number[1].scalar_value) ||
            same_observation(a->owner, world, index[0], b->owner, world,
                             index[1], true));
}

/* What an earlier read found where this ref to an element points, or at the
 * field below it that the fields lead to, if none of the places that it can
 * name has changed since. */
NLValueId nl_integer_earlier_read(const NLCheckedFragment *f,
                                  const NLSemanticContext *world,
                                  NLCheckedNodeId ref, const size_t *fields,
                                  size_t depth, NLValueFactId changed)
{
    ElementPath path, other;
    if (!element_path(f, world, ref, &path) ||
        depth > NL_SEMANTIC_MAX_DEPTH - path.depth)
        return 0;
    memmove(path.fields + depth, path.fields,
            path.depth * sizeof(*path.fields));
    for (size_t i = 0; i < depth; ++i)
        path.fields[i] = fields[depth - 1 - i];
    path.depth += depth;
    /* Every node of the fragments around this one was evaluated before. */
    for (; f; f = range_parent(f))
        for (size_t i = f->count; i-- > 0;) {
            const NLCheckedNodeView *const n = &f->nodes[i];
            if (n->kind != NL_CHECKED_LINK_READ || n->result_count != 1 ||
                n->value_use != NL_VALUE_COPIED || !n->read_fact ||
                n->read_fact < changed ||
                !element_path(f, world, n->first_argument, &other) ||
                other.depth > path.depth ||
                memcmp(path.fields + (path.depth - other.depth), other.fields,
                       other.depth * sizeof(*path.fields)) ||
                !same_element(world, &path, &other))
                continue;
            NLValueId found = n->results[0].value;
            for (size_t rest = path.depth - other.depth; found && rest-- > 0;) {
                NLSemanticValueView package;
                found = nl_semantic_value_view(world, found, &package) &&
                                path.fields[rest] < package.field_count
                            ? package.fields[path.fields[rest]]
                            : 0;
            }
            if (found)
                return found;
        }
    return 0;
}

/* Whether both values of this function are Copies of one evaluation. */
bool nl_integer_same_copy(const NLCheckedFragment *f,
                          const NLSemanticContext *world, NLValueId a,
                          NLValueId b)
{
    NLSemanticValueView v;
    if (!nl_semantic_value_view(world, a, &v))
        return false;
    const NLCheckedFragment *const home = function_fragment(f);
    const NLCheckedFragment *x = f, *y = f;
    a = copy_origin_from(home, &x, world, a, v.type);
    b = copy_origin_from(home, &y, world, b, v.type);
    return a && a == b && x == y;
}

/* A completed inquiry can have no fact. Failure means range workspace OOM. */
static bool span_length_fact(const NLCheckedFragment *f,
                             const NLSemanticContext *world, NLCheckedNodeId id,
                             const NLCheckedNodeView *node,
                             const NLIntegerType *type,
                             const NLIntegerSpanBounds *bounds, bool *known)
{
    *known = false;
    if (!bounds || type->kind != NL_TYPE_USIZE ||
        node->kind != NL_CHECKED_SPAN_LENGTH || node->argument_count != 1 ||
        !node->first_argument || node->first_argument >= id ||
        !node->has_scalar_result || !node->scalar_result.known)
        return true;
    const NLSemanticValueView *span = bounds->span;
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticValueView input;
    if (!(arg && arg->type == span->type && arg->result_count == 1 &&
          arg->results[0].type == span->type && !arg->next_argument &&
          nl_semantic_value_view(world, arg->results[0].value, &input) &&
          input.type == span->type && !input.reference_count &&
          input.reference.place == span->reference.place &&
          input.reference.incarnation == span->reference.incarnation &&
          input.reference.scope == span->reference.scope &&
          input.reference.provenance == span->reference.provenance &&
          input.reference.readable == span->reference.readable &&
          input.reference.writable == span->reference.writable &&
          node->scalar_result.value == input.span_length &&
          span_loan(f, node->span, input.reference) == bounds->loan))
        return true;
    if (input.span_start == span->span_start &&
        input.span_length == span->span_length) {
        const NLCheckedFragment *owner = f;
        if (!bounds->source) {
            *known = true;
            return true;
        }
        const NLCheckedNodeView *source =
            span_reference_source(&owner, world, node->first_argument + 1,
                                  arg->results[0].value, input);
        /* Two whole projections of the same Array loan have the same length
         * for every actual. A subspan still needs the exact checked source. */
        *known = source == bounds->source ||
                 (source && source->kind == NL_CHECKED_ARRAY_SPAN &&
                  bounds->source->kind == NL_CHECKED_ARRAY_SPAN);
        return true;
    }
    if (bounds->source)
        return true;

    /* A different span can give a numerical bound only if its own checked
     * source fixes that length without a particular caller's scalar values.
     * The target span and its placement remain separate obligations. */
    NLSemanticPlaceView root;
    NLSemanticTypeView array_type;
    if (!nl_semantic_place_view(world, input.reference.place, &root) ||
        !nl_semantic_type_view(world, root.type, &array_type) ||
        array_type.kind != NL_TYPE_ARRAY ||
        input.span_start > array_type.element_count ||
        input.span_length > array_type.element_count - input.span_start)
        return true;
    const NLCheckedFragment *owner = f;
    const NLCheckedNodeView *producer = span_reference_source(
        &owner, world, node->first_argument + 1, arg->results[0].value, input);
    if (!producer ||
        span_loan(owner, producer->span, input.reference) != bounds->loan)
        return true;
    if (producer->kind == NL_CHECKED_ARRAY_SPAN) {
        *known = producer->argument_count == 1 && input.span_start == 0 &&
                 input.span_length == array_type.element_count;
        return true;
    }
    if (producer->kind != NL_CHECKED_SUBSPAN || producer->argument_count != 3)
        return true;
    const NLCheckedNodeView *base =
        nl_checked_node_view(owner, producer->first_argument);
    const NLCheckedNodeView *start =
        base ? nl_checked_node_view(owner, base->next_argument) : NULL;
    const NLCheckedNodeView *extent =
        start ? nl_checked_node_view(owner, start->next_argument) : NULL;
    if (!base || !start || !extent || extent->next_argument ||
        extent->type != nl_semantic_core_type(world, NL_TYPE_USIZE))
        return true;
    const NLIntegerType *usize = nl_integer_kind(NL_TYPE_USIZE);
    NLIntegerRange range = nl_integer_type_range(usize);
    /* The sibling extent must stand without the target's specialized bounds. */
    if (!lexical_expression_range(owner, world, start->next_argument, usize,
                                  NULL, &range))
        return false;
    *known =
        range.lower == input.span_length && range.upper == input.span_length;
    return true;
}

/* A non-loop write may select only the destination identified by the same
 * checked span. A numerical bound from another span (or a literal of the
 * same size) proves range but not the singular write destination. */
static bool exact_span_length(const NLCheckedFragment *f,
                              const NLSemanticContext *world,
                              NLCheckedNodeId id, const NLIntegerType *type,
                              const NLIntegerSpanBounds *bounds)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (!node || node->result_count != 1)
        return false;
    const NLCheckedFragment *owner = f;
    const NLValueId source =
        copy_origin(&owner, world, node->results[0].value, node->type);
    const size_t last = owner == f ? id : owner->count;
    for (NLCheckedNodeId n = 1; source && n <= last; ++n) {
        const NLCheckedNodeView *candidate = nl_checked_node_view(owner, n);
        NLSemanticValueView value;
        bool known;
        if (candidate->kind == NL_CHECKED_SPAN_LENGTH &&
            candidate->result_count == 1 &&
            candidate->results[0].value == source &&
            nl_guard_scalar_value(world, source, candidate->type, &value) &&
            value.scalar_known &&
            value.scalar_value == bounds->span->span_length)
            return span_length_fact(owner, world, n, candidate, type, bounds,
                                    &known) &&
                   known;
    }
    return false;
}

static bool lexical_element_range(const NLCheckedFragment *,
                                  const NLSemanticContext *, NLCheckedNodeId,
                                  const NLIntegerSpanBounds *,
                                  NLIntegerRangeRefine, void *,
                                  NLIntegerRange *);

static bool linear_element_range(const NLCheckedFragment *,
                                 const NLSemanticContext *,
                                 NLCheckedNodeId base, NLCheckedNodeId index,
                                 NLSemanticValueView span, NLIntegerPath,
                                 NLIntegerRange *);

bool nl_integer_span_point(const NLCheckedFragment *f,
                           const NLSemanticContext *world,
                           NLCheckedNodeId reference, bool inductive_loop,
                           NLIntegerPath path, NLIntegerSpanPoint *point)
{
    *point = (NLIntegerSpanPoint){0};
    const NLCheckedNodeView *ref = nl_checked_node_view(f, reference);
    NLSemanticValueView capability, span, index;
    if (!ref || ref->result_count != 1 ||
        !nl_semantic_value_view(world, ref->results[0].value, &capability) ||
        !capability.reference_count || capability.type != ref->type)
        return true;
    const NLCheckedFragment *owner = f;
    NLValueId issued = ref->results[0].value;
    const NLCheckedNodeView *element =
        span_original(&owner, world, reference + 1, &issued, capability);
    /* A field lies in the element that its base names. */
    for (size_t depth = 0; element && element->kind == NL_CHECKED_FIELD_REF &&
                           depth < NL_SEMANTIC_MAX_DEPTH;
         ++depth) {
        const NLCheckedNodeView *const base =
            nl_checked_node_view(owner, element->first_argument);
        if (!base || base->result_count != 1 ||
            !nl_semantic_value_view(world, base->results[0].value, &capability))
            return true;
        issued = base->results[0].value;
        element = span_original(&owner, world, element->first_argument + 1,
                                &issued, capability);
    }
    if (!element)
        point->given = issued;
    if (!element || element->kind != NL_CHECKED_SPAN_ELEMENT ||
        element->argument_count != 2)
        return true;
    const NLCheckedNodeView *base =
        nl_checked_node_view(owner, element->first_argument);
    const NLCheckedNodeView *operand =
        base ? nl_checked_node_view(owner, base->next_argument) : NULL;
    const NLTypeId usize = nl_semantic_core_type(world, NL_TYPE_USIZE);
    if (!base || base->result_count != 1 || !operand ||
        operand->next_argument || operand->type != usize ||
        operand->result_count != 1 ||
        !nl_guard_scalar_value(world, operand->results[0].value, usize,
                               &index) ||
        !nl_semantic_value_view(world, base->results[0].value, &span) ||
        span.type != base->type || span.reference_count || !span.span_length)
        return true;
    const NLCheckedFragment *span_owner = owner;
    NLValueId original = base->results[0].value;
    const NLCheckedNodeView *source = span_original(
        &span_owner, world, element->first_argument + 1, &original, span);
    const NLCheckedNodeView *loan =
        span_loan(owner, element->span, span.reference);
    if ((source ? source->kind == NL_CHECKED_SPAN_ELEMENT
                : !original || !span.span_open) ||
        (loan ? loan->loan.access != NL_ACCESS_WRITE || loan->loan.from_ptr ||
                    (loan->field.present && !span.span_open)
              : !inductive_loop))
        return true;
    const NLIntegerSpanBounds bounds = {.loan = loan,
                                        .source = source,
                                        .span = &span,
                                        .direct_point = !inductive_loop,
                                        .refine = path.refine,
                                        .path = path.context};
    NLIntegerRange range =
        nl_integer_type_range(nl_integer_kind(NL_TYPE_USIZE));
    if (!span.span_open &&
        !(inductive_loop ? lexical_element_range(
                               owner, world, base->next_argument, &bounds,
                               path.refine, path.context, &range)
                         : path.refine(path.context, owner, world, operand,
                                       &bounds, &range)))
        return false;
    if (inductive_loop &&
        (span.span_open || nl_integer_range_empty(range) ||
         range.upper >= span.span_length) &&
        !linear_element_range(owner, world, element->first_argument,
                              base->next_argument, span, path, &range))
        return false;
    point->bounded =
        !nl_integer_range_empty(range) && range.upper < span.span_length;
    point->skipped =
        point->bounded && index.scalar_known &&
        (index.scalar_value < range.lower || index.scalar_value > range.upper);
    return true;
}

/* Follow the exact evaluated package to a lexical producer that can supply
 * bounds without treating a specialized parameter or a field as constant. */
static NLCheckedNodeId range_copy_origin(const NLCheckedFragment **owner,
                                         const NLSemanticContext *world,
                                         NLCheckedNodeId use,
                                         const NLCheckedNodeView *copy,
                                         const NLIntegerType *type,
                                         const NLIntegerSpanBounds *span_bounds)
{
    if (copy->kind != NL_CHECKED_IDENTIFIER ||
        copy->value_use != NL_VALUE_COPIED)
        return 0;
    const NLCheckedFragment *origin = *owner;
    const NLValueId value =
        copy_origin(&origin, world, copy->results[0].value, copy->type);
    if (!value)
        return 0;
    const size_t limit = origin == *owner ? use - 1 : origin->count;
    for (NLCheckedNodeId id = nl_checked_issued(origin, value, 0);
         id && id <= limit; id = nl_checked_issued(origin, value, id)) {
        const NLCheckedNodeView *n = nl_checked_node_view(origin, id);
        if (n->type == copy->type && n->result_count == 1 &&
            n->results[0].type == copy->type &&
            (range_literal(n, type) ||
             (span_bounds && n->kind == NL_CHECKED_SPAN_LENGTH) ||
             range_operation(origin, n, type) != NL_INTEGER_INVALID ||
             nl_ordinary_integer_conversion(origin, world, n) ||
             n->kind == NL_CHECKED_BLOCK)) {
            *owner = origin;
            return id;
        }
    }
    return 0;
}

typedef struct {
    const NLSemanticContext *world;
    const NLIntegerSpanBounds *span_bounds;
    NLIntegerRangeRefine refine;
    void *path;
    PredicateMemo producers;
    bool source_only; /* only literals, not what one call's actuals prove */
    bool retaining;
    bool contradictory;
} ExpressionRangeWalk;

static bool expression_range(ExpressionRangeWalk *, const NLCheckedFragment *,
                             NLCheckedNodeId, const NLIntegerType *, size_t,
                             bool, NLIntegerRange *);

static bool intersect_copy_producer(ExpressionRangeWalk *walk,
                                    const NLCheckedFragment *f,
                                    NLCheckedNodeId id,
                                    const NLCheckedNodeView *node,
                                    const NLIntegerType *type, size_t depth,
                                    bool specialize, NLIntegerRange *range)
{
    const NLCheckedNodeId producer =
        range_copy_origin(&f, walk->world, id, node, type, walk->span_bounds);
    if (!producer)
        return true;
    /* Several Copies can refer to the same evaluated producer. One query
     * uses a single receiving world and path. Depth also affects the bound. */
    const PredicateKey key = {.owner = f,
                              .world = walk->world,
                              .node = producer,
                              .arm = specialize,
                              .depth = depth};
    PredicateMemo *memo = &walk->producers;
    if (memo->capacity) {
        const PredicateEntry *known =
            predicate_slot(memo->entries, memo->capacity, key);
        if (known->key.owner) {
            *range =
                nl_integer_range_intersect(*range, known->value.answer.range);
            return true;
        }
    }
    NLIntegerRange derived = nl_integer_type_range(type);
    if (!expression_range(walk, f, producer, type, depth, specialize,
                          &derived) ||
        !remember_predicate(
            memo, (PredicateEntry){
                      key, {.answer = {.proved = true, .range = derived}}}))
        return false;
    *range = nl_integer_range_intersect(*range, derived);
    return true;
}

/* The ordered interval uses the sign bit for its coordinate system. Convert
 * both endpoints only after proving that the entire source interval fits. */
static NLIntegerRange converted_range(const NLIntegerType *source,
                                      const NLIntegerType *target,
                                      NLIntegerRange input)
{
    const uint64_t source_sign = nl_integer_sign(source);
    const uint64_t target_sign = nl_integer_sign(target);
    return (NLIntegerRange){
        nl_integer_conversion_bits(source, target, input.lower ^ source_sign) ^
            target_sign,
        nl_integer_conversion_bits(source, target, input.upper ^ source_sign) ^
            target_sign};
}

static bool intersect_conversion_source(
    ExpressionRangeWalk *walk, const NLCheckedFragment *f, NLCheckedNodeId id,
    const NLCheckedNodeView *node, const NLIntegerType *target, size_t depth,
    bool specialize, NLIntegerRange *range)
{
    if (!nl_ordinary_integer_conversion(f, walk->world, node) ||
        node->argument_count != 1 || node->first_argument >= id)
        return true;
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticTypeView type;
    if (!arg || arg->terminates || arg->next_argument ||
        arg->result_count != 1 ||
        !nl_semantic_type_view(walk->world, arg->type, &type))
        return true;
    const NLIntegerType *source = nl_integer_kind(type.kind);
    NLIntegerRange input = nl_integer_type_range(source);
    if (!expression_range(walk, f, node->first_argument, source, depth,
                          specialize, &input))
        return false;
    if (nl_integer_conversion_fits(source, target, input))
        *range = nl_integer_range_intersect(
            *range, converted_range(source, target, input));
    return true;
}

static bool expression_range(ExpressionRangeWalk *walk,
                             const NLCheckedFragment *f, NLCheckedNodeId id,
                             const NLIntegerType *type, size_t depth,
                             bool specialize, NLIntegerRange *range)
{
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    NLSemanticTypeView declared;
    NLSemanticValueView value;
    if (!node || node->result_count != 1 ||
        !nl_semantic_type_view(walk->world, node->type, &declared) ||
        declared.kind != type->kind || node->results[0].type != node->type ||
        !nl_guard_scalar_value(walk->world, node->results[0].value, node->type,
                               &value) ||
        !nl_integer_operand_bits_fit(type, value))
        return true;
    if (walk->refine && !walk->refine(walk->path, f, walk->world, node,
                                      walk->span_bounds, range))
        return false;
    if (!walk->source_only && value.scalar_bounds.present) {
        const NLIntegerRange path = *range;
        *range = nl_integer_carried_range(value, path);
        walk->contradictory |=
            walk->retaining && (value.scalar_bounds.unentered ||
                                path.lower > value.scalar_bounds.upper ||
                                path.upper < value.scalar_bounds.lower);
    }
    const NLIntegerRange direct = *range;
    /* A particular call can take an earlier Return. If its exact result
     * contradicts a nonempty continuing range for this same value, derive
     * any missing bounds from the continuing facts and source literals.
     * Its specialized operands do not describe this edge. */
    const uint64_t ordered = value.scalar_value ^ nl_integer_sign(type);
    if (value.scalar_known && !nl_integer_range_empty(*range) &&
        (ordered < range->lower || ordered > range->upper)) {
        if (specialize || walk->retaining)
            walk->contradictory = true;
        specialize = false;
    }
    if (depth < NL_SEMANTIC_MAX_DEPTH && !nl_integer_range_empty(*range) &&
        !intersect_copy_producer(walk, f, id, node, type, depth + 1, specialize,
                                 range))
        return false;
    if (depth < NL_SEMANTIC_MAX_DEPTH && !nl_integer_range_empty(*range) &&
        !intersect_conversion_source(walk, f, id, node, type, depth + 1,
                                     specialize, range))
        return false;
    const NLCheckedNodeView *tail =
        node->kind == NL_CHECKED_BLOCK && !node->terminates
            ? nl_checked_node_view(f, node->tail)
            : NULL;
    if (tail && depth < NL_SEMANTIC_MAX_DEPTH && node->tail > id &&
        contains(node->span, tail->span) && !tail->terminates &&
        tail->type == node->type && tail->result_count == 1 &&
        tail->results[0].value == node->results[0].value &&
        tail->results[0].type == node->type &&
        !expression_range(walk, f, node->tail, type, depth + 1, specialize,
                          range))
        return false;
    const NLIntegerOp op = range_operation(f, node, type);
    const NLCheckedNodeView *const left =
        nl_checked_node_view(f, node->first_argument);
    NLCheckedUsizeOperands operands;
    if (op != NL_INTEGER_INVALID && depth < NL_SEMANTIC_MAX_DEPTH &&
        !nl_integer_range_empty(*range) && left &&
        (nl_integer_shift(op) ||
         nl_checked_usize_operands(f, id, node, node->type, &operands))) {
        const NLIntegerType *const right_type =
            nl_integer_shift(op) ? nl_integer_kind(NL_TYPE_USIZE) : type;
        NLIntegerRange lhs = nl_integer_type_range(type), derived;
        NLIntegerRange rhs = nl_integer_type_range(right_type);
        if (!expression_range(walk, f, node->first_argument, type, depth + 1,
                              specialize, &lhs) ||
            !expression_range(walk, f, left->next_argument, right_type,
                              depth + 1, specialize, &rhs))
            return false;
        if (nl_integer_shift(op)
                ? nl_integer_shift_range(type, op, lhs, rhs, &derived)
                : nl_integer_range_result(type, op, lhs, rhs, &derived))
            *range = nl_integer_range_intersect(*range, derived);
    }
    bool lexical_literal = range_literal(node, type);
    if (!specialize && !lexical_literal &&
        !span_length_fact(f, walk->world, id, node, type, walk->span_bounds,
                          &lexical_literal))
        return false;
    if (specialize ||
        (lexical_literal && value.scalar_known && node->has_scalar_result &&
         node->scalar_result.type == node->type && node->scalar_result.known &&
         node->scalar_result.value == value.scalar_value))
        *range = nl_integer_value_range(type, value, *range);
    if (nl_integer_range_empty(*range)) {
        /* How the value was made contradicts the path. What the path says of
         * the value itself is still a fact. */
        walk->contradictory = true;
        *range = direct;
    }
    return true;
}

/* Reuse the current path for the evaluated upper operand. The nested
 * inquiry uses direct integer facts by omitting further refinement of
 * comparison operands. */
static bool span_comparison_bound(const NLCheckedFragment *f,
                                  const NLSemanticContext *world,
                                  NLCheckedNodeId id, const NLIntegerType *type,
                                  const NLIntegerSpanBounds *bounds,
                                  NLIntegerRange *range)
{
    const NLIntegerSpanBounds direct = {.loan = bounds->loan,
                                        .source = bounds->source,
                                        .span = bounds->span,
                                        .nested = true,
                                        .refine = bounds->refine,
                                        .path = bounds->path};
    ExpressionRangeWalk walk = {.world = world,
                                .span_bounds = &direct,
                                .refine = bounds->refine,
                                .path = bounds->path};
    const bool success = expression_range(&walk, f, id, type, 0, false, range);
    free(walk.producers.entries);
    if (walk.contradictory)
        *range = (NLIntegerRange){1, 0};
    return success;
}

bool nl_integer_expression_range(const NLCheckedFragment *f,
                                 const NLSemanticContext *world,
                                 NLCheckedNodeId id, const NLIntegerType *type,
                                 NLIntegerRangeRefine refine, void *path,
                                 NLIntegerRange *range)
{
    ExpressionRangeWalk walk = {.world = world, .refine = refine, .path = path};
    const bool success = expression_range(&walk, f, id, type, 0, true, range);
    free(walk.producers.entries);
    return success;
}

bool nl_integer_retained_range(const NLCheckedFragment *f,
                               const NLSemanticContext *world,
                               NLCheckedNodeId id, const NLIntegerType *type,
                               NLIntegerRangeRefine refine, void *path,
                               NLIntegerRange *range, bool *contradictory)
{
    ExpressionRangeWalk walk = {
        .world = world, .refine = refine, .path = path, .retaining = true};
    const NLIntegerRange all = *range;
    const bool success = expression_range(&walk, f, id, type, 0, false, range);
    free(walk.producers.entries);
    *contradictory = walk.contradictory;
    if (walk.contradictory) {
        const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
        NLSemanticValueView value;
        /* What the value carried remains, and what the path says of the value
         * itself as far as the two agree. */
        const NLIntegerRange carried =
            nl_semantic_value_view(world, node->results[0].value, &value)
                ? nl_integer_carried_range(value, all)
                : all;
        *range = nl_integer_range_intersect(carried, *range);
        if (nl_integer_range_empty(*range))
            *range = carried;
    }
    return success;
}

NLScalarBounds nl_integer_join_bounds(const NLIntegerType *type,
                                      NLSemanticValueView a,
                                      NLSemanticValueView b)
{
    if (nl_integer_unentered(a))
        return b.scalar_bounds;
    if (nl_integer_unentered(b))
        return a.scalar_bounds;
    const uint32_t from = a.scalar_bounds.from && b.scalar_bounds.from
                              ? a.scalar_bounds.from | b.scalar_bounds.from
                              : 0;
    if (!a.scalar_bounds.present || !b.scalar_bounds.present)
        return (NLScalarBounds){.from = from};
    const NLIntegerRange hull = nl_integer_range_hull(
        (NLIntegerRange){a.scalar_bounds.lower, a.scalar_bounds.upper},
        (NLIntegerRange){b.scalar_bounds.lower, b.scalar_bounds.upper});
    const size_t ones = (size_t)nl_integer_mask(type);
    return (NLScalarBounds){
        .present = true,
        .excludes_zero = nl_integer_carried_exclusion(type, a, 0) &&
                         nl_integer_carried_exclusion(type, b, 0),
        .excludes_ones = nl_integer_carried_exclusion(type, a, ones) &&
                         nl_integer_carried_exclusion(type, b, ones),
        .from = from,
        .lower = hull.lower,
        .upper = hull.upper};
}

/* One evaluated integer. Reads of one unchanged field version are the same
 * integer; a later version is another. The atom of a signed one is its distance
 * from the least value of its type, so that no atom is negative. */
typedef struct {
    const NLCheckedFragment *owner;
    const NLSemanticContext *world;
    NLValueId value;
    const NLCheckedField *field;
    const NLCheckedFragment *field_owner;
    NLCheckedNodeId producer; /* in the owner, or zero */
    ValuePart part;           /* where it is in what was joined there */
    uint64_t maximum;
    uint64_t offset; /* the integer is the atom without it */
    bool asked;      /* no value, but the product that is asked for */
    bool entered;    /* no value, but one if its owner was evaluated */
    bool truth;      /* a bool, which is one if it is true */
} LinearAtom;

/* The edges whose facts are being collected, from the inquiry inwards. */
typedef struct LinearScope {
    const NLCheckedFragment *edge;
    const struct LinearScope *outer;
    size_t depth;
} LinearScope;

/* The facts of an inquiry, in blocks. */
enum {
    LINEAR_BLOCK = 128
};
typedef struct LinearBlock {
    struct LinearBlock *previous;
    size_t count;
    NLLinearFact facts[LINEAR_BLOCK];
} LinearBlock;

/* Each form once, however many facts have it. */
enum {
    LINEAR_FORMS = 64
};
typedef struct LinearKept {
    struct LinearKept *next;
    NLLinearForm form;
} LinearKept;

/* A form that outlives the inquiry it came from. */
typedef struct {
    size_t count;
    struct {
        LinearAtom atom; /* without an owner, a parameter of the loop */
        NLWide factor;
    } terms[NL_LINEAR_VALUE_TERMS];
    NLWide constant;
    bool with_caller;  /* what this one call gave made it true at the entry */
    bool begins_wrong; /* a trial that failed before any step */
} LinearRelation;

NLCheckedFragment *nl_checked_first_fragment(const NLCheckedFragment *f)
{
    f = function_fragment(f);
    while (f->value_caller)
        f = function_fragment(f->value_caller);
    return (NLCheckedFragment *)f;
}

/* None of these limits leads to an answer. A relation is only looked for where
 * a question needs it, so no search takes the absence of one for a fact. A
 * proof only counts with facts of its own that can be true together, and a
 * relation that nobody found is not one of them. */
enum {
    LOOP_RELATIONS = 12,    /* of the wide search */
    LOOP_ANY_RELATIONS = 8, /* the plain search ends here, and after these the
                             * wide one takes only plain ones */
    LOOP_NEAR = 3,          /* relations that differ by less than the drift */
    LOOP_DRIFT = 16,
    LOOP_OUTSIDE = 16,
    LOOP_REFUSALS = 8, /* how often the body is checked again without some */
    /* No relation is tried twice in one check of the body. At these numbers the
     * trials end, which bounds the search. */
    LOOP_TRIALS = 256,
    LOOP_LONE_TRIALS = 64
};
struct NLLoopRelations {
    const NLCheckedFragment *body;
    NLCheckedNodeId initials[NL_CONTROL_MAX_SLOTS];
    size_t slots;
    NLLoopRelations *refused;
    bool closed; /* the whole body was checked */
    size_t count;
    LinearRelation kept[LOOP_RELATIONS];
    size_t wrong; /* helpers in the proof under way */
    /* Not kept by a Continue without other helpers. */
    size_t lone_count;
    LinearRelation lone[LOOP_LONE_TRIALS];
    /* Not true at the entry, or not proved after the body was checked. */
    size_t trial_count;
    LinearRelation trials[LOOP_TRIALS];
    /* The same of its result, which no Continue has to keep. */
    size_t result_count;
    LinearRelation results[LOOP_TRIALS];
    /* Every condition that was decided when the check of the loop began, and
     * after those of its function the ones at the call of it. */
    size_t guard_count, call_count;
    /* The refused ones of a loop outlive the checks of the loop around it. */
    NLLoopRelations *inside, *next;
    bool nested;
    size_t place; /* in the source */
    const NLCheckedFragment *outside[LOOP_OUTSIDE];
    NLIntegerGuard guards[];
};

struct NLIntegerLinear {
    LinearAtom *atoms;
    size_t atom_count, atom_capacity;
    LinearBlock *blocks;
    size_t fact_count;
    LinearKept *forms[LINEAR_FORMS];
    const NLLinearFact *facts;
    /* They hold beside each edge of a join. */
    const NLLinearFact *beside;
    /* While its conditions are read once more, beside what they say. */
    const NLIntegerPath *path;
    bool joined; /* two edges were, so that what is beside them can tell */
    const NLCheckedFragment *home; /* the function of the inquiry */
    const NLCheckedFragment *site; /* the edge where it asks */
    const LinearScope *scope;
    NLLinearForm goal;       /* the question */
    NLLinearForm factors[2]; /* of the product that is asked for, if any */
    size_t product;          /* its atom */
    bool multiplies;
    bool signs; /* a factor of it can be negative as far as its type says */
    const NLLinearFact *known; /* all that was known, when it failed */
    const NLLinearFact *open;  /* the only edge of a join that failed */
    bool asked;
    bool versions, failed;
    size_t work;                 /* facts and steps, a measure of the time */
    size_t *room;                /* for the question, or NULL */
    bool wide;                   /* the second way of searching, see below */
    NLLinearExamples examples;   /* only of that way */
    const NLLinearFact *lengths; /* of the spans in the forms just read */
    /* Facts that a limit left open. They stay out of every proof. */
    const NLLinearFact *doubts;
    bool incomplete; /* a limit kept out a fact that has no form here */
    bool crowded;   /* failed only because the wide search had too many facts */
    bool undecided; /* the inquiry failed only because of a limit */
    bool unentered; /* the answer is yes because nothing gets here */
    bool contradicted; /* the facts here cannot all be true */
    bool concluded;    /* a join said that the question holds */
    /* To look at why each edge of a join says so, and what comes of it. */
    bool judges, emptied;
};

static NLWide linear_maximum(const void *atoms, size_t atom)
{
    const LinearAtom *const a = &((const LinearAtom *)atoms)[atom];
    /* A product that is larger than this counts as this. It is more than any
     * factor or bound, so that all that is said of the product stays true. */
    return a->asked ? (NLWide)1 << 70 : (NLWide)a->maximum;
}

static NLLinearSearch linear_search(NLIntegerLinear *l)
{
    return (NLLinearSearch){.maximum = linear_maximum,
                            .atoms = l->atoms,
                            .rounds = l->wide,
                            .work = &l->work,
                            .room = l->room,
                            .failed = &l->failed,
                            .examples = l->wide ? &l->examples : NULL};
}

/* CHECK refuses blocks that are nested deeper than this. Values that come from
 * each other can still lead further. */
static bool too_deep(const GuardQuery *query, size_t depth)
{
    if (depth < NL_SEMANTIC_MAX_DEPTH)
        return false;
    if (query->linear)
        query->linear->incomplete = true;
    return true;
}

/* Adds to a form that a fact or the question comes from. */
static bool linear_add(NLIntegerLinear *l, NLLinearForm *form,
                       const NLLinearForm *added, NLWide factor)
{
    const bool fits = nl_linear_add(form, added, factor);
    l->incomplete |= !fits;
    return fits;
}

static NLLinearAnswer linear_proves(NLIntegerLinear *l,
                                    const NLLinearFact *facts,
                                    const NLLinearForm *goal)
{
    return nl_linear_proves(facts, goal, linear_search(l));
}

/* Whether a limit kept a proof out. Everything follows from a contradiction,
 * and that is no proof, so a limit on the way to it changes nothing. */
static bool linear_limited(NLIntegerLinear *l, const NLLinearFact *facts,
                           NLLinearAnswer proves)
{
    return proves == NL_LINEAR_LIMIT &&
           nl_linear_contradicts(facts, linear_search(l)) != NL_LINEAR_YES;
}

static const NLLinearForm *linear_kept(NLIntegerLinear *l,
                                       const NLLinearForm *form)
{
    size_t hash = (size_t)form->constant + form->count;
    for (size_t i = 0; i < form->count; ++i)
        hash =
            hash * 31 + form->terms[i].atom * 7 + (size_t)form->terms[i].factor;
    LinearKept **const first = &l->forms[hash % LINEAR_FORMS];
    for (const LinearKept *k = *first; k; k = k->next)
        if (nl_linear_same(&k->form, form))
            return &k->form;
    LinearKept *const kept = malloc(sizeof(*kept));
    if (!kept)
        return NULL;
    *kept = (LinearKept){*first, *form};
    *first = kept;
    return &kept->form;
}

/* The conditions that the wide search reads once more multiply where one is
 * inside another. A question of it ends without an answer at this number, which
 * is more than an ordinary function may cost and takes about 100 megabytes. A
 * program that is accepted can need hundreds of thousands. */
enum {
    LINEAR_WIDE_FACTS = 4000000
};

/* The form is one that is kept, or null without memory for it. */
static const NLLinearFact *linear_cell(NLIntegerLinear *l,
                                       const NLLinearForm *form, bool unequal,
                                       const NLLinearFact *next)
{
    LinearBlock *block = l->blocks;
    ++l->work;
    if (l->wide && l->fact_count == LINEAR_WIDE_FACTS) {
        l->crowded = l->failed = true;
        return next;
    }
    if (form && (!block || block->count == LINEAR_BLOCK)) {
        block = malloc(sizeof(*block));
        if (block) {
            block->previous = l->blocks;
            block->count = 0;
            l->blocks = block;
        }
    }
    if (!form || !block) {
        l->failed = true;
        return next;
    }
    ++l->fact_count;
    NLLinearFact *const fact = &block->facts[block->count++];
    *fact = (NLLinearFact){next, form, unequal};
    return fact;
}

static const NLLinearFact *linear_fact(NLIntegerLinear *l, NLLinearForm form,
                                       bool unequal, const NLLinearFact *next)
{
    return linear_cell(l, linear_kept(l, &form), unequal, next);
}

static const NLLinearFact *
linear_meet(NLIntegerLinear *l, const NLLinearFact *a, const NLLinearFact *b)
{
    for (; a; a = a->next)
        b = linear_cell(l, a->form, a->unequal, b);
    return b;
}

/* Whether the form follows from the others, so that this fact holds. Without
 * an answer it stays out. */
static bool linear_follows(NLIntegerLinear *l, const NLLinearFact *facts,
                           const NLLinearForm *form, const NLLinearFact *fact)
{
    NLLinearAnswer answer = linear_proves(l, facts, form);
    if (answer == NL_LINEAR_NO && l->doubts)
        answer = linear_proves(l, linear_meet(l, l->doubts, facts), form) ==
                         NL_LINEAR_NO
                     ? NL_LINEAR_NO
                     : NL_LINEAR_LIMIT;
    if (!linear_limited(l, facts, answer))
        return answer == NL_LINEAR_YES;
    if (fact->unequal) {
        l->incomplete = true;
        return false;
    }
    for (const NLLinearFact *f = l->doubts; f; f = f->next)
        if (nl_linear_same(f->form, fact->form))
            return false;
    l->doubts = linear_fact(l, *fact->form, false, l->doubts);
    return false;
}

/* A fact that a limit kept out could have been the contradiction. There is none
 * if even all of these facts together do not contradict the others. */
static NLLinearAnswer linear_contradicts(NLIntegerLinear *l,
                                         const NLLinearFact *facts)
{
    NLLinearAnswer answer = nl_linear_contradicts(facts, linear_search(l));
    if (answer == NL_LINEAR_NO && l->doubts)
        answer = nl_linear_contradicts(linear_meet(l, l->doubts, facts),
                                       linear_search(l));
    else if (answer == NL_LINEAR_YES)
        return answer;
    return answer == NL_LINEAR_NO && !l->incomplete ? NL_LINEAR_NO
                                                    : NL_LINEAR_LIMIT;
}

/* a <= b, with a distance that can be part of the comparison. */
static const NLLinearFact *
linear_at_most(NLIntegerLinear *l, const NLLinearForm *a, const NLLinearForm *b,
               NLWide distance, const NLLinearFact *next)
{
    NLLinearForm form = *a;
    const NLLinearForm offset = {.constant = distance};
    return linear_add(l, &form, b, -1) && linear_add(l, &form, &offset, 1)
               ? linear_fact(l, form, false, next)
               : next;
}

static const NLLinearFact *linear_equal(NLIntegerLinear *l,
                                        const NLLinearForm *a,
                                        const NLLinearForm *b,
                                        const NLLinearFact *next)
{
    return linear_at_most(l, a, b, 0, linear_at_most(l, b, a, 0, next));
}

static bool linear_entails(NLIntegerLinear *l, const NLLinearFact *facts,
                           const NLLinearFact *wanted)
{
    if (!wanted->unequal)
        return linear_follows(l, facts, wanted->form, wanted);
    for (const NLLinearFact *f = facts; f; f = f->next)
        if (f->unequal && nl_linear_same(f->form, wanted->form))
            return true;
    for (int sign = -1; sign <= 1; sign += 2) {
        NLLinearForm strict = {.constant = 1};
        if (linear_add(l, &strict, wanted->form, sign) &&
            linear_follows(l, facts, &strict, wanted))
            return true;
    }
    return false;
}

static const NLLinearFact *linear_strict(NLIntegerLinear *,
                                         const NLLinearFact *);
static const NLLinearFact *linear_asked(NLIntegerLinear *,
                                        const NLLinearFact *);

/* Whether these facts, which contradict each other, are all that answers the
 * question. */
static bool linear_empty(NLIntegerLinear *l, const NLLinearFact *facts)
{
    return linear_contradicts(l, facts) == NL_LINEAR_YES &&
           (l->emptied || nl_linear_agreed(facts, &l->goal, linear_search(l)) !=
                              NL_LINEAR_YES);
}

/* If an edge was taken, the other conditions on the path can say more. */
static bool linear_taken(NLIntegerLinear *l, const NLLinearFact *edge,
                         bool *empty)
{
    const NLIntegerPath *const path = l->path;
    if (!path || l->failed)
        return false;
    const NLLinearFact *const facts = l->facts, *const beside = l->beside;
    l->path = NULL;
    l->beside = edge;
    l->facts = NULL;
    l->failed |= !path->facts(path->context, l);
    const NLLinearFact *const all =
        linear_strict(l, linear_asked(l, linear_meet(l, l->facts, edge)));
    l->facts = facts;
    l->beside = beside;
    l->path = path;
    const bool proves =
        !l->failed && (linear_proves(l, all, &l->goal) == NL_LINEAR_YES ||
                       linear_contradicts(l, all) == NL_LINEAR_YES);
    *empty = l->judges && proves && linear_empty(l, all);
    return proves;
}

/* Only what holds on both edges remains after them. Each edge can answer the
 * question itself in its own way. A fact of the path to the inquiry holds
 * beside both, because evaluated values do not change. */
static const NLLinearFact *
linear_join(NLIntegerLinear *l, const NLLinearFact *a, const NLLinearFact *b)
{
    const NLLinearFact *const edges[] = {a, b};
    l->joined = true;
    const NLLinearFact *const known[] = {
        l->beside ? linear_meet(l, a, l->beside) : a,
        l->beside ? linear_meet(l, b, l->beside) : b};
    const NLLinearFact *both = NULL;
    for (size_t i = 0; i < 2; ++i) {
        /* Everything follows from facts that contradict each other. */
        const bool beside =
            l->beside && !(l->judges && linear_contradicts(l, known[1 - i]) ==
                                            NL_LINEAR_YES);
        for (const NLLinearFact *f = edges[i]; f; f = f->next)
            if (linear_entails(l, edges[1 - i], f) ||
                (beside && linear_entails(l, known[1 - i], f)))
                both = linear_cell(l, f->form, f->unequal, both);
    }
    bool proves[2], empty[2];
    for (size_t i = 0; i < 2; ++i) {
        const NLLinearFact *const facts =
            linear_strict(l, linear_asked(l, known[i]));
        proves[i] = linear_follows(l, facts, &l->goal,
                                   &(NLLinearFact){.form = &l->goal});
        /* What is known beside this edge can say that it was not taken. */
        proves[i] |= l->wide && l->beside && !proves[i] &&
                     linear_contradicts(l, facts) == NL_LINEAR_YES;
        empty[i] = l->judges && proves[i] && linear_empty(l, facts);
        proves[i] |= !proves[i] && linear_taken(l, facts, &empty[i]);
    }
    if (proves[0] && proves[1]) {
        l->concluded = true;
        l->emptied |= empty[0] && empty[1];
        return linear_fact(l, l->goal, false, both);
    }
    if (proves[0] || proves[1])
        l->open = edges[proves[0]];
    return both;
}

static size_t linear_atom(NLIntegerLinear *l, LinearAtom atom)
{
    if (l->versions && !atom.asked && !atom.entered) {
        atom.field = field_version(atom.owner, atom.value);
        if (atom.field)
            atom.field_owner =
                field_version_owner(atom.owner, atom.field->child_fact);
        if (!atom.field_owner)
            atom.field = NULL;
    }
    for (size_t i = 0; i < l->atom_count && !atom.asked; ++i) {
        const LinearAtom *const known = &l->atoms[i];
        const NLCheckedField *const x = known->field, *const y = atom.field;
        if (known->asked || known->entered != atom.entered)
            continue;
        if ((known->owner == atom.owner && known->value == atom.value) ||
            (x && y && known->field_owner == atom.field_owner &&
             same_field_version(x, y)))
            return i;
    }
    if (l->atom_count == l->atom_capacity) {
        const size_t capacity = l->atom_capacity ? l->atom_capacity * 2 : 32;
        LinearAtom *const atoms =
            capacity <= SIZE_MAX / sizeof(*atoms)
                ? realloc(l->atoms, capacity * sizeof(*atoms))
                : NULL;
        if (!atoms) {
            l->failed = true;
            return SIZE_MAX;
        }
        l->atoms = atoms;
        l->atom_capacity = capacity;
    }
    l->atoms[l->atom_count] = atom;
    return l->atom_count++;
}

static const NLIntegerType *linear_type(const NLSemanticContext *, NLTypeId);

/* The right side of a logical operation was evaluated on this edge, with the
 * products in it. */
static const NLLinearFact *linear_entered(NLIntegerLinear *l,
                                          const NLCheckedFragment *arm,
                                          const NLLinearFact *facts)
{
    const NLIntegerType *type;
    for (size_t i = 0; l->wide && i < l->atom_count; ++i) {
        const LinearAtom *const a = &l->atoms[i];
        const NLCheckedNodeView *const n =
            a->owner == arm ? nl_checked_node_view(arm, a->producer) : NULL;
        if (!n || !(type = linear_type(a->world, n->type)) ||
            range_operation(arm, n, type) != NL_INTEGER_MUL)
            continue;
        const size_t atom = linear_atom(
            l, (LinearAtom){.owner = arm, .maximum = 1, .entered = true});
        return atom != SIZE_MAX
                   ? linear_fact(l,
                                 (NLLinearForm){.count = 1,
                                                .terms = {{atom, -1}},
                                                .constant = 1},
                                 false, facts)
                   : facts;
    }
    return facts;
}

/* More than any value of a type, and the same wherever it is used. */
#define LINEAR_FAR ((NLWide)1 << 68)

/* The integer that an atom stands for. */
static NLLinearForm linear_self(const NLIntegerLinear *l, size_t atom)
{
    return (NLLinearForm){.count = 1,
                          .terms = {{atom, 1}},
                          .constant = -(NLWide)l->atoms[atom].offset};
}

static const NLIntegerType *linear_type(const NLSemanticContext *world,
                                        NLTypeId id)
{
    /* A byte is no integer, but both of its conversions keep one number. */
    NLSemanticTypeView type;
    const NLIntegerType *const integer =
        nl_semantic_type_view(world, id, &type)
            ? nl_integer_kind(type.kind == NL_TYPE_BYTE ? NL_TYPE_U8
                                                        : type.kind)
            : NULL;
    return nl_integer_representation(integer) &&
                   integer->family != NL_INTEGER_MODULAR
               ? integer
               : NULL;
}

/* The integer that this pattern of a type stands for. */
static NLWide linear_integer(const NLIntegerType *type, size_t bits)
{
    const uint64_t sign = nl_integer_sign(type);
    return (NLWide)(bits ^ sign) - (NLWide)sign;
}

static void linear_free(NLIntegerLinear *l)
{
    while (l->blocks) {
        LinearBlock *const block = l->blocks;
        l->blocks = block->previous;
        free(block);
    }
    for (size_t i = 0; i < LINEAR_FORMS; ++i)
        while (l->forms[i]) {
            LinearKept *const kept = l->forms[i];
            l->forms[i] = kept->next;
            free(kept);
        }
    free(l->atoms);
    nl_linear_forget(&l->examples);
}

/* Find the operation that issued an evaluated value in its own fragment. */
static NLCheckedNodeId linear_producer(const NLCheckedFragment *f,
                                       NLValueId value, NLTypeId type)
{
    for (NLCheckedNodeId id = nl_checked_issued(f, value, 0); id;
         id = nl_checked_issued(f, value, id)) {
        const NLCheckedNodeView *const n = nl_checked_node_view(f, id);
        if (n->type != type || n->result_count != 1 ||
            n->results[0].type != type)
            continue;
        if (integer_operation(n->kind) || n->kind == NL_CHECKED_LOOP ||
            ((n->kind == NL_CHECKED_IF || n->kind == NL_CHECKED_MATCH) &&
             n->normal_arms > 1))
            return id;
    }
    return 0;
}

static bool linear_length(NLIntegerLinear *, const NLCheckedFragment *,
                          const NLSemanticContext *, NLCheckedNodeId span,
                          size_t depth, NLLinearForm *);
static bool linear_issued(NLIntegerLinear *, const NLCheckedFragment *,
                          const NLSemanticContext *, NLValueId, NLTypeId,
                          size_t depth, NLLinearForm *);

/* What the exits of this called function join in, or zero. */
static NLValueId returned_value(const NLCheckedFragment *body)
{
    const NLCheckedNodeView *const root =
        body && body->value_caller && !body->paths_closed &&
                nl_control_exits_count(body->exits)
            ? nl_checked_node_view(body, body->root)
            : NULL;
    return !root                     ? 0
           : root->terminates        ? root->returned.value
           : root->result_count == 1 ? root->results[0].value
                                     : 0;
}

/* Whether that is this value, or a package with this value in it. */
static bool joins_returns(const NLCheckedFragment *body,
                          const NLSemanticContext *world, NLValueId value,
                          ValuePart *part)
{
    const NLValueId result = returned_value(body);
    *part = (ValuePart){0};
    return result && value > body->caller_values &&
           (value == result || find_part(world, result, value, part));
}

/* The choice or the loop that joined a package with this value in it. */
static NLCheckedNodeId linear_package(const NLCheckedFragment *f,
                                      const NLSemanticContext *world,
                                      NLValueId value, ValuePart *part)
{
    for (NLCheckedNodeId id = 1; id <= f->count; ++id) {
        const NLCheckedNodeView *const n = nl_checked_node_view(f, id);
        *part = (ValuePart){0};
        if (n->result_count == 1 &&
            (n->kind == NL_CHECKED_LOOP ||
             ((n->kind == NL_CHECKED_IF || n->kind == NL_CHECKED_MATCH) &&
              n->normal_arms > 1)) &&
            find_part(world, n->results[0].value, value, part))
            return id;
    }
    return 0;
}

static bool linear_value(NLIntegerLinear *l, const NLCheckedFragment *f,
                         const NLSemanticContext *world, NLCheckedNodeId id,
                         size_t depth, NLLinearForm *out)
{
    const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
    if (!node || node->result_count != 1 || node->results[0].type != node->type)
        return false;
    return linear_issued(l, f, world, node->results[0].value, node->type, depth,
                         out);
}

/* An operation was admitted because its exact result fits. Its value then
 * equals the same sum over the integers. A modular one can wrap, so it stays
 * an atom of its own. */
static bool linear_operation(NLIntegerLinear *l, const NLCheckedFragment *f,
                             const NLSemanticContext *world, NLCheckedNodeId id,
                             const NLIntegerType *type, size_t depth,
                             NLLinearForm *out)
{
    const NLCheckedNodeView *const n = nl_checked_node_view(f, id);
    const NLCheckedNodeView *const left =
        nl_checked_node_view(f, n->first_argument);
    const NLIntegerOp op = range_operation(f, n, type);
    NLLinearForm a, b;
    *out = (NLLinearForm){0};
    return left && nl_integer_bounded_arithmetic(op) &&
           linear_value(l, f, world, n->first_argument, depth + 1, &a) &&
           linear_value(l, f, world, left->next_argument, depth + 1, &b) &&
           (op == NL_INTEGER_MUL
                ? (!b.count && linear_add(l, out, &a, b.constant)) ||
                      (!a.count && linear_add(l, out, &b, a.constant))
                : linear_add(l, out, &a, 1) &&
                      linear_add(l, out, &b, op == NL_INTEGER_SUB ? -1 : 1));
}

/* The choice or the loop that joined a value which no operation issued. Zero if
 * returns or a match did. */
static NLCheckedNodeId linear_joined(const NLCheckedFragment *f,
                                     const NLSemanticContext *world,
                                     NLValueId value, ValuePart *part)
{
    const NLCheckedNodeId joined = linear_package(f, world, value, part);
    if (!joined && !joins_returns(f, world, value, part) &&
        f->result_match_payload)
        (void)find_part(world, f->result_match_payload, value, part);
    return joined;
}

/* A bool is one or zero here. */
static bool linear_truth(NLIntegerLinear *l, const NLCheckedFragment *f,
                         const NLSemanticContext *world, NLValueId value,
                         NLLinearForm *out)
{
    const NLTypeId type = nl_semantic_core_type(world, NL_TYPE_BOOL);
    *out = (NLLinearForm){0};
    LinearAtom atom = {.owner = f, .world = world, .maximum = 1, .truth = true};
    atom.producer = predicate_of(&atom.owner, world, value);
    if (atom.producer) {
        atom.value =
            nl_checked_node_view(atom.owner, atom.producer)->results[0].value;
    } else {
        atom.owner = f;
        atom.value = copy_origin_from(l->home, &atom.owner, world, value, type);
        if (!atom.value)
            return false;
        /* A called choice can test a literal supplied by the caller. Its
         * origin must stay within the function asking this question. */
        size_t otherwise;
        PredicateOrigin from;
        if (fixed_value(atom.owner, world, atom.value, type, &otherwise,
                        &from)) {
            out->constant = !otherwise;
            return true;
        }
        atom.producer = linear_producer(atom.owner, atom.value, type);
        if (!atom.producer)
            atom.producer =
                linear_joined(atom.owner, world, atom.value, &atom.part);
    }
    const size_t index = linear_atom(l, atom);
    if (index == SIZE_MAX)
        return false;
    *out = linear_self(l, index);
    return true;
}

static bool linear_issued(NLIntegerLinear *l, const NLCheckedFragment *f,
                          const NLSemanticContext *world, NLValueId id,
                          NLTypeId kind, size_t depth, NLLinearForm *out)
{
    if (l->wide && kind == nl_semantic_core_type(world, NL_TYPE_BOOL))
        return linear_truth(l, f, world, id, out);
    const NLIntegerType *const type = linear_type(world, kind);
    l->incomplete |= depth >= NL_SEMANTIC_MAX_DEPTH;
    if (!type || depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    const NLCheckedFragment *owner = f;
    const NLValueId value = copy_origin_from(l->home, &owner, world, id, kind);
    if (!value)
        return false;
    const NLCheckedNodeId producer = linear_producer(owner, value, kind);
    const NLCheckedNodeView *const n = nl_checked_node_view(owner, producer);
    *out = (NLLinearForm){0};
    if (n && range_literal(n, type) && n->has_scalar_result &&
        n->scalar_result.known) {
        out->constant = linear_integer(type, n->scalar_result.value);
        return true;
    }
    if (n && n->kind == NL_CHECKED_SPAN_LENGTH &&
        linear_length(l, owner, world, n->first_argument, depth + 1, out))
        return true;
    const NLCheckedNodeView *const left =
        n && n->first_argument < producer
            ? nl_checked_node_view(owner, n->first_argument)
            : NULL;
    if (left &&
        (nl_ordinary_integer_conversion(owner, world, n) ||
         nl_ordinary_octet_conversion(owner, world, n)) &&
        linear_value(l, owner, world, n->first_argument, depth + 1, out))
        return true;
    if (left && left->next_argument < producer &&
        linear_operation(l, owner, world, producer, type, depth, out) &&
        out->count <= NL_LINEAR_VALUE_TERMS)
        return true;
    ValuePart part = {0};
    const NLCheckedNodeId joined =
        l->wide && !producer ? linear_joined(owner, world, value, &part)
                             : producer;
    const size_t atom =
        linear_atom(l, (LinearAtom){.owner = owner,
                                    .world = world,
                                    .value = value,
                                    .producer = joined,
                                    .part = part,
                                    .maximum = nl_integer_mask(type),
                                    .offset = nl_integer_sign(type)});
    if (atom == SIZE_MAX)
        return false;
    *out = linear_self(l, atom);
    return true;
}

/* What an exit gave for this part of what several exits joined. */
static bool linear_given(NLIntegerLinear *l, const NLCheckedFragment *f,
                         const NLSemanticContext *world, NLCheckedNodeId id,
                         const ValuePart *part, NLLinearForm *out)
{
    const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
    if (!part->depth)
        return linear_value(l, f, world, id, 0, out);
    if (!node || node->result_count != 1)
        return false;
    NLValueId value = node->results[0].value;
    NLSemanticValueView v;
    for (size_t i = 0; i < part->depth; ++i) {
        if (!nl_semantic_value_view(world, value, &v))
            return false;
        const size_t field = part->fields[i];
        if (field == HEAP_LENGTH_PART) {
            if (i + 1 != part->depth || !nl_heap_array_type(world, v.type))
                return false;
            value = v.length_value;
        } else {
            if (field >= v.field_count)
                return false;
            value = v.fields[field];
        }
    }
    return nl_semantic_value_view(world, value, &v) &&
           linear_issued(l, f, world, value, v.type, 0, out);
}

/* The length of a heap array is the count of its allocation. The length of
 * another open span is the evaluated extent of its own subspan. The
 * length of a parameter, or of what a match takes out of one, is one unknown
 * integer, the same for every Copy. */
static bool linear_span(NLIntegerLinear *l, const NLCheckedFragment *f,
                        const NLSemanticContext *world, NLCheckedNodeId before,
                        NLValueId original, size_t depth, NLLinearForm *out)
{
    NLSemanticValueView span;
    if (!nl_semantic_value_view(world, original, &span) || span.reference_count)
        return false;
    *out = (NLLinearForm){.constant = span.span_length};
    if (!span.span_open)
        return true;
    if (span.length_value)
        return linear_issued(l, f, world, span.length_value,
                             nl_semantic_core_type(world, NL_TYPE_USIZE), depth,
                             out);
    const NLCheckedNodeView *source =
        span_original(&f, world, before, &original, span);
    /* A parameter is what the call gave, as far as its caller asks. */
    for (size_t i = 0; !source && original && f->value_caller && l->wide &&
                       original <= f->caller_values && f != l->home &&
                       i < NL_SEMANTIC_MAX_DEPTH;
         ++i) {
        nl_asked_caller(f);
        f = f->value_caller;
        if (!nl_semantic_value_view(world, original, &span))
            return false;
        source = span_original(&f, world, (NLCheckedNodeId)f->count + 1,
                               &original, span);
    }
    if (!source && original && range_parent(f) == f->result_match_parent) {
        const size_t atom = linear_atom(
            l, (LinearAtom){.owner = f,
                            .world = world,
                            .value = original,
                            .maximum = span.span_formal
                                           ? l->wide ? PTRDIFF_MAX : SIZE_MAX
                                           : span.span_length});
        *out = (NLLinearForm){.count = 1, .terms = {{atom, 1}}};
        return atom != SIZE_MAX;
    }
    const NLCheckedNodeView *const base =
        source && source->kind == NL_CHECKED_SUBSPAN
            ? nl_checked_node_view(f, source->first_argument)
            : NULL;
    const NLCheckedNodeView *const start =
        base ? nl_checked_node_view(f, base->next_argument) : NULL;
    return start && linear_value(l, f, world, start->next_argument, depth, out);
}

static bool linear_extent(NLIntegerLinear *l, const NLCheckedFragment *f,
                          const NLSemanticContext *world, NLCheckedNodeId id,
                          size_t depth, NLLinearForm *out)
{
    const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
    NLSemanticValueView span;
    return node && node->result_count == 1 &&
           nl_semantic_value_view(world, node->results[0].value, &span) &&
           span.type == node->type &&
           linear_span(l, f, world, id + 1, node->results[0].value, depth, out);
}

/* No range is larger than PTRDIFF_MAX bytes, and an element has at least one.
 * This holds where the span was evaluated. The specification has no sentence
 * for all ranges: allocation (3.2c) and entries from C (31.1) say it, and this
 * compiler refuses larger types of fixed arrays. */
static bool linear_length(NLIntegerLinear *l, const NLCheckedFragment *f,
                          const NLSemanticContext *world, NLCheckedNodeId id,
                          size_t depth, NLLinearForm *out)
{
    const NLLinearForm most = {.constant = PTRDIFF_MAX};
    if (!linear_extent(l, f, world, id, depth, out))
        return false;
    if (l->wide &&
        (out->count > 1 ||
         (out->count && l->atoms[out->terms[0].atom].maximum > PTRDIFF_MAX)))
        l->lengths = linear_at_most(l, out, &most, 0, l->lengths);
    return true;
}

static bool same_length(const NLCheckedFragment *f,
                        const NLSemanticContext *use_world, NLValueId a,
                        const NLCheckedFragment *owner,
                        const NLSemanticContext *guard_world, NLValueId b,
                        NLTypeId type)
{
    const NLCheckedNodeView *const x =
        nl_checked_node_view(f, linear_producer(f, a, type));
    const NLCheckedNodeView *const y =
        x && x->kind == NL_CHECKED_SPAN_LENGTH
            ? nl_checked_node_view(owner, linear_producer(owner, b, type))
            : NULL;
    if (!y || y->kind != NL_CHECKED_SPAN_LENGTH)
        return false;
    NLIntegerLinear l = {.home = function_fragment(f),
                         .wide = searches_wide(f)};
    NLLinearForm one, other;
    const bool same =
        linear_extent(&l, f, use_world, x->first_argument, 0, &one) &&
        linear_extent(&l, owner, guard_world, y->first_argument, 0, &other) &&
        nl_linear_add(&one, &other, -1) && !one.count && !one.constant;
    linear_free(&l);
    return same;
}

static const NLLinearFact *linear_comparison(NLIntegerLinear *l,
                                             const NLCheckedFragment *owner,
                                             const NLSemanticContext *world,
                                             NLScalarComparison op,
                                             const NLCheckedNodeId operands[2])
{
    NLLinearForm a, b;
    l->lengths = NULL;
    if (!linear_value(l, owner, world, operands[0], 0, &a) ||
        !linear_value(l, owner, world, operands[1], 0, &b))
        return NULL;
    const NLLinearFact *const known = l->lengths;
    switch (op) {
    case NL_COMPARE_LESS:
        return linear_at_most(l, &a, &b, 1, known);
    case NL_COMPARE_LESS_EQUAL:
        return linear_at_most(l, &a, &b, 0, known);
    case NL_COMPARE_GREATER:
        return linear_at_most(l, &b, &a, 1, known);
    case NL_COMPARE_GREATER_EQUAL:
        return linear_at_most(l, &b, &a, 0, known);
    case NL_COMPARE_EQUAL:
        return linear_equal(l, &a, &b, known);
    case NL_COMPARE_UNEQUAL:
        return linear_add(l, &a, &b, -1) ? linear_fact(l, a, true, known)
                                         : known;
    default:
        return known;
    }
}

/* This atom is what an exit gave. What the exit knows of that holds for it. */
static const NLLinearFact *linear_chosen(NLIntegerLinear *l, size_t atom,
                                         const NLLinearForm *tail,
                                         const NLLinearFact *facts)
{
    const NLLinearForm joined = linear_self(l, atom);
    const NLLinearFact *result = linear_equal(l, &joined, tail, facts);
    if (tail->count == 1 && tail->terms[0].factor == 1 &&
        tail->constant == -(NLWide)l->atoms[tail->terms[0].atom].offset)
        for (const NLLinearFact *f = facts; f; f = f->next)
            for (size_t i = 0; i < f->form->count; ++i) {
                const NLWide factor = f->form->terms[i].factor;
                NLLinearForm form = *f->form;
                if (form.terms[i].atom == tail->terms[0].atom &&
                    linear_add(l, &form, tail, -factor) &&
                    linear_add(l, &form, &joined, factor))
                    result = linear_fact(l, form, f->unequal, result);
            }
    /* A number has no name to replace. What bounds a value by a number then
     * bounds it by the joined value, at the same distance. */
    for (const NLLinearFact *f = l->wide && !tail->count ? facts : NULL; f;
         f = f->next) {
        NLLinearForm form = *f->form;
        const NLWide factor = form.count == 1 ? -form.terms[0].factor : 0;
        if ((factor == 1 || factor == -1) && !f->unequal &&
            linear_add(l, &form, &joined, factor) &&
            linear_add(l, &form, tail, -factor))
            result = linear_fact(l, form, false, result);
    }
    return result;
}

/* The joined value equals the one that this edge gives. A bound of a single
 * original is also a bound of the joined value, which another edge can
 * share. */
static const NLLinearFact *linear_choice(NLIntegerLinear *l, size_t atom,
                                         const NLCheckedFragment *edge,
                                         const NLCheckedFragment *owner,
                                         NLCheckedNodeId given,
                                         const NLLinearFact *facts)
{
    const LinearAtom chosen = l->atoms[atom];
    const size_t first = chosen.part.depth ? 0 : atom;
    const size_t end = chosen.part.depth ? l->atom_count : atom + 1;
    /* The edge tells of the values that are known by then. */
    for (int known = 0; known < 2; ++known) {
        for (size_t i = first; i < end; ++i) {
            const LinearAtom other = l->atoms[i];
            NLLinearForm tail;
            if (i != atom &&
                (!other.part.depth || other.owner != chosen.owner ||
                 other.producer != chosen.producer))
                continue;
            l->lengths = NULL;
            const bool given_one = linear_given(
                l, owner, nl_fragment_world(edge), given, &other.part, &tail);
            facts = known ? facts : linear_meet(l, l->lengths, facts);
            if (known && given_one)
                facts = linear_chosen(l, i, &tail, facts);
        }
        facts = known ? facts : linear_edge(l, edge, facts);
    }
    return facts;
}

bool nl_integer_guard_linear(NLIntegerLinear *l, const NLIntegerGuard *g,
                             const NLSemanticContext *world)
{
    PredicateMemo memo = {0};
    const GuardQuery query = {
        .question = LINEAR_FACTS, .linear = l, .memo = &memo};
    const GuardAnswer answer =
        guard_answers(g->owner, world, g->site, g->arm, &query, 0);
    free(memo.entries);
    l->facts = linear_meet(l, answer.facts, l->facts);
    l->failed |= memo.failed;
    return !l->failed;
}

/* The ways out of an ordinary function that its callers see: each Return, in
 * whatever arm or loop it is, and the end of the block. */
enum {
    FUNCTION_EXITS = 32
};
typedef struct {
    const NLCheckedFragment *edge;
    NLCheckedNodeId site, given;
} FunctionExit;
typedef struct {
    size_t count;
    FunctionExit exits[FUNCTION_EXITS];
} FunctionExits;

static bool same_exit(FunctionExit a, FunctionExit b)
{
    const NLSourceSpan x = nl_checked_node_view(a.edge, a.site)->span;
    const NLSourceSpan y = nl_checked_node_view(b.edge, b.site)->span;
    return x.start_byte == y.start_byte && x.end_byte == y.end_byte;
}

/* An arm that is the only one to go on is also in the fragment around it. Its
 * Returns are listed once. */
static bool list_returns(const NLCheckedFragment *f, FunctionExits *list,
                         size_t depth)
{
    if (depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    for (NLCheckedNodeId id = 1; id <= f->count; ++id) {
        const NLCheckedNodeView *const n = nl_checked_node_view(f, id);
        if (n->kind != NL_CHECKED_RETURN)
            continue;
        const FunctionExit exit = {f, id, n->initializer};
        size_t i = 0;
        while (i < list->count && !same_exit(list->exits[i], exit))
            ++i;
        if (i == FUNCTION_EXITS || n->initializer >= id)
            return false;
        if (i == list->count)
            list->exits[list->count++] = exit;
    }
    for (size_t i = 0; i < f->arm_count; ++i)
        if (!f->arms[i].artifact ||
            !list_returns(f->arms[i].artifact, list, depth + 1))
            return false;
    return true;
}

/* All of them, or none if the list is not complete. The checked body has one
 * record of every Return. */
static size_t function_exits(const NLCheckedFragment *body, FunctionExits *list)
{
    const NLCheckedNodeView *const root =
        nl_checked_node_view(body, body->root);
    list->count = 0;
    if (!root || root->kind != NL_CHECKED_BLOCK ||
        !nl_control_exits_count(body->exits) ||
        nl_control_exits_count(body->exits) >= FUNCTION_EXITS ||
        !list_returns(body, list, 0) ||
        list->count != nl_control_exits_count(body->exits))
        return list->count = 0;
    for (size_t i = 0; i < list->count; ++i)
        if (nl_control_exit_view(body->exits, i)->kind != NL_EXIT_RETURN)
            return list->count = 0;
    if (!root->terminates) {
        if (!root->tail)
            return list->count = 0;
        list->exits[list->count++] =
            (FunctionExit){body, root->tail, root->tail};
    }
    return list->count;
}

/* Whether no Return of the function comes before this value was issued. */
static bool before_returns(const NLCheckedFragment *body, NLValueId value)
{
    FunctionExits list;
    if (!nl_control_exits_count(body->exits))
        return true;
    if (!function_exits(body, &list))
        return false;
    for (size_t i = 0; i < list.count; ++i) {
        const NLCheckedFragment *edge = list.exits[i].edge, *within = NULL;
        for (; edge != body; edge = range_parent(edge))
            within = edge;
        if (within && value > within->branch_value_prefix)
            return false;
    }
    return true;
}

/* Whether every execution on this edge evaluated this atom. A choice can have
 * skipped the arm that did, unless every other arm left the block, and an edge
 * can have left before the atom had its turn. Atoms of a skipped arm are listed
 * too, because the inquiry reads the arms of a joined value. */
static bool linear_evaluated(const NLIntegerLinear *l, size_t index,
                             const NLCheckedFragment *edge)
{
    const NLCheckedFragment *f = l->atoms[index].owner;
    NLValueId issued = l->atoms[index].value;
    ValuePart part;
    for (size_t depth = 0; f && depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLCheckedFragment *around = edge;
        NLValueId last = SIZE_MAX;
        for (size_t i = 0; around && i < NL_SEMANTIC_MAX_DEPTH; ++i) {
            if (around == f)
                return l->atoms[index].value <= last;
            /* An exit of a called function comes after what its caller had. */
            const NLCheckedFragment *const parent = range_parent(around);
            last = parent ? around->branch_value_prefix : around->caller_values;
            around = parent              ? parent
                     : around != l->home ? around->value_caller
                                         : NULL;
        }
        const NLCheckedFragment *const parent =
            f->if_parent ? f->if_parent : f->result_match_parent;
        if (parent) {
            const NLCheckedNodeView *const choice = nl_checked_node_view(
                parent,
                f->if_parent ? f->if_parent_node : f->result_match_node);
            const NLCheckedNodeView *const root =
                nl_checked_node_view(f, f->root);
            if (!choice || choice->normal_arms != 1 || !root ||
                root->terminates)
                return false;
            f = parent;
        } else if (f->scalar_loop_owner || f == l->home) {
            return false;
        } else {
            if (!f->grant_parent) {
                nl_asked_caller(f);
                if (f->value_caller &&
                    !joins_returns(f, l->atoms[index].world, issued, &part) &&
                    !before_returns(f, issued))
                    return false;
            }
            issued = f->grant_parent ? issued : f->caller_values + 1;
            f = f->grant_parent ? f->grant_parent : f->value_caller;
        }
    }
    return false;
}

/* Another function can ask about the result of this one. */
static bool function_result(const NLIntegerLinear *l,
                            const NLCheckedFragment *body,
                            const NLSemanticContext *world, NLValueId value)
{
    ValuePart part;
    return l->wide && body != l->home &&
           joins_returns(body, world, value, &part);
}

/* Whether this is the result of the loop with this body, or of the function. */
static bool result_atom(const NLCheckedFragment *body, const LinearAtom *atom)
{
    if (body->scalar_loop_owner)
        return atom->owner == body->scalar_loop_owner &&
               atom->producer == body->scalar_loop_site;
    /* Its part was found when the atom was made. */
    const NLValueId result = returned_value(body);
    return atom->owner == body && !atom->producer && result &&
           (atom->part.depth || atom->value == result);
}

/* The Breaks of a loop. Its body, or null if one of them is not known. */
static const NLCheckedFragment *loop_breaks(const NLCheckedFragment *owner,
                                            NLCheckedNodeId loop,
                                            FunctionExits *list)
{
    const NLCheckedFragment *const body = nl_checked_loop_body(owner, loop);
    list->count = 0;
    if (!body || body->scalar_loop_owner != owner ||
        body->scalar_loop_site != loop)
        return NULL;
    for (size_t i = 0; i < nl_control_exits_count(body->exits); ++i) {
        const NLControlExitView *const exit =
            nl_control_exit_view(body->exits, i);
        if (exit->kind != NL_EXIT_BREAK)
            continue;
        const NLCheckedFragment *const edge = exit->source_owner;
        const NLCheckedNodeView *const node =
            edge ? nl_checked_node_view(edge, exit->source_node) : NULL;
        if (!node || node->kind != NL_CHECKED_BREAK ||
            node->initializer >= exit->source_node ||
            list->count == FUNCTION_EXITS)
            return NULL;
        list->exits[list->count++] =
            (FunctionExit){edge, exit->source_node, node->initializer};
    }
    return body;
}

/* The function or the loop whose exits join in this sum. */
static const NLCheckedFragment *sum_exits(const GuardQuery *query,
                                          const NLCheckedFragment *owner,
                                          const NLSemanticContext *world,
                                          NLCheckedNodeId id,
                                          FunctionExits *list)
{
    const NLCheckedNodeView *const n = nl_checked_node_view(owner, id);
    const NLValueId value =
        n && n->result_count == 1
            ? copy_origin(&owner, world, n->results[0].value, n->type)
            : 0;
    if (value && function_result(query->linear, owner, world, value))
        return function_exits(owner, list) ? owner : NULL;
    for (NLCheckedNodeId i = 1; value && i <= owner->count; ++i) {
        const NLCheckedNodeView *const loop = nl_checked_node_view(owner, i);
        if (loop->kind == NL_CHECKED_LOOP && loop->result_count == 1 &&
            loop->results[0].value == value)
            return loop_breaks(owner, i, list);
    }
    return NULL;
}

/* Each exit of a loop or a function gives its operand to the result, or to the
 * payload of the result if it gives this variant. What its path says is about
 * the values of the iteration that it left. */
static GuardAnswer exit_answers(const NLCheckedFragment *body,
                                const FunctionExits *list, size_t variant,
                                bool payload, const GuardQuery *query,
                                size_t depth)
{
    GuardAnswer joined = no_fact;
    size_t given = 0;
    if (too_deep(query, depth))
        return no_fact;
    for (size_t i = 0; body && i < list->count; ++i) {
        const FunctionExit exit = list->exits[i];
        const NLSemanticContext *const world = nl_fragment_world(exit.edge);
        size_t result = 0;
        PredicateOrigin from;
        const bool fixed = variant && fixed_result(exit.edge, world, exit.given,
                                                   &result, &from);
        if (fixed && result != variant)
            continue;
        GuardAnswer answer = prior_guard(exit.edge, exit.site, body, query);
        if (!variant) {
            answer = linear_answer(linear_choice(query->linear, query->joined,
                                                 exit.edge, exit.edge,
                                                 exit.given, answer.facts));
        } else if (fixed && payload) {
            answer = linear_answer(linear_choice(
                query->linear, query->joined, exit.edge, from.owner,
                nl_checked_node_view(from.owner, from.node)->initializer,
                answer.facts));
        } else {
            if (!fixed) {
                GuardQuery inner = *query;
                if (payload) {
                    inner.fragment = exit.edge;
                    inner.joined_site =
                        sum_choice(&inner.fragment, world, exit.given);
                }
                answer =
                    meet_facts(query, answer,
                               variant_answers(exit.edge, world, exit.given,
                                               variant, &inner, depth + 1));
            }
            answer = edge_answers(query, exit.edge, answer);
        }
        joined = given++ ? join_facts(query, joined, answer) : answer;
    }
    return joined;
}

/* The value that an arm received from a sum is the payload of that sum. */
static GuardAnswer payload_answers(const LinearAtom *atom, GuardQuery *query)
{
    const NLCheckedFragment *const arm = atom->owner;
    ValuePart part = {0};
    const NLCheckedNodeView *const match =
        arm->result_match_payload &&
                (arm->result_match_payload == atom->value ||
                 (query->linear->wide &&
                  find_part(atom->world, arm->result_match_payload, atom->value,
                            &part)))
            ? nl_checked_node_view(arm->result_match_parent,
                                   arm->result_match_node)
            : NULL;
    if (!match || match->initializer >= arm->result_match_node)
        return no_fact;
    query->fragment = arm->result_match_parent;
    query->joined_site =
        sum_choice(&query->fragment, atom->world, match->initializer);
    if (query->joined_site)
        return chosen_answers(query->fragment, atom->world, query->joined_site,
                              arm->result_match_variant, 0, query, false, 0);
    if (!query->linear->wide)
        return no_fact;
    FunctionExits list;
    const NLCheckedFragment *const body =
        sum_exits(query, arm->result_match_parent, atom->world,
                  match->initializer, &list);
    return exit_answers(body, &list, arm->result_match_variant, true, query, 0);
}

/* The one-based slot of a loop that this atom is a parameter of. */
static size_t loop_parameter(const NLCheckedFragment *body, LinearAtom atom)
{
    return body->loop_relations && (!atom.owner || atom.owner == body) &&
                   atom.value > body->branch_value_prefix &&
                   atom.value - body->branch_value_prefix <=
                       body->loop_relations->slots
               ? atom.value - body->branch_value_prefix
               : 0;
}

/* Whether another function asks about the parameter of a callee. The form is
 * what the call gave for it. */
static bool linear_parameter(NLIntegerLinear *l, LinearAtom atom,
                             NLLinearForm *out)
{
    const NLSemanticContext *const world = atom.world;
    const NLLinearForm offset = {.constant = atom.offset};
    NLSemanticValueView value;
    return l->wide && atom.owner->value_caller && atom.owner != l->home &&
           atom.value <= atom.owner->caller_values &&
           nl_semantic_value_view(world, atom.value, &value) &&
           (linear_type(world, value.type)
                ? linear_issued(l, atom.owner, world, atom.value, value.type, 0,
                                out)
                : linear_span(l, atom.owner, world,
                              (NLCheckedNodeId)atom.owner->count + 1,
                              atom.value, 0, out)) &&
           linear_add(l, out, &offset, 1);
}

static bool relation_form(NLIntegerLinear *l, const NLCheckedFragment *body,
                          const NLSemanticContext *world,
                          const LinearRelation *relation, NLLinearForm *out)
{
    *out = (NLLinearForm){.constant = relation->constant};
    for (size_t i = 0; i < relation->count; ++i) {
        LinearAtom atom = relation->terms[i].atom;
        atom.owner = atom.owner ? atom.owner : body;
        atom.world = world;
        NLLinearForm term;
        if (!linear_parameter(l, atom, &term)) {
            const size_t index = linear_atom(l, atom);
            term = (NLLinearForm){.count = 1, .terms = {{index, 1}}};
            if (index == SIZE_MAX)
                return false;
        }
        if (!linear_add(l, out, &term, relation->terms[i].factor))
            return false;
    }
    return true;
}

/* What the loop keeps of one of its parameters. */
static const NLLinearFact *loop_facts(NLIntegerLinear *l, size_t index,
                                      const NLLinearFact *facts)
{
    const LinearAtom atom = l->atoms[index];
    const NLLoopRelations *const loop =
        atom.owner ? atom.owner->loop_relations : NULL;
    if (!loop || !loop_parameter(atom.owner, atom))
        return facts;
    for (size_t i = 0; i < loop->count; ++i) {
        const LinearRelation *const relation = &loop->kept[i];
        /* The first of its parameters brings it. */
        size_t t = 0;
        while (relation->terms[t].atom.owner)
            ++t;
        NLLinearForm form;
        if (relation->terms[t].atom.value == atom.value &&
            relation_form(l, atom.owner, atom.world, relation, &form))
            facts = linear_fact(l, form, false, facts);
    }
    return facts;
}

/* The least constant that the facts name and that this evaluated integer does
 * not exceed. A smaller one than a constant that it may exceed needs no
 * question, and neither does a larger one than a constant that it does not. */
static bool linear_most(NLIntegerLinear *l, const NLLinearFact *facts,
                        const NLLinearForm *value, NLWide *most)
{
    bool found = false;
    NLWide exceeded = -1;
    for (const NLLinearFact *f = facts; f; f = f->next) {
        if (f->unequal || f->form->count != 1 || f->form->terms[0].factor < 1)
            continue;
        const NLWide bound = -f->form->constant / f->form->terms[0].factor -
                             (NLWide)l->atoms[f->form->terms[0].atom].offset;
        NLLinearForm above = {.constant = -bound};
        if (bound <= exceeded || (found && bound >= *most) ||
            !nl_linear_add(&above, value, 1))
            continue;
        if (linear_proves(l, facts, &above) == NL_LINEAR_YES) {
            *most = bound;
            found = true;
        } else {
            exceeded = bound;
        }
    }
    return found;
}

/* The largest constant that the facts name and that this evaluated integer
 * reaches, or none above this one. */
static NLWide linear_least(NLIntegerLinear *l, const NLLinearFact *facts,
                           const NLLinearForm *value, NLWide least)
{
    NLWide missed = -1;
    for (const NLLinearFact *f = facts; f; f = f->next) {
        if (f->unequal || f->form->count != 1 || f->form->terms[0].factor > -1)
            continue;
        const NLWide factor = -f->form->terms[0].factor;
        const NLWide bound = f->form->constant / factor +
                             (f->form->constant % factor > 0) -
                             (NLWide)l->atoms[f->form->terms[0].atom].offset;
        NLLinearForm below = {.constant = bound};
        if (bound <= least || (missed >= 0 && bound >= missed) ||
            !nl_linear_add(&below, value, -1))
            continue;
        if (linear_proves(l, facts, &below) == NL_LINEAR_YES)
            least = bound;
        else
            missed = bound;
    }
    return least;
}

/* The two operands of this operation, if one issued the atom. */
static bool linear_operands(NLIntegerLinear *l, size_t index,
                            NLIntegerOp operation, NLLinearForm operands[2])
{
    const LinearAtom atom = l->atoms[index];
    const NLCheckedNodeView *const n =
        nl_checked_node_view(atom.owner, atom.producer);
    const NLIntegerType *const type =
        n ? linear_type(atom.world, n->type) : NULL;
    const NLCheckedNodeView *const left =
        type && range_operation(atom.owner, n, type) == operation
            ? nl_checked_node_view(atom.owner, n->first_argument)
            : NULL;
    return left &&
           linear_value(l, atom.owner, atom.world, n->first_argument, 0,
                        &operands[0]) &&
           linear_value(l, atom.owner, atom.world, left->next_argument, 0,
                        &operands[1]);
}

static bool linear_positive(NLIntegerLinear *l, const NLLinearFact *facts,
                            const NLLinearForm *value)
{
    NLLinearForm negative = {0};
    return nl_linear_add(&negative, value, -1) &&
           linear_proves(l, facts, &negative) == NL_LINEAR_YES;
}

/* A bound of one factor leaves a multiple of the other. Where x <= a / y, the
 * product x * y is at most a, and not negative, if x and a are not. A negative
 * y makes the quotient and x zero. A bound needs both factors to be positive.
 * An edge can compare with the quotient only if the division was evaluated. On
 * another edge x is zero, and so is the product. a is not less there either. */
static const NLLinearFact *linear_bounded(NLIntegerLinear *l,
                                          const NLLinearForm *self,
                                          const NLLinearForm factors[2],
                                          bool signs, const NLLinearFact *facts)
{
    const NLLinearFact *result = facts;
    const NLLinearForm zero = {0};
    const size_t count = l->atom_count;
    const bool positive[] = {!signs || linear_positive(l, facts, &factors[0]),
                             !signs || linear_positive(l, facts, &factors[1])};
    /* A square is not negative, whatever sign its factor has. */
    bool found = (positive[0] && positive[1]) ||
                 (l->wide && nl_linear_same(&factors[0], &factors[1]));
    for (size_t i = 0; i < 2; ++i) {
        NLWide most;
        NLLinearForm multiple = {0}, operands[2];
        if (positive[0] && positive[1] &&
            linear_most(l, facts, &factors[i], &most) &&
            nl_linear_add(&multiple, &factors[1 - i], most))
            result = linear_at_most(l, self, &multiple, 0, result);
        for (size_t q = 0; positive[i] && q < count; ++q) {
            NLLinearForm order = factors[i], step = *self;
            const NLLinearForm quotient = linear_self(l, q);
            if (linear_operands(l, q, NL_INTEGER_DIV, operands) &&
                nl_linear_same(&operands[1], &factors[1 - i]) &&
                nl_linear_add(&order, &quotient, -1) &&
                linear_proves(l, facts, &order) == NL_LINEAR_YES &&
                linear_positive(l, facts, &operands[0])) {
                /* Below the quotient, one more of the other factor fits. */
                ++order.constant;
                if (l->wide && linear_proves(l, facts, &order) == NL_LINEAR_YES)
                    (void)nl_linear_add(&step, &operands[1], 1);
                result = linear_at_most(l, &step, &operands[0], 0, result);
                found = true;
            }
        }
    }
    return signs && found ? linear_at_most(l, &zero, self, 0, result) : result;
}

/* What the facts say of the product that is asked for. */
static const NLLinearFact *linear_asked(NLIntegerLinear *l,
                                        const NLLinearFact *facts)
{
    if (!l->multiplies || l->failed)
        return facts;
    const NLLinearForm self = {.count = 1, .terms = {{l->product, 1}}};
    /* A factor that is no more than a bound and is not equal to it is less. */
    return linear_bounded(l, &self, l->factors, l->signs,
                          l->wide ? linear_strict(l, facts) : facts);
}

/* Whether the facts say that the owner of this atom was evaluated. */
static bool linear_was_entered(NLIntegerLinear *l, const NLLinearFact *facts,
                               size_t index)
{
    for (size_t i = 0; i < l->atom_count; ++i) {
        const NLLinearForm unentered = {
            .count = 1, .terms = {{i, -1}}, .constant = 1};
        if (l->atoms[i].entered && l->atoms[i].owner == l->atoms[index].owner)
            return linear_proves(l, facts, &unentered) == NL_LINEAR_YES;
    }
    return false;
}

/* Of two products with one factor in common, the one with the smaller other
 * factor is smaller, by the common factor at least. So y * w + x < h * w
 * follows from y < h and x < w. Nothing is said of a negative factor. */
static const NLLinearFact *linear_product(NLIntegerLinear *l, size_t index,
                                          const NLLinearFact *facts)
{
    const NLLinearForm self = linear_self(l, index);
    NLLinearForm ours[2], theirs[2];
    const bool signs = l->atoms[index].offset;
    if (!linear_operands(l, index, NL_INTEGER_MUL, ours))
        return facts;
    const NLLinearFact *result = linear_bounded(l, &self, ours, signs, facts);
    if (signs && !(linear_positive(l, facts, &ours[0]) &&
                   linear_positive(l, facts, &ours[1])))
        return result;
    const size_t count = l->atom_count;
    for (size_t other = 0; other < count; ++other) {
        if (other == index ||
            !(linear_evaluated(l, other, l->scope->edge) ||
              linear_was_entered(l, facts, other)) ||
            !linear_operands(l, other, NL_INTEGER_MUL, theirs))
            continue;
        const NLLinearForm larger = linear_self(l, other);
        for (size_t pair = 0; pair < 4; ++pair) {
            const NLLinearForm *const common = &ours[pair & 1];
            NLLinearForm order = ours[1 - (pair & 1)], step = self;
            if (!nl_linear_same(common, &theirs[pair >> 1]) ||
                !nl_linear_add(&order, &theirs[1 - (pair >> 1)], -1))
                continue;
            if (linear_proves(l, facts, &order) != NL_LINEAR_YES)
                continue;
            ++order.constant;
            if (linear_proves(l, facts, &order) == NL_LINEAR_YES &&
                !nl_linear_add(&step, common, 1))
                continue;
            result = linear_at_most(l, &step, &larger, 0, result);
        }
    }
    return result;
}

/* A signed quotient by a positive constant rounds towards zero, and the
 * remainder has the sign of the dividend. */
static const NLLinearFact *
linear_truncated(NLIntegerLinear *l, const NLLinearForm *self, NLIntegerOp op,
                 const NLLinearForm *dividend, const NLLinearForm *divisor,
                 const NLLinearFact *facts)
{
    const NLWide by = divisor->constant;
    if (divisor->count || by < 1)
        return facts;
    const NLLinearForm zero = {0}, most = {.constant = by - 1};
    NLLinearForm scaled = {0};
    const bool positive = linear_positive(l, facts, dividend);
    if (op == NL_INTEGER_REM) {
        const NLLinearForm least = {.constant = 1 - by};
        facts = linear_at_most(l, self, &most, 0, facts);
        return positive
                   ? linear_at_most(l, &zero, self, 0,
                                    linear_at_most(l, self, dividend, 0, facts))
                   : linear_at_most(l, &least, self, 0, facts);
    }
    if (!nl_linear_add(&scaled, self, by))
        return facts;
    facts = linear_at_most(l, dividend, &scaled, 1 - by, facts);
    facts = linear_at_most(l, &scaled, dividend, positive ? 0 : 1 - by, facts);
    return positive ? linear_at_most(l, &zero, self, 0, facts) : facts;
}

/* That the bool of this atom has this value. */
static NLLinearForm linear_is(const NLIntegerLinear *l, size_t atom, bool truth)
{
    NLLinearForm form = linear_self(l, atom);
    if (truth) {
        form.terms[0].factor = -1;
        form.constant = 1;
    }
    return form;
}

/* Where the bool is not so, the form is lower than anything that it says of
 * values of the types. A product that is asked for can be larger. */
static bool linear_unless(const NLIntegerLinear *l, NLLinearForm *form,
                          const NLLinearForm *is)
{
    if (form->count > 2 || form->constant > LINEAR_FAR / 4)
        return false;
    for (size_t i = 0; i < form->count; ++i)
        if (form->terms[i].factor > 1 || form->terms[i].factor < -1 ||
            l->atoms[form->terms[i].atom].asked)
            return false;
    return nl_linear_add(form, is, -LINEAR_FAR);
}

static const NLLinearFact *linear_known(NLIntegerLinear *l,
                                        const NLCheckedFragment *f,
                                        const NLSemanticContext *world,
                                        NLCheckedNodeId condition, bool truth)
{
    NLLinearForm form;
    if (!l->wide || !linear_value(l, f, world, condition, 0, &form))
        return NULL;
    /* A copied literal excludes the opposite edge even without a Bool atom. */
    if (!form.count)
        return (form.constant != 0) != truth
                   ? linear_fact(l, (NLLinearForm){.constant = 1}, false, NULL)
                   : NULL;
    return linear_fact(l, linear_is(l, form.terms[0].atom, truth), false, NULL);
}

/* What the condition says that this bool is the result of, for either value. */
static const NLLinearFact *linear_condition(NLIntegerLinear *l, size_t index,
                                            const NLLinearFact *facts)
{
    const LinearAtom atom = l->atoms[index];
    const NLLinearFact *const beside = l->beside;
    const NLIntegerPath *const path = l->path;
    l->beside = NULL;
    l->path = NULL;
    for (size_t arm = 0; arm < 2 && !l->failed; ++arm) {
        PredicateMemo memo = {0};
        const GuardQuery query = {
            .question = LINEAR_FACTS, .linear = l, .memo = &memo};
        const NLLinearForm is = linear_is(l, index, !arm);
        const GuardAnswer answer = predicate_answers(
            atom.owner, atom.world, atom.producer, arm, &query, false, 0);
        for (const NLLinearFact *f = answer.facts; f; f = f->next) {
            NLLinearForm form = *f->form;
            if (!f->unequal && linear_unless(l, &form, &is))
                facts = linear_fact(l, form, false, facts);
        }
        free(memo.entries);
        l->failed |= memo.failed;
    }
    l->beside = beside;
    l->path = path;
    return facts;
}

/* Whether facts lead from the goal to this atom. */
static bool linear_concerns(const NLIntegerLinear *l, size_t index,
                            const NLLinearFact *facts)
{
    bool reached[LINEAR_REACHED] = {false};
    if (index >= LINEAR_REACHED)
        return true;
    for (size_t i = 0; i < l->goal.count; ++i)
        if (l->goal.terms[i].atom < LINEAR_REACHED)
            reached[l->goal.terms[i].atom] = true;
    for (size_t i = 0; l->multiplies && i < 2; ++i)
        for (size_t k = 0; k < l->factors[i].count; ++k)
            if (l->factors[i].terms[k].atom < LINEAR_REACHED)
                reached[l->factors[i].terms[k].atom] = true;
    for (bool more = true; more && !reached[index];) {
        more = false;
        for (const NLLinearFact *f = facts; f; f = f->next) {
            size_t near = 0;
            for (size_t i = 0; i < f->form->count; ++i)
                near += f->form->terms[i].atom >= LINEAR_REACHED ||
                        reached[f->form->terms[i].atom];
            if (!near || near == f->form->count)
                continue;
            more = true;
            for (size_t i = 0; i < f->form->count; ++i)
                if (f->form->terms[i].atom < LINEAR_REACHED)
                    reached[f->form->terms[i].atom] = true;
        }
    }
    return reached[index];
}

/* What the operation that issued an atom says of its value. This holds only
 * where that operation was evaluated. */
static const NLLinearFact *linear_definition(NLIntegerLinear *l, size_t index,
                                             const NLLinearFact *facts)
{
    const LinearAtom atom = l->atoms[index];
    const NLCheckedNodeView *const n =
        nl_checked_node_view(atom.owner, atom.producer);
    const NLLinearForm self = linear_self(l, index);
    if (atom.truth && n && !atom.part.depth && n->kind != NL_CHECKED_LOOP)
        return linear_condition(l, index, facts);
    if (!n)
        facts = loop_facts(l, index, facts);
    if (!n || n->kind == NL_CHECKED_IF || n->kind == NL_CHECKED_MATCH ||
        n->kind == NL_CHECKED_LOOP) {
        PredicateMemo memo = {0};
        GuardQuery query = {.fragment = atom.owner,
                            .question = LINEAR_FACTS,
                            .linear = l,
                            .joined = index,
                            .joined_site = atom.producer,
                            .memo = &memo};
        const NLLinearFact *const beside = l->beside;
        l->beside = beside ? linear_meet(l, facts, beside) : facts;
        FunctionExits list = {0};
        const NLCheckedFragment *const body =
            n && n->kind == NL_CHECKED_LOOP
                ? loop_breaks(atom.owner, atom.producer, &list)
            : !n && function_result(l, atom.owner, atom.world, atom.value) &&
                    (atom.truth || linear_concerns(l, index, facts)) &&
                    function_exits(atom.owner, &list)
                ? atom.owner
                : NULL;
        const GuardAnswer answer =
            body ? exit_answers(body, &list, 0, false, &query, 0)
            : !n ? payload_answers(&atom, &query)
            : n->kind == NL_CHECKED_LOOP
                ? no_fact
                : joined_guard_answers(atom.owner, atom.world, atom.producer,
                                       &query, 0);
        l->beside = beside;
        free(memo.entries);
        l->failed |= memo.failed;
        return linear_meet(l, answer.facts, facts);
    }
    const NLIntegerType *const type = linear_type(atom.world, n->type);
    const NLIntegerOp op = range_operation(atom.owner, n, type);
    const bool shift = op == NL_INTEGER_SHR;
    const NLCheckedNodeView *const left =
        nl_checked_node_view(atom.owner, n->first_argument);
    NLLinearForm a, b;
    if (left &&
        linear_operation(l, atom.owner, atom.world, atom.producer, type, 0, &a))
        return linear_equal(l, &self, &a, facts);
    if (op == NL_INTEGER_MUL)
        return linear_product(l, index, facts);
    if (!(shift || nl_integer_divrem(op)) || !left ||
        !linear_value(l, atom.owner, atom.world, n->first_argument, 0, &a) ||
        !linear_value(l, atom.owner, atom.world, left->next_argument, 0, &b))
        return facts;
    if (type->family == NL_INTEGER_SIGNED)
        return linear_truncated(l, &self, op, &a, &b, facts);
    facts = linear_at_most(l, &self, &a, 0, facts);
    if (op == NL_INTEGER_REM)
        return linear_at_most(l, &self, &b, 1, facts);
    if (l->wide && b.count && !shift) {
        /* A divisor that is at least this leaves no more than this does. */
        const NLWide least = linear_least(l, facts, &b, 1);
        NLLinearForm product = {0};
        return least > 1 && linear_add(l, &product, &self, least)
                   ? linear_at_most(l, &product, &a, 0, facts)
                   : facts;
    }
    if (b.count || b.constant < 0 || (shift && b.constant >= type->bits))
        return facts;
    const NLWide divisor = shift ? (NLWide)1 << b.constant : b.constant;
    NLLinearForm product = {0};
    if (divisor && linear_add(l, &product, &self, divisor)) {
        facts = linear_at_most(l, &product, &a, 0, facts);
        facts = linear_at_most(l, &a, &product, 1 - divisor, facts);
    }
    return facts;
}

/* Each value is defined on the outermost edge that evaluated it. */
static const NLLinearFact *linear_edge(NLIntegerLinear *l,
                                       const NLCheckedFragment *edge,
                                       const NLLinearFact *facts)
{
    const LinearScope scope = {.edge = edge,
                               .outer = l->scope,
                               .depth = l->scope ? l->scope->depth + 1 : 0};
    if (scope.depth >= NL_SEMANTIC_MAX_DEPTH) {
        l->incomplete = true;
        return facts;
    }
    for (size_t i = 0; i < l->atom_count && !l->failed; ++i) {
        const LinearScope *outer = scope.outer;
        /* No more facts for a question that gets no answer now. */
        if (l->room && !*l->room) {
            l->incomplete = true;
            break;
        }
        if (l->atoms[i].asked || l->atoms[i].entered)
            continue;
        while (outer && !linear_evaluated(l, i, outer->edge))
            outer = outer->outer;
        if (outer || !linear_evaluated(l, i, edge))
            continue;
        l->scope = &scope;
        facts = linear_definition(l, i, facts);
        l->scope = scope.outer;
    }
    return facts;
}

/* Two integers in order that are not equal are in strict order. */
static const NLLinearFact *linear_strict(NLIntegerLinear *l,
                                         const NLLinearFact *facts)
{
    const NLLinearFact *result = facts;
    for (const NLLinearFact *f = facts; f; f = f->next)
        for (int sign = -1; f->unequal && sign <= 1; sign += 2) {
            const NLLinearForm one = {.constant = 1};
            NLLinearForm form = {0};
            NLLinearForm strict = {0};
            if (linear_add(l, &form, f->form, sign) &&
                linear_add(l, &strict, &form, 1) &&
                linear_add(l, &strict, &one, 1) &&
                linear_follows(l, facts, &form,
                               &(NLLinearFact){.form = &strict}))
                result = linear_fact(l, strict, false, result);
        }
    return result;
}

/* Bounds that an evaluated value carries, or its value in this one call. Both
 * are in the order of the type here, as the atom itself is. An actual can
 * contradict an edge of its callee. It then says nothing here. */
static const NLLinearFact *linear_carried(NLIntegerLinear *l, size_t index,
                                          const NLLinearFact *facts)
{
    const LinearAtom atom = l->atoms[index];
    const NLLinearForm self = {.count = 1, .terms = {{index, 1}}};
    NLSemanticValueView value;
    if (atom.asked || atom.entered || atom.truth ||
        !nl_semantic_value_view(atom.world, atom.value, &value) ||
        !linear_evaluated(l, index, l->site))
        return facts;
    const NLScalarBounds bounds = value.scalar_bounds;
    const NLLinearFact *result = facts;
    if (bounds.present && !bounds.unentered) {
        const NLLinearForm lower = {.constant = bounds.lower},
                           upper = {.constant = bounds.upper};
        result = linear_at_most(l, &lower, &self, 0, result);
        result = linear_at_most(l, &self, &upper, 0, result);
    }
    if (value.scalar_known) {
        const NLLinearForm known = {.constant =
                                        value.scalar_value ^ atom.offset};
        result = linear_equal(l, &self, &known, result);
    }
    return result;
}

typedef struct {
    const NLCheckedFragment *fragment;
    const NLSemanticContext *world;
    NLCheckedNodeId added, subtracted; /* zero when absent */
    NLCheckedNodeId second;            /* also added */
    NLCheckedNodeId times;             /* a constant that multiplies the sum */
    NLCheckedNodeId extent;            /* the length of this span is added */
    NLCheckedNodeId length;            /* the length of this span is taken */
    bool least;   /* the bound is a lower one, so all of that changes sign */
    bool product; /* the sum is multiplied by a value that is no constant */
    bool signs;   /* and the types have negative values */
    NLWide constant;
    /* Or a relation of a loop, where the parameters stand for the values that
     * an edge gives them, and its result for the operand of a Break. */
    const LinearRelation *relation;
    const NLCheckedFragment *body;
    const NLCheckedNodeId *arguments;
    NLCheckedNodeId broken;
    bool exit;                     /* asked where an exit leaves the body */
    const NLCheckedFragment *home; /* if not the function that asks */
} LinearGoal;

static bool relation_goal(NLIntegerLinear *l, const LinearGoal *goal,
                          NLLinearForm *out)
{
    const LinearRelation *const relation = goal->relation;
    *out = (NLLinearForm){.constant = relation->constant};
    for (size_t i = 0; i < relation->count; ++i) {
        LinearRelation one = {.count = 1, .terms = {relation->terms[i]}};
        const LinearAtom atom = one.terms[0].atom;
        const size_t slot = loop_parameter(goal->body, atom);
        const NLCheckedNodeId given =
            slot ? goal->arguments ? goal->arguments[slot - 1] : 0
            : result_atom(goal->body, &atom) ? goal->broken
                                             : 0;
        NLLinearForm term;
        one.terms[0].factor = 1;
        if (!(given
                  ? linear_given(l, goal->fragment, goal->world, given,
                                 &atom.part, &term) &&
                        linear_add(l, &term,
                                   &(NLLinearForm){.constant = atom.offset}, 1)
                  : relation_form(l, goal->body, goal->world, &one, &term)) ||
            !linear_add(l, out, &term, relation->terms[i].factor))
            return false;
    }
    return true;
}

static bool linear_sum(NLIntegerLinear *l, const LinearGoal *goal,
                       NLLinearForm *out)
{
    NLLinearForm form;
    *out = (NLLinearForm){0};
    if (goal->times) {
        NLLinearForm factor;
        return linear_value(l, goal->fragment, goal->world, goal->added, 0,
                            &form) &&
               linear_value(l, goal->fragment, goal->world, goal->times, 0,
                            &factor) &&
               (factor.count
                    ? !form.count && linear_add(l, out, &factor, form.constant)
                    : linear_add(l, out, &form, factor.constant));
    }
    const NLCheckedNodeId ids[] = {goal->added, goal->second, goal->subtracted};
    for (size_t i = 0; i < 3; ++i)
        if (ids[i] &&
            (!linear_value(l, goal->fragment, goal->world, ids[i], 0, &form) ||
             !linear_add(l, out, &form, i == 2 ? -1 : 1)))
            return false;
    const NLCheckedNodeId spans[] = {goal->extent, goal->length};
    for (size_t i = 0; i < 2; ++i)
        if (spans[i] && (!linear_length(l, goal->fragment, goal->world,
                                        spans[i], 0, &form) ||
                         !linear_add(l, out, &form, i ? -1 : 1)))
            return false;
    return true;
}

static bool linear_goal(NLIntegerLinear *l, const LinearGoal *goal,
                        NLLinearForm *out)
{
    NLLinearForm sum;
    if (goal->relation)
        return relation_goal(l, goal, out);
    *out = (NLLinearForm){.constant = goal->constant};
    if (goal->product) {
        l->product = linear_atom(l, (LinearAtom){.owner = goal->fragment,
                                                 .world = goal->world,
                                                 .value = SIZE_MAX,
                                                 .asked = true});
        l->multiplies = l->product != SIZE_MAX &&
                        linear_value(l, goal->fragment, goal->world,
                                     goal->added, 0, &l->factors[0]) &&
                        linear_value(l, goal->fragment, goal->world,
                                     goal->times, 0, &l->factors[1]);
        l->signs = goal->signs;
        sum = (NLLinearForm){.count = 1, .terms = {{l->product, 1}}};
        return l->multiplies && linear_add(l, out, &sum, 1);
    }
    return linear_sum(l, goal, &sum) &&
           linear_add(l, out, &sum, goal->least ? -1 : 1);
}

/* The one reader of comparisons between several values on the current path.
 * CHECK and the C17 replay differ only in how they walk that path. */
static bool linear_inquiry(NLIntegerLinear *l, const LinearGoal *wanted,
                           NLIntegerPath path, bool *contradictory)
{
    *contradictory = false;
    l->lengths = NULL;
    if (!linear_goal(l, wanted, &l->goal)) {
        l->undecided = l->incomplete;
        return false;
    }
    /* The question is about values that were evaluated here. */
    l->facts = l->lengths;
    if (!path.facts(path.context, l))
        return false;
    const NLLinearForm goal = l->goal;
    l->scope = NULL;
    const NLLinearFact *facts =
        linear_strict(l, linear_asked(l, linear_edge(l, l->site, l->facts)));
    NLLinearAnswer proves = linear_proves(l, facts, &goal);
    /* The edges of a join did not know yet what the atoms behind it say. */
    if (!l->failed && proves != NL_LINEAR_YES) {
        facts =
            linear_strict(l, linear_asked(l, linear_edge(l, l->site, facts)));
        proves = linear_proves(l, facts, &goal);
    }
    /* An earlier fact can be what tells the sign of a factor on an edge. */
    if (!l->failed && proves != NL_LINEAR_YES &&
        (l->signs || (l->wide && l->joined))) {
        l->beside = facts;
        l->path = l->wide ? &path : NULL;
        const bool read = path.facts(path.context, l);
        l->path = NULL;
        l->beside = NULL;
        if (!read)
            return false;
        facts = linear_strict(
            l, linear_asked(l, linear_edge(l, l->site,
                                           linear_meet(l, l->facts, facts))));
        proves = linear_proves(l, facts, &goal);
    }
    if (l->failed)
        return false;
    /* Every fact holds in every execution that comes here. Where they
     * contradict each other, none does. */
    if (linear_contradicts(l, facts) == NL_LINEAR_YES) {
        l->contradicted = true;
        l->unentered =
            l->emptied ||
            nl_linear_agreed(facts, &goal, linear_search(l)) != NL_LINEAR_YES;
        return true;
    }
    if (proves == NL_LINEAR_YES) {
        /* Contradictory facts prove nothing of this edge. A proof whose own
         * facts can be true together does not need the others. */
        const NLLinearAnswer contradicts = linear_contradicts(l, facts);
        const NLLinearAnswer agreed =
            contradicts == NL_LINEAR_NO
                ? NL_LINEAR_YES
                : nl_linear_agreed(facts, &goal, linear_search(l));
        *contradictory = agreed != NL_LINEAR_YES;
        l->undecided =
            contradicts == NL_LINEAR_LIMIT && agreed == NL_LINEAR_LIMIT;
        return !*contradictory;
    }
    /* The value of the result can be asked for where the bounds of one call
     * say nothing of the iteration that broke, so a Break needs the relation
     * itself. */
    const bool breaks = wanted->relation && !wanted->arguments;
    const NLLinearFact *carried = facts;
    for (size_t i = 0; !breaks && i < l->atom_count; ++i)
        carried = linear_carried(l, i, carried);
    carried = linear_strict(l, linear_asked(l, carried));
    l->known = carried;
    l->asked = true;
    if (l->failed)
        return false;
    proves = linear_proves(l, carried, &goal);
    l->undecided =
        l->incomplete || l->doubts || linear_limited(l, carried, proves);
    if (proves != NL_LINEAR_YES)
        return false;
    if (linear_contradicts(l, carried) == NL_LINEAR_YES) {
        l->contradicted = true;
        l->unentered =
            l->emptied ||
            nl_linear_agreed(carried, &goal, linear_search(l)) != NL_LINEAR_YES;
        return true;
    }
    if (linear_contradicts(l, carried) != NL_LINEAR_NO) {
        carried = facts;
        for (size_t i = 0; i < l->atom_count; ++i) {
            const NLLinearFact *const more = linear_carried(l, i, carried);
            if (more != carried && linear_contradicts(l, more) == NL_LINEAR_NO)
                carried = more;
        }
        carried = linear_strict(l, carried);
    }
    proves = linear_proves(l, carried, &goal);
    const NLLinearAnswer contradicts = linear_contradicts(l, carried);
    l->undecided = proves != NL_LINEAR_NO && contradicts != NL_LINEAR_YES;
    return proves == NL_LINEAR_YES && contradicts == NL_LINEAR_NO;
}

static bool find_relation(NLIntegerLinear *, const LinearGoal *, NLIntegerPath,
                          bool *found);

/* False signals workspace OOM. */
static bool linear_proved(const LinearGoal *goal, NLIntegerPath path,
                          bool *found)
{
    const LinearScope site = {.edge = goal->fragment};
    bool contradictory = true;
    *found = false;
    NLCheckedFragment *const first = nl_checked_first_fragment(goal->fragment);
    /* The rest of the check then ends soon, without an answer to this. */
    if (first->proof_limit && first->proof_work >= first->proof_limit) {
        if (path.limited)
            *path.limited = true;
        return true;
    }
    bool success = true, limited = false;
    for (int copies_only = 0; success && copies_only < 2 && contradictory;
         ++copies_only) {
        NLIntegerLinear l = {
            .versions = !copies_only,
            .home = goal->home ? goal->home : function_fragment(goal->fragment),
            .site = goal->fragment,
            .scope = &site,
            .room = first->proof_room,
            .wide = searches_wide(goal->fragment)};
        *found = linear_inquiry(&l, goal, path, &contradictory);
        if (!*found && !contradictory && path.finds && !l.failed && l.asked &&
            !find_relation(&l, goal, path, found))
            l.failed = true;
        first->proof_work += l.work;
        linear_free(&l);
        if (l.crowded) {
            *found = false;
            limited = true;
            break;
        }
        success = !l.failed;
        limited |= l.undecided;
        /* What a join says of the question looks like any other fact. It says
         * it of a place that nothing gets to as well. */
        const bool judges = success && *found && !l.unentered && l.concluded &&
                            l.contradicted && path.unentered;
        if (judges) {
            NLIntegerLinear again = {.versions = l.versions,
                                     .home = l.home,
                                     .site = l.site,
                                     .scope = &site,
                                     .room = l.room,
                                     .wide = l.wide,
                                     .judges = true};
            bool ignored;
            (void)linear_inquiry(&again, goal, path, &ignored);
            first->proof_work += again.work;
            linear_free(&again);
            /* Too many facts leave open why the answer is yes. The proof stays,
             * and there is only nothing to tell of this place. */
            success = again.crowded || !again.failed;
            l.unentered = !again.crowded && again.unentered;
        }
        if (success && l.unentered && path.unentered)
            path.unentered(path.context);
    }
    if (path.limited && !*found && limited)
        *path.limited = true;
    return success;
}

bool nl_integer_linear_unentered(const NLCheckedFragment *f,
                                 const NLSemanticContext *world,
                                 NLIntegerPath path, bool *unentered)
{
    /* Only a contradiction proves that one is at most zero. */
    const LinearGoal goal = {.fragment = f, .world = world, .constant = 1};
    path.unentered = NULL;
    return linear_proved(&goal, path, unentered);
}

/* Whether the sum of the goal lies between these ends. One that cannot be
 * negative needs no question about the lower end. */
static bool linear_between(LinearGoal goal, NLWide least, NLWide most,
                           bool negative, NLIntegerPath path, bool *fits)
{
    goal.constant = -most;
    if (!linear_proved(&goal, path, fits))
        return false;
    if (!*fits || !negative)
        return true;
    goal.least = true;
    goal.constant = least;
    return linear_proved(&goal, path, fits);
}

static bool linear_fits(LinearGoal goal, const NLIntegerType *type,
                        bool negative, NLIntegerPath path, bool *fits)
{
    const uint64_t sign = nl_integer_sign(type);
    return linear_between(goal, -(NLWide)sign,
                          (NLWide)nl_integer_mask(type) - (NLWide)sign,
                          negative, path, fits);
}

/* Whether neither factor of a product is too large for its type. What one of
 * them can be says how large the other may be. Without that, both may be half
 * as long as the type. */
static bool linear_multiplied(const NLCheckedFragment *f,
                              const NLSemanticContext *world,
                              const NLIntegerType *type,
                              const NLCheckedNodeId factors[2],
                              NLIntegerPath path, bool *fits)
{
    const bool negative = type->family == NL_INTEGER_SIGNED;
    const uint64_t sign = nl_integer_sign(type);
    const uint64_t most = nl_integer_mask(type) - sign;
    for (size_t i = 0; i < 2; ++i) {
        NLIntegerRange range = nl_integer_type_range(type);
        if (!nl_integer_expression_range(f, world, factors[i], type,
                                         path.refine, path.context, &range))
            return false;
        if (nl_integer_range_empty(range))
            continue;
        const uint64_t below = range.lower < sign ? sign - range.lower : 0;
        const uint64_t above = range.upper > sign ? range.upper - sign : 0;
        const uint64_t largest = below > above ? below : above;
        const uint64_t other = largest ? most / largest : most;
        const LinearGoal goal = {
            .fragment = f, .world = world, .added = factors[1 - i]};
        /* Nothing is known of this factor. */
        if (other < 2)
            continue;
        if (!linear_between(goal, -(NLWide)other, other, negative, path, fits))
            return false;
        if (*fits)
            return true;
    }
    const NLWide half =
        ((NLWide)1 << ((type->bits - (negative ? 1 : 0)) / 2)) - 1;
    *fits = true;
    for (size_t i = 0; *fits && i < 2; ++i) {
        const LinearGoal goal = {
            .fragment = f, .world = world, .added = factors[i]};
        if (!linear_between(goal, -half, half, negative, path, fits))
            return false;
    }
    return true;
}

bool nl_integer_linear_arithmetic(const NLCheckedFragment *f,
                                  const NLSemanticContext *world,
                                  const NLIntegerType *type, NLIntegerOp op,
                                  NLCheckedNodeId left, NLCheckedNodeId right,
                                  NLIntegerPath path, bool *fits)
{
    const bool divides = nl_integer_divrem(op);
    *fits = false;
    if (type->family == NL_INTEGER_MODULAR ||
        (!divides && !nl_integer_shift(op) &&
         !nl_integer_bounded_arithmetic(op)))
        return true;
    LinearGoal goal = {.fragment = f, .world = world};
    if (type->family == NL_INTEGER_SIGNED && !divides) {
        goal.added = left;
        *(op == NL_INTEGER_MUL   ? &goal.times
          : op == NL_INTEGER_SUB ? &goal.subtracted
                                 : &goal.second) = right;
        if (!linear_fits(goal, type, true, path, fits))
            return false;
        goal.signs = true;
        goal.constant = -(NLWide)nl_integer_sign(type) + 1;
    } else if (divides) {
        goal.subtracted = right;
        goal.constant = 1;
    } else if (nl_integer_shift(op)) {
        goal.added = right;
        goal.constant = 1 - (NLWide)type->bits;
    } else if (op == NL_INTEGER_SUB) {
        goal.added = right;
        goal.subtracted = left;
    } else {
        goal.added = left;
        *(op == NL_INTEGER_MUL ? &goal.times : &goal.second) = right;
        goal.constant = -(NLWide)nl_integer_mask(type);
    }
    if (!goal.signs && !linear_proved(&goal, path, fits))
        return false;
    if (*fits || op != NL_INTEGER_MUL)
        return true;
    if (!linear_multiplied(f, world, type, (NLCheckedNodeId[]){left, right},
                           path, fits))
        return false;
    if (*fits)
        return true;
    /* One whose factors are not negative needs no question about a lower end.
     */
    goal.product = true;
    path.finds &= searches_wide(f);
    return linear_proved(&goal, path, fits);
}

bool nl_integer_linear_conversion(const NLCheckedFragment *f,
                                  const NLSemanticContext *world,
                                  const NLIntegerType *source,
                                  const NLIntegerType *target,
                                  NLCheckedNodeId operand, NLIntegerPath path,
                                  bool *fits)
{
    const LinearGoal goal = {.fragment = f, .world = world, .added = operand};
    *fits = false;
    if (source->family == NL_INTEGER_MODULAR)
        return true;
    return linear_fits(goal, target, source->family == NL_INTEGER_SIGNED, path,
                       fits);
}

/* A constant start and extent keep the exact elements. Otherwise the span is
 * open: its facts name every element that it can contain, and its length is
 * the evaluated extent. */
bool nl_integer_subspan(const NLCheckedFragment *f,
                        const NLSemanticContext *world, NLCheckedNodeId base,
                        NLIntegerPath path, NLSemanticValueView *span,
                        bool *fits)
{
    const NLCheckedNodeView *const from = nl_checked_node_view(f, base);
    const NLCheckedNodeView *const start =
        from ? nl_checked_node_view(f, from->next_argument) : NULL;
    *fits = false;
    if (!start || !start->next_argument)
        return true;
    const LinearGoal goal = {.fragment = f,
                             .world = world,
                             .added = from->next_argument,
                             .second = start->next_argument,
                             .length = base};
    if (!linear_proved(&goal, path, fits))
        return false;
    if (!*fits) {
        /* When this call does not reach the subspan, any part of the base can
         * stand for it. */
        NLSemanticValueView part;
        const NLCheckedNodeId ids[] = {goal.added, goal.second};
        for (size_t i = 0; i < 2; ++i) {
            const NLCheckedNodeView *const n = nl_checked_node_view(f, ids[i]);
            *fits |=
                n && n->result_count == 1 &&
                nl_semantic_value_view(world, n->results[0].value, &part) &&
                nl_integer_unentered(part);
        }
        span->span_open |= *fits;
        return true;
    }
    NLIntegerLinear l = {.home = function_fragment(f),
                         .wide = searches_wide(f)};
    NLLinearForm first, extent;
    const bool exact_start =
        linear_value(&l, f, world, goal.added, 0, &first) && !first.count;
    const bool exact_extent =
        linear_value(&l, f, world, goal.second, 0, &extent) && !extent.count;
    linear_free(&l);
    if (l.failed)
        return false;
    if (exact_start && span->span_formal &&
        first.constant >= span->span_length) {
        /* This call has no such element. Each one can stand for it. */
        return true;
    }
    if (exact_start && first.constant > span->span_length) {
        *fits = false;
        return true;
    }
    if (exact_start) {
        span->span_start += (size_t)first.constant;
        span->span_length -= (size_t)first.constant;
    }
    if (exact_start && exact_extent && !span->span_open)
        span->span_length = (size_t)extent.constant;
    else
        span->span_open = true;
    return true;
}

bool nl_integer_raw_range(const NLCheckedFragment *f,
                          const NLSemanticContext *world,
                          NLCheckedNodeId offset, NLCheckedNodeId count,
                          size_t length, NLIntegerPath path, bool *fits)
{
    const LinearGoal goal = {.fragment = f,
                             .world = world,
                             .added = offset,
                             .second = count,
                             .constant = (count ? 0 : 1) - (NLWide)length};
    return linear_proved(&goal, path, fits);
}

NLValueId nl_integer_value_origin(const NLCheckedFragment *f,
                                  const NLSemanticContext *world,
                                  NLCheckedNodeId id)
{
    const NLCheckedNodeView *const node = nl_checked_node_view(f, id);
    return copy_origin(&f, world, node->results[0].value, node->type);
}

bool nl_integer_in_length(const NLCheckedFragment *f,
                          const NLSemanticContext *world,
                          NLCheckedNodeId number, NLCheckedNodeId span,
                          bool below, bool widely, NLIntegerPath path,
                          bool *holds)
{
    const LinearGoal goal = {.fragment = f,
                             .world = world,
                             .added = number,
                             .length = span,
                             .constant = below};
    NLCheckedFragment *const body = (NLCheckedFragment *)function_fragment(f);
    const bool wide = body->wide;
    body->wide |= widely;
    const bool done = linear_proved(&goal, path, holds);
    body->wide = wide;
    return done;
}

bool nl_integer_same_length(const NLCheckedFragment *f,
                            const NLSemanticContext *world,
                            NLCheckedNodeId left, NLCheckedNodeId right,
                            NLIntegerPath path, bool *same)
{
    const LinearGoal at_most = {
        .fragment = f, .world = world, .extent = left, .length = right};
    const LinearGoal at_least = {
        .fragment = f, .world = world, .extent = right, .length = left};
    return linear_proved(&at_most, path, same) &&
           (!*same || linear_proved(&at_least, path, same));
}

static bool index_in_span(NLIntegerRange range, size_t length)
{
    return !nl_integer_range_empty(range) && range.upper < length;
}

static bool lexical_element_range(const NLCheckedFragment *f,
                                  const NLSemanticContext *world,
                                  NLCheckedNodeId id,
                                  const NLIntegerSpanBounds *span_bounds,
                                  NLIntegerRangeRefine refine, void *path,
                                  NLIntegerRange *range)
{
    const NLIntegerType *usize = nl_integer_kind(NL_TYPE_USIZE);
    ExpressionRangeWalk lexical = {.world = world,
                                   .span_bounds = span_bounds,
                                   .refine = refine,
                                   .path = path};
    NLIntegerRange bounds = nl_integer_type_range(usize);
    const bool success =
        expression_range(&lexical, f, id, usize, 0, false, &bounds);
    free(lexical.producers.entries);
    if (!success || lexical.contradictory)
        return success;
    if (index_in_span(bounds, span_bounds->span->span_length))
        *range = bounds;
    return true;
}

static bool element_range(const NLCheckedFragment *f,
                          const NLSemanticContext *world,
                          NLCheckedNodeId base_id, NLCheckedNodeId id,
                          NLIntegerRangeRefine refine, void *path,
                          NLIntegerRange *range)
{
    const NLIntegerType *usize = nl_integer_kind(NL_TYPE_USIZE);
    ExpressionRangeWalk actual = {
        .world = world, .refine = refine, .path = path};
    bool success = expression_range(&actual, f, id, usize, 0, true, range);
    free(actual.producers.entries);
    if (!success)
        return false;
    /* Once this call's values contradict an arm, no specialized position
     * can stand in for its retained source proof. Both CHECK and C17 must
     * discard it before trying the same lexical loan and span. */
    if (actual.contradictory)
        *range = (NLIntegerRange){1, 0};
    const NLCheckedNodeView *base = nl_checked_node_view(f, base_id);
    NLSemanticValueView span;
    if (!base || base_id >= id || base->result_count != 1 ||
        base->results[0].type != base->type ||
        !nl_semantic_value_view(world, base->results[0].value, &span) ||
        span.type != base->type || span.reference_count) {
        *range = (NLIntegerRange){1, 0};
        return true;
    }
    if (index_in_span(*range, span.span_length))
        return true;
    const NLCheckedNodeView *operand = nl_checked_node_view(f, id);
    const NLCheckedNodeView *loan =
        operand ? span_loan(f, operand->span, span.reference) : NULL;
    NLIntegerSpanBounds bounds = {.loan = loan, .span = &span};
    if (actual.contradictory) {
        success =
            lexical_element_range(f, world, id, &bounds, refine, path, range);
        if (!success || index_in_span(*range, span.span_length))
            return success;
    }
    /* Match the evaluated span projection before composing comparisons
     * that use its extent. */
    const NLCheckedFragment *owner = f;
    bounds.source = span_reference_source(&owner, world, base_id + 1,
                                          base->results[0].value, span);
    if (!bounds.source || bounds.source->kind == NL_CHECKED_SPAN_ELEMENT ||
        span_loan(owner, bounds.source->span, span.reference) != loan)
        return true;
    bounds.refine = refine;
    bounds.path = path;
    NLIntegerRange lexical = {1, 0};
    success =
        lexical_element_range(f, world, id, &bounds, refine, path, &lexical);
    if (success && index_in_span(lexical, span.span_length))
        *range = actual.contradictory
                     ? lexical
                     : nl_integer_range_intersect(*range, lexical);
    return success;
}

/* Every element that an index below the length of the span can select. */
static bool linear_element_range(const NLCheckedFragment *f,
                                 const NLSemanticContext *world,
                                 NLCheckedNodeId base, NLCheckedNodeId id,
                                 NLSemanticValueView span, NLIntegerPath path,
                                 NLIntegerRange *range)
{
    const LinearGoal goal = {.fragment = f,
                             .world = world,
                             .added = id,
                             .length = base,
                             .constant = 1};
    bool below = false;
    if (span.span_length && !linear_proved(&goal, path, &below))
        return false;
    if (below)
        *range = (NLIntegerRange){0, span.span_length - 1};
    return true;
}

bool nl_integer_span_element_range(const NLCheckedFragment *f,
                                   const NLSemanticContext *world,
                                   NLCheckedNodeId base_id, NLCheckedNodeId id,
                                   NLIntegerPath path, NLIntegerRange *range)
{
    const NLCheckedNodeView *base = nl_checked_node_view(f, base_id);
    const NLCheckedNodeView *operand = nl_checked_node_view(f, id);
    NLSemanticValueView span, index;
    const bool known =
        base && base->result_count == 1 && operand &&
        operand->result_count == 1 &&
        nl_semantic_value_view(world, base->results[0].value, &span);
    /* The facts of an open span do not say how long it is. */
    if (known && span.span_open)
        *range = (NLIntegerRange){1, 0};
    else if (!element_range(f, world, base_id, id, path.refine, path.context,
                            range))
        return false;
    if (!known || (!span.span_open && index_in_span(*range, span.span_length)))
        return true;
    if (!linear_element_range(f, world, base_id, id, span, path, range))
        return false;
    /* When this call does not reach the element, each one can stand for it. */
    if (span.span_length && !index_in_span(*range, span.span_length) &&
        nl_semantic_value_view(world, operand->results[0].value, &index) &&
        nl_integer_unentered(index))
        *range = (NLIntegerRange){0, span.span_length - 1};
    return true;
}

static bool lexical_expression_range(const NLCheckedFragment *f,
                                     const NLSemanticContext *world,
                                     NLCheckedNodeId id,
                                     const NLIntegerType *type,
                                     const NLIntegerSpanBounds *span_bounds,
                                     NLIntegerRange *range)
{
    ExpressionRangeWalk walk = {
        .world = world, .span_bounds = span_bounds, .source_only = true};
    const bool success = expression_range(&walk, f, id, type, 0, false, range);
    free(walk.producers.entries);
    return success;
}

static const NLIntegerType *conversion_type(const NLSemanticContext *c,
                                            NLTypeId id)
{
    NLSemanticTypeView type;
    const NLIntegerType *integer =
        nl_semantic_type_view(c, id, &type) ? nl_integer_kind(type.kind) : NULL;
    return nl_integer_representation(integer) ? integer : NULL;
}

bool nl_ordinary_integer_conversion(const NLCheckedFragment *f,
                                    const NLSemanticContext *c,
                                    const NLCheckedNodeView *node)
{
    if (node->kind != NL_CHECKED_NUMERIC_CONVERSION)
        return false;
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, node->first_argument);
    const NLIntegerType *target = conversion_type(c, node->type);
    return arg && arg->type != node->type &&
           nl_integer_conversion_pair(conversion_type(c, arg->type), target) &&
           (node->name.start_byte == node->name.end_byte ||
            nl_integer_type_name(f->source, node->name) == target);
}

bool nl_ordinary_octet_conversion(const NLCheckedFragment *f,
                                  const NLSemanticContext *c,
                                  const NLCheckedNodeView *node)
{
    if (node->kind != NL_CHECKED_NUMERIC_CONVERSION)
        return false;
    const NLCheckedNodeView *const arg =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticTypeView source, target;
    return arg && nl_semantic_type_view(c, arg->type, &source) &&
           nl_semantic_type_view(c, node->type, &target) &&
           nl_byte_u8_conversion_pair(source.kind, target.kind);
}

typedef struct {
    const NLCheckedFragment *fragment, *body;
    NLCheckedNodeId site;
} ExpressionReplay;

static bool expression_replay_range(void *context,
                                    const NLCheckedFragment *operand_owner,
                                    const NLSemanticContext *operand_world,
                                    const NLCheckedNodeView *operand,
                                    const NLIntegerSpanBounds *span_bounds,
                                    NLIntegerRange *range)
{
    const ExpressionReplay *path = context;
    return replay_range(path->fragment, path->site, path->body, operand_owner,
                        operand_world, operand, span_bounds, range);
}

static bool expression_replay_facts(void *context, NLIntegerLinear *l)
{
    const ExpressionReplay *path = context;
    PredicateMemo memo = {0};
    const GuardQuery query = {
        .question = LINEAR_FACTS, .linear = l, .memo = &memo};
    const GuardAnswer answer =
        prior_guard(path->fragment, path->site, path->body, &query);
    free(memo.entries);
    l->facts = linear_meet(l, answer.facts, l->facts);
    l->failed |= memo.failed;
    return !l->failed;
}

static NLIntegerPath replay_path(ExpressionReplay *path)
{
    return (NLIntegerPath){.refine = expression_replay_range,
                           .facts = expression_replay_facts,
                           .context = path};
}

/* The conditions that held where the loop began, whoever asks and wherever.
 * Later ones are not in the list, so they cannot take part. */
static bool loop_entry_facts(void *context, NLIntegerLinear *l)
{
    const NLLoopRelations *const loop = context;
    for (size_t i = 0; i < loop->guard_count; ++i)
        if (!nl_integer_guard_linear(l, &loop->guards[i],
                                     nl_fragment_world(loop->body)))
            return false;
    return true;
}

/* The conditions that held at the call of its function join them. */
static bool call_entry_facts(void *context, NLIntegerLinear *l)
{
    const NLLoopRelations *const loop = context;
    for (size_t i = 0; i < loop->call_count; ++i)
        if (!nl_integer_guard_linear(l, &loop->guards[loop->guard_count + i],
                                     nl_fragment_world(loop->body)))
            return false;
    return loop_entry_facts(context, l);
}

typedef struct {
    ExpressionReplay loop, call;
} CallReplay;

static bool call_replay_facts(void *context, NLIntegerLinear *l)
{
    CallReplay *const path = context;
    return expression_replay_facts(&path->loop, l) &&
           expression_replay_facts(&path->call, l);
}

/* The call that this body was checked for, or zero. */
static NLCheckedNodeId call_site(const NLCheckedFragment *callee)
{
    const NLCheckedFragment *const caller = callee->value_caller;
    for (size_t i = 0; caller && i < caller->body_count; ++i)
        if (caller->bodies[i] == callee)
            return caller->body_calls[i];
    return 0;
}

static NLIntegerPath loop_entry(NLLoopRelations *loop, bool finds)
{
    return (NLIntegerPath){
        .facts = loop_entry_facts, .context = loop, .finds = finds};
}

/* The path to one exit of a loop body, after the path to the loop. */
typedef struct {
    const NLCheckedFragment *body, *edge;
    NLCheckedNodeId site;
    NLIntegerPath entry;
} LoopEdge;

static bool loop_edge_facts(void *context, NLIntegerLinear *l)
{
    const LoopEdge *const path = context;
    ExpressionReplay inside = {
        .fragment = path->edge, .site = path->site, .body = path->body};
    return expression_replay_facts(&inside, l) &&
           path->entry.facts(path->entry.context, l);
}

/* Whether every exit of this kind proves the relation of what it gives. */
static bool exits_keep(const NLCheckedFragment *body,
                       const LinearRelation *relation, NLControlExitKind kind,
                       NLIntegerPath entry, bool *kept)
{
    *kept = true;
    for (size_t i = 0; *kept && i < nl_control_exits_count(body->exits); ++i) {
        const NLControlExitView *const exit =
            nl_control_exit_view(body->exits, i);
        if (exit->kind != kind)
            continue;
        const NLCheckedFragment *const edge = exit->source_owner;
        const NLCheckedNodeView *const node =
            edge ? nl_checked_node_view(edge, exit->source_node) : NULL;
        if (!node ||
            node->kind != (kind == NL_EXIT_BREAK ? NL_CHECKED_BREAK
                                                 : NL_CHECKED_CONTINUE)) {
            *kept = false;
            return true;
        }
        NLCheckedNodeId arguments[NL_CONTROL_MAX_SLOTS] = {0};
        NLCheckedNodeId argument = node->initializer;
        for (size_t slot = 0;
             kind != NL_EXIT_BREAK && slot < body->loop_relations->slots;
             ++slot) {
            const NLCheckedNodeView *const given =
                nl_checked_node_view(edge, argument);
            arguments[slot] = argument;
            argument = given ? given->next_argument : 0;
            if (!given) {
                *kept = false;
                return true;
            }
        }
        LoopEdge path = {body, edge, exit->source_node, entry};
        const LinearGoal goal = {
            .fragment = edge,
            .world = nl_fragment_world(edge),
            .relation = relation,
            .body = body,
            .arguments = kind == NL_EXIT_BREAK ? NULL : arguments,
            .broken = kind == NL_EXIT_BREAK ? node->initializer : 0,
            .exit = true};
        if (!linear_proved(&goal,
                           (NLIntegerPath){.facts = loop_edge_facts,
                                           .context = &path,
                                           .finds = entry.finds},
                           kept))
            return false;
    }
    return true;
}

static bool entry_keeps(const NLCheckedFragment *body,
                        const LinearRelation *relation, NLIntegerPath entry,
                        bool *kept)
{
    LinearGoal goal = {.fragment = body->scalar_loop_owner,
                       .world = nl_fragment_world(body),
                       .relation = relation,
                       .body = body,
                       .arguments = body->loop_relations->initials};
    CallReplay replay;
    if (relation->with_caller) {
        const NLCheckedFragment *const callee = function_fragment(body);
        const NLCheckedNodeId call = call_site(callee);
        *kept = false;
        if (!call)
            return true;
        nl_asked_caller(callee);
        goal.home = function_fragment(callee->value_caller);
        if (entry.facts == loop_entry_facts) {
            entry.facts = call_entry_facts;
        } else {
            replay.loop = *(const ExpressionReplay *)entry.context;
            replay.call = (ExpressionReplay){.fragment = callee->value_caller,
                                             .site = call};
            entry.facts = call_replay_facts;
            entry.context = &replay;
        }
    }
    /* No condition or value from before the loop speaks of a parameter, so only
     * the relations of loops before or around it can answer here. */
    return linear_proved(&goal, entry, kept);
}

static bool same_terms(const LinearRelation *a, const LinearRelation *b)
{
    if (a->count != b->count)
        return false;
    for (size_t i = 0; i < a->count; ++i) {
        size_t j = 0;
        while (j < b->count &&
               (a->terms[i].atom.owner != b->terms[j].atom.owner ||
                a->terms[i].atom.value != b->terms[j].atom.value ||
                a->terms[i].factor != b->terms[j].factor))
            ++j;
        if (j == b->count)
            return false;
    }
    return true;
}

static bool same_relation(const LinearRelation *a, const LinearRelation *b)
{
    return a->constant == b->constant && same_terms(a, b);
}

static bool lists(const LinearRelation *relations, size_t count,
                  const LinearRelation *relation)
{
    for (size_t i = 0; i < count; ++i)
        if (same_relation(&relations[i], relation))
            return true;
    return false;
}

/* A relation that was wrong without what the call gave can be true with it. */
static bool tried(const NLLoopRelations *loop, const LinearRelation *relation,
                  bool result)
{
    const bool with_caller = function_fragment(loop->body)->asked_result;
    const bool wide = searches_wide(loop->body);
    result &= wide;
    const size_t count = result ? loop->result_count : loop->trial_count;
    const LinearRelation *const trials = result ? loop->results : loop->trials;
    for (size_t i = 0; i < count; ++i)
        if ((trials[i].with_caller || !with_caller) &&
            (trials[i].constant == relation->constant ||
             (wide && trials[i].begins_wrong &&
              trials[i].constant < relation->constant)) &&
            same_terms(&trials[i], relation))
            return true;
    return count == LOOP_TRIALS;
}

/* What is wrong at the first step leaves nothing for a stricter one to add. */
static void give_up(NLLoopRelations *loop, const LinearRelation *relation,
                    bool result, bool begins_wrong)
{
    const bool wide = searches_wide(loop->body);
    result &= wide; /* the plain search has one list */
    size_t *const count = result ? &loop->result_count : &loop->trial_count;
    LinearRelation *const trials = result ? loop->results : loop->trials;
    const bool with_caller = function_fragment(loop->body)->asked_result;
    size_t at = 0;
    while (at < *count && !(wide && begins_wrong && trials[at].begins_wrong &&
                            trials[at].with_caller == with_caller &&
                            trials[at].constant > relation->constant &&
                            same_terms(&trials[at], relation)))
        ++at;
    if (at == LOOP_TRIALS)
        return;
    *count += at == *count;
    trials[at] = *relation;
    trials[at].with_caller = with_caller;
    trials[at].begins_wrong = begins_wrong;
}

/* Kept already, or found wrong in this check of the body or before. */
static bool lists_relation(const NLLoopRelations *list,
                           const LinearRelation *relation)
{
    for (; list; list = list->refused)
        if (lists(list->kept, list->count, relation) ||
            (!list->body && lists(list->trials, list->trial_count, relation)))
            return true;
    return false;
}

static size_t count_near(const LinearRelation *relations, size_t count,
                         const LinearRelation *relation)
{
    size_t near = 0;
    for (size_t i = 0; i < count; ++i) {
        const NLWide apart = relations[i].constant - relation->constant;
        near += apart > -LOOP_DRIFT && apart < LOOP_DRIFT &&
                same_terms(&relations[i], relation);
    }
    return near;
}

/* A count that nothing bounds asks for one less in each step, without end. */
static bool drifts(const NLLoopRelations *loop, const LinearRelation *relation)
{
    const NLLoopRelations *const refused = loop->refused;
    size_t near = count_near(loop->kept, loop->count, relation);
    if (refused)
        near += count_near(refused->trials, refused->trial_count, relation);
    return near >= LOOP_NEAR;
}

/* The value was there before the loop, so no iteration changes it. */
static bool before_loop(const NLCheckedFragment *body, LinearAtom atom)
{
    const NLCheckedFragment *f = body;
    for (size_t i = 0; f && i < NL_SEMANTIC_MAX_DEPTH; ++i) {
        const NLCheckedFragment *const parent = range_parent(f);
        if (parent == atom.owner)
            return parent && atom.value <= f->branch_value_prefix;
        f = parent;
    }
    return false;
}

/* Another function asks about the result of a loop in a callee. The loop knows
 * a value of that function as the parameter that received it. */
enum {
    LOOP_ACTUALS = 16
};
typedef struct {
    size_t count;
    struct {
        size_t atom;
        NLWide more; /* the parameter received this much more */
        LinearAtom parameter;
    } given[LOOP_ACTUALS];
} LoopActuals;

static void loop_actuals(NLIntegerLinear *l, const NLCheckedFragment *body,
                         const NLSemanticContext *world, LoopActuals *actuals)
{
    const NLCheckedFragment *const callee = function_fragment(body);
    const NLCheckedFragment *const caller = callee->value_caller;
    actuals->count = 0;
    if (!caller || callee == l->home)
        return;
    const NLCheckedNodeView *node =
        nl_checked_node_view(caller, call_site(callee));
    for (NLCheckedNodeId id = node ? node->first_argument : 0;
         id && actuals->count < LOOP_ACTUALS; id = node->next_argument) {
        node = nl_checked_node_view(caller, id);
        if (!node)
            return;
        NLSemanticValueView value;
        if (node->result_count != 1 ||
            !nl_semantic_value_view(world, node->results[0].value, &value))
            continue;
        const NLIntegerType *const type = linear_type(world, value.type);
        LinearAtom atom = {.owner = callee,
                           .world = world,
                           .value = node->results[0].value,
                           .maximum =
                               type ? nl_integer_mask(type) : PTRDIFF_MAX,
                           .offset = type ? nl_integer_sign(type) : 0};
        NLLinearForm form;
        if ((type || value.span_formal) && linear_parameter(l, atom, &form) &&
            form.count == 1 && form.terms[0].factor == 1) {
            atom.world = NULL;
            actuals->given[actuals->count].atom = form.terms[0].atom;
            actuals->given[actuals->count].more = form.constant;
            actuals->given[actuals->count++].parameter = atom;
        }
    }
}

/* What the loop calls this value, if it was there before the loop. The name
 * can be that of a parameter that received a little more. */
static bool earlier_value(const NLCheckedFragment *body,
                          const LoopActuals *actuals, size_t index,
                          LinearAtom *atom, NLWide *more)
{
    size_t found = actuals->count;
    *more = 0;
    if (before_loop(body, *atom))
        return true;
    for (size_t i = 0; i < actuals->count; ++i)
        if (actuals->given[i].atom == index &&
            (found == actuals->count || !actuals->given[i].more))
            found = i;
    if (found == actuals->count)
        return false;
    *atom = actuals->given[found].parameter;
    *more = actuals->given[found].more;
    return true;
}

/* The relation that this form states about one loop, if it does. */
static bool loop_relation(const NLIntegerLinear *l,
                          const NLCheckedFragment *body,
                          const LoopActuals *actuals, bool result,
                          const NLLinearForm *form, LinearRelation *out)
{
    bool about = false;
    NLLinearForm number = {.constant = form->constant};
    if (form->count > NL_LINEAR_VALUE_TERMS)
        return false;
    *out = (LinearRelation){.count = form->count};
    for (size_t i = 0; i < form->count; ++i) {
        LinearAtom atom = l->atoms[form->terms[i].atom];
        /* A product that is asked for has no value yet. */
        if (atom.asked)
            return false;
        atom.world = NULL;
        atom.field = NULL;
        atom.field_owner = NULL;
        const bool own =
            result ? result_atom(body, &atom) : loop_parameter(body, atom) != 0;
        NLWide more = 0;
        about |= own;
        if (!own &&
            !earlier_value(body, actuals, form->terms[i].atom, &atom, &more))
            return false;
        if (!nl_linear_add(&number, &(NLLinearForm){.constant = more},
                           -form->terms[i].factor))
            return false;
        if (own && !result)
            atom.owner = NULL;
        out->terms[i].atom = atom;
        out->terms[i].factor = form->terms[i].factor;
    }
    out->constant = number.constant;
    return about;
}

/* Whether every Continue keeps this relation, with the other ones and with
 * helpers that are found while it is proved. The helpers stay if it does. */
static bool prove_relation(const NLCheckedFragment *body, size_t asked,
                           bool *kept)
{
    NLLoopRelations *const loop = body->loop_relations;
    const NLIntegerPath entry = loop_entry(loop, true);
    const size_t helpers = loop->count;
    const bool closed = loop->closed;
    loop->closed = false;
    loop->wrong = 0;
    bool success =
        exits_keep(body, &loop->kept[asked], NL_EXIT_CONTINUE, entry, kept);
    for (size_t i = helpers; success && *kept && i < loop->count;) {
        success =
            exits_keep(body, &loop->kept[i], NL_EXIT_CONTINUE, entry, kept);
        if (!success || *kept) {
            ++i;
            continue;
        }
        /* What was proved with a wrong helper is proved again without it. */
        ++loop->wrong;
        give_up(loop, &loop->kept[i], false, false);
        loop->count = i = helpers;
        success =
            exits_keep(body, &loop->kept[asked], NL_EXIT_CONTINUE, entry, kept);
    }
    loop->closed = closed;
    loop->wrong = 0;
    if (!success || !*kept)
        loop->count = helpers;
    return success;
}

/* What most loops keep. After several others, only these are taken. */
static bool plain_relation(const LinearRelation *relation)
{
    for (size_t i = 0; i < relation->count; ++i)
        if (relation->terms[i].factor != 1 && relation->terms[i].factor != -1)
            return false;
    const NLWide bound = relation->count == 2   ? LOOP_DRIFT
                         : relation->count == 3 ? 2
                                                : 0;
    return relation->count < 2 ||
           (relation->constant < bound && relation->constant > -bound);
}

/* Take the relation as a fact of the loop if its edges prove it. While the
 * body is being checked, its Continues are not known yet. */
static bool keep_relation(const NLCheckedFragment *body,
                          const LinearRelation *relation, bool *kept)
{
    NLLoopRelations *const loop = body->loop_relations;
    LinearRelation held = *relation;
    const bool wide = searches_wide(body);
    const size_t most = wide ? LOOP_RELATIONS : LOOP_ANY_RELATIONS;
    *kept = false;
    /* After too many wrong ones, the last check of the body uses none. */
    if (loop->count == most || loop->wrong == most ||
        (loop->refused && loop->refused->wrong == LOOP_REFUSALS) ||
        (wide &&
         (loop->count >= LOOP_ANY_RELATIONS ||
          (loop->refused && loop->refused->wrong >= LOOP_REFUSALS / 2)) &&
         !plain_relation(relation)) ||
        lists_relation(loop, relation) || tried(loop, relation, false) ||
        (wide && drifts(loop, relation)))
        return true;
    if (!entry_keeps(body, relation, loop_entry(loop, true), kept))
        return false;
    held.with_caller = !*kept && function_fragment(body)->asked_result;
    if (held.with_caller &&
        !entry_keeps(body, &held, loop_entry(loop, true), kept))
        return false;
    if (!*kept) {
        give_up(loop, relation, false, true);
        return true;
    }
    loop->kept[loop->count++] = held;
    if (!loop->closed)
        return true;
    const bool success = prove_relation(body, loop->count - 1, kept);
    if (!success || !*kept) {
        --loop->count;
        give_up(loop, relation, false, false);
    }
    return success;
}

enum {
    LOOP_QUESTIONS = 24,
    LOOP_OPPOSITES = 8,
    LOOP_REVERSED = 8,
    LOOP_LISTED = LOOP_QUESTIONS + LOOP_OPPOSITES + LOOP_REVERSED,
    /* What is left of a question while other values are taken out of it. */
    LOOP_REMAINDERS = 48,
    LOOP_DIFFERENCES = 16,
    LOOP_CONDITIONS = 16,
    LOOP_ALL_QUESTIONS =
        LOOP_LISTED + LOOP_REMAINDERS + LOOP_DIFFERENCES + LOOP_CONDITIONS
};

/* The question without what this fact answers of it. */
static void ask_without(NLLinearForm questions[LOOP_QUESTIONS], size_t *count,
                        size_t from, const NLLinearFact *fact, bool shares)
{
    NLLinearForm rest = questions[from];
    bool shared = false;
    for (size_t i = 0; i < rest.count; ++i)
        for (size_t j = 0; j < fact->form->count; ++j)
            shared |= rest.terms[i].atom == fact->form->terms[j].atom &&
                      rest.terms[i].factor == fact->form->terms[j].factor;
    if (fact->unequal || shared != shares ||
        !nl_linear_add(&rest, fact->form, -1) || !rest.count)
        return;
    for (size_t i = 0; i < *count; ++i)
        if (nl_linear_same(&questions[i], &rest))
            return;
    if (*count < LOOP_QUESTIONS)
        questions[(*count)++] = rest;
}

static bool shares_atom(const NLLinearForm *a, const NLLinearForm *b)
{
    for (size_t i = 0; i < a->count; ++i)
        for (size_t j = 0; j < b->count; ++j)
            if (a->terms[i].atom == b->terms[j].atom)
                return true;
    return false;
}

/* A product is a question about its factors. */
static bool asks_about(const NLIntegerLinear *l, const NLLinearForm *form)
{
    return shares_atom(form, &l->goal) ||
           (l->multiplies && (shares_atom(form, &l->factors[0]) ||
                              shares_atom(form, &l->factors[1])));
}

/* What would answer the question together with at most two known facts. The
 * facts of its own values come first. */
static bool plain_question(const NLLinearForm *form)
{
    enum {
        LARGE = 1 << 16
    };
    if (form->count > 1 && (form->constant > LARGE || form->constant < -LARGE))
        return false;
    for (size_t i = 0; i < form->count; ++i)
        if (form->terms[i].factor != 1 && form->terms[i].factor != -1)
            return false;
    return true;
}

static size_t loop_questions(const NLIntegerLinear *l,
                             NLLinearForm questions[LOOP_ALL_QUESTIONS])
{
    size_t count = 1;
    questions[0] = l->goal;
    /* Numbers alone do not answer it, so nothing may get here. */
    if (!l->goal.count)
        questions[0].constant = 1;
    /* That a signed value never becomes negative is what most loops keep of
     * it, and no fact names it. */
    for (size_t i = 0; i < l->goal.count && count < LOOP_QUESTIONS; ++i) {
        const size_t atom = l->goal.terms[i].atom;
        if (l->atoms[atom].offset)
            questions[count++] =
                (NLLinearForm){.count = 1,
                               .terms = {{atom, -1}},
                               .constant = (NLWide)l->atoms[atom].offset};
    }
    for (const NLLinearFact *f = l->known; f; f = f->next)
        ask_without(questions, &count, 0, f, true);
    for (const NLLinearFact *f = l->open; f; f = f->next)
        ask_without(questions, &count, 0, f, true);
    for (size_t i = 0; i < l->goal.count; ++i) {
        const LinearAtom *const a = &l->atoms[l->goal.terms[i].atom];
        const NLLinearForm bound = {.count = 1,
                                    .constant = -(NLWide)a->maximum,
                                    .terms = {{l->goal.terms[i].atom, 1}}};
        const NLLinearFact most = {.form = &bound};
        ask_without(questions, &count, 0, &most, true);
    }
    const size_t direct = count;
    for (const NLLinearFact *f = l->known; f; f = f->next)
        ask_without(questions, &count, 0, f, false);
    for (size_t from = 1; from < direct; ++from)
        for (const NLLinearFact *f = l->known; f; f = f->next)
            ask_without(questions, &count, from, f, true);
    /* Or nothing gets here, because the loop keeps the opposite of what the
     * path says. */
    const size_t opposites = count + LOOP_OPPOSITES;
    /* A loop that ends where its count equals something stays on one side. */
    const size_t sides = count;
    for (const NLLinearFact *f = l->known; f; f = f->next)
        for (int sign = 1; f->unequal && sign >= -1; sign -= 2) {
            NLLinearForm side = {0};
            if (count < opposites &&
                (l->wide ? asks_about(l, f->form)
                         : shares_atom(f->form, &l->goal)) &&
                nl_linear_add(&side, f->form, sign))
                questions[count++] = side;
        }
    const size_t sides_end = count;
    for (const NLLinearFact *f = l->known; f; f = f->next) {
        NLLinearForm opposite = {.constant = 1};
        if (!f->unequal && count < opposites && f->form->count &&
            nl_linear_add(&opposite, f->form, -1))
            questions[count++] = opposite;
    }
    if (!l->wide)
        return count;
    /* A count that ends past its bound was never above it. */
    const size_t reversed = count + LOOP_REVERSED;
    for (const NLLinearFact *f = l->known; f; f = f->next) {
        NLLinearForm side = {0};
        if (!f->unequal && count < reversed && f->form->count > 1 &&
            nl_linear_add(&side, f->form, -1))
            questions[count++] = side;
    }
    /* The sides and then the plain ones first. One with a larger factor, or
     * with the bound of a type between two values, is seldom what a loop keeps.
     * But it can answer as well as the plain one, and then takes its place. */
    NLLinearForm all[LOOP_ALL_QUESTIONS];
    memcpy(all, questions, count * sizeof(all[0]));
    size_t next = 1;
    for (int rank = 0; rank < 3; ++rank)
        for (size_t i = 1; i < count; ++i)
            if (rank == (i >= sides && i < sides_end ? 0
                         : plain_question(&all[i])   ? 1
                                                     : 2))
                questions[next++] = all[i];
    return count;
}

static void add_question(NLIntegerLinear *l, NLLinearForm *questions,
                         size_t *count, size_t most, const NLLinearForm *form)
{
    size_t near = 0;
    l->work += *count + 1;
    for (size_t i = 0; i < *count; ++i) {
        NLLinearForm apart = *form;
        if (!nl_linear_add(&apart, &questions[i], -1) || apart.count)
            continue;
        if (!apart.constant)
            return;
        near += apart.constant > -LOOP_DRIFT && apart.constant < LOOP_DRIFT;
    }
    if (*count < most && form->count && near < LOOP_NEAR)
        questions[(*count)++] = *form;
}

/* A value of one iteration cannot be in a relation of the loop. The facts say
 * what is left of the question without it, in whatever multiple they name it.
 * Once only parameters and earlier values are left, the path can still replace
 * a parameter by one that it is compared with. */
static void loop_remainders(NLIntegerLinear *l, const NLCheckedFragment *body,
                            const LoopActuals *actuals, bool result,
                            NLLinearForm questions[LOOP_ALL_QUESTIONS],
                            size_t *count)
{
    NLLinearForm forms[LOOP_REMAINDERS];
    size_t found = 0;
    const size_t most = *count + LOOP_REMAINDERS;
    add_question(l, forms, &found, LOOP_REMAINDERS, &l->goal);
    for (size_t from = 0; from < found; ++from) {
        const NLLinearForm form = forms[from];
        size_t inner = form.count;
        for (size_t i = 0; i < form.count; ++i) {
            LinearAtom atom = l->atoms[form.terms[i].atom];
            NLWide more;
            if (!earlier_value(body, actuals, form.terms[i].atom, &atom,
                               &more) &&
                !(result ? result_atom(body, &atom)
                         : loop_parameter(body, atom) != 0)) {
                inner = i;
                break;
            }
        }
        if (inner == form.count)
            add_question(l, questions, count, most, &form);
        for (size_t i = inner == form.count ? 0 : inner;
             i < (inner == form.count ? form.count : inner + 1); ++i) {
            const size_t atom = form.terms[i].atom;
            NLLinearForm rest;
            bool cut = false;
            for (const NLLinearFact *f = l->known; f; f = f->next, ++l->work)
                if (!f->unequal &&
                    nl_linear_without(&form, f->form, atom, &rest, &cut))
                    add_question(l, forms, &found, LOOP_REMAINDERS, &rest);
            const NLWide sign = form.terms[i].factor > 0 ? 1 : -1;
            const NLLinearForm type = {
                .count = 1,
                .terms = {{atom, sign}},
                .constant = sign > 0 ? -linear_maximum(l->atoms, atom) : 0};
            if (inner < form.count &&
                nl_linear_without(&form, &type, atom, &rest, &cut))
                add_question(l, forms, &found, LOOP_REMAINDERS, &rest);
        }
    }
}

/* The value of this parameter in an iteration, less the one at the entry. */
static bool loop_change(NLIntegerLinear *l, const NLCheckedFragment *body,
                        size_t slot, NLLinearForm *change)
{
    const NLSemanticContext *const world = nl_fragment_world(body);
    const NLValueId parameter = body->branch_value_prefix + slot + 1;
    NLSemanticValueView value;
    NLLinearForm initial;
    return nl_semantic_value_view(world, parameter, &value) &&
           linear_issued(l, body, world, parameter, value.type, 0, change) &&
           linear_value(l, body->scalar_loop_owner, world,
                        body->loop_relations->initials[slot], 0, &initial) &&
           nl_linear_add(change, &initial, -1);
}

/* A count often grows by no more than another parameter changes, on every way
 * through the body. The entry then gives the distance between them. */
static void loop_differences(NLIntegerLinear *l, const NLCheckedFragment *body,
                             NLLinearForm questions[LOOP_ALL_QUESTIONS],
                             size_t *count)
{
    const size_t slots = body->loop_relations->slots;
    const size_t most = *count + LOOP_DIFFERENCES;
    for (size_t i = 0; i < l->goal.count; ++i) {
        const size_t slot =
            loop_parameter(body, l->atoms[l->goal.terms[i].atom]);
        const NLWide sign = l->goal.terms[i].factor > 0 ? 1 : -1;
        NLLinearForm one, other;
        if (!slot || !loop_change(l, body, slot - 1, &one))
            continue;
        for (size_t j = 0; j < slots; ++j)
            for (int with = -1; with <= 1; with += 2) {
                NLLinearForm sum = {0};
                if (j != slot - 1 && loop_change(l, body, j, &other) &&
                    nl_linear_add(&sum, &one, sign) &&
                    nl_linear_add(&sum, &other, with))
                    add_question(l, questions, count, most, &sum);
            }
    }
}

/* A bool that the loop carries can say when its other values have a relation.
 */
static void loop_conditions(NLIntegerLinear *l, const NLCheckedFragment *body,
                            NLLinearForm questions[LOOP_ALL_QUESTIONS],
                            size_t *count)
{
    const size_t asked = *count, most = *count + LOOP_CONDITIONS;
    for (const NLLinearFact *f = l->known; f; f = f->next) {
        const LinearAtom *const atom =
            f->form->count == 1 ? &l->atoms[f->form->terms[0].atom] : NULL;
        if (!atom || !atom->truth || f->unequal || !loop_parameter(body, *atom))
            continue;
        const NLLinearForm is =
            linear_is(l, f->form->terms[0].atom, f->form->terms[0].factor < 0);
        if (!nl_linear_same(&is, f->form))
            continue;
        for (size_t i = 0; i < asked; ++i) {
            NLLinearForm form = questions[i];
            if (linear_unless(l, &form, &is))
                add_question(l, questions, count, most, &form);
        }
    }
}

/* Whether every exit of a function proves the relation of what it gives. The
 * loops around the exits can find what they keep for that. */
static bool returns_keep(const NLCheckedFragment *body,
                         const LinearRelation *relation, bool *kept)
{
    FunctionExits list;
    const size_t count = function_exits(body, &list);
    *kept = count != 0;
    for (size_t i = 0; *kept && i < count; ++i) {
        const FunctionExit exit = list.exits[i];
        ExpressionReplay path = {
            .fragment = exit.edge, .site = exit.site, .body = body};
        const LinearGoal goal = {.fragment = exit.edge,
                                 .world = nl_fragment_world(exit.edge),
                                 .relation = relation,
                                 .body = body,
                                 .broken = exit.given,
                                 .exit = true};
        NLIntegerPath asked = replay_path(&path);
        asked.finds = true;
        if (!linear_proved(&goal, asked, kept))
            return false;
    }
    return true;
}

/* The result of a called function answers the question if every exit of that
 * function gives a value with a relation that would. */
static bool ask_returns(NLIntegerLinear *l, const NLCheckedFragment *body,
                        const LoopActuals *actuals,
                        const NLLinearForm *questions, size_t count,
                        const LinearGoal *goal, NLIntegerPath again,
                        bool *found)
{
    NLLoopRelations *const store = body->result_relations;
    for (size_t q = 0; q < count && !*found; ++q) {
        LinearRelation relation;
        bool kept;
        if (!loop_relation(l, body, actuals, true, &questions[q], &relation) ||
            tried(store, &relation, true))
            continue;
        if (!returns_keep(body, &relation, &kept) ||
            (kept && !linear_proved(goal, again, found)))
            return false;
        if (!*found)
            give_up(store, &relation, true, true);
    }
    return true;
}
/* How the result of a call compares with what the call gave is what most
 * callers rely on, together with facts of their own. */
static bool compare_result(NLIntegerLinear *l, const NLCheckedFragment *body,
                           const LoopActuals *actuals, bool *any)
{
    NLLoopRelations *const loop = body->loop_relations;
    NLLoopRelations *const store = loop ? loop : body->result_relations;
    for (size_t a = 0, count = l->atom_count; a < count; ++a)
        for (size_t g = 0;
             result_atom(body, &l->atoms[a]) && g < 2 * actuals->count; ++g) {
            const size_t given = actuals->given[g / 2].atom;
            const NLWide sign = g % 2 ? 1 : -1;
            const NLLinearForm form = {.count = 2,
                                       .terms = {{a, sign}, {given, -sign}},
                                       .constant =
                                           -sign * actuals->given[g / 2].more};
            const size_t before = loop ? loop->count : 0;
            LinearRelation relation;
            bool kept;
            if (given == a || l->atoms[a].offset != l->atoms[given].offset ||
                !loop_relation(l, body, actuals, true, &form, &relation) ||
                tried(store, &relation, true))
                continue;
            if (!(loop ? exits_keep(body, &relation, NL_EXIT_BREAK,
                                    loop_entry(loop, true), &kept)
                       : returns_keep(body, &relation, &kept)))
                return false;
            give_up(store, &relation, true, true);
            *any |= kept;
            if (!kept && loop)
                loop->count = before;
        }
    return true;
}

/* Ask what the edges of this loop keep, or what the exits of this loop or this
 * function have in common. */
static bool opposite_sides(const NLLinearForm *a, const NLLinearForm *b)
{
    NLLinearForm sum = *a;
    return nl_linear_add(&sum, b, 1) && !sum.count && !sum.constant;
}

static bool ask_body(NLIntegerLinear *l, const NLCheckedFragment *body,
                     bool result, NLLinearForm *questions, size_t count,
                     const LinearGoal *goal, NLIntegerPath path, bool *found)
{
    const bool edge = path.facts == loop_edge_facts;
    LoopActuals actuals;
    path.finds = false;
    loop_actuals(l, body, goal->world, &actuals);
    if (!body->loop_relations && !body->result_relations &&
        !(((NLCheckedFragment *)body)->result_relations =
              nl_loop_relations_create(body, 0)))
        return false;
    if (result && function_fragment(body) != l->home) {
        bool compared = false;
        if (!compare_result(l, body, &actuals, &compared) ||
            (compared && !linear_proved(goal, path, found)))
            return false;
        if (*found)
            return true;
    }
    if (l->wide)
        loop_remainders(l, body, &actuals, result, questions, &count);
    if (l->wide && !result) {
        loop_differences(l, body, questions, &count);
        loop_conditions(l, body, questions, &count);
    }
    if (!body->loop_relations)
        return ask_returns(l, body, &actuals, questions, count, goal, path,
                           found);
    /* An edge first takes a relation that the Continues keep as it is, and
     * only then one that needs others in turn. */
    NLLoopRelations *const loop = body->loop_relations;
    size_t before = loop->count;
    bool both = false;
    for (size_t q = edge && !result ? 0 : count; q < 2 * count && !*found;
         ++q) {
        const bool finds = q >= count;
        const NLIntegerPath entry = loop_entry(loop, finds);
        LinearRelation relation;
        bool kept;
        if (!both)
            before = loop->count;
        both = false;
        if (!loop_relation(l, body, &actuals, result, &questions[q % count],
                           &relation) ||
            (result && tried(loop, &relation, true)) ||
            (!finds && (loop->lone_count == LOOP_LONE_TRIALS ||
                        lists(loop->lone, loop->lone_count, &relation)))) {
            loop->count = before;
            continue;
        }
        /* What the Breaks need of the parameters answers for a result. */
        if (!(result ? exits_keep(body, &relation, NL_EXIT_BREAK, entry, &kept)
                     : keep_relation(body, &relation, &kept)) ||
            (kept && !linear_proved(goal, path, found)))
            return false;
        if (result && !kept)
            give_up(loop, &relation, true, true);
        if (*found && !finds) {
            if (!exits_keep(body, &relation, NL_EXIT_CONTINUE, entry, found))
                return false;
            if (!*found)
                loop->lone[loop->lone_count++] = relation;
        }
        /* A value that is held between both sides is the same in each step. */
        both = l->wide && !*found && kept && q % count + 1 < count &&
               opposite_sides(&questions[q % count], &questions[q % count + 1]);
        if (!*found && !both)
            loop->count = before;
    }
    if (!*found && both)
        loop->count = before;
    return true;
}

/* The failed question can be about what a loop keeps. False signals workspace
 * OOM. */
static const NLCheckedFragment *loop_around(const NLCheckedFragment *f)
{
    for (size_t i = 0; f && !f->loop_relations && i < NL_SEMANTIC_MAX_DEPTH;
         ++i)
        f = range_parent(f);
    return f;
}
static bool find_relation(NLIntegerLinear *l, const LinearGoal *goal,
                          NLIntegerPath path, bool *found)
{
    NLLinearForm questions[LOOP_ALL_QUESTIONS];
    size_t listed = 0;
    /* The loop around the question, or the one that issued a value in it. */
    const NLCheckedFragment *around = loop_around(goal->fragment);
    const bool edge = path.facts == loop_edge_facts;
    for (size_t a = 0; (a <= l->atom_count || around) && !*found; ++a) {
        const bool result = a < l->atom_count;
        const NLCheckedFragment *const body =
            !result ? around
            : l->atoms[a].producer
                ? nl_checked_loop_body(l->atoms[a].owner, l->atoms[a].producer)
            : function_result(l, l->atoms[a].owner, l->atoms[a].world,
                              l->atoms[a].value)
                ? l->atoms[a].owner
                : NULL;
        /* Then the loops outside of that one. */
        if (!result)
            around = around && !edge && l->wide
                         ? loop_around(range_parent(around))
                         : NULL;
        if (!body || !(body->loop_relations || !body->scalar_loop_owner))
            continue;
        if (!listed)
            listed = loop_questions(l, questions);
        NLCheckedFragment *const callee =
            (NLCheckedFragment *)function_fragment(body);
        const bool asked = callee->asked_result;
        /* The edges of a loop ask for its own relations, and for those of a
         * callee without what the call gave. So nothing inside the loop relies
         * on a relation that is dropped again. */
        if ((callee == l->home || !l->wide) && result && edge)
            continue;
        if (callee != l->home && l->wide)
            callee->asked_result = !edge;
        const bool success =
            ask_body(l, body, result, questions, listed, goal, path, found);
        callee->asked_result = asked;
        if (!success)
            return false;
    }
    return true;
}

NLLoopRelations *nl_loop_relations_create(const NLCheckedFragment *body,
                                          size_t guards)
{
    NLLoopRelations *const loop =
        calloc(1, sizeof(*loop) + guards * sizeof(loop->guards[0]));
    if (loop)
        loop->body = body;
    return loop;
}

/* The loop around this one is checked again without a relation that it does not
 * keep. Each value outside of this loop then has another owner. */
static void enter_again(NLLoopRelations *refused,
                        const NLCheckedFragment *parent)
{
    LinearRelation *const lists[] = {refused->trials, refused->results};
    const size_t counts[] = {refused->trial_count, refused->result_count};
    const NLCheckedFragment *outside[LOOP_OUTSIDE] = {NULL};
    for (size_t i = 0; parent && i < LOOP_OUTSIDE; ++i) {
        outside[i] = parent;
        parent = range_parent(parent);
    }
    for (size_t list = 0; list < 2; ++list)
        for (size_t i = 0; i < counts[list]; ++i)
            for (size_t t = 0; t < lists[list][i].count; ++t) {
                LinearAtom *const atom = &lists[list][i].terms[t].atom;
                size_t at = 0;
                while (at < LOOP_OUTSIDE && refused->outside[at] != atom->owner)
                    ++at;
                if (atom->owner && at < LOOP_OUTSIDE)
                    atom->owner = outside[at];
            }
    memcpy(refused->outside, outside, sizeof(outside));
    /* Without the relation around it, a plain one can hold that was not found
     * before. */
    if (refused->wrong > LOOP_REFUSALS / 2)
        refused->wrong = LOOP_REFUSALS / 2;
}

NLLoopRelations *nl_loop_relations_refused(const NLCheckedFragment *parent,
                                           size_t place)
{
    const NLCheckedFragment *const around = loop_around(parent);
    NLLoopRelations *const store = around && searches_wide(parent)
                                       ? around->loop_relations->refused
                                       : NULL;
    NLLoopRelations *refused = store ? store->inside : NULL;
    while (refused && refused->place != place)
        refused = refused->next;
    if (!refused && (refused = nl_loop_relations_create(NULL, 0)) && store) {
        refused->nested = true;
        refused->place = place;
        refused->next = store->inside;
        store->inside = refused;
    }
    if (refused && store)
        enter_again(refused, parent);
    return refused;
}

void nl_loop_relations_leave(NLLoopRelations *refused)
{
    if (!refused || refused->nested)
        return;
    while (refused->inside) {
        NLLoopRelations *const inside = refused->inside;
        refused->inside = inside->next;
        inside->nested = false;
        nl_loop_relations_leave(inside);
    }
    free(refused);
}

void nl_loop_relations_enter(NLLoopRelations *loop, const NLIntegerGuard *guard,
                             bool caller)
{
    loop->guards[loop->guard_count + loop->call_count] = *guard;
    ++*(caller ? &loop->call_count : &loop->guard_count);
}

void nl_loop_relations_start(NLLoopRelations *loop,
                             const NLCheckedNodeId *initials, size_t count,
                             NLLoopRelations *refused)
{
    memcpy(loop->initials, initials, count * sizeof(*initials));
    loop->slots = count;
    loop->refused = refused;
}

/* The first relation that an edge does not keep, or the count. */
static bool relations_kept(const NLCheckedFragment *body, NLIntegerPath entry,
                           size_t *first)
{
    const NLLoopRelations *const loop = body->loop_relations;
    bool kept = true;
    for (*first = 0; loop && *first < loop->count; ++*first) {
        const LinearRelation *const relation = &loop->kept[*first];
        if (!entry_keeps(body, relation, entry, &kept) ||
            (kept &&
             !exits_keep(body, relation, NL_EXIT_CONTINUE, entry, &kept)))
            return false;
        if (!kept)
            break;
    }
    return true;
}

NLCheckStatus nl_loop_relations_close(const NLCheckedFragment *body,
                                      NLLoopRelations *refused)
{
    NLLoopRelations *const loop = body->loop_relations;
    const size_t asked = loop ? loop->count : 0;
    bool success = true, all = true;
    /* One that fails although the others are taken for true fails without them
     * as well, so one more check of the body can leave out all of those. */
    const bool wide = searches_wide(body);
    for (size_t i = 0; success && (all || wide) && i < asked; ++i) {
        bool kept;
        success = prove_relation(body, i, &kept);
        if (success && !kept && refused->trial_count < LOOP_TRIALS)
            refused->trials[refused->trial_count++] = loop->kept[i];
        all &= kept;
    }
    if (!success)
        return NL_CHECK_OUT_OF_MEMORY;
    refused->wrong += !all;
    if (!all)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (loop) {
        loop->closed = true;
        loop->refused = NULL;
    }
    return NL_CHECK_OK;
}

NLCheckStatus nl_loop_relations_replay(const NLCheckedFragment *body)
{
    /* The finished tree tells the entry's conditions once more. */
    ExpressionReplay path = {.fragment = body->scalar_loop_owner,
                             .site = body->scalar_loop_site};
    const NLIntegerPath entry = replay_path(&path);
    size_t first;
    const bool success = relations_kept(body, entry, &first);
    if (!success)
        return NL_CHECK_OUT_OF_MEMORY;
    return !body->loop_relations || first == body->loop_relations->count
               ? NL_CHECK_OK
               : NL_CHECK_ANALYSIS_PRECISION_LIMIT;
}

bool nl_integer_replay_linear(const NLCheckedFragment *f, NLCheckedNodeId site,
                              const NLCheckedFragment *body,
                              const NLIntegerType *type, NLIntegerOp op,
                              NLCheckedNodeId left, NLCheckedNodeId right,
                              bool *fits)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_linear_arithmetic(f, nl_fragment_world(f), type, op, left,
                                        right, replay_path(&path), fits);
}

bool nl_integer_replay_subspan(const NLCheckedFragment *f, NLCheckedNodeId site,
                               const NLCheckedFragment *body,
                               NLCheckedNodeId base, NLSemanticValueView *span,
                               bool *fits)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_subspan(f, nl_fragment_world(f), base, replay_path(&path),
                              span, fits);
}

bool nl_integer_replay_raw_range(const NLCheckedFragment *f,
                                 NLCheckedNodeId site,
                                 const NLCheckedFragment *body,
                                 NLCheckedNodeId offset, NLCheckedNodeId count,
                                 size_t length, bool *fits)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_raw_range(f, nl_fragment_world(f), offset, count, length,
                                replay_path(&path), fits);
}

bool nl_integer_replay_same_length(const NLCheckedFragment *f,
                                   NLCheckedNodeId site,
                                   const NLCheckedFragment *body,
                                   NLCheckedNodeId left, NLCheckedNodeId right,
                                   bool *same)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_same_length(f, nl_fragment_world(f), left, right,
                                  replay_path(&path), same);
}

bool nl_integer_replay_expression_range(const NLCheckedFragment *f,
                                        NLCheckedNodeId site,
                                        const NLCheckedFragment *body,
                                        NLCheckedNodeId operand,
                                        const NLIntegerType *type,
                                        NLIntegerRange *range)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_expression_range(f, nl_fragment_world(f), operand, type,
                                       expression_replay_range, &path, range);
}

bool nl_integer_replay_span_element_range(const NLCheckedFragment *f,
                                          NLCheckedNodeId site,
                                          const NLCheckedFragment *body,
                                          NLCheckedNodeId span,
                                          NLCheckedNodeId operand,
                                          NLIntegerRange *range)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_span_element_range(f, nl_fragment_world(f), span, operand,
                                         replay_path(&path), range);
}

bool nl_integer_replay_span_point(const NLCheckedFragment *f,
                                  NLCheckedNodeId site,
                                  const NLCheckedFragment *body,
                                  NLCheckedNodeId reference,
                                  bool inductive_loop,
                                  NLIntegerSpanPoint *point)
{
    ExpressionReplay path = {.fragment = f, .body = body, .site = site};
    return nl_integer_span_point(f, nl_fragment_world(f), reference,
                                 inductive_loop, replay_path(&path), point);
}

NLCheckStatus nl_integer_conversion_validate(const NLCheckedFragment *f,
                                             NLCheckedNodeId id,
                                             const NLCheckedFragment *body)
{
    const NLCheckStatus invalid = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLCheckedNodeView *node = nl_checked_node_view(f, id);
    if (!node ||
        !nl_ordinary_integer_conversion(f, nl_fragment_world(f), node) ||
        node->argument_count != 1 || node->first_argument >= id ||
        !node->has_scalar_result || node->scalar_result.type != node->type ||
        node->result_count != 1 || node->results[0].type != node->type)
        return invalid;
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, node->first_argument);
    NLSemanticValueView input, result;
    if (!arg || arg->next_argument || arg->result_count != 1 ||
        arg->results[0].type != arg->type ||
        !nl_guard_scalar_value(nl_fragment_world(f), arg->results[0].value,
                               arg->type, &input) ||
        /* The number can be part of a package by now. */
        !carried_part(nl_fragment_world(f), node->results[0].value, node->type,
                      &result) ||
        node->scalar_result.known != result.scalar_known ||
        node->scalar_result.value != result.scalar_value)
        return invalid;
    const NLIntegerType *source =
        conversion_type(nl_fragment_world(f), arg->type);
    const NLIntegerType *target =
        conversion_type(nl_fragment_world(f), node->type);
    if (!nl_integer_operand_bits_fit(source, input))
        return invalid;
    NLIntegerRange range = nl_integer_type_range(source);
    const bool known =
        input.scalar_known &&
        nl_integer_conversion_fits(
            source, target, nl_integer_value_range(source, input, range));
    if (result.scalar_known &&
        (!known ||
         result.scalar_value !=
             nl_integer_conversion_bits(source, target, input.scalar_value)))
        return invalid;
    if (known || nl_integer_unentered(input) ||
        nl_integer_conversion_fits(source, target, range))
        return NL_CHECK_OK;
    if (!nl_integer_replay_expression_range(f, id, body, node->first_argument,
                                            source, &range))
        return NL_CHECK_OUT_OF_MEMORY;
    if (nl_integer_conversion_fits(source, target, range) ||
        nl_integer_replay_unentered(f, id, body))
        return NL_CHECK_OK;
    ExpressionReplay path = {.fragment = f, .body = body, .site = id};
    bool fits;
    if (!nl_integer_linear_conversion(f, nl_fragment_world(f), source, target,
                                      node->first_argument, replay_path(&path),
                                      &fits))
        return NL_CHECK_OUT_OF_MEMORY;
    return fits ? NL_CHECK_OK : invalid;
}
