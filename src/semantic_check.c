#include "address_data_internal.h"
#include "allocated_node_internal.h"
#include "array4_source_internal.h"
#include "c17_local_field_internal.h"
#include "captured_read_internal.h"
#include "copy_body_internal.h"
#include "copy_old_result_internal.h"
#include "division_usize_internal.h"
#include "export_internal.h"
#include "fixed_field_internal.h"
#include "function_body_internal.h"
#include "guarded_usize_internal.h"
#include "h_origin_internal.h"
#include "if_field_internal.h"
#include "linear_break_internal.h"
#include "newlang/array4.h"
#include "newlang/parser.h"
#include "numeric_conversion_internal.h"
#include "ordinary_control_internal.h"
#include "ordinary_integer_internal.h"
#include "pure_u8_internal.h"
#include "scalar_comparison_internal.h"
#include "semantic_internal.h"
#include "stutter_control_internal.h"
#include "syntax_internal.h"
#include "unchecked_ref_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct LoopControl {
    struct LoopControl *parent;             /* borrowed lexical target stack */
    const NLCheckedFragment *source_parent; /* actual owning CHECK graph */
    const struct Check *source_entry; /* lexical entry of a generic loop */
    NLControlTarget *target;
    NLControlState *entry;
    NLLoopHeader *header;
    bool unrepeated; /* no header: a second iteration has no rule yet */
    const NLCheckedFragment
        *replay_body; /* ordered control and generic C17 nodes */
    bool stuttering;  /* private whole-source relation, not generic closure */
    struct NLStutterProof *stutter; /* borrowed during this whole-source walk */
    struct NLCurrentLoopProof *current; /* distinct changing-current relation */
    /* Non-recurrent source execution only. This is the actual working world,
     * never the separate owned Break snapshot's numeric namespace. */
    NLSemanticContext *normal_context;
    NLCheckedResult normal_result;
    NLTypeId types[NL_CONTROL_MAX_SLOTS];
    size_t count, bindings, places, scopes;
} LoopControl;

/* Where a call was refused, from the line in the innermost body to the line
 * in the body that made the outermost call. */
typedef struct {
    struct {
        const NLFunctionBody *body; /* borrowed from the active registration */
        NLSourceSpan span;          /* relative to the retained body source */
    } steps[NL_DIAGNOSTIC_PATH];
    size_t count;
} BodyDiagnosticPath;

typedef struct {
    NLArray4ReadSource syntax;
    NLArray4UpdateSource update;
    NLSymbolId destination;
    NLCheckedNodeId loan;
} Array4ReadCheck;

/* The inner operations of store(b, replace(a, read(b))). */
typedef struct {
    NLSyntaxNode read, replace, store;
} Exchange;

/* Each replay carries one real outcome to the enclosing closed allocation
 * exit. Both start at the same issued Some and check both source arms. */
typedef struct {
    NLValueId original[2];
    size_t arm;
    NLValueId selected;
} OwnerChoice;

typedef struct IntegerGuardPath {
    NLIntegerGuard guard;
    const NLSemanticContext *world; /* evaluation world of the guard */
    struct IntegerGuardPath *outer;
} IntegerGuardPath;

typedef struct {
    const NLSyntaxView *syntax;
    const NLSource *source;
    char *name;
    NLTypeId type;
    bool resolving;
} UnitTypeDeclaration;

/* A borrowed arm checks its body under one selected variant. The selection is
 * a hypothesis about the caller's sum, never a Change of it. */
typedef struct BorrowedArm {
    const struct BorrowedArm *outer;
    const NLSemanticContext *entry; /* the world before this selection */
    NLPlaceId root;
    NLValueFactId fact; /* root fact after the selection */
    size_t variant;
    NLScopeId scope; /* payload loan, if the arm binds one */
    NLValueId input; /* matched ref, held until the arm is left */
} BorrowedArm;

/* A few whole-source loop relations are recognised by their shape and keep a
 * proof of their own. What one of them cannot finish, the ordinary loop can
 * still accept, so their use is not a reason to reject a unit. */
typedef struct {
    bool ordinary_only, shaped;
} LoopRoutes;

typedef struct {
    const NLSyntaxView *match;
    NLSourceSpan name;
    NLCheckedNodeId trial;
} BoundAllocation;

/* Each choice on a path leaves at least one other path. More choices than
 * this are therefore on more paths than are checked. */
enum {
    PATH_WORLDS = 16, /* paths that one body is checked along */
    PATH_CHOICES = PATH_WORLDS - 1,
    PATH_TRIALS = NL_SEMANTIC_MAX_ENTRIES, /* paths of single calls */
    PATH_ROUNDS = 64                       /* passes that learn SITE_* */
};

/* A choice that nothing outside one call can tell apart ends with that call.
 * This is used for a body with more paths than are checked one by one. Which
 * calls those are is learned from passes that answer nothing else: a call
 * around a choice is first checked along its own paths, and one whose paths end
 * differently leaves the choice to the call around it. */
typedef enum {
    SITE_PLAIN, /* no choice reached this call */
    SITE_CLOSED,
    SITE_SPLIT
} PathSite;

typedef struct PathCall {
    const NLSyntaxView *site;
    const struct PathCall *outer;
} PathCall;

typedef struct {
    struct {
        const NLSyntaxView *syntax;
        PathSite kind;
    } *sites;
    size_t count, rounds, trials;
    const PathCall *call; /* the innermost call being checked */
    bool closing;         /* the paths of the whole body are too many */
    bool changed;         /* this pass only learns */
    bool full;            /* out of host memory */
} PathSites;

/* One path through the joins that would mix different links. A body whose
 * joined worlds prove too little is checked again along each of its paths.
 * Every execution follows one of them, so all of them have to pass. */
typedef struct {
    PathSites *sites; /* shared by every path of the body */
    size_t pick[PATH_CHOICES], ways[PATH_CHOICES];
    bool owner[PATH_CHOICES]; /* chose which allocation is handed on */
    size_t known;             /* choices that this path has fixed or met */
    size_t used;              /* choices that this check has passed */
    bool limited;
    bool impossible; /* inside an arm that a known tag excludes */
    /* Pointer failures behind two or more choices, which may exclude each
     * other. They are certain only when no path passes. */
    bool failed, passed;
    NLCheckDiagnostic failure;
} Paths;

typedef struct Check {
    Paths *paths;            /* borrowed while one path of a body is checked */
    bool closing_call;       /* one path of this call stands for the others */
    LoopRoutes *loop_routes; /* borrowed through one checked unit */
    NLCheckedFragment *origin_root, *origin_invocation;
    NLCheckedNodeId origin_call;
    NLCheckedNodeId body_call; /* exact immediate call, not the root call */
    struct Check *caller;      /* borrowed synchronous active call chain */
    NLSemanticContext *context;
    NLCheckedFragment *artifact;
    const NLCheckedFragment *replay_exit_owner; /* temporary exit set owner */
    const NLSource *source;
    UnitTypeDeclaration *unit_types; /* unpublished declaration graph */
    size_t unit_type_count;
    const NLSource *type_failure_source;
    const NLSemanticContext *guard_entry; /* synchronous actual IF prefix */
    IntegerGuardPath
        *integer_guard_path; /* borrowed through the current lexical walk */
    const NLSyntaxView *integer_guard_item;
    NLIntegerGuard *normal_integer_guard; /* current block item's output */
    OwnerChoice *owner_choice;
    size_t depth;
    size_t binding_floor, namespace_floor;
    size_t body_function, body_steps;
    size_t branch_steps;
    size_t *branch_budget; /* synchronous finite checking/replay work */
    size_t *body_budget;   /* borrowed counter for this synchronous body walk */
    bool in_function_body, definition, terminated, in_source_loan;
    bool retained_array_skip; /* this fork checked a source-only write */
    bool iterating; /* a loop repeats this code, here or in a caller */
    const bool *replayed_changes; /* places that CHECK found a loop to change */
    bool foreign_position;        /* the next type is that of a parameter */
    bool foreign_referent;        /* the next type is what its ref refers to */
    bool assertion_condition; /* §8.4 reads and already selected operators */
    bool span_position; /* the next type is that of an ordinary parameter */
    bool span_option;   /* the next expression is an argument or scrutinee */
    const Array4ReadCheck *array4_read; /* borrowed while checking one loan */
    const Exchange *exchange;           /* borrowed while checking one swap */
    bool capture_copy_body; /* actual or unpublished local-Copy contents */
    NLSymbolId nominal_octet_symbol;
    NLSymbolId readonly_u8_parameter;
    NLSemanticBindingView readonly_binding;
    NLSemanticPlaceView readonly_place;
    bool *scalar_h_read; /* borrowed synchronous enclosing body CHECK */
    bool *result_world;  /* completed ptr IF / scalar control, not authority */
    const NLSyntaxView
        *ptr_value_demand; /* one exact initializer, not permission */
    NLTypeId function_result;
    size_t function_binding_floor, function_scope_floor, function_place_floor;
    size_t function_value_prefix;
    NLValueFactId function_fact_prefix;
    size_t function_domain_floor, function_region_floor;
    /* Only the isolated definition world has symbolic Domain formals. */
    size_t symbolic_domains;
    size_t symbolic_owner_values, symbolic_owner_places;
    NLCheckedResult
        returned;      /* compatibility summary, never exit classification */
    LoopControl *loop; /* synchronous borrowed nearest-loop context */
    bool loan_in_loop; /* a lexical loan prevents inheriting its outer target */
    NLControlTarget *function_target; /* borrowed active function identity */
    size_t arm_floor;
    bool has_arm_floor, in_match_arm;
    bool unreached; /* The scrutinee of an enclosing match is known to have
                     * another variant, so no execution enters this arm. Its
                     * types, names and duties are still checked. */
    const BorrowedArm *borrowed_arm; /* borrowed through this function body */
    bool allocation_some_path; /* nearest trial outcome, not ancestor success */
    bool closure_probe;   /* isolated #244 certificate integration, never CLI */
    bool recursive_grant; /* a trial of a recursive target is around this */
    bool copy_grant;      /* Ordinary Copy trial, independent of success. */
    size_t allocation_depth; /* one-link gate two; certified profile five */
    size_t allocation_sites;
    size_t *allocation_budget; /* borrowed counter, active body walk only */
    bool allocated_slice;  /* owned Some world, never a runtime success claim */
    NLTypeId relay_header; /* signature resolution, never a value issuer */
    const NLSyntaxView *allocation_body, *current_block, *simple_initializer;
    BoundAllocation *bound_allocation; /* borrowed from the lexical block */
    NLSymbolId allocation_bundle;
    NLCheckedNodeId block_previous;
    bool proof_limited; /* the last question reached a limit unanswered */
    NLCheckStatus status;
    NLCheckDiagnostic diagnostic;
    BodyDiagnosticPath diagnostic_path;
} Check;

/* A failed control snapshot owns the diagnostic and its expression origin. */
static void inherit_check_diagnostic(Check *check, const Check *snapshot)
{
    check->status = snapshot->status;
    check->diagnostic = snapshot->diagnostic;
    check->diagnostic_path = snapshot->diagnostic_path;
}

static void fail(Check *check, NLCheckStatus status, NLSourceSpan span,
                 const char *code, const char *message)
{
    if (check->status != NL_CHECK_OK) {
        return;
    }
    const char *category = "semantic";
    if (status == NL_CHECK_SEMANTIC_UNSUPPORTED) {
        category = "unsupported";
    } else if (status == NL_CHECK_ANALYSIS_PRECISION_LIMIT) {
        category = "precision";
    } else if (status == NL_CHECK_OUT_OF_MEMORY ||
               status == NL_CHECK_RESOURCE_LIMIT) {
        category = "host";
    } else if (status == NL_CHECK_INTERNAL_ERROR) {
        category = "internal";
    }
    check->status = status;
    check->diagnostic = (NLCheckDiagnostic){
        {NL_DIAG_ERROR, category, code, message, NULL, NULL, 0}, span};
    check->diagnostic_path = (BodyDiagnosticPath){0};
}

/* A condition without a proof. The user can do something else about a search
 * that stopped early than about comparisons that do not say enough. */
static void unproved(Check *check, NLSourceSpan span, const char *code,
                     const char *message)
{
    const bool limited = check->proof_limited;
    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
         limited ? "PROOF-SEARCH-LIMIT" : code,
         limited ? "the search for a proof reached its limit; assert the "
                   "needed comparison just before, or compare fewer values"
                 : message);
}

#define NUMBER_TEXT(number) #number
#define LIMIT_TEXT(number) NUMBER_TEXT(number)

/* Every table of the context has the same limit. */
static const char *full_table(const NLSemanticContext *c)
{
    if (c->value_count == NL_SEMANTIC_MAX_ENTRIES)
        return "one entry and all of its calls have more than " LIMIT_TEXT(
            NL_SEMANTIC_MAX_ENTRIES) " values, and each call checks the body "
                                     "of its function again; make the calls "
                                     "in a loop, or make fewer of them";
    if (c->binding_count == NL_SEMANTIC_MAX_ENTRIES ||
        c->place_count == NL_SEMANTIC_MAX_ENTRIES)
        return "one entry and all of its calls have more than " LIMIT_TEXT(
            NL_SEMANTIC_MAX_ENTRIES) " names and places, and each call checks "
                                     "the body of its function again; make "
                                     "the calls in a loop, or make fewer of "
                                     "them";
    return "P3 implementation resource budget exceeded";
}

static const char many_fields[] = "a struct has more than " LIMIT_TEXT(
    NL_SEMANTIC_MAX_FIELDS) " fields; put some of them into another struct";

/* The program is not wrong. It is larger than this compiler accepts. */
static void too_many(Check *check, NLSourceSpan span, const char *message)
{
    fail(check, NL_CHECK_RESOURCE_LIMIT, span, "P3-RESOURCE-LIMIT", message);
}

static bool host(Check *check, NLCheckStatus status, NLSourceSpan span)
{
    if (status == NL_CHECK_OK) {
        return true;
    }
    fail(check, status, span,
         status == NL_CHECK_OUT_OF_MEMORY    ? "P3-OUT-OF-MEMORY"
         : status == NL_CHECK_RESOURCE_LIMIT ? "P3-RESOURCE-LIMIT"
                                             : "P3-INTERNAL",
         status == NL_CHECK_OUT_OF_MEMORY
             ? "host allocation failed during semantic checking"
         : status == NL_CHECK_RESOURCE_LIMIT ? full_table(check->context)
                                             : "invalid semantic module state");
    return false;
}

/* The fixed five-node closure records its reads. Other nodes have no such
 * record, whatever their number. */
static bool captured_nodes(const Check *check)
{
    const NLSemanticContext *c = check->context;
    for (size_t i = 0;
         check->allocated_slice && c->region_count == 5 && i < c->type_count;
         ++i)
        if (nl_recursive_local_type(c, i + 1))
            return true;
    return false;
}

static bool closure_status(Check *check, NLCheckStatus status,
                           NLSourceSpan span)
{
    if (status == NL_CHECK_ANALYSIS_PRECISION_LIMIT) {
        fail(check, status, span, "CAPTURED-CLOSURE-PRECISION",
             "complete original-owner fork/cleanup proof is unavailable");
        return false;
    }
    return host(check, status, span);
}

static bool equal_name(Check *check, NLSourceSpan span, const char *name)
{
    NLSourceView view;
    if (!nl_source_view(check->source, span, &view)) {
        fail(check, NL_CHECK_INTERNAL_ERROR, span, "P3-INTERNAL",
             "invalid syntax name span");
        return false;
    }
    const size_t length =
        strlen(name); /* owned host registry string, not source */
    return length == view.length && memcmp(view.bytes, name, length) == 0;
}

static bool lexical_name(Check *check, const void *bytes, size_t length,
                         NLSourceSpan span)
{
    const NLOrdinaryNameClass kind = nl_ordinary_name_class(bytes, length);
    if (kind == NL_NAME_ADMISSIBLE)
        return true;
    fail(check, NL_CHECK_SEMANTIC_ERROR, span, nl_ordinary_name_code(kind),
         nl_ordinary_name_message(kind));
    return false;
}

static bool lexical_source_name(Check *check, NLSourceSpan span)
{
    NLSourceView bytes;
    if (!nl_source_view(check->source, span, &bytes)) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, span);
        return false;
    }
    return lexical_name(check, bytes.bytes, bytes.length, span);
}

/* The number types are established names. So a declaration of one conflicts
 * with it, and the registration says so. */
static bool type_source_name(Check *check, NLSourceSpan span)
{
    return nl_integer_type_name(check->source, span) ||
           equal_name(check, span, "byte") || lexical_source_name(check, span);
}

static NLSymbolId lexical_binding(Check *check, NLSourceSpan span)
{
    for (size_t i = check->context->binding_count; i > check->namespace_floor;
         --i) {
        if (!check->context->bindings[i - 1].hidden &&
            equal_name(check, span, check->context->bindings[i - 1].name)) {
            return i;
        }
    }
    return 0;
}

static NLSymbolId resolve_binding(Check *check, NLSourceSpan span)
{
    const NLSymbolId symbol = lexical_binding(check, span);
    if (!symbol)
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-UNKNOWN-BINDING",
             "unknown semantic binding");
    return symbol;
}

static NLCheckedNodeView *view(Check *check, NLCheckedNodeId id)
{
    return &check->artifact->nodes[id - 1];
}

static NLCheckedNodeId add(Check *check, NLCheckedNodeView node)
{
    NLCheckedNodeId id = 0;
    const NLCheckStatus status = nl_checked_add(check->artifact, node, &id);
    if (status == NL_CHECK_RESOURCE_LIMIT)
        too_many(check, node.span,
                 "one body has more than " LIMIT_TEXT(
                     NL_SEMANTIC_MAX_ENTRIES) " operations; move some of them "
                                              "to another function");
    else
        (void)host(check, status, node.span);
    return id;
}

/* A loop repeats its code, so no single choice there stands for a path. */
static Paths *open_paths(const Check *check)
{
    return check->loop || check->iterating ? NULL : check->paths;
}

static PathSite path_site(const PathSites *sites, const NLSyntaxView *syntax)
{
    for (size_t i = 0; i < sites->count; ++i)
        if (sites->sites[i].syntax == syntax)
            return sites->sites[i].kind;
    return SITE_PLAIN;
}

/* What is learned holds from the next pass on. This one would mix the two. */
static void learn_site(PathSites *sites, const NLSyntaxView *syntax,
                       PathSite kind)
{
    size_t i = 0;
    while (i < sites->count && sites->sites[i].syntax != syntax)
        ++i;
    if (i == sites->count) {
        void *const grown =
            realloc(sites->sites, (i + 1) * sizeof(*sites->sites));
        sites->full |= !grown;
        if (!grown)
            return;
        sites->sites = grown;
        sites->sites[sites->count++].syntax = syntax;
    }
    sites->sites[i].kind = kind;
    sites->changed = true;
}

/* The innermost call around a choice that is not known to let its paths
 * differ might end it. A function exit chooses for the caller of its call. */
static void learn_choice(PathSites *sites, bool at_exit)
{
    if (!sites->closing || sites->rounds == PATH_ROUNDS)
        return;
    const PathCall *call = sites->call;
    if (call && at_exit)
        call = call->outer;
    while (call && path_site(sites, call->site) == SITE_SPLIT)
        call = call->outer;
    if (call && path_site(sites, call->site) == SITE_PLAIN)
        learn_site(sites, call->site, SITE_CLOSED);
}

/* Which of the ways that meet here does this path come from? */
static bool choose_path(Check *check, bool at_exit, size_t ways, size_t *pick,
                        NLSourceSpan span)
{
    Paths *paths = check->paths;
    learn_choice(paths->sites, at_exit);
    if (paths->sites->changed) {
        *pick = 0;
        return true;
    }
    if (paths->used == paths->known) {
        if (paths->known == PATH_CHOICES) {
            paths->limited = true;
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "CONTROL-PATH-LIMIT",
                 "too many joins on one path mix different links");
            return false;
        }
        paths->pick[paths->known] = 0;
        paths->ways[paths->known++] = ways;
    } else if (paths->ways[paths->used] != ways) {
        paths->limited = true;
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "CONTROL-PATH-LIMIT", "a repeated arm meets other joins");
        return false;
    }
    *pick = paths->pick[paths->used++];
    return true;
}

/* The value holds the duty to release one allocation. */
static bool owner_package(const NLSemanticContext *c, NLTypeId type)
{
    return type && type <= c->type_count &&
           c->types[type - 1].one_backing_target;
}

/* Which allocation is handed on? Nothing ends such a choice before the call
 * around it does, so a second one on the same path would double the paths each
 * time. It counts as too many, and the calls that end alike are closed. */
static bool choose_owner(Check *check, bool at_exit, size_t ways, size_t *pick,
                         NLSourceSpan span)
{
    Paths *paths = check->paths;
    const size_t at = paths->used;
    if (!choose_path(check, at_exit, ways, pick, span))
        return false;
    if (paths->sites->changed)
        return true;
    for (size_t i = 0; i < at; ++i)
        if (paths->owner[i]) {
            paths->limited = true;
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "CONTROL-PATH-LIMIT",
                 "one path chooses between allocations again");
            return false;
        }
    paths->owner[at] = true;
    return true;
}

static bool next_path(Paths *paths)
{
    while (paths->known &&
           paths->pick[paths->known - 1] + 1 == paths->ways[paths->known - 1])
        --paths->known;
    if (!paths->known)
        return false;
    ++paths->pick[paths->known - 1];
    return true;
}

/* The choices that one arm made, from the first to before the last. */
typedef struct {
    size_t first, last;
} PathChoices;

/* A checked arm runs again in the world that goes on. It repeats its own
 * choices. The result restores the count of all that were made. */
static size_t begin_path_replay(Paths *paths, PathChoices arm, bool impossible)
{
    if (!paths)
        return 0;
    const size_t used = paths->used;
    paths->used = arm.first;
    paths->impossible |= impossible;
    return used;
}

/* An arm that met other choices this time followed no path that is counted. */
static void end_path_replay(Paths *paths, PathChoices arm, size_t used)
{
    if (!paths)
        return;
    paths->limited |= paths->used != arm.last;
    paths->used = used;
}

/* The target that an excluded arm assumed for its link lasts until the arm or
 * the function that goes on from it ends. No execution ever holds it. */
static void forget_assumed(NLSemanticContext *c, size_t floor)
{
    for (size_t i = floor; i < c->place_count; ++i)
        if (c->places[i].live && c->places[i].unreached &&
            c->places[i].independent_root)
            nl_raw_forget_root(c, i + 1);
}

/* No execution of this path enters the arm, so a violation there is no
 * violation of the program. */
static void unreached_failure(const Paths *paths, Check *branch)
{
    if (paths && paths->impossible &&
        branch->status == NL_CHECK_SEMANTIC_ERROR) {
        branch->status = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        branch->diagnostic.diagnostic.category = "precision";
    }
}

static NLTypeId compound(Check *check, NLSemanticTypeKind kind, NLTypeId target,
                         NLAccessSyntax access, bool exclusive,
                         NLSourceSpan span)
{
    const NLSemanticTypeView holder = check->context->types[target - 1].view;
    if (holder.owns_heap &&
        (kind != NL_TYPE_REF || holder.kind == NL_TYPE_SUM)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span, "HEAP-ARRAY-TARGET",
             holder.kind == NL_TYPE_SUM
                 ? "a sum that carries a heap array moves and cannot be lent"
                 : "only a ref can lead to a place that holds a heap array");
        return 0;
    }
    NLTypeId id = 0;
    (void)host(
        check,
        nl_sem_compound(check->context, kind, target, access, exclusive, &id),
        span);
    return id;
}

static bool enter(Check *check, NLSourceSpan span)
{
    if (check->depth >= NL_SEMANTIC_MAX_DEPTH) {
        fail(check, NL_CHECK_RESOURCE_LIMIT, span, "P3-DEPTH-LIMIT",
             "P3 implementation semantic traversal depth exceeded");
        return false;
    }
    ++check->depth;
    return true;
}

static NLTypeId nominal_application(Check *, const NLSyntaxView *, bool);
static NLTypeId result_application(Check *, const NLSyntaxView *);
static NLTypeId complete_unit_type(Check *, UnitTypeDeclaration *);

/* Exact builtin type registration is part of the unpublished CHECK world.
 * Source units reserve it before resolving dependent product layouts. */
static NLTypeId integer_type(Check *check, const NLIntegerType *integer,
                             NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    NLTypeId type = nl_semantic_core_type(c, integer->kind);
    if (type)
        return type;
    if (!nl_integer_representation(integer)) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "INTEGER-TARGET-PRECISION",
             "target needs a wider checked scalar representation");
        return 0;
    }
    if (!host(check, nl_sem_nominal(c, integer->name, true, true, &type), span))
        return 0;
    NLSemanticTypeView *view = &c->types[type - 1].view;
    view->kind = integer->kind;
    view->layout_known = true;
    view->size = integer->size;
    view->alignment = integer->alignment;
    return type;
}

static bool predefined_result_application(Check *check, const NLSyntaxView *s)
{
    const NLNominalFamily *family = check->context->nominal_family;
    const NLSourceSpan name = s->data.aggregate.type_name;
    return equal_name(check, name, "Result") &&
           (!family || !equal_name(check, name, family->name) ||
            nl_syntax_next_argument(s->data.aggregate.type_arguments));
}

static bool heap_array_application(Check *check, const NLSyntaxView *s)
{
    const NLNominalFamily *family = check->context->nominal_family;
    const NLSourceSpan name = s->data.aggregate.type_name;
    return equal_name(check, name, "HeapArray") &&
           (!family || !equal_name(check, name, family->name));
}

static bool span_parameter_element(const NLSemanticContext *, NLTypeId, size_t);
static NLTypeId check_type(Check *, const NLSyntaxNode *);

/* The type of section 3.2c, with its one element type. */
static NLTypeId heap_array_type(Check *check, const NLSyntaxNode *element,
                                NLSourceSpan span)
{
    if (!element || nl_syntax_next_argument(element)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "HEAP-ARRAY-TYPE-ARITY",
             "HeapArray requires exactly one element type");
        return 0;
    }
    const NLTypeId target = check_type(check, element);
    if (!target)
        return 0;
    if (!span_parameter_element(check->context, target, 0)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "HEAP-ARRAY-ELEMENT",
             "a heap array holds numbers, bool, byte, or products and fixed "
             "Arrays of them");
        return 0;
    }
    NLTypeId type = 0;
    return host(check, nl_heap_array_registry(check->context, target, &type),
                span)
               ? type
               : 0;
}

static NLTypeId scalar_option_application(Check *, const NLSyntaxView *);

static NLTypeId check_type_application(Check *check, const NLSyntaxView *node,
                                       bool completing, bool span_position)
{
    if (equal_name(check, node->data.aggregate.type_name, "Option")) {
        const NLSyntaxView *const payload =
            nl_syntax_node_view(node->data.aggregate.type_arguments);
        check->span_position =
            span_position && payload && payload->kind == NL_SYNTAX_TYPE_SPAN;
        const NLTypeId option = scalar_option_application(check, node);
        check->span_position = false;
        return option;
    }
    if (predefined_result_application(check, node))
        return result_application(check, node);
    if (heap_array_application(check, node))
        return heap_array_type(check, node->data.aggregate.type_arguments,
                               node->span);
    return nominal_application(check, node, completing);
}

/* Every ordinary target shares one core grant type. */
static NLTypeId core_grant_type(Check *check, NLSourceSpan span)
{
    const NLTypeId target =
        check->relay_header ? check->relay_header
                            : nl_semantic_core_type(check->context, NL_TYPE_U8);
    NLTypeId option = 0;
    return host(check, nl_allocated_registry(check->context, target, &option),
                span)
               ? check->context->types[option - 1].variant_types[1]
               : 0;
}

/* No element holds a sum or an address, so a write through a span ends no
 * capability that another parameter can carry. */
static bool span_parameter_element(const NLSemanticContext *c, NLTypeId type,
                                   size_t depth)
{
    const NLTypeEntry *const t = &c->types[type - 1];
    if (nl_integer_kind(t->view.kind) || t->view.kind == NL_TYPE_BOOL ||
        t->view.kind == NL_TYPE_BYTE)
        return true;
    if (depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    if (t->view.owns_heap)
        return false;
    if (nl_fixed_array_type(c, type))
        return span_parameter_element(c, t->view.target, depth + 1);
    if (!nl_ordinary_copy_product_type(c, type))
        return false;
    for (size_t i = 0; i < t->view.field_count; ++i)
        if (!span_parameter_element(c, t->field_types[i], depth + 1))
            return false;
    return true;
}

static NLTypeId check_type(Check *check, const NLSyntaxNode *syntax)
{
    const NLSyntaxView *const node = nl_syntax_node_view(syntax);
    if (!enter(check, node->span)) {
        return 0;
    }
    const bool span_position = check->span_position;
    check->span_position = false;
    const bool foreign_position = check->foreign_position;
    const bool foreign_referent = check->foreign_referent;
    check->foreign_position = check->foreign_referent = false;
    NLTypeId result = 0;
    if (node->kind == NL_SYNTAX_ARRAY4_TYPE) {
        (void)host(check, nl_array4_registry(check->context, &result),
                   node->span);
    } else if (node->kind == NL_SYNTAX_FIXED_ARRAY_TYPE) {
        const NLTypeId element = check_type(check, node->data.array4.type);
        if (element) {
            const NLCheckStatus status = nl_fixed_array_registry(
                check->context, element, node->data.array4.count, &result);
            if (status == NL_CHECK_SEMANTIC_UNSUPPORTED)
                fail(check, status, node->span, "ARRAY-ELEMENT-LAYOUT",
                     "Array needs a complete storable Copy element layout");
            else
                (void)host(check, status, node->span);
        }
    } else if (node->kind == NL_SYNTAX_OPTION_U8) {
        (void)host(check,
                   nl_ordinary_option_registry(
                       check->context,
                       nl_semantic_core_type(check->context, NL_TYPE_U8),
                       &result),
                   node->span);
    } else if (node->kind == NL_SYNTAX_TYPE_APPLICATION) {
        result = check_type_application(check, node, false, span_position);
    } else if (node->kind == NL_SYNTAX_TYPE_NAME) {
        const NLIntegerType *integer =
            nl_integer_type_name(check->source, node->data.name);
        if (integer)
            result = integer_type(check, integer, node->span);
        for (size_t i = 0; !result && i < check->context->type_count; ++i) {
            const char *const name = check->context->types[i].name;
            if (name != NULL && equal_name(check, node->data.name, name)) {
                result = i + 1;
                break;
            }
        }
        if (!result || check->context->types[result - 1].incomplete)
            for (size_t i = 0; i < check->unit_type_count; ++i)
                if (equal_name(check, node->data.name,
                               check->unit_types[i].name)) {
                    result = complete_unit_type(check, &check->unit_types[i]);
                    break;
                }
        if (result == 0 && equal_name(check, node->data.name, "OneBacking"))
            result = core_grant_type(check, node->span);
        if (result == 0 && check->status == NL_CHECK_OK) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, node->span, "P3-UNKNOWN-TYPE",
                 "unknown semantic type name");
        } else if (result != 0 &&
                   check->context->types[result - 1].incomplete) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, node->span,
                 "REC-INCOMPLETE-TYPE",
                 "incomplete header has no ordinary type use");
            result = 0;
        } else if (result != 0 && check->context->types[result - 1].foreign &&
                   !foreign_referent) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, node->span,
                 "EXTERN-TYPE-POSITION",
                 "a type of C is only what a ref parameter refers to");
            result = 0;
        }
    } else if (node->kind == NL_SYNTAX_OPTION_BACKING) {
        NLTypeId h = 0;
        for (size_t i = 0; i < check->context->type_count; ++i)
            if (nl_recursive_local_type(check->context, i + 1))
                h = i + 1;
        NLCheckStatus status =
            nl_allocated_registry(check->context, h, &result);
        if (status == NL_CHECK_SEMANTIC_UNSUPPORTED)
            fail(check, status, node->span, "ALLOCATED-TYPE-PROFILE",
                 "requires one completed recursive H");
        else
            (void)host(check, status, node->span);
    } else if (node->kind == NL_SYNTAX_OPTION_PTR) {
        const NLSyntaxView *target =
            nl_syntax_node_view(node->data.ptr_type.target);
        NLTypeId header = 0;
        for (size_t i = 0; i < check->context->type_count; ++i)
            if (check->context->types[i].name != NULL &&
                !check->context->types[i].foreign &&
                equal_name(check, target->data.name,
                           check->context->types[i].name))
                header = i + 1;
        for (size_t i = 0; !header && i < check->unit_type_count; ++i) {
            UnitTypeDeclaration *d = &check->unit_types[i];
            if (d->syntax->kind == NL_SYNTAX_AVS_STRUCT &&
                !d->syntax->data.avs_struct.foreign &&
                equal_name(check, target->data.name, d->name) &&
                host(check, nl_link_header(check->context, d->name, &d->type),
                     target->span))
                header = d->type;
        }
        const NLTypeEntry *entry =
            header ? &check->context->types[header - 1] : NULL;
        if (header == 0) {
            if (check->status == NL_CHECK_OK)
                fail(check, NL_CHECK_SEMANTIC_ERROR, target->span,
                     "P3-UNKNOWN-TYPE", "unknown recursive target name");
        } else if (!entry->recursive_header && !entry->linked &&
                   !nl_ordinary_copy_product_type(check->context, header)) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, target->span,
                 "REC-SELF-TARGET",
                 "exact Option target requires the bounded nominal header");
        } else {
            NLTypeId ptr = compound(check, NL_TYPE_PTR, header, NL_ACCESS_READ,
                                    false, node->span);
            if (ptr != 0)
                (void)host(check,
                           nl_recursive_option(check->context, ptr, &result),
                           node->span);
        }
    } else if (node->kind == NL_SYNTAX_TYPE_PTR ||
               node->kind == NL_SYNTAX_TYPE_REF) {
        const bool is_ref = node->kind == NL_SYNTAX_TYPE_REF;
        check->foreign_referent =
            foreign_position && is_ref && !node->data.ref_type.is_exclusive;
        const NLTypeId target =
            check_type(check, is_ref ? node->data.ref_type.target
                                     : node->data.ptr_type.target);
        if (target != 0) {
            result = compound(
                check, is_ref ? NL_TYPE_REF : NL_TYPE_PTR, target,
                is_ref ? node->data.ref_type.access : NL_ACCESS_READ,
                is_ref && node->data.ref_type.is_exclusive, node->span);
        }
    } else if (node->kind == NL_SYNTAX_TYPE_SPAN) {
        const NLTypeId target = check_type(check, node->data.ref_type.target);
        if (!target) {
            /* the element type already failed */
        } else if (!span_position) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, node->span,
                 "SPAN-TYPE-POSITION",
                 "a span type is only the type of a function parameter");
        } else if (!span_parameter_element(check->context, target, 0)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, node->span,
                 "SPAN-PARAMETER-ELEMENT",
                 "a span parameter holds numbers, bool, byte, or products and "
                 "fixed Arrays of them");
        } else {
            result = compound(check, NL_TYPE_SPAN, target,
                              node->data.ref_type.access, false, node->span);
        }
    } else {
        fail(check, NL_CHECK_INTERNAL_ERROR, node->span, "P3-INTERNAL",
             "expected type syntax");
    }
    --check->depth;
    return result;
}

static bool scope_active(const NLSemanticContext *c, NLScopeId scope)
{
    size_t remaining = c->scope_count;
    while (scope != 0 && remaining-- != 0) {
        if (scope > c->scope_count || !c->scopes[scope - 1].active) {
            return false;
        }
        scope = c->scopes[scope - 1].parent;
    }
    return scope == 0;
}

static bool suspended(const NLSemanticContext *c, NLValueId value)
{
    const NLScopeId parent_scope = c->values[value - 1].reference.scope;
    for (size_t i = 0; i < c->scope_count; ++i) {
        const NLSemanticScopeView scope = c->scopes[i];
        if (scope.active &&
            (scope.parent_authority == value ||
             (scope.parent_authority == 0 && parent_scope != 0 &&
              scope.parent == parent_scope))) {
            return true;
        }
    }
    return false;
}

static bool reference_fact_live(Check *check, NLValueId value,
                                NLReferenceFacts fact, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticValueView v = c->values[value - 1];
    const NLSemanticTypeView type = c->types[v.type - 1].view;
    if (fact.provenance == NL_PROVENANCE_UNKNOWN || fact.place == 0 ||
        fact.place > c->place_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "P3-UNKNOWN-PROVENANCE",
             "safe operation needs proven pointer/ref provenance");
        return false;
    }
    if (fact.provenance != NL_PROVENANCE_VALID) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-INVALID-PROVENANCE",
             "pointer/ref provenance is invalid");
        return false;
    }
    const NLSemanticPlaceView p = c->places[fact.place - 1];
    if (type.kind == NL_TYPE_REF && p.parent_sum != 0 &&
        (fact.occurrence_dependency == 0 ||
         fact.occurrence_dependency !=
             c->places[p.parent_sum - 1].payload_occurrence)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P6-OCCURRENCE-DEPENDENCY",
             "conditional payload ref needs its current occurrence dependency");
        return false;
    }
    if (fact.occurrence_dependency != 0 &&
        (fact.occurrence_dependency > c->occurrence_count ||
         !c->occurrences[fact.occurrence_dependency - 1].live)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P6-DEAD-OCCURRENCE",
             "payload occurrence has ended");
        return false;
    }
    if (!nl_fixed_live(c, fact.place) || p.incarnation != fact.incarnation ||
        (p.placement.region != 0 &&
         !c->regions[p.placement.region - 1].view.live)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-STALE-POINTER",
             "pointer/ref does not refer to a current live incarnation");
        return false;
    }
    if (type.kind == NL_TYPE_SPAN
            ? !nl_fixed_array_type(c, p.type) ||
                  c->types[p.type - 1].view.target != type.target
            : p.type != type.target) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-REFERENT-TYPE",
             "referent type does not match pointer/ref target");
        return false;
    }
    if (type.kind == NL_TYPE_REF || type.kind == NL_TYPE_SPAN) {
        if (fact.scope == 0) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "P3-UNKNOWN-SCOPE", "ref scope evidence is unknown");
            return false;
        }
        if (!scope_active(c, fact.scope)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-DEAD-SCOPE",
                 "ref scope has ended");
            return false;
        }
        if (type.is_exclusive && suspended(c, value)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-SUSPENDED-AUTHORITY",
                 "exclusive parent has a live conflicting child reborrow");
            return false;
        }
        if (!fact.readable ||
            (type.access == NL_ACCESS_WRITE && !fact.writable)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-ACCESS",
                 "reference access evidence does not permit requested mode");
            return false;
        }
    }
    return true;
}

static bool imprecise(Check *check)
{
    check->status = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    check->diagnostic.diagnostic.category = "precision";
    return false;
}

/* One of several candidates can belong to a path that does not reach this
 * operation. Its violation is no proof that the program is wrong. */
static void candidate_failure(Check *check, NLSemanticValueView value)
{
    if (value.reference_count && check->status == NL_CHECK_SEMANTIC_ERROR)
        (void)imprecise(check);
}

static bool reference_live(Check *check, NLValueId value, NLSourceSpan span)
{
    const NLSemanticValueView v = check->context->values[value - 1];
    for (size_t i = 0; i < nl_sem_ref_count(v); ++i)
        if (!reference_fact_live(check, value, nl_sem_ref_fact(v, i), span)) {
            /* A ref must not outlive the scope of any candidate. */
            if (check->context->types[v.type - 1].view.kind == NL_TYPE_PTR)
                candidate_failure(check, v);
            return false;
        }
    return true;
}

static NLDomainId live_link_origin(const NLSemanticContext *, NLTypeId,
                                   NLReferenceFacts, NLBackingRange *);

static NLDomainId link_read_origin(const NLSemanticContext *c,
                                   NLReferenceFacts ref)
{
    const NLSemanticPlaceView child = c->places[ref.place - 1];
    if (child.parent_aggregate) {
        const NLSemanticPlaceView root = c->places[child.parent_aggregate - 1];
        if (!nl_ordinary_copy_product_type(c, root.type) ||
            root.incarnation != child.parent_incarnation ||
            child.parent_field_index >= root.fixed_field_count ||
            root.fixed_fields[child.parent_field_index] != ref.place)
            return 0;
        ref.place = child.parent_aggregate;
        ref.incarnation = child.parent_incarnation;
    }
    ref.scope = 0;
    NLBackingRange range;
    return live_link_origin(c, c->places[ref.place - 1].type, ref, &range);
}

static bool concrete_ref(Check *check, NLValueId value, NLSourceSpan span)
{
    if (check->context->values[value - 1].reference_count != 0) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "P7-SINGULAR-REF-PRECISION",
             "operation requires a concrete referent; joined ref facts are "
             "retained");
        return false;
    }
    return true;
}

typedef enum {
    PLACE_ACCESS,
    PLACE_EXCLUSIVE,
    PLACE_CHANGE,
    PLACE_END
} PlaceUse;

/* Ordinary observation leaves the current occurrence intact. Change and
 * End checks also protect the dependent capabilities of its descendants. */
static bool conflicts(Check *check, NLPlaceId place, PlaceUse use,
                      NLValueId except, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    const bool exclusive = use == PLACE_EXCLUSIVE, ending = use == PLACE_END;
    for (size_t i = 0; i < c->value_count; ++i) {
        /* Most values have ended. Their types need not be read. */
        if (i + 1 == except || c->values[i].carrier == NL_CARRIER_ENDED)
            continue;
        const NLSemanticTypeView t = c->types[c->values[i].type - 1].view;
        if (t.kind != NL_TYPE_REF && t.kind != NL_TYPE_SPAN)
            continue;
        const NLSemanticValueView v = c->values[i];
        for (size_t alternative = 0; alternative < nl_sem_ref_count(v);
             ++alternative) {
            const NLReferenceFacts fact = nl_sem_ref_fact(v, alternative);
            if (fact.scope != 0 && !scope_active(c, fact.scope)) {
                continue;
            }
            if (t.is_exclusive && suspended(c, i + 1)) {
                continue;
            }
            if (use != PLACE_ACCESS && fact.occurrence_dependency != 0) {
                NLSemanticOccurrenceView occurrence;
                if (!nl_semantic_occurrence_view(c, fact.occurrence_dependency,
                                                 &occurrence)) {
                    (void)host(check, NL_CHECK_INTERNAL_ERROR, span);
                    return true;
                }
                if (occurrence.live &&
                    nl_fixed_contains(c, place, occurrence.root)) {
                    fail(check, NL_CHECK_SEMANTIC_ERROR, span,
                         "P6-OCCURRENCE-CONFLICT",
                         "operation conflicts with a live payload ref "
                         "dependency");
                    return true;
                }
            }
            if (fact.place == 0 || fact.scope == 0) {
                if (exclusive || ending || t.is_exclusive) {
                    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                         "P3-UNKNOWN-ALIAS",
                         "unknown live ref facts cannot prove "
                         "acquisition/transition safety");
                    return true;
                }
            } else if (nl_fixed_overlap(c, fact.place, place) &&
                       (exclusive || ending || t.is_exclusive)) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-REF-CONFLICT",
                     "operation conflicts with a live reference capability");
                return true;
            }
        }
    }
    return false;
}

static NLSymbolId available(Check *check, NLSourceSpan name)
{
    const NLSymbolId symbol = resolve_binding(check, name);
    if (symbol != 0 && check->context->bindings[symbol - 1].view.availability !=
                           NL_AVAILABLE) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P3-USE-AFTER-CONSUME",
             "use of consumed semantic binding");
        return 0;
    }
    return symbol;
}

static bool opaque_value(const NLUncheckedProof *p, NLValueId value)
{
    if (!p || !p->has_pointer || p->copy_count > NL_UNCHECKED_COPY_LIMIT)
        return false;
    if (p->pointer_result == value)
        return true;
    for (size_t i = 0; i < p->copy_count; ++i)
        if (p->copies[i].to == value)
            return true;
    return false;
}
static bool qualified_active(const Check *check)
{
    const NLUncheckedProof *p = nl_h_unchecked_data(check->artifact);
    return p && p->has_pointer && p->has_read && p->read.assumed_conditions &&
           p->read.scope && scope_active(check->context, p->read.scope) &&
           p->read.reference_value &&
           p->read.reference_value <= check->context->value_count &&
           check->context->values[p->read.reference_value - 1].carrier !=
               NL_CARRIER_ENDED;
}

static NLPlaceId array_child_root(const NLSemanticContext *, NLPlaceId);
static bool set_match_sum(Check *, NLPlaceId, NLValueId, NLSourceSpan);
static NLPlaceId ordinary_sum_loan_root(const Check *, NLReferenceFacts,
                                        NLAccessSyntax);

static NLCheckedNodeId binding_use(Check *check, NLSymbolId symbol,
                                   NLSourceSpan span, NLSourceSpan name)
{
    NLSemanticContext *const c = check->context;
    if (symbol == 0) {
        return 0;
    }
    if (c->bindings[symbol - 1].view.availability != NL_AVAILABLE) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-USE-AFTER-CONSUME",
             "use of consumed semantic binding");
        return 0;
    }
    const NLSemanticBindingView binding = c->bindings[symbol - 1].view;
    const NLSemanticTypeView type = c->types[binding.type - 1].view;
    const NLUncheckedProof *qualified = nl_h_unchecked_data(check->artifact);
    if (type.kind == NL_TYPE_REF && qualified && qualified->has_pointer &&
        qualified->has_read && qualified->read.assumed_conditions &&
        qualified->read.reference_value == binding.value) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "UNCHECKED-REF-USE",
             "qualified read-ref is confined to its selected scoped read");
        return 0;
    }
    if ((type.kind == NL_TYPE_REF || type.kind == NL_TYPE_SPAN) &&
        !reference_live(check, binding.value, span)) {
        return 0;
    }
    NLValueId value = binding.value;
    if (type.is_copy) {
        if ((nl_fixed_type(c, binding.type) ||
             nl_nominal_instance(c, binding.type)) &&
            conflicts(check, binding.place, PLACE_ACCESS, 0, span))
            return 0;
        if (!host(check, nl_sem_copy_value(c, binding.value, &value), span)) {
            return 0;
        }
    } else {
        const NLCheckStatus ending =
            nl_fixed_end_dependencies(c, binding.place, SIZE_MAX);
        if (ending != NL_CHECK_OK) {
            fail(check, ending, span, "FIELD-END-DEPENDENCY",
                 "surviving value depends on the ending root");
            return 0;
        }
        if (conflicts(check, binding.place, PLACE_END, 0, span)) {
            return 0;
        }
        nl_sum_detach(c, binding.place);
        nl_fixed_detach(c, binding.place);
        c->bindings[symbol - 1].view.availability = NL_CONSUMED;
        c->places[binding.place - 1].live = false;
        c->places[binding.place - 1].current_value = 0;
        c->places[binding.place - 1].current_fact = 0;
        c->places[binding.place - 1].governing_domain = 0;
        c->values[value - 1].carrier = NL_CARRIER_LOOSE;
        c->values[value - 1].owner_place = 0;
    }
    const NLSemanticValueView original = c->values[binding.value - 1];
    const bool array_point_copy =
        type.kind == NL_TYPE_REF && !type.is_exclusive &&
        original.reference_count &&
        array_child_root(c, original.references[0].place);
    const bool joined_link_copy =
        original.reference_count && nl_root_pointer_type(c, binding.type);
    const NLCheckedNodeId id = add(
        check,
        (NLCheckedNodeView){
            .kind = NL_CHECKED_IDENTIFIER,
            .span = span,
            .name = name,
            .type = binding.type,
            .symbol = symbol,
            .copied_from =
                type.is_copy &&
                        (type.kind == NL_TYPE_BOOL ||
                         type.kind == NL_TYPE_BYTE ||
                         type.kind == NL_TYPE_ARRAY ||
                         type.kind == NL_TYPE_SPAN || array_point_copy ||
                         joined_link_copy || nl_integer_kind(type.kind) ||
                         nl_ordinary_copy_sum_type(c, binding.type) ||
                         nl_ordinary_copy_product_type(c, binding.type))
                    ? binding.value
                    : 0,
            .value_use = type.is_copy ? NL_VALUE_COPIED : NL_VALUE_CONSUMED,
            .result_count = 1,
            .results = {{binding.type, value}},
            .has_reference_result = type.kind == NL_TYPE_PTR &&
                                    c->values[value - 1].reference_count == 0 &&
                                    c->values[value - 1].reference.provenance ==
                                        NL_PROVENANCE_VALID,
            .reference_result = c->values[value - 1].reference});
    NLUncheckedProof *p = nl_h_unchecked_build(check->artifact);
    if (id && type.kind == NL_TYPE_PTR && opaque_value(p, binding.value)) {
        if (p->copy_count == NL_UNCHECKED_COPY_LIMIT) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "UNCHECKED-COPY-PRECISION", "finite Copy lineage exhausted");
            return 0;
        }
        p->copies[p->copy_count++] =
            (NLUncheckedCopy){binding.value, value, id, symbol};
    }
    return id;
}

static NLCheckedNodeId identifier(Check *check, const NLSyntaxView *syntax)
{
    return binding_use(check, available(check, syntax->data.name), syntax->span,
                       syntax->data.name);
}

static bool ref_compatible(NLSemanticTypeView actual,
                           NLSemanticTypeView expected)
{
    return (actual.kind == NL_TYPE_REF || actual.kind == NL_TYPE_SPAN) &&
           actual.kind == expected.kind && actual.target == expected.target &&
           actual.is_exclusive == expected.is_exclusive &&
           (actual.access == expected.access ||
            (!actual.is_exclusive && actual.access == NL_ACCESS_WRITE &&
             expected.access == NL_ACCESS_READ));
}

static bool span_type(const NLSemanticContext *c, NLTypeId type)
{
    return c->types[type - 1].view.kind == NL_TYPE_SPAN;
}

static bool ordinary_product_ref(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView ref;
    return nl_semantic_type_view(c, type, &ref) && ref.kind == NL_TYPE_REF &&
           !ref.is_exclusive && nl_ordinary_copy_product_type(c, ref.target);
}

static bool copy_call_aggregate_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_copy_product_type(c, type) ||
           nl_fixed_array_type(c, type) || nl_ordinary_copy_sum_type(c, type);
}

static bool ordinary_aggregate_ref(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView ref;
    return nl_semantic_type_view(c, type, &ref) && ref.kind == NL_TYPE_REF &&
           !ref.is_exclusive && copy_call_aggregate_type(c, ref.target);
}

static bool ordinary_scalar_ref(const NLSemanticContext *c, NLTypeId type)
{
    NLSemanticTypeView ref;
    return nl_semantic_type_view(c, type, &ref) && ref.kind == NL_TYPE_REF &&
           !ref.is_exclusive && nl_ordinary_scalar_loan_type(c, ref.target);
}

static bool ordinary_domain_read_ref(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeView ref = c->types[type - 1].view;
    return ref.kind == NL_TYPE_REF && !ref.is_exclusive &&
           ref.access == NL_ACCESS_READ &&
           ref.target == nl_semantic_domain_type(c);
}

/* A pointer to any Copy object that a grant can hold. What the object is made
 * of does not matter to the Domain that keeps it alive. */
static bool ordinary_root_pointer(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeView pointer = c->types[type - 1].view;
    return pointer.kind == NL_TYPE_PTR &&
           nl_ordinary_copy_member_type(c, pointer.target);
}

static bool ordinary_product_pointer(const NLSemanticContext *c, NLTypeId type)
{
    return nl_link_pointer_type(c, type) &&
           nl_ordinary_copy_product_type(c, c->types[type - 1].view.target);
}

static bool has_domain_ref_parameter(const NLSemanticContext *c,
                                     const NLFunctionEntry *function)
{
    for (size_t i = 0; i < function->count; ++i)
        if (ordinary_domain_read_ref(c, function->parameters[i]))
            return true;
    return false;
}

static bool ordinary_resource_owner(const NLSemanticContext *c, NLTypeId type)
{
    return type == nl_semantic_domain_type(c) ||
           type == nl_semantic_core_type(c, NL_TYPE_ALLOCATION) ||
           nl_owner_product_type(c, type);
}

/* A scalar pointer without a Domain in the signature can also name a lexical
 * object. Its definition keeps one symbolic target of its own. */
static bool relative_root_pointer(const NLSemanticContext *c,
                                  const NLFunctionEntry *function,
                                  NLTypeId type)
{
    return ordinary_product_pointer(c, type) ||
           (ordinary_root_pointer(c, type) &&
            has_domain_ref_parameter(c, function));
}

static bool ordinary_resource_body(const NLSemanticContext *c,
                                   const NLFunctionEntry *function)
{
    /* A dedicated receiver keeps its own issuance and executable evidence
     * even when it has owner formals. */
    if (!function->body || function->owner_receiver)
        return false;
    if (ordinary_resource_owner(c, function->result))
        return true;
    for (size_t i = 0; i < function->count; ++i)
        if (ordinary_resource_owner(c, function->parameters[i]))
            return true;
    return false;
}

static bool symbolic_owner_pointer(const Check *check,
                                   const NLSemanticValueView *pointer)
{
    return check->definition && pointer->reference.place &&
           pointer->reference.place <= check->symbolic_owner_places &&
           nl_ordinary_copy_member_type(
               check->context,
               check->context->types[pointer->type - 1].view.target);
}

/* The first use of a symbolic root shows which Domain formal governs it. Its
 * fields live and end with the root. */
static void govern_symbolic_root(NLSemanticContext *c, NLPlaceId place,
                                 NLDomainId domain)
{
    c->places[place - 1].governing_domain = domain;
    for (size_t i = 0; i < c->places[place - 1].fixed_field_count; ++i)
        govern_symbolic_root(c, c->places[place - 1].fixed_fields[i], domain);
}

static bool unplaced_independent_root(NLSemanticPlaceView place)
{
    return place.independent_root && !place.parent_sum &&
           !place.parent_aggregate && !place.governing_domain &&
           !place.placement.region;
}

static bool symbolic_domain_root(const Check *check, NLSemanticPlaceView place)
{
    return place.governing_domain &&
           place.governing_domain <= check->symbolic_domains &&
           place.independent_root && !place.parent_sum &&
           !place.parent_aggregate && !place.placement.region;
}

static bool lexical_scalar_root(const NLSemanticContext *c,
                                NLSemanticPlaceView place)
{
    return place.implicit_local && unplaced_independent_root(place) &&
           nl_ordinary_scalar_loan_type(c, place.type);
}

static bool ordinary_product_ref_field(Check *check, const NLSyntaxView *field)
{
    if (!field || field->kind != NL_SYNTAX_FIELD_DESIGNATOR)
        return false;
    const NLSymbolId base =
        lexical_binding(check, field->data.field_designator.base);
    const NLSemanticContext *c = check->context;
    return base && ordinary_product_ref(c, c->bindings[base - 1].view.type);
}

static NLCheckedNodeId expression(Check *, const NLSyntaxNode *);
static NLCheckedNodeId expression_for_parameter(Check *, const NLSyntaxNode *,
                                                NLTypeId);

static NLCheckedNodeId binding_argument(Check *check, NLSymbolId symbol,
                                        NLTypeId expected, NLSourceSpan span,
                                        NLSourceSpan name)
{
    NLSemanticContext *const c = check->context;
    if (c->bindings[symbol - 1].view.availability != NL_AVAILABLE) {
        return binding_use(check, symbol, span, name);
    }
    if (expected != 0) {
        const NLSemanticBindingView binding = c->bindings[symbol - 1].view;
        const NLSemanticTypeView actual = c->types[binding.type - 1].view;
        const NLSemanticTypeView wanted = c->types[expected - 1].view;
        if (actual.kind == NL_TYPE_REF && actual.is_exclusive &&
            wanted.kind == NL_TYPE_REF && actual.target == wanted.target &&
            actual.access == NL_ACCESS_WRITE &&
            wanted.access == NL_ACCESS_READ) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                 "P3-EXCLUSIVE-MODE-UNSUPPORTED",
                 "exclusive mode-changing argument compatibility is not "
                 "established by the call-local reborrow rule alone");
            return 0;
        }
        /* Section 12.1 requires an exclusive selected parameter. Reject
         * ordinary adaptation before creating a child or consuming authority;
         * independently constructed ordinary children use the ordinary path. */
        if (actual.kind == NL_TYPE_REF && actual.is_exclusive &&
            wanted.kind == NL_TYPE_REF && !wanted.is_exclusive) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-TYPE-MISMATCH",
                 "exclusive actual cannot automatically fit an ordinary ref "
                 "parameter");
            return 0;
        }
        if (actual.kind == NL_TYPE_REF && actual.is_exclusive &&
            ref_compatible(actual, wanted)) {
            if (!reference_live(check, binding.value, span)) {
                return 0;
            }
            if (!concrete_ref(check, binding.value, span))
                return 0;
            if (conflicts(check, c->values[binding.value - 1].reference.place,
                          PLACE_EXCLUSIVE, binding.value, span)) {
                return 0;
            }
            NLScopeId child_scope;
            if (!host(check,
                      nl_sem_new_scope(
                          c, c->values[binding.value - 1].reference.scope, true,
                          &child_scope),
                      span)) {
                return 0;
            }
            c->scopes[child_scope - 1].parent_authority = binding.value;
            NLSemanticValueView child = c->values[binding.value - 1];
            child.type = expected;
            child.reference.scope = child_scope;
            NLValueId value;
            if (!host(check, nl_sem_new_value(c, child, &value), span)) {
                return 0;
            }
            return add(check,
                       (NLCheckedNodeView){.kind = NL_CHECKED_IDENTIFIER,
                                           .span = span,
                                           .name = name,
                                           .type = expected,
                                           .symbol = symbol,
                                           .value_use = NL_VALUE_REBORROWED,
                                           .parameter_type = expected,
                                           .reborrow_scope = child_scope,
                                           .result_count = 1,
                                           .results = {{expected, value}}});
        }
    }
    return binding_use(check, symbol, span, name);
}

static bool retain_integer_proof(Check *, NLCheckedNodeId);

static bool fold_bounds(Check *, NLValueId, bool *, const NLSemanticContext *,
                        NLValueId, NLSourceSpan);

static NLCheckedNodeId parameter_match(Check *check, NLCheckedNodeId id,
                                       NLTypeId expected)
{
    NLSemanticContext *const c = check->context;
    if (id == 0 || expected == 0) {
        return id;
    }
    NLCheckedNodeView *const checked = view(check, id);
    checked->parameter_type = expected;
    if (checked->result_count == 0 && expected == 1 && checked->type == 1) {
        return id;
    }
    if (checked->result_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, view(check, id)->span,
             "P3-ARGUMENT-RESULTS",
             "argument needs one result; multi-result receiving is outside P3");
        return 0;
    }
    if (checked->type == expected) {
        return id;
    }
    const NLSemanticTypeView actual = c->types[checked->type - 1].view;
    const NLSemanticTypeView wanted = c->types[expected - 1].view;
    if (!actual.is_exclusive && !wanted.is_exclusive &&
        ref_compatible(actual, wanted)) {
        checked->contextually_weakened = true;
        return id;
    }
    fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, id)->span,
         "P3-TYPE-MISMATCH",
         "argument semantic type does not match selected parameter");
    return 0;
}

static NLCheckedNodeId argument(Check *check, const NLSyntaxNode *syntax,
                                NLTypeId expected)
{
    const NLSyntaxView *const node = nl_syntax_node_view(syntax);
    NLCheckedNodeId id;
    if (node->kind == NL_SYNTAX_EXPR_NAME &&
        !equal_name(check, node->data.name, "unit")) {
        const NLSymbolId symbol = available(check, node->data.name);
        if (symbol == 0) {
            return 0;
        }
        id = binding_argument(check, symbol, expected, node->span,
                              node->data.name);
        if (id && !retain_integer_proof(check, id))
            return 0;
    } else {
        check->span_option = true;
        id = expression_for_parameter(check, syntax, expected);
    }
    if (check->terminated)
        return id;
    return parameter_match(check, id, expected);
}

static bool ref_field_selection(Check *, const NLSyntaxView *, bool,
                                NLCheckedField *, NLValueId *);
static bool product_label(Check *, const NLSyntaxView *, NLTypeId, size_t *);
static bool one_of_elements(const NLSemanticContext *, NLValueId);
static NLTypeId write_parameter(Check *check, const NLSyntaxNode *syntax)
{
    const NLSyntaxView *const node = nl_syntax_node_view(syntax);
    if (node->kind == NL_SYNTAX_FIELD_DESIGNATOR &&
        (check->allocated_slice || ordinary_product_ref_field(check, node))) {
        const NLSymbolId base =
            available(check, node->data.field_designator.base);
        if (!base)
            return 0;
        const NLSemanticBindingView named =
            check->context->bindings[base - 1].view;
        if (one_of_elements(check->context, named.value)) {
            const NLTypeId product =
                check->context->types[named.type - 1].view.target;
            size_t index;
            return product_label(check, node, product, &index)
                       ? compound(check, NL_TYPE_REF,
                                  check->context->types[product - 1]
                                      .field_types[index],
                                  NL_ACCESS_WRITE, false, node->span)
                       : 0;
        }
        NLCheckedField field;
        NLValueId parent;
        if (!ref_field_selection(check, node, false, &field, &parent))
            return 0;
        return compound(check, NL_TYPE_REF, field.type, NL_ACCESS_WRITE, false,
                        node->span);
    }
    if (node->kind != NL_SYNTAX_EXPR_NAME ||
        equal_name(check, node->data.name, "unit")) {
        return 0;
    }
    const NLSymbolId symbol = available(check, node->data.name);
    if (symbol == 0) {
        return 0;
    }
    const NLSemanticTypeView type =
        check->context
            ->types[check->context->bindings[symbol - 1].view.type - 1]
            .view;
    if (type.kind != NL_TYPE_REF) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, node->span,
             "P3-WRITE-REF-REQUIRED", "destination needs ref<write,T>");
        return 0;
    }
    return compound(check, NL_TYPE_REF, type.target, NL_ACCESS_WRITE, false,
                    node->span);
}

static NLValueId one_result(Check *check, NLCheckedNodeId id)
{
    const NLCheckedNodeView node = *view(check, id);
    if (node.result_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, node.span,
             "P3-SINGLE-RESULT-REQUIRED",
             "this operand requires one semantic value");
        return 0;
    }
    return node.results[0].value;
}

static NLValueId new_value(Check *check, NLSemanticValueView value,
                           NLSourceSpan span)
{
    NLValueId id = 0;
    /* A heap array of unknown origin has one unknown length for as long as it
     * exists. */
    if (nl_heap_array_type(check->context, value.type) && !value.length_value) {
        const NLTypeId usize =
            nl_semantic_core_type(check->context, NL_TYPE_USIZE);
        if (!host(check,
                  nl_sem_new_value(check->context,
                                   (NLSemanticValueView){.type = usize},
                                   &value.length_value),
                  span))
            return 0;
        nl_sem_end_value(check->context, value.length_value);
    }
    (void)host(check, nl_sem_new_value(check->context, value, &id), span);
    return id;
}

/* The unique unit needs a package at a storage boundary even when the
 * expression itself produced no result. Never materialize a terminating edge.
 */
static NLValueId storage_operand(Check *check, NLCheckedNodeId id,
                                 NLTypeId target)
{
    const NLCheckedNodeView *n = view(check, id);
    if (target == nl_semantic_unit_type(check->context) && n->type == target &&
        !n->terminates && !n->result_count)
        return new_value(check, (NLSemanticValueView){.type = target}, n->span);
    return one_result(check, id);
}

/* True for the expression that stands for the calls from C. Nothing follows its
 * call, so nothing may change the world that the call has sealed. */
static bool called_from_c(const Check *check)
{
    return check->context->external_arguments &&
           check->artifact == check->origin_root;
}

static void end_temporary(Check *check, NLValueId value)
{
    nl_sem_end_value(check->context, value);
}

static NLDomainId domain_reference(Check *check, NLValueId value,
                                   bool exclusive, bool payload_read,
                                   NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticValueView v = c->values[value - 1];
    const NLSemanticTypeView t = c->types[v.type - 1].view;
    if (t.kind != NL_TYPE_REF || t.target != 2 || t.is_exclusive != exclusive ||
        (t.access != NL_ACCESS_READ &&
         (exclusive || t.access != NL_ACCESS_WRITE))) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-DOMAIN-REF-REQUIRED",
             "operand needs compatible domain reference authority");
        return 0;
    }
    if (!reference_live(check, value, span)) {
        return 0;
    }
    if (!concrete_ref(check, value, span))
        return 0;
    if (v.reference.occurrence_dependency && !payload_read) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "ALLOCATED-REF-DEPENDENCY-PRECISION",
             "a borrowed Domain payload needs a scoped read use");
        return 0;
    }
    const NLValueId package = c->places[v.reference.place - 1].current_value;
    const NLDomainId domain = c->values[package - 1].domain;
    if (domain == 0 || domain > c->domain_count ||
        !c->domains[domain - 1].live) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-DEAD-DOMAIN",
             "domain reference does not refer to live domain identity");
        return 0;
    }
    return domain;
}

static bool ordinary_copy_child_replace(Check *check, NLCheckedNodeId operand,
                                        NLReferenceFacts reference,
                                        NLSemanticPlaceView child)
{
    const NLSemanticContext *c = check->context;
    const NLPlaceId owner = child.parent_aggregate;
    const NLCheckedNodeView *actual = view(check, operand);
    if (!check->in_function_body || !check->in_source_loan ||
        check->allocated_slice || !owner || !reference.scope ||
        actual->kind != NL_CHECKED_IDENTIFIER ||
        !nl_ordinary_copy_product_type(c, child.type))
        return false;
    const NLSemanticPlaceView parent = c->places[owner - 1];
    if (!parent.implicit_local || !parent.independent_root ||
        !nl_ordinary_copy_product_type(c, parent.type))
        return false;
    for (NLCheckedNodeId id = 1; id < operand; ++id) {
        const NLCheckedNodeView *header = view(check, id);
        if (header->kind != NL_CHECKED_LOAN_HEADER ||
            header->loan.scope != reference.scope)
            continue;
        return header->loan.implicit_local && !header->loan.from_ptr &&
               !header->loan.is_exclusive &&
               header->loan.access == NL_ACCESS_WRITE &&
               header->loan.ref_symbol == actual->symbol &&
               header->loan.place == reference.place &&
               header->loan.incarnation == reference.incarnation &&
               header->field.present && header->field.parent == owner &&
               header->field.child == reference.place &&
               header->field.index == child.parent_field_index &&
               header->field.parent_incarnation == parent.incarnation &&
               header->field.child_incarnation == child.incarnation &&
               header->field.type == child.type;
    }
    return false;
}

static bool scalar_root_type(Check *check, NLTypeId type, NLSourceSpan span)
{
    const NLSemanticTypeKind kind = check->context->types[type - 1].view.kind;
    if (check->allocated_slice && nl_recursive_local_type(check->context, type))
        return true;
    if (check->context->types[type - 1].view.field_count != 0 ||
        ((kind != NL_TYPE_NOMINAL || type == 2) && kind != NL_TYPE_STORAGE &&
         kind != NL_TYPE_ALLOCATION && kind != NL_TYPE_BOOL &&
         kind != NL_TYPE_BYTE && !nl_integer_kind(kind) &&
         kind != NL_TYPE_ADDR && kind != NL_TYPE_SUM)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
             "P3-ROOT-PAYLOAD-UNSUPPORTED",
             "root transitions support flat payloads; nested ref/slot/domain "
             "payloads require additional checking");
        return false;
    }
    return true;
}

static bool allocated_copy_root(const Check *check, NLSemanticPlaceView place)
{
    /* The scope of the ref is checked where the ref is used. A helper that
     * received the ref owes the same proof as the code around the loan. */
    return place.independent_root && !place.parent_aggregate &&
           !place.parent_sum && place.placement.region &&
           place.governing_domain &&
           nl_allocated_copy_type(check->context, place.type);
}

static bool ordinary_product_place(const NLSemanticContext *c,
                                   NLSemanticPlaceView place)
{
    if (place.independent_root)
        return nl_ordinary_copy_product_type(c, place.type);
    const NLPlaceId parent = place.parent_aggregate;
    return parent && parent <= c->place_count &&
           nl_ordinary_copy_product_type(c, c->places[parent - 1].type) &&
           nl_ordinary_copy_member_type(c, place.type);
}

static bool write_ref(Check *check, NLValueId value, NLSourceSpan span)
{
    const NLSemanticTypeView t =
        check->context->types[check->context->values[value - 1].type - 1].view;
    if (t.kind != NL_TYPE_REF || t.access != NL_ACCESS_WRITE ||
        t.is_exclusive) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-WRITE-REF-REQUIRED",
             "destination needs ordinary ref<write,T> or its checked reborrow");
        return false;
    }
    if (!reference_live(check, value, span)) {
        return false;
    }
    if (!concrete_ref(check, value, span))
        return false;
    return !conflicts(check, check->context->values[value - 1].reference.place,
                      PLACE_CHANGE, value, span);
}

/* Bindings designate places. Change(place) updates their current package;
 * historical package IDs must not be reused by a later identifier move. */
static NLPlaceId outermost_place(const NLSemanticContext *c, NLPlaceId place)
{
    while (c->places[place - 1].parent_aggregate)
        place = c->places[place - 1].parent_aggregate;
    return place;
}

static void refresh_bindings(Check *check, NLPlaceId place)
{
    NLSemanticContext *const c = check->context;
    /* A change inside a place also changes every package around it. */
    place = outermost_place(c, place);
    for (size_t i = 0; i < c->binding_count; ++i) {
        if (c->bindings[i].view.place == place &&
            c->bindings[i].view.availability == NL_AVAILABLE) {
            c->bindings[i].view.value = c->places[place - 1].current_value;
        }
    }
}

static void refresh_sum_bindings(Check *check, NLPlaceId place)
{
    for (; place; place = check->context->places[place - 1].parent_sum)
        refresh_bindings(check, place);
}

/* Follow the package that owns a value to the place holding it. */
static bool value_within(const NLSemanticContext *c, NLValueId value,
                         NLPlaceId root)
{
    for (size_t depth = 0; value && depth <= NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLSemanticValueView v = c->values[value - 1];
        if (v.carrier == NL_CARRIER_ENDED)
            return false;
        if (v.owner_place)
            return nl_fixed_contains(c, root, v.owner_place);
        value = v.sum_owner ? v.sum_owner : v.aggregate_owner;
    }
    return false;
}

/* Leave one borrowed arm. If the arm did not write its sum, the selected
 * variant was only a hypothesis: reinstate the exact package and occurrence
 * of the entry world. A real Change keeps the arm's current package. */
static bool leave_borrowed_arm(Check *check, const BorrowedArm *arm)
{
    NLSemanticContext *c = check->context;
    const NLSemanticContext *entry = arm->entry;
    if (arm->scope)
        c->scopes[arm->scope - 1].active = false;
    if (c->places[arm->root - 1].current_fact != arm->fact)
        return true;
    if (entry->places[arm->root - 1].current_fact == arm->fact)
        return false; /* the entry already had this exact variant */
    for (size_t i = 0; i < c->value_count; ++i)
        if (value_within(c, i + 1, arm->root))
            nl_sem_end_value(c, i + 1);
    for (size_t i = 0; i < entry->value_count; ++i)
        if (value_within(entry, i + 1, arm->root))
            c->values[i] = entry->values[i];
    for (size_t i = 0; i < c->occurrence_count; ++i)
        if (nl_fixed_contains(c, arm->root, c->occurrences[i].root)) {
            if (i < entry->occurrence_count)
                c->occurrences[i] = entry->occurrences[i];
            else
                c->occurrences[i].live = false;
        }
    for (size_t i = 0; i < c->place_count; ++i) {
        if (!nl_fixed_contains(c, arm->root, i + 1))
            continue;
        if (i < entry->place_count) {
            c->places[i] = entry->places[i];
        } else {
            c->places[i].live = false;
            c->places[i].current_value = 0;
            c->places[i].current_fact = 0;
            c->places[i].payload_occurrence = 0;
        }
    }
    refresh_sum_bindings(check, arm->root);
    /* The arm left its root as it was, and only this variant enters it. */
    NLSemanticValueView *const whole =
        &c->values[c->places[arm->root - 1].current_value - 1];
    if (!whole->variant) {
        whole->absent_variants = ~(UINT32_C(1) << (arm->variant - 1));
        whole->absent_variants &=
            (UINT32_C(1) << c->types[whole->type - 1].view.variant_count) - 1;
    }
    return false;
}

/* A terminating edge leaves every borrowed arm between it and its target. */
static void leave_borrowed_arms(Check *check, const BorrowedArm *target)
{
    for (const BorrowedArm *arm = check->borrowed_arm; arm && arm != target;
         arm = arm->outer) {
        (void)leave_borrowed_arm(check, arm);
        end_temporary(check, arm->input);
    }
}

/* The Array around an element, or around a field at any depth inside one. */
static NLPlaceId array_child_root(const NLSemanticContext *c, NLPlaceId child)
{
    for (size_t depth = 0;
         child && child <= c->place_count && depth <= NL_SEMANTIC_MAX_DEPTH;
         ++depth) {
        child = c->places[child - 1].parent_aggregate;
        if (child && child <= c->place_count &&
            nl_fixed_array_type(c, c->places[child - 1].type))
            return child;
    }
    return 0;
}

static NLValueId unknown_product_member(Check *, NLTypeId, NLSourceSpan,
                                        size_t);
static bool checked_expression_range(void *, const NLCheckedFragment *,
                                     const NLSemanticContext *,
                                     const NLCheckedNodeView *,
                                     const NLIntegerSpanBounds *,
                                     NLIntegerRange *);
static bool checked_linear_facts(void *, NLIntegerLinear *);
static NLIntegerPath checked_path(Check *check)
{
    check->proof_limited = false;
    return (NLIntegerPath){.refine = checked_expression_range,
                           .facts = checked_linear_facts,
                           .context = check,
                           .finds = true,
                           .limited = &check->proof_limited};
}

/* A Change of one element whose new value nobody knows. The caller first asks
 * about every element that the operation can write. */
static bool element_change_allowed(Check *check, NLPlaceId child, NLValueId ref,
                                   NLSourceSpan span)
{
    if (conflicts(check, child, PLACE_CHANGE, ref, span))
        return false;
    const NLCheckStatus status =
        nl_fixed_change_dependencies(check->context, child, 0);
    if (status == NL_CHECK_OK)
        return true;
    fail(check, status, span, "FIELD-VALUE-DEPENDENCY",
         "Change conflicts with a surviving current-value dependency");
    return false;
}

static bool forget_element(Check *check, NLPlaceId child, NLTypeId type,
                           NLSourceSpan span)
{
    const NLValueId unknown = unknown_product_member(check, type, span, 0);
    return unknown &&
           host(check, nl_fixed_change(check->context, child, unknown, true),
                span);
}

/* The range proof of the element that a ref names. What a parameter names was
 * proved where the caller issued the ref. */
static bool selected_point(Check *check, NLCheckedNodeId reference,
                           NLIntegerSpanPoint *point)
{
    const NLSemanticContext *const c = check->context;
    if (!nl_integer_span_point(check->artifact, c, reference, true,
                               checked_path(check), point))
        return false;
    if (!point->given || !check->caller || !check->body_function)
        return true;
    NLCheckedNodeId actual =
        view(check->caller, check->body_call)->first_argument;
    for (size_t i = 0; actual;
         ++i, actual = view(check->caller, actual)->next_argument)
        if (c->bindings[check->function_binding_floor + i].view.value ==
            point->given)
            return selected_point(check->caller, actual, point);
    return true;
}

/* The index can select one of several children. Check every possible child of
 * that point selection, observing all conflict and dependency rules. Its
 * abstract result and state describe a choice of one Change, so no child
 * keeps an old value fact. */
static bool retained_array_change(Check *check, NLCheckedNodeId call,
                                  NLCheckedNodeView operation,
                                  const NLCheckedNodeId *args, NLValueId ref,
                                  NLValueId incoming)
{
    NLSemanticContext *c = check->context;
    const NLSourceSpan span = view(check, args[0])->span;
    const NLSemanticValueView capability = c->values[ref - 1];
    const NLSemanticTypeView type = c->types[capability.type - 1].view;
    const NLPlaceId root = array_child_root(c, capability.references[0].place);
    if (!root || type.kind != NL_TYPE_REF || type.access != NL_ACCESS_WRITE ||
        type.is_exclusive ||
        !(nl_ordinary_copy_member_type(c, type.target) ||
          nl_fixed_array_type(c, type.target)) ||
        !nl_ordinary_copy_package(c, type.target, incoming, 0, 0))
        return write_ref(check, ref, span);
    NLIntegerSpanPoint point;
    if (!selected_point(check, args[0], &point))
        return host(check, NL_CHECK_OUT_OF_MEMORY, span);
    if (!point.bounded)
        return write_ref(check, ref, span);
    if (!reference_live(check, ref, span))
        return false;
    const NLReferenceFacts selected = capability.references[0];
    for (size_t i = 0; i < capability.reference_count; ++i) {
        const NLReferenceFacts target = capability.references[i];
        if (array_child_root(c, target.place) != root ||
            target.scope != selected.scope || !target.writable ||
            target.occurrence_dependency ||
            !nl_ordinary_copy_package(
                c, type.target, c->places[target.place - 1].current_value, 0,
                c->places[c->places[target.place - 1].parent_aggregate - 1]
                    .current_value))
            return write_ref(check, ref, span);
        if (!element_change_allowed(check, target.place, ref, span))
            return false;
    }
    for (size_t i = 0; i < capability.reference_count; ++i)
        if (!forget_element(check, capability.references[i].place, type.target,
                            span))
            return false;
    refresh_bindings(check, root);
    if (operation.kind == NL_CHECKED_REPLACE) {
        const NLValueId old =
            unknown_product_member(check, type.target, span, 0);
        if (!old)
            return false;
        operation.type = type.target;
        operation.result_count = 1;
        operation.results[0] = (NLCheckedResult){type.target, old};
    }
    *view(check, call) = operation;
    check->retained_array_skip |= point.skipped;
    return true;
}

static bool shared_payload(Check *, NLValueId, NLSourceSpan);

static bool primitive(Check *check, NLCheckedNodeId call,
                      const NLCheckedNodeId *args)
{
    NLSemanticContext *const c = check->context;
    NLCheckedNodeView operation = *view(check, call);
    const NLCheckedKind kind = operation.kind;
    const NLSourceSpan span = operation.span;
    operation.type = 1;
    if (kind == NL_CHECKED_DOMAIN_CREATE) {
        NLDomainId domain;
        NLValueId value;
        if (!host(check, nl_sem_new_domain(c, &domain, &value), span)) {
            return false;
        }
        operation.lifetime_domain = domain;
        operation.type = 2;
        operation.result_count = 1;
        operation.results[0] = (NLCheckedResult){2, value};
    } else if (kind == NL_CHECKED_REGISTERED_CALL) {
        const NLFunctionEntry function = c->functions[operation.function - 1];
        if (function.result != 1) {
            const NLValueId value = new_value(
                check, (NLSemanticValueView){.type = function.result}, span);
            if (value == 0) {
                return false;
            }
            operation.result_count = 1;
            operation.results[0] = (NLCheckedResult){function.result, value};
        }
        operation.type = function.result;
    } else if (kind == NL_CHECKED_DOMAIN_FINALIZE) {
        const NLValueId value = one_result(check, args[0]);
        if (value == 0) {
            return false;
        }
        const NLDomainId domain = c->values[value - 1].domain;
        if (domain == 0 || !c->domains[domain - 1].live) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-DEAD-DOMAIN", "cannot finalize a dead domain");
            return false;
        }
        for (size_t i = 0; i < c->place_count; ++i) {
            if (c->places[i].live && c->places[i].governing_domain == domain &&
                c->places[i].unreached)
                nl_raw_forget_root(c, i + 1);
            if (c->places[i].live && c->places[i].governing_domain == domain) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                     "P3-GOVERNED-ROOTS-LIVE",
                     "cannot finalize LifetimeDomain while governed live roots "
                     "remain");
                return false;
            }
        }
        c->domains[domain - 1].live = false;
    } else if (kind == NL_CHECKED_PTR_FROM_REF) {
        const NLValueId value = one_result(check, args[0]);
        if (value == 0) {
            return false;
        }
        const NLSemanticValueView ref = c->values[value - 1];
        const NLSemanticTypeView t = c->types[ref.type - 1].view;
        if (t.kind != NL_TYPE_REF) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-REF-REQUIRED", "ptr_from_ref requires a reference");
            return false;
        }
        if (t.is_exclusive) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
                 view(check, args[0])->span,
                 "P3-EXCLUSIVE-CONVERSION-UNSUPPORTED",
                 "exclusive ptr_from_ref input needs additional adjudicated "
                 "evidence");
            return false;
        }
        if (!reference_live(check, value, view(check, args[0])->span)) {
            return false;
        }
        if (!concrete_ref(check, value, view(check, args[0])->span))
            return false;
        if (nl_fixed_array_type(c, t.target) ||
            array_child_root(c, ref.reference.place) ||
            c->places[outermost_place(c, ref.reference.place) - 1].stand_in) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                 "SPAN-POINTER-DEFERRED",
                 "Array loan cannot produce a pointer");
            return false;
        }
        if (ref.dependencies != NL_DEPENDENCY_FREE) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "P3-DEPENDENCIES-UNSUPPORTED",
                 "ptr conversion does not preserve this value dependency "
                 "evidence");
            return false;
        }
        /* With such a pointer, an operation without `unchecked` could read or
         * end the root on the promise alone. */
        if (ref.reference.assumed) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "UNCHECKED-REF-USE",
                 "the promise behind this ref does not prove a pointer");
            return false;
        }
        const NLTypeId type =
            compound(check, NL_TYPE_PTR, t.target, NL_ACCESS_READ, false, span);
        if (type == 0) {
            return false;
        }
        NLSemanticValueView ptr = {.type = type,
                                   .dependencies = ref.dependencies,
                                   .reference = ref.reference};
        ptr.reference.scope = 0;
        ptr.reference.occurrence_dependency = 0;
        const NLValueId result = new_value(check, ptr, span);
        if (result == 0) {
            return false;
        }
        operation.type = type;
        operation.result_count = 1;
        operation.results[0] = (NLCheckedResult){type, result};
        operation.has_reference_result = true;
        operation.reference_result = ptr.reference;
    } else if (kind == NL_CHECKED_INITIALIZE) {
        const NLValueId slot = one_result(check, args[0]);
        const NLValueId incoming = storage_operand(
            check, args[1],
            check->copy_grant && slot
                ? c->types[c->values[slot - 1].type - 1].view.target
                : 0);
        const NLValueId stable = one_result(check, args[2]);
        if (slot == 0 || incoming == 0 || stable == 0) {
            return false;
        }
        const NLSemanticValueView slot_value = c->values[slot - 1];
        const NLSemanticTypeView slot_type = c->types[slot_value.type - 1].view;
        if (slot_type.kind != NL_TYPE_SLOT || slot_value.slot_place == 0) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-SLOT-REQUIRED",
                 "initialize requires a typed empty slot responsibility");
            return false;
        }
        if (!(check->allocated_slice && slot_value.occupancy.region &&
              nl_allocated_type(c, slot_type.target)) &&
            !scalar_root_type(check, slot_type.target,
                              view(check, args[0])->span)) {
            return false;
        }
        if (c->values[incoming - 1].type != slot_type.target) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[1])->span,
                 "P3-TYPE-MISMATCH",
                 "initialize value does not match slot target type");
            return false;
        }
        const NLDomainId domain = domain_reference(check, stable, false, false,
                                                   view(check, args[2])->span);
        if (domain == 0) {
            return false;
        }
        const NLPlaceId place = slot_value.slot_place;
        if (c->places[place - 1].live ||
            c->places[place - 1].type != slot_type.target) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-SLOT-NOT-EMPTY",
                 "slot destination is not definitely empty with matching type");
            return false;
        }
        bool readable = true, writable = true;
        if (slot_value.occupancy.region != 0) {
            const NLSemanticBackingView backing =
                c->regions[slot_value.occupancy.region - 1].view;
            if (!backing.ordinary_write) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                     "P4-INITIALIZE-BACKING-WRITE",
                     "typed initialize requires destination backing write "
                     "access");
                return false;
            }
            readable = backing.ordinary_read;
            writable = backing.ordinary_write;
        }
        if (!host(check, nl_sem_install(c, place, incoming, domain), span) ||
            !host(check, nl_raw_start_root(c, slot, place), span)) {
            return false;
        }
        const NLTypeId type = compound(check, NL_TYPE_PTR, slot_type.target,
                                       NL_ACCESS_READ, false, span);
        if (type == 0) {
            return false;
        }
        const NLValueId result = new_value(
            check,
            (NLSemanticValueView){
                .type = type,
                .reference = {.place = place,
                              .incarnation = c->places[place - 1].incarnation,
                              .provenance = NL_PROVENANCE_VALID,
                              .readable = readable,
                              .writable = writable}},
            span);
        if (result == 0) {
            return false;
        }
        operation.type = type;
        operation.result_count = 1;
        operation.results[0] = (NLCheckedResult){type, result};
        operation.has_reference_result = true;
        operation.reference_result = c->values[result - 1].reference;
        operation.lifetime_place = place;
        operation.lifetime_incarnation = c->places[place - 1].incarnation;
        operation.lifetime_domain = domain;
        operation.lifetime_range = c->places[place - 1].placement;
        operation.backing = operation.lifetime_range.region;
    } else if (kind == NL_CHECKED_TAKE || kind == NL_CHECKED_DESTROY) {
        const NLValueId ptr = one_result(check, args[0]);
        const NLValueId ending = one_result(check, args[1]);
        if (ptr == 0 || ending == 0) {
            return false;
        }
        const NLSemanticValueView token = c->values[ptr - 1];
        if (c->types[token.type - 1].view.kind != NL_TYPE_PTR) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-PTR-REQUIRED", "take/destroy requires ptr<T>");
            return false;
        }
        if (!reference_live(check, ptr, view(check, args[0])->span) ||
            !concrete_ref(check, ptr, view(check, args[0])->span)) {
            return false;
        }
        const NLPlaceId place = token.reference.place;
        if (c->places[place - 1].unreached) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "UNREACHED-ARM-END",
                 "an arm for the other variant ends the target of its link");
            return false;
        }
        if (kind == NL_CHECKED_DESTROY &&
            symbolic_owner_pointer(check, &token) &&
            !c->places[place - 1].placement.region) {
            const NLDomainId domain = domain_reference(
                check, ending, true, false, view(check, args[1])->span);
            if (!domain)
                return false;
            const NLDomainId prior = c->places[place - 1].governing_domain;
            if (domain > check->symbolic_domains ||
                (prior && prior != domain)) {
                fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                     "P8-RELATIVE-DOMAIN",
                     "ending requires a corresponding Domain formal");
                return false;
            }
            /* The symbolic root has an identity before it has a backing.
             * Model the full occupied range for this definition only. The
             * actual operation below always uses the caller's original root. */
            govern_symbolic_root(c, place, domain);
            if (!host(check, nl_raw_model_definition_root(c, place), span))
                return false;
        }
        const NLSemanticPlaceView old = c->places[place - 1];
        operation.lifetime_place = place;
        operation.lifetime_incarnation = old.incarnation;
        operation.lifetime_domain = old.governing_domain;
        operation.lifetime_range = old.placement;
        operation.backing = old.placement.region;
        if (kind == NL_CHECKED_TAKE &&
            (!token.reference.readable ||
             (old.placement.region != 0 &&
              !c->regions[old.placement.region - 1].view.ordinary_read))) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P4-TAKE-BACKING-READ",
                 "take requires source ordinary read access to materialize "
                 "the current value");
            return false;
        }
        if (!old.independent_root) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-NOT-LIFETIME-ROOT",
                 "target is not an independently lifetime-ending root");
            return false;
        }
        if (!(check->allocated_slice && old.placement.region &&
              nl_allocated_type(c, old.type)) &&
            !scalar_root_type(check, old.type, view(check, args[0])->span)) {
            return false;
        }
        const NLDomainId domain = domain_reference(check, ending, true, false,
                                                   view(check, args[1])->span);
        if (domain == 0) {
            return false;
        }
        if (domain != old.governing_domain) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[1])->span,
                 "P3-DOMAIN-MISMATCH",
                 "lifetime-ending authority refers to wrong LifetimeDomain");
            return false;
        }
        if (conflicts(check, place, PLACE_END, 0, view(check, args[0])->span)) {
            return false;
        }
        if (kind == NL_CHECKED_DESTROY &&
            !c->types[old.type - 1].view.is_discardable) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                 "P3-DISCARDABLE-REQUIRED", "destroy requires Discardable(T)");
            return false;
        }
        const NLCheckStatus end_status =
            nl_fixed_end_dependencies(c, place, SIZE_MAX);
        if (end_status != NL_CHECK_OK) {
            fail(check, end_status, span, "FIELD-END-DEPENDENCY",
                 "surviving value depends on ending root");
            return false;
        }
        nl_sum_detach(c, place);
        nl_fixed_detach(c, place);
        if (kind == NL_CHECKED_DESTROY)
            nl_sem_end_value(c, old.current_value);
        c->places[place - 1].live = false;
        c->places[place - 1].placement = (NLBackingRange){0};
        c->places[place - 1].current_value = 0;
        c->places[place - 1].current_fact = 0;
        c->places[place - 1].governing_domain = 0;
        c->values[old.current_value - 1].carrier =
            kind == NL_CHECKED_TAKE ? NL_CARRIER_LOOSE : NL_CARRIER_ENDED;
        c->values[old.current_value - 1].owner_place = 0;
        const NLTypeId slot_type = compound(check, NL_TYPE_SLOT, old.type,
                                            NL_ACCESS_READ, false, span);
        if (slot_type == 0) {
            return false;
        }
        const NLValueId slot = new_value(
            check,
            (NLSemanticValueView){.type = slot_type, .slot_place = place},
            span);
        if (slot == 0 ||
            !host(check, nl_raw_end_root(c, old.placement, slot), span)) {
            return false;
        }
        operation.type = kind == NL_CHECKED_TAKE ? old.type : slot_type;
        operation.result_count = kind == NL_CHECKED_TAKE ? 2 : 1;
        if (kind == NL_CHECKED_TAKE) {
            operation.results[0] =
                (NLCheckedResult){old.type, old.current_value};
            operation.results[1] = (NLCheckedResult){slot_type, slot};
        } else {
            operation.results[0] = (NLCheckedResult){slot_type, slot};
        }
    } else if (kind == NL_CHECKED_REPLACE || kind == NL_CHECKED_STORE ||
               kind == NL_CHECKED_SWAP) {
        const NLValueId first = one_result(check, args[0]);
        if (first && !shared_payload(check, first, view(check, args[0])->span))
            return false;
        if (first != 0 && kind != NL_CHECKED_SWAP &&
            c->types[c->values[first - 1].type - 1].view.kind == NL_TYPE_REF &&
            c->values[first - 1].reference_count == 0) {
            const NLPlaceId target = c->values[first - 1].reference.place;
            if (target != 0 && target <= c->place_count &&
                c->places[target - 1].parent_aggregate != 0 &&
                view(check, args[1])->type != c->places[target - 1].type) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[1])->span,
                     "P3-TYPE-MISMATCH",
                     "new value type differs from fixed field type");
                return false;
            }
        }
        const NLValueId second = storage_operand(
            check, args[1],
            check->copy_grant && first && kind != NL_CHECKED_SWAP
                ? c->types[c->values[first - 1].type - 1].view.target
                : 0);
        if (first && second && kind != NL_CHECKED_SWAP &&
            c->values[first - 1].reference_count)
            return retained_array_change(check, call, operation, args, first,
                                         second);
        if (first == 0 || second == 0 ||
            !write_ref(check, first, view(check, args[0])->span)) {
            return false;
        }
        const NLPlaceId place = c->values[first - 1].reference.place;
        const NLSemanticPlaceView old = c->places[place - 1];
        /* A complete Copy product can be the actual child of an ordinary
         * lexical field loan. It remains a child Change, never a root or an
         * authority-bearing aggregate operation. */
        const bool copy_child =
            (kind == NL_CHECKED_REPLACE &&
             ordinary_copy_child_replace(
                 check, args[0], c->values[first - 1].reference, old)) ||
            (kind != NL_CHECKED_SWAP && array_child_root(c, place) &&
             (nl_ordinary_copy_product_type(c, old.type) ||
              nl_fixed_array_type(c, old.type)));
        const bool ordinary_payload =
            kind != NL_CHECKED_SWAP && old.parent_sum &&
            nl_ordinary_copy_product_type(c, old.type) &&
            ordinary_sum_loan_root(check, c->values[first - 1].reference,
                                   NL_ACCESS_WRITE);
        const bool allocated_copy = allocated_copy_root(check, old);
        const bool ordinary_product = ordinary_product_place(c, old);
        if (!copy_child && !ordinary_payload && !allocated_copy &&
            !ordinary_product &&
            !scalar_root_type(check, old.type, view(check, args[0])->span)) {
            return false;
        }
        if (kind == NL_CHECKED_SWAP) {
            if (old.parent_aggregate != 0 || allocated_copy ||
                ordinary_product) {
                fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                     "FIELD-SWAP-PROFILE",
                     "fixed-field swap is outside the bounded mutation slice");
                return false;
            }
            if (c->types[old.type - 1].view.kind == NL_TYPE_SUM ||
                old.parent_sum != 0) {
                fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                     "P6-SWAP-UNSUPPORTED",
                     "sum/conditional payload swap is outside this slice");
                return false;
            }
            if (!write_ref(check, second, view(check, args[1])->span)) {
                return false;
            }
            const NLPlaceId other = c->values[second - 1].reference.place;
            if (c->places[other - 1].parent_aggregate != 0) {
                fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                     "FIELD-SWAP-PROFILE",
                     "fixed-field swap is outside the bounded mutation slice");
                return false;
            }
            if (c->places[other - 1].type != old.type) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[1])->span,
                     "P3-TYPE-MISMATCH", "swap referent types differ");
                return false;
            }
            if (other != place) {
                const NLValueId other_value =
                    c->places[other - 1].current_value;
                NLValueFactId first_fact, second_fact;
                if (!host(check, nl_sem_fresh_fact(c, &first_fact), span) ||
                    !host(check, nl_sem_fresh_fact(c, &second_fact), span)) {
                    return false;
                }
                c->places[place - 1].current_value = other_value;
                c->places[place - 1].current_fact = first_fact;
                c->places[other - 1].current_value = old.current_value;
                c->places[other - 1].current_fact = second_fact;
                c->values[other_value - 1].owner_place = place;
                c->values[old.current_value - 1].owner_place = other;
                refresh_bindings(check, place);
                refresh_bindings(check, other);
            }
        } else {
            if (c->values[second - 1].type != old.type) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[1])->span,
                     "P3-TYPE-MISMATCH",
                     "new value type differs from destination");
                return false;
            }
            if (kind == NL_CHECKED_STORE &&
                !c->types[old.type - 1].view.is_discardable) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
                     "P3-DISCARDABLE-REQUIRED",
                     "store requires Discardable(T)");
                return false;
            }
            const NLCheckStatus dep = nl_fixed_change_dependencies(
                c, place, kind == NL_CHECKED_STORE ? old.current_value : 0);
            if (dep != NL_CHECK_OK) {
                fail(check, dep, span, "FIELD-VALUE-DEPENDENCY",
                     "Change conflicts with a surviving current-value "
                     "dependency");
                return false;
            }
            if (old.parent_aggregate != 0) {
                const NLPlaceId root = old.parent_aggregate;
                const NLSemanticPlaceView before = c->places[root - 1];
                NLCheckedField evidence = {
                    .present = true,
                    .dependency_compatible = true,
                    .nominal = before.type,
                    .type = old.type,
                    .index = old.parent_field_index,
                    .parent = root,
                    .child = place,
                    .parent_incarnation = before.incarnation,
                    .child_incarnation = old.incarnation,
                    .parent_fact = before.current_fact,
                    .child_fact = old.current_fact,
                    .access = NL_ACCESS_WRITE,
                    .old_value = old.current_value,
                    .new_value = second,
                    .payload_occurrence = old.payload_occurrence};
                for (size_t i = 0; i < c->binding_count; ++i)
                    if (!c->bindings[i].hidden &&
                        c->bindings[i].view.place == root)
                        evidence.base = i + 1;
                if (view(check, args[0])->field.present &&
                    view(check, args[0])->field.child == place)
                    evidence.base = view(check, args[0])->field.base;
                const bool record =
                    check->allocated_slice &&
                    c->types[before.type - 1].recursive_header &&
                    c->types[before.type - 1].view.field_count == 4;
                if (record && kind != NL_CHECKED_REPLACE) {
                    fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                         "THREE-LINK-CHANGE-PROFILE",
                         "three-link source selects replace only");
                    return false;
                }
                const NLNodeJoinProof *join = check->artifact->node_join_parent;
                const bool record_join =
                    join != NULL && root <= join->view.entry->place_count &&
                    old.parent_field_index == 0 &&
                    check->artifact->field_change_count == 0;
                size_t lexical_roots = 0;
                if (!check->allocated_slice && join == NULL)
                    for (size_t i = 0; i < c->place_count; ++i)
                        if (c->places[i].live &&
                            c->places[i].independent_root &&
                            nl_recursive_local_type(c, c->places[i].type) &&
                            c->places[i].fixed_field_count == 2)
                            ++lexical_roots;
                /* Existing owned Change storage, no capacity/source rule
                 * change. Extra operations remain checked but cannot certify
                 * the two-operation profile (validator checks full coverage).
                 */
                const bool record_links =
                    kind == NL_CHECKED_REPLACE && lexical_roots == 3 &&
                    check->artifact->field_change_count < 2;
                if ((record_join || record_links) &&
                    !host(check,
                          nl_captured_change_begin(check->artifact, call, c),
                          span))
                    return false;
                if (record && !closure_status(check,
                                              nl_captured_change_begin(
                                                  check->artifact, call, c),
                                              span))
                    return false;
                if (!host(check, nl_if_field_before(check->artifact, call, c),
                          span))
                    return false;
                if (check->capture_copy_body &&
                    !host(check,
                          nl_copy_body_before(check->artifact, call, c, root),
                          span))
                    return false;
                if (!host(check,
                          nl_fixed_change(c, place, second,
                                          kind == NL_CHECKED_STORE),
                          span))
                    return false;
                evidence.parent_post_fact = c->places[root - 1].current_fact;
                evidence.child_post_fact = c->places[place - 1].current_fact;
                evidence.post_payload_occurrence =
                    c->places[place - 1].payload_occurrence;
                operation.field = evidence;
                refresh_bindings(check, root);
                if (kind == NL_CHECKED_REPLACE) {
                    operation.type = old.type;
                    operation.result_count = 1;
                    operation.results[0] =
                        (NLCheckedResult){old.type, old.current_value};
                }
                *view(check, call) = operation;
                if (!host(check, nl_if_field_event(check->artifact, call, c),
                          span))
                    return false;
                if (check->capture_copy_body &&
                    !host(check,
                          nl_copy_body_event(check->artifact, call, c, false),
                          span))
                    return false;
                if ((record || record_join || record_links) &&
                    !host(check, nl_captured_change_end(check->artifact, c),
                          span))
                    return false;
                return true;
            }
            NLValueFactId fact;
            if (!host(check, nl_sem_fresh_fact(c, &fact), span)) {
                return false;
            }
            if (!ordinary_payload)
                nl_sum_detach(c, place);
            c->places[place - 1].current_value = second;
            c->places[place - 1].current_fact = fact;
            c->values[second - 1].carrier = NL_CARRIER_PLACE;
            c->values[second - 1].owner_place = place;
            c->values[old.current_value - 1].carrier =
                kind == NL_CHECKED_REPLACE ? NL_CARRIER_LOOSE
                                           : NL_CARRIER_ENDED;
            c->values[old.current_value - 1].owner_place = 0;
            c->values[old.current_value - 1].sum_owner = 0;
            if (kind == NL_CHECKED_STORE)
                nl_sem_end_value(c, old.current_value);
            const bool refresh_product = ordinary_payload || ordinary_product;
            if (!host(check,
                      refresh_product ? nl_fixed_refresh_product(c, place)
                                      : nl_sum_attach(c, place),
                      span) ||
                !host(check, nl_sum_payload_changed(c, place), span))
                return false;
            refresh_sum_bindings(check, place);
            if (kind == NL_CHECKED_REPLACE) {
                operation.type = old.type;
                operation.result_count = 1;
                operation.results[0] =
                    (NLCheckedResult){old.type, old.current_value};
            }
        }
    }
    *view(check, call) = operation;
    return true;
}

static NLCheckedNodeId source_block(Check *, const NLSyntaxView *);
static bool run_body(Check *, NLCheckedNodeId, const NLFunctionEntry *,
                     const NLCheckedNodeId *, NLTypeId);

static NLCheckedNodeId allocated_raw(Check *, const NLSyntaxView *,
                                     NLRawOperationKind);
static NLCheckedNodeId allocated_ref(Check *, const NLSyntaxNode *);
static NLCheckedNodeId ordinary_copy_read(Check *, const NLSyntaxView *);
static NLCheckedNodeId copy_elements(Check *, const NLSyntaxView *);
static NLCheckedNodeId raw_bytes(Check *, const NLSyntaxView *, NLCheckedKind);
static NLCheckedNodeId foreign_call(Check *, const NLSyntaxView *);
static bool foreign_arguments_apart(Check *, NLCheckedNodeId,
                                    const NLFunctionEntry *,
                                    const NLCheckedNodeId *);
static bool names_foreign(const NLSemanticContext *, NLTypeId);
static NLCheckedNodeId array_intrinsic(Check *, const NLSyntaxView *,
                                       NLCheckedKind);

/* §18.1a admission is read-only. Arguments have undergone ordinary Copy/move
 * in the private transaction, but no callee bindings/effects exist yet. */
static bool owner_entry(Check *check, NLCheckedNodeId id,
                        const NLFunctionEntry *function,
                        const NLCheckedNodeId *arguments)
{
    NLSemanticContext *c = check->context;
    const NLSourceSpan span = view(check, id)->span;
    const NLTypedOwnerDefinition d = function->body->owner_definition;
    if (!d.definition_checked || d.requirements != NL_OWNER_ALL_REQUIREMENTS ||
        d.target != c->types[function->parameters[0] - 1].view.target ||
        (d.step_count != 4 && d.step_count != 5) || !check->allocated_slice ||
        check->allocation_depth != 2 || check->body_function == 0 ||
        strcmp(c->functions[check->body_function - 1].name, "main") != 0) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "P193-CALL-PROFILE", "requires the closed two-H main call world");
        return false;
    }
    for (size_t i = 0; i < d.step_count; ++i)
        if (d.steps[i] != (NLTypedOwnerStep)(i + (d.step_count == 4 ? 1 : 0))) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "P193-CALL-DEFINITION",
                 "conditional definition evidence incomplete");
            return false;
        }
    NLValueId values[3];
    for (size_t i = 0; i < 3; ++i) {
        values[i] = one_result(check, arguments[i]);
        if (values[i] == 0)
            return false;
        const NLCheckedNodeView a = *view(check, arguments[i]);
        if (a.kind != NL_CHECKED_IDENTIFIER || a.symbol == 0 ||
            a.value_use != (i == 0 ? NL_VALUE_COPIED : NL_VALUE_CONSUMED)) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "P193-CALL-TRANSFER", "requires original available bindings");
            return false;
        }
        if (c->values[values[i] - 1].dependencies != NL_DEPENDENCY_FREE ||
            c->values[values[i] - 1].value_dependency_count != 0) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "P193-CALL-DEPENDENCY",
                 "input dependency proof is incomplete");
            return false;
        }
    }
    if (!reference_live(check, values[0], span) ||
        !concrete_ref(check, values[0], span))
        return false;
    check->status = nl_owner_relations(c, values, &d, span, &check->diagnostic);
    if (check->status != NL_CHECK_OK)
        return false;
    const NLReferenceFacts f = c->values[values[0] - 1].reference;
    const NLSemanticPlaceView root = c->places[f.place - 1];
    const NLSemanticValueView domain = c->values[values[2] - 1];
    /* These existing checks prove unique occupancy/Allocation and preservation
     * against all surviving Value/Occurrence blockers, not only selected p. */
    if (!host(check, nl_raw_validate(c), span))
        return false;
    if (conflicts(check, f.place, PLACE_END, 0, span))
        return false;
    NLCheckStatus blockers = nl_fixed_end_dependencies(c, f.place, SIZE_MAX);
    if (blockers != NL_CHECK_OK) {
        fail(check, blockers, span, "P193-CALL-BLOCKER",
             "surviving dependency blocks receiver EndRoot");
        return false;
    }
    for (size_t i = 0; i < c->place_count; ++i)
        if (c->places[i].live && c->places[i].independent_root &&
            c->places[i].governing_domain == domain.domain &&
            i + 1 != f.place) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P193-CALL-DOMAIN-ROOTS",
                 "received domain also governs an unrelated live root");
            return false;
        }
    if (check->artifact->owner_entry != NULL) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "P193-CALL-PRECISION",
             "one receiver call per bounded path artifact");
        return false;
    }
    if (!host(check, nl_sem_clone(c, &check->artifact->owner_entry), span))
        return false;
    check->artifact->owner_entry_call = id;
    check->artifact->destroy_owner_entry = nl_semantic_destroy;
    view(check, id)->owner_call.definition = d;
    view(check, id)->owner_call.entry_proved = true;
    view(check, id)->owner_call.root = f.place;
    view(check, id)->owner_call.incarnation = f.incarnation;
    view(check, id)->owner_call.range = root.placement;
    view(check, id)->owner_call.domain = domain.domain;
    for (size_t i = 0; i < 3; ++i) {
        view(check, id)->owner_call.inputs[i] = values[i];
        view(check, id)->owner_call.donor[i] =
            view(check, arguments[i])->symbol;
    }
    return true;
}

static const NLFunctionEntry *local_body_function(const Check *check)
{
    const NLSemanticContext *c = check->context;
    if (!check->in_function_body || check->in_source_loan ||
        check->allocated_slice || check->body_function == 0 ||
        check->body_function > c->function_count)
        return NULL;
    return &c->functions[check->body_function - 1];
}

/* Recursive and aggregate units retain their current scalar source rules. */
static const NLFunctionEntry *local_scalar_function(const Check *check)
{
    const NLFunctionEntry *function = local_body_function(check);
    const NLSemanticContext *c = check->context;
    if (!function)
        return NULL;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].recursive_header || c->types[i].view.field_count != 0)
            return NULL;
    return function;
}

static bool local_address_context(const Check *check)
{
    const NLFunctionEntry *f = local_scalar_function(check);
    return f && f->count == 0 &&
           f->result == nl_semantic_unit_type(check->context) &&
           strcmp(f->name, "main") == 0;
}

/* Shared source shape for a direct write to one local field. The checker
 * still constructs the loan, checks the actual call and proves its exit. */
static const NLSyntaxView *local_field_write_tail(const NLSyntaxView *loan)
{
    if (!loan || loan->kind != NL_SYNTAX_LOCAL_WRITE_LOAN ||
        loan->data.loan.from_ptr || loan->data.loan.is_exclusive ||
        loan->data.loan.access != NL_ACCESS_WRITE)
        return NULL;
    const NLSyntaxView *field = nl_syntax_node_view(loan->data.loan.source);
    const NLSyntaxView *inner = nl_syntax_node_view(loan->data.loan.body);
    if (!field || field->kind != NL_SYNTAX_FIELD_DESIGNATOR || !inner ||
        inner->kind != NL_SYNTAX_BLOCK || inner->data.block.items)
        return NULL;
    const NLSyntaxView *call = nl_syntax_node_view(inner->data.block.tail);
    if (!call || call->kind != NL_SYNTAX_EXPR_CALL ||
        call->data.call.argument_count != 2)
        return NULL;
    const NLSyntaxNode *arg = call->data.call.arguments;
    const NLSyntaxView *ref = nl_syntax_node_view(arg);
    const NLSyntaxView *value =
        nl_syntax_node_view(nl_syntax_next_argument(arg));
    return ref && ref->kind == NL_SYNTAX_EXPR_NAME && value &&
                   (value->kind == NL_SYNTAX_U8_LITERAL ||
                    value->kind == NL_SYNTAX_EXPR_NAME)
               ? call
               : NULL;
}

static bool local_octet_name(const NLSource *source, NLSourceSpan span,
                             const char *name)
{
    NLSourceView spelling;
    return name && nl_source_view(source, span, &spelling) &&
           spelling.length == strlen(name) &&
           !memcmp(spelling.bytes, name, spelling.length);
}

static bool local_octet_named_call(const NLSource *source,
                                   const NLSyntaxView *call, const char *name)
{
    return call && call->kind == NL_SYNTAX_EXPR_CALL &&
           local_octet_name(source, call->data.call.callee, name);
}

static bool local_octet_same_name(const NLSource *source, NLSourceSpan a,
                                  NLSourceSpan b)
{
    NLSourceView left, right;
    return nl_source_view(source, a, &left) &&
           nl_source_view(source, b, &right) && left.length == right.length &&
           !memcmp(left.bytes, right.bytes, left.length);
}

/* A computed-byte writer is a selected calling contract for one descriptor
 * and one original field. Qualify the invocation without selecting a different
 * scalar conversion rule. */
static bool descriptor_selector_invocation(const Check *check)
{
    size_t entry;
    NLSourceSpan site;
    if (!local_body_function(check) ||
        !nl_guarded_byte_descriptor_source(check->context, check->body_function,
                                           &entry, &site))
        return false;
    const Check *caller = check->caller;
    if (!caller)
        return check->definition;
    const NLCheckedNodeView *call =
        nl_checked_node_view(caller->artifact, check->body_call);
    return caller->body_function == entry && !caller->in_source_loan &&
           caller->source ==
               check->context->functions[entry - 1].body->source &&
           call && call->function == check->body_function &&
           call->span.start_byte == site.start_byte &&
           call->span.end_byte == site.end_byte;
}

static NLTypeId local_coordinate_type(Check *check, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    NLTypeId type = nl_semantic_core_type(c, NL_TYPE_UINTPTR);
    if (type == 0) {
        /* Reserve the core coordinate only in a CHECK world using it. Other
         * profiles keep their original type table and allocation sequence. */
        if (!host(check, nl_sem_nominal(c, "uintptr", true, true, &type), span))
            return 0;
        c->types[type - 1].view.kind = NL_TYPE_UINTPTR;
    }
    return type;
}

static NLCheckedNodeId local_scalar_result(Check *check, NLSourceSpan span,
                                           NLCheckedNodeId first,
                                           NLCheckedNodeId second,
                                           NLCheckedKind kind,
                                           NLScalarValue scalar)
{
    const NLValueId input = one_result(check, first);
    if (input == 0)
        return 0;
    const NLValueId value =
        new_value(check,
                  (NLSemanticValueView){.type = scalar.type,
                                        .scalar_known = scalar.known,
                                        .scalar_value = scalar.value},
                  span);
    if (value == 0)
        return 0;
    end_temporary(check, input);
    if (second != 0) {
        end_temporary(check, one_result(check, second));
        view(check, first)->next_argument = second;
    }
    return add(check, (NLCheckedNodeView){.kind = kind,
                                          .span = span,
                                          .type = scalar.type,
                                          .first_argument = first,
                                          .argument_count = second == 0 ? 1 : 2,
                                          .result_count = 1,
                                          .results = {{scalar.type, value}},
                                          .has_scalar_result = true,
                                          .scalar_result = scalar});
}

static NLCheckedNodeId local_conversion_result(Check *check, NLSourceSpan span,
                                               NLCheckedNodeId arg,
                                               NLSemanticTypeKind target,
                                               bool octet)
{
    const NLValueId operand = arg ? one_result(check, arg) : 0;
    if (operand == 0)
        return 0;
    NLSemanticContext *c = check->context;
    const NLSemanticValueView input = c->values[operand - 1];
    const NLSemanticTypeKind source = c->types[input.type - 1].view.kind;
    if (octet ? !nl_byte_u8_conversion_pair(source, target)
              : !nl_scalar_conversion_pair(source, target)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "NUMERIC-CONVERSION-TYPE",
             octet && target == NL_TYPE_U8
                 ? "u8 conversion in this record profile requires a nominal "
                   "byte operand"
             : target == NL_TYPE_BYTE
                 ? "byte conversion requires a nominal u8 operand"
             : target == NL_TYPE_U8
                 ? "u8 conversion requires a nominal byte, usize or uintptr "
                   "operand"
                 : "expected a different nominal u8, usize or uintptr operand");
        return 0;
    }
    if ((!input.scalar_known &&
         (input.scalar_value ||
          (!octet && !nl_numeric_runtime_widening(source, target)))) ||
        input.dependencies != NL_DEPENDENCY_FREE ||
        input.value_dependency_count || input.reference.place ||
        input.reference_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "NUMERIC-CONVERSION-PRECISION",
             "expected an independent known scalar value");
        return 0;
    }
    if (input.scalar_known &&
        !nl_scalar_conversion_fits(source, target, input.scalar_value)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "NUMERIC-CONVERSION-RANGE",
             "numeric operand is outside the destination range");
        return 0;
    }
    const NLTypeId result = target == NL_TYPE_UINTPTR
                                ? local_coordinate_type(check, span)
                                : nl_semantic_core_type(c, target);
    return result == 0
               ? 0
               : local_scalar_result(check, span, arg, 0,
                                     NL_CHECKED_NUMERIC_CONVERSION,
                                     (NLScalarValue){result, input.scalar_known,
                                                     input.scalar_value});
}

static bool unshadowed_call_name(Check *, NLSourceSpan);
static bool logical_right_not_evaluated(const Check *);

static bool range_on_path_in_world(Check *check,
                                   const NLCheckedFragment *operand_owner,
                                   const NLSemanticContext *operand_world,
                                   const NLCheckedNodeView *operand,
                                   const NLIntegerSpanBounds *span_bounds,
                                   NLIntegerRange *range)
{
    const NLIntegerRange before = *range;
    /* Facts that contradict each other prove nothing here. Fewer of them can
     * still satisfy the obligation. */
    for (NLRangeAttempt attempt = NL_RANGE_EVERY_FACT;
         attempt < NL_RANGE_ATTEMPTS; ++attempt) {
        *range = before;
        for (const IntegerGuardPath *p = check->integer_guard_path; p;
             p = p->outer)
            if (!nl_integer_guard_span_range(&p->guard, p->world, operand_owner,
                                             operand_world, operand, attempt,
                                             span_bounds, range))
                return host(check, NL_CHECK_OUT_OF_MEMORY, operand->span);
        if (!nl_integer_range_empty(*range))
            break;
    }
    return true;
}

static bool integer_range_on_path(Check *check,
                                  const NLCheckedFragment *operand_owner,
                                  const NLCheckedNodeView *operand,
                                  const NLIntegerSpanBounds *span_bounds,
                                  NLIntegerRange *range)
{
    return range_on_path_in_world(check, operand_owner, check->context, operand,
                                  span_bounds, range);
}

static bool integer_order_on_path(Check *check, const NLCheckedNodeView *lower,
                                  const NLCheckedNodeView *upper, bool strict)
{
    for (const IntegerGuardPath *p = check->integer_guard_path; p;
         p = p->outer) {
        bool found;
        if (!nl_integer_guard_order(&p->guard, check->artifact, check->context,
                                    lower, upper, strict, &found))
            return host(check, NL_CHECK_OUT_OF_MEMORY, lower->span);
        if (found)
            return true;
    }
    return false;
}

static bool checked_linear_facts(void *context, NLIntegerLinear *linear)
{
    const Check *check = context;
    for (const IntegerGuardPath *p = check->integer_guard_path; p; p = p->outer)
        if (!nl_integer_guard_linear(linear, &p->guard, p->world))
            return false;
    return true;
}

static bool checked_expression_range(void *context,
                                     const NLCheckedFragment *operand_owner,
                                     const NLSemanticContext *operand_world,
                                     const NLCheckedNodeView *operand,
                                     const NLIntegerSpanBounds *span_bounds,
                                     NLIntegerRange *range)
{
    Check *check = context;
    return range_on_path_in_world(check, operand_owner, operand_world, operand,
                                  span_bounds, range);
}

static void integer_conversion_failure(Check *check, NLSourceSpan span,
                                       bool out_of_range, const char *message)
{
    if (out_of_range)
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "NUMERIC-CONVERSION-RANGE",
             message);
    else
        unproved(check, span, "NUMERIC-CONVERSION-PRECISION", message);
}

static bool ordinary_loop_control(const LoopControl *loop)
{
    const Check *entry = loop ? loop->source_entry : NULL;
    return entry && !loop->parent && !entry->loan_in_loop &&
           !entry->recursive_grant &&
           nl_control_ordinary_loop_header(loop->header);
}

static bool ordinary_loop_entry(const LoopControl *loop)
{
    return loop && loop->count && ordinary_loop_control(loop);
}

static NLCheckedNodeId ordinary_integer_conversion(Check *check,
                                                   const NLSyntaxView *call,
                                                   const NLIntegerType *target)
{
    const NLSourceSpan name = call->data.call.callee;
    if (call->data.call.argument_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P3-ARITY",
             "integer conversion requires one operand");
        return 0;
    }
    const NLCheckedNodeId arg = expression(check, call->data.call.arguments);
    if (!arg || check->terminated)
        return arg;
    const NLSemanticContext *c = check->context;
    const NLValueId value = one_result(check, arg);
    if (!value)
        return 0;
    const NLSemanticValueView input = c->values[value - 1];
    const NLSemanticTypeKind source_kind = c->types[input.type - 1].view.kind;
    const NLIntegerType *source = nl_integer_kind(source_kind);
    /* The separate octet and address profiles retain their source contracts.
     * Their operands have already been evaluated in this world. */
    const NLSyntaxView *operand =
        nl_syntax_node_view(call->data.call.arguments);
    if (nl_byte_u8_conversion_pair(source_kind, target->kind))
        return local_conversion_result(check, call->span, arg, target->kind,
                                       true);
    if (!source && operand->kind == NL_SYNTAX_EXPR_NAME &&
        nl_scalar_conversion_pair(source_kind, target->kind) &&
        local_address_context(check))
        return local_conversion_result(check, call->span, arg, target->kind,
                                       false);
    const bool narrow_quantity =
        source_kind == NL_TYPE_USIZE && target->kind == NL_TYPE_U8;
    /* An octet conversion is an ordinary value operation. Its range still has
     * to be proved below. Descriptor selectors retain their separate
     * current-formal contract. */
    const bool ordinary = local_scalar_function(check) || check->copy_grant ||
                          ordinary_loop_entry(check->loop);
    const bool descriptor =
        !ordinary && narrow_quantity && descriptor_selector_invocation(check);
    if (source == target) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, call->span,
             "NUMERIC-CONVERSION-PROFILE",
             "explicit conversion requires distinct integer types");
        return 0;
    }
    if (nl_integer_representation(source) &&
        !nl_integer_conversion_pair(source, target)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, call->span,
             "NUMERIC-CONVERSION-TYPE",
             "a modular integer converts only from a usize and to a usize");
        return 0;
    }
    if (!nl_integer_conversion_pair(source, target) ||
        !nl_integer_operand_bits_fit(source, input)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, call->span,
             "NUMERIC-CONVERSION-TYPE", "expected an ordinary integer operand");
        return 0;
    }
    if (input.dependencies != NL_DEPENDENCY_FREE ||
        input.value_dependency_count || input.reference.place ||
        input.reference_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, call->span,
             "NUMERIC-CONVERSION-PRECISION",
             "expected an independent integer value");
        return 0;
    }
    check->proof_limited = false;
    const char *const descriptor_precision =
        "narrowing needs the same current formal on its proven true edge";
    if (descriptor &&
        (!nl_guarded_u8_operand(check->artifact, c,
                                check->function_binding_floor + 1, arg) ||
         !nl_guarded_usize_same_current(check->guard_entry, c,
                                        check->function_binding_floor + 1))) {
        integer_conversion_failure(check, call->span, false,
                                   descriptor_precision);
        return 0;
    }
    NLIntegerRange range = nl_integer_type_range(source);
    const bool known =
        input.scalar_known &&
        nl_integer_conversion_fits(
            source, target, nl_integer_value_range(source, input, range));
    const bool total = nl_integer_conversion_fits(source, target, range);
    if (!known && !total) {
        if (!nl_integer_expression_range(check->artifact, c, arg, source,
                                         checked_expression_range, check,
                                         &range)) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, call->span);
            return 0;
        }
        bool fits = nl_integer_conversion_fits(source, target, range) ||
                    nl_integer_unentered(input) ||
                    logical_right_not_evaluated(check);
        if (!fits &&
            !nl_integer_linear_conversion(check->artifact, c, source, target,
                                          arg, checked_path(check), &fits)) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, call->span);
            return 0;
        }
        if (!fits) {
            integer_conversion_failure(check, call->span, input.scalar_known,
                                       descriptor
                                           ? descriptor_precision
                                           : "evaluated integer is not proved "
                                             "to fit the destination type");
            return 0;
        }
    }
    const NLTypeId result = integer_type(check, target, name);
    const bool result_known = known && !descriptor;
    const size_t bits =
        result_known
            ? nl_integer_conversion_bits(source, target, input.scalar_value)
            : 0;
    const NLCheckedNodeId id =
        result
            ? local_scalar_result(check, call->span, arg, 0,
                                  NL_CHECKED_NUMERIC_CONVERSION,
                                  (NLScalarValue){result, result_known, bits})
            : 0;
    if (id)
        view(check, id)->name = name;
    return id;
}

static NLCheckedNodeId local_address(Check *check, const NLSyntaxView *syntax,
                                     bool to_address)
{
    const NLSyntaxView *operand =
        nl_syntax_node_view(syntax->data.call.arguments);
    if (syntax->data.call.argument_count != 1 || operand == NULL ||
        operand->kind != NL_SYNTAX_EXPR_NAME) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "ADDR-OPERAND-PROFILE",
             "address data conversion requires one named operand");
        return 0;
    }
    const NLCheckedNodeId arg = identifier(check, operand);
    const NLValueId input = arg ? one_result(check, arg) : 0;
    if (input == 0)
        return 0;
    NLSemanticContext *c = check->context;
    const NLSemanticValueView ptr = c->values[input - 1];
    const NLSemanticTypeView type = c->types[ptr.type - 1].view;
    if (!to_address && type.kind == NL_TYPE_U8)
        return local_conversion_result(check, syntax->span, arg,
                                       NL_TYPE_UINTPTR, false);
    const NLTypeId address = nl_semantic_core_type(c, NL_TYPE_ADDR);
    if ((!to_address &&
         (type.kind == NL_TYPE_ADDR || type.kind == NL_TYPE_USIZE)) ||
        (to_address && type.kind == NL_TYPE_UINTPTR)) {
        if (ptr.dependencies != NL_DEPENDENCY_FREE ||
            ptr.value_dependency_count != 0 || ptr.reference.place != 0 ||
            ptr.reference_count != 0) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operand->span,
                 "ADDRESS-CONVERSION-PRECISION",
                 "conversion requires independent scalar address data");
            return 0;
        }
        if (type.kind == NL_TYPE_USIZE &&
            (!ptr.scalar_known ||
             !nl_scalar_conversion_fits(NL_TYPE_USIZE, NL_TYPE_UINTPTR,
                                        ptr.scalar_value))) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operand->span,
                 "UINTPTR-CONVERSION-RANGE",
                 "conversion requires a known representable quantity");
            return 0;
        }
        const NLTypeId result =
            to_address ? address : local_coordinate_type(check, syntax->span);
        return result == 0 ? 0
                           : local_scalar_result(
                                 check, syntax->span, arg, 0,
                                 NL_CHECKED_ADDRESS_DATA_CONVERSION,
                                 (NLScalarValue){result, ptr.scalar_known,
                                                 ptr.scalar_value});
    }
    if (!to_address) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, operand->span,
             "UINTPTR-CONVERSION-TYPE",
             "uintptr requires nominal addr or a representable usize");
        return 0;
    }
    if (type.kind != NL_TYPE_PTR) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, operand->span, "ADDR-PTR-TYPE",
             "addr requires a pointer operand");
        return 0;
    }
    if (!concrete_ref(check, input, operand->span) ||
        !reference_live(check, input, operand->span))
        return 0;
    const NLSemanticPlaceView root = c->places[ptr.reference.place - 1];
    if (type.target != nl_semantic_core_type(c, NL_TYPE_U8) ||
        !root.implicit_local || !root.independent_root ||
        root.placement.region != 0 || root.governing_domain != 0 ||
        ptr.reference.scope != 0 || ptr.dependencies != NL_DEPENDENCY_FREE ||
        ptr.value_dependency_count != 0) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operand->span,
             "ADDR-LOCAL-PROFILE", "addr requires a live lexical u8 root");
        return 0;
    }
    /* The runtime coordinate is unknown. Do not carry the pointer's
     * provenance, authority or relationships into the scalar package. */
    return local_scalar_result(check, syntax->span, arg, 0,
                               NL_CHECKED_ADDR_FROM_PTR,
                               (NLScalarValue){address, false, 0});
}

static bool unshadowed_call_name(Check *check, NLSourceSpan name)
{
    if (!lexical_binding(check, name))
        return true;
    fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P3-NOT-CALLABLE",
         "ordinary call resolves to a local binding");
    return false;
}

static NLCheckedNodeId core_assertion(Check *check, const NLSyntaxView *syntax)
{
    if (syntax->data.call.argument_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->data.call.callee,
             "P3-ARITY", "assert requires one Bool argument");
        return 0;
    }
    check->assertion_condition = true;
    const NLCheckedNodeId id = expression(check, syntax->data.call.arguments);
    check->assertion_condition = false;
    if (!id)
        return 0;
    const NLCheckedNodeView *condition = view(check, id);
    const NLTypeId boolean =
        nl_semantic_core_type(check->context, NL_TYPE_BOOL);
    if (check->terminated || condition->type != boolean ||
        condition->result_count != 1 || condition->results[0].type != boolean) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, condition->span,
             "ASSERT-CONDITION",
             "assert condition requires one exact core Bool result");
        return 0;
    }
    end_temporary(check, condition->results[0].value);
    return add(check, (NLCheckedNodeView){
                          .kind = NL_CHECKED_ASSERT,
                          .span = syntax->span,
                          .name = syntax->data.call.callee,
                          .type = nl_semantic_unit_type(check->context),
                          .initializer = id});
}

/* A resolved call needs its argument and effect bookkeeping independently
 * of the temporary checked views used by contextual builtins. */
static bool affine_sum_relay_signature(const NLSemanticContext *c,
                                       const NLTypeId *parameters, size_t count,
                                       NLTypeId result)
{
    return count == 1 && parameters[0] == result &&
           nl_ordinary_sum_type(c, result) &&
           !c->types[result - 1].view.is_copy &&
           !c->types[result - 1].view.owns_heap;
}

static NLCheckedNodeId call_resolved(Check *check, const NLSyntaxView *syntax,
                                     NLTypeId expected_parameter,
                                     size_t function_id)
{
    NLSemanticContext *const c = check->context;
    NLFunctionEntry function = c->functions[function_id - 1];
    /* Ordinary calls and core replace share lexical-first resolution.
     * A local binding can hide either callee. */
    if ((function.kind == NL_CHECKED_REGISTERED_CALL ||
         function.kind == NL_CHECKED_REPLACE) &&
        !unshadowed_call_name(check, syntax->data.call.callee))
        return 0;
    if (function.body != NULL) {
        for (const Check *active = check; active != NULL;
             active = active->caller) {
            if (active->body_function == function_id) {
                fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
                     "P11-RECURSIVE-ANALYSIS-PRECISION",
                     "resolved recursive body requires SCC summary analysis");
                return 0;
            }
        }
    }
    if (check->in_function_body &&
        function.kind != NL_CHECKED_REGISTERED_CALL &&
        function.kind != NL_CHECKED_PTR_FROM_REF &&
        function.kind != NL_CHECKED_REPLACE &&
        function.kind != NL_CHECKED_STORE && function.kind != NL_CHECKED_SWAP &&
        function.kind != NL_CHECKED_DOMAIN_FINALIZE &&
        !(check->allocated_slice && (function.kind == NL_CHECKED_INITIALIZE ||
                                     function.kind == NL_CHECKED_TAKE ||
                                     function.kind == NL_CHECKED_DESTROY))) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "P8-BODY-OPERATION",
             "operation is outside the bounded function body profile");
        return 0;
    }
    if (syntax->data.call.argument_count != function.count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->data.call.callee,
             "P3-ARITY", "argument count differs from resolved signature");
        return 0;
    }
    const bool affine_relay =
        function.body &&
        affine_sum_relay_signature(c, function.parameters, function.count,
                                   function.result);
    const bool owner_selector =
        function.body && check->owner_choice &&
        !check->owner_choice->selected &&
        nl_owner_choice_signature(c, function.parameters, function.count,
                                  function.result);
    if (function.body == NULL && function.caller_effects) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->data.call.callee,
             "P3-EFFECT-SUMMARY-UNSUPPORTED",
             "caller-visible function effects are outside P3");
        return 0;
    }
    if (function.body == NULL && function.hidden_dependencies) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->data.call.callee,
             "P3-DEPENDENCIES-UNSUPPORTED",
             "function dependency summary is outside P3");
        return 0;
    }
    if (function.body == NULL && function.kind == NL_CHECKED_REGISTERED_CALL &&
        (c->types[function.result - 1].view.field_count != 0 ||
         (c->types[function.result - 1].view.kind != NL_TYPE_NOMINAL &&
          c->types[function.result - 1].view.kind != NL_TYPE_BOOL &&
          function.result != 1) ||
         function.result == 2)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->data.call.callee,
             "P3-RESULT-SUMMARY-UNSUPPORTED",
             "returned core authority/capability facts need a richer function "
             "summary");
        return 0;
    }
    const NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = function.kind,
                                       .span = syntax->span,
                                       .name = syntax->data.call.callee,
                                       .function = function_id,
                                       .body_backed = function.body != NULL});
    if (id == 0) {
        return 0;
    }
    NLCheckedNodeId arguments[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    const NLSyntaxNode *argument_syntax = syntax->data.call.arguments;
    NLCheckedNodeId tail = 0;
    NLTypeId destination_parameter = 0;
    const bool quantity_pair =
        !check->definition &&
        nl_quantity_usize_function(c, function_id, NL_QUANTITY_MAX_ARGUMENTS);
    for (size_t i = 0; i < function.count; ++i) {
        NLTypeId expected = function.kind == NL_CHECKED_REGISTERED_CALL
                                ? function.parameters[i]
                                : 0;
        if ((function.kind == NL_CHECKED_TAKE ||
             function.kind == NL_CHECKED_DESTROY) &&
            i == 1) {
            expected = compound(check, NL_TYPE_REF, 2, NL_ACCESS_READ, true,
                                nl_syntax_node_view(argument_syntax)->span);
        }
        if (function.kind == NL_CHECKED_DOMAIN_FINALIZE) {
            expected = 2;
        }
        if (function.kind == NL_CHECKED_INITIALIZE && i == 2) {
            expected = compound(check, NL_TYPE_REF, 2, NL_ACCESS_READ, false,
                                nl_syntax_node_view(argument_syntax)->span);
        }
        if ((function.kind == NL_CHECKED_REPLACE ||
             function.kind == NL_CHECKED_STORE ||
             function.kind == NL_CHECKED_SWAP) &&
            i == 0) {
            destination_parameter = write_parameter(check, argument_syntax);
            expected = destination_parameter;
        }
        if (function.kind == NL_CHECKED_SWAP && i == 1) {
            expected = destination_parameter;
        }
        if (check->status != NL_CHECK_OK) {
            return 0;
        }
        if (function.kind == NL_CHECKED_REGISTERED_CALL &&
            !function.owner_receiver && !affine_relay && !owner_selector &&
            !(ordinary_resource_body(c, &function) &&
              ordinary_resource_owner(c, expected)) &&
            (expected == 2 ||
             c->types[expected - 1].view.kind == NL_TYPE_SLOT ||
             c->types[expected - 1].view.kind == NL_TYPE_STORAGE ||
             c->types[expected - 1].view.kind == NL_TYPE_ALLOCATION ||
             nl_sum_authority(c, expected))) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
                 nl_syntax_node_view(argument_syntax)->span,
                 "P3-AUTHORITY-SUMMARY-UNSUPPORTED",
                 "affine core authority transfer needs a richer user-function "
                 "summary");
            return 0;
        }
        arguments[i] = argument(check, argument_syntax, expected);
        if (arguments[i] == 0)
            return 0;
        /* The argument may have replaced the world and its function table. */
        function = c->functions[function_id - 1];
        if (function.kind != NL_CHECKED_REGISTERED_CALL &&
            names_foreign(c, view(check, arguments[i])->type)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR,
                 nl_syntax_node_view(argument_syntax)->span, "EXTERN-TYPE-USE",
                 "a ref to a type of C is only an argument of a function");
            return 0;
        }
        if (check->terminated) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
                 "P9-OPERAND-TERMINATION",
                 "termination with pending call operands is outside P9");
            return 0;
        }
        if (function.kind == NL_CHECKED_REGISTERED_CALL) {
            const NLCheckedNodeView *argument_view = view(check, arguments[i]);
            const NLValueId value = argument_view->result_count == 1
                                        ? argument_view->results[0].value
                                        : 0;
            if (value != 0 &&
                c->types[c->values[value - 1].type - 1].view.kind ==
                    NL_TYPE_REF) {
                if (!reference_live(check, value,
                                    view(check, arguments[i])->span))
                    return 0;
                if (function.body == NULL &&
                    c->values[value - 1].reference_count != 0 &&
                    (c->types[expected - 1].view.access != NL_ACCESS_READ ||
                     function.caller_effects || function.hidden_dependencies)) {
                    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
                         view(check, arguments[i])->span, "P7-CALL-PRECISION",
                         "joined ref argument requires read-only/no-effect "
                         "call");
                    return 0;
                }
            }
        }
        if (function.body == NULL &&
            function.kind == NL_CHECKED_REGISTERED_CALL && expected != 0 &&
            c->types[expected - 1].view.kind == NL_TYPE_REF &&
            c->types[c->types[expected - 1].view.target - 1].view.kind ==
                NL_TYPE_SUM &&
            c->types[expected - 1].view.access == NL_ACCESS_WRITE) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
                 view(check, arguments[i])->span, "P6-CALL-PRESERVATION",
                 "whole-sum write call needs an occurrence-preservation "
                 "summary");
            return 0;
        }
        if (function.kind == NL_CHECKED_REGISTERED_CALL &&
            view(check, arguments[i])->result_count > 1) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
                 view(check, arguments[i])->span, "P3-ARGUMENT-RESULTS",
                 "multi-result argument receiving is outside P3");
            return 0;
        }
        if (tail == 0) {
            view(check, id)->first_argument = arguments[i];
        } else {
            NLCheckedNodeView *earlier = view(check, tail);
            if (quantity_pair && earlier->kind == NL_CHECKED_REGISTERED_CALL &&
                earlier->body_backed && earlier->argument_count &&
                nl_quantity_usize_function(c, earlier->function,
                                           earlier->argument_count)) {
                if (!host(check,
                          nl_h_custody_link_usize_actual(check->artifact, id,
                                                         tail, arguments[i]),
                          syntax->span))
                    return 0;
            } else {
                earlier->next_argument = arguments[i];
            }
        }
        tail = arguments[i];
        ++view(check, id)->argument_count;
        argument_syntax = nl_syntax_next_argument(argument_syntax);
    }
    if (function.owner_receiver &&
        !owner_entry(check, id, &function, arguments))
        return 0;
    if (function.body && function.body->foreign &&
        !foreign_arguments_apart(check, id, &function, arguments))
        return 0;
    if (!(function.body != NULL
              ? run_body(check, id, &function, arguments, expected_parameter)
              : primitive(check, id, arguments))) {
        return 0;
    }
    /* Finish each call-local child only at the call's return, after all later
     * argument evaluation and the primitive. No child-derived result escapes
     * the supported user-call contract. Forwarded package results stay alive.
     */
    for (size_t i = 0; i < function.count && !called_from_c(check); ++i) {
        const NLCheckedNodeView *argument_view = view(check, arguments[i]);
        if (argument_view->reborrow_scope != 0) {
            c->scopes[argument_view->reborrow_scope - 1].active = false;
        }
        for (size_t r = 0; r < argument_view->result_count; ++r) {
            const NLValueId value = argument_view->results[r].value;
            const NLValueCarrier carrier = c->values[value - 1].carrier;
            bool forwarded = carrier == NL_CARRIER_PLACE ||
                             carrier == NL_CARRIER_SUM ||
                             carrier == NL_CARRIER_AGGREGATE;
            for (size_t s = 0; s < view(check, id)->result_count; ++s) {
                forwarded =
                    forwarded || view(check, id)->results[s].value == value;
            }
            if (!forwarded) {
                end_temporary(check, value);
            }
        }
    }
    return id;
}
static size_t core_operation(const NLSemanticContext *c, NLCheckedKind kind)
{
    for (size_t i = 0; i < c->function_count; ++i)
        if (c->functions[i].kind == kind && !c->functions[i].body)
            return i + 1;
    return 0;
}

/* An exchange of two ordinary Copy values has the state and the facts of its
 * two Changes: the first place takes a copy of the second value, and the
 * second place takes what the first held. For one place this restores it.
 * An operand that is not a name is evaluated once, into a binding that has
 * the call's text up to the operand's end for a name. No source name can
 * spell that. */
static NLCheckedNodeId exchange_copies(Check *check, const NLSyntaxView *swap)
{
    const NLSyntaxNode *const left = swap->data.call.arguments;
    const NLSyntaxNode *const operands[] = {left,
                                            nl_syntax_next_argument(left)};
    const NLSourceSpan texts[] = {
        {swap->span.start_byte, operands[0]->view.span.end_byte},
        {swap->span.start_byte, operands[1]->view.span.end_byte}};
    NLSyntaxNode names[2], bindings[2];
    NLSyntaxNode block = {
        .view = {.kind = NL_SYNTAX_BLOCK, .span = swap->span}};
    const NLSyntaxNode **next = &block.view.data.block.items;
    for (size_t i = 0; i < 2; ++i) {
        names[i] = *operands[i];
        names[i].argument_next = NULL;
        if (names[i].view.kind == NL_SYNTAX_EXPR_NAME)
            continue;
        bindings[i] =
            (NLSyntaxNode){.view = {.kind = NL_SYNTAX_BINDING,
                                    .span = operands[i]->view.span,
                                    .data.binding = {texts[i], operands[i]}}};
        names[i].view.kind = NL_SYNTAX_EXPR_NAME;
        names[i].view.data.name = texts[i];
        *next = &bindings[i];
        next = (const NLSyntaxNode **)&bindings[i].argument_next;
        ++block.view.data.block.item_count;
    }
    NLSyntaxNode source = names[1], target = names[1];
    Exchange inner = {.read = {.view = *swap}, .replace = {.view = *swap}};
    inner.read.view.data.call.arguments = &source;
    inner.read.view.data.call.argument_count = 1;
    names[0].argument_next = &inner.read;
    inner.replace.view.data.call.arguments = &names[0];
    target.argument_next = &inner.replace;
    inner.store.view = *swap;
    inner.store.view.data.call.arguments = &target;
    block.view.data.block.tail = &inner.store;
    const Exchange *const outer = check->exchange;
    check->exchange = &inner;
    const NLCheckedNodeId id =
        expression(check, block.view.data.block.items ? &block : &inner.store);
    check->exchange = outer;
    return id;
}

/* The operand names a ref to another kind of target. */
static bool other_ref_operand(Check *check, const NLSyntaxNode *syntax)
{
    const NLSyntaxView *const node = nl_syntax_node_view(syntax);
    if (node->kind != NL_SYNTAX_EXPR_NAME)
        return false;
    const NLSemanticContext *const c = check->context;
    const NLSymbolId symbol = lexical_binding(check, node->data.name);
    if (!symbol)
        return true;
    const NLSemanticTypeView type =
        c->types[c->bindings[symbol - 1].view.type - 1].view;
    return type.kind != NL_TYPE_REF || type.is_exclusive ||
           !(nl_ordinary_copy_member_type(c, type.target) ||
             nl_ordinary_copy_sum_type(c, type.target));
}

static bool array_subscript(Check *, NLCheckedNodeId);

static NLCheckedNodeId try_heap_array(Check *check, const NLSyntaxView *s)
{
    const NLTypeId type = heap_array_type(check, s->data.call.type, s->span);
    if (!type)
        return 0;
    if (s->data.call.argument_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P3-ARITY",
             "try_heap_array requires one length");
        return 0;
    }
    NLSemanticContext *const c = check->context;
    const NLCheckedNodeId length = expression(check, s->data.call.arguments);
    if (!length || check->terminated)
        return length;
    const NLValueId count = one_result(check, length);
    if (!count || !array_subscript(check, length))
        return 0;
    NLTypeId option = 0;
    if (!host(check, nl_ordinary_option_registry(c, type, &option), s->span))
        return 0;
    /* Nothing is known of the elements beside their type. The length goes
     * with the array to whoever receives it. */
    const NLValueId array = unknown_product_member(check, type, s->span, 0);
    if (!array)
        return 0;
    c->values[array - 1].length_value = count;
    nl_sem_end_value(c, array);
    NLSemanticValueView trial = {.type = option};
    const NLValueId bounds[NL_SEMANTIC_MAX_VARIANTS] = {[1] = array};
    if (!host(check, nl_sem_set_payload_bounds(c, &trial, bounds), s->span))
        return 0;
    const NLValueId value = new_value(check, trial, s->span);
    if (!value)
        return 0;
    end_temporary(check, count);
    return add(check, (NLCheckedNodeView){.kind = NL_CHECKED_TRY_HEAP_ARRAY,
                                          .name = s->data.call.callee,
                                          .span = s->span,
                                          .type = option,
                                          .first_argument = length,
                                          .argument_count = 1,
                                          .result_count = 1,
                                          .results = {{option, value}}});
}

static NLCheckedNodeId release_heap(Check *check, const NLSyntaxView *s)
{
    if (s->data.call.argument_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P3-ARITY",
             "release_heap requires one heap array");
        return 0;
    }
    const NLCheckedNodeId array = expression(check, s->data.call.arguments);
    if (!array || check->terminated)
        return array;
    const NLValueId value = one_result(check, array);
    if (!value)
        return 0;
    if (!nl_heap_array_type(check->context, view(check, array)->type)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, array)->span,
             "HEAP-ARRAY-REQUIRED", "release_heap consumes one HeapArray");
        return 0;
    }
    end_temporary(check, value);
    return add(check, (NLCheckedNodeView){
                          .kind = NL_CHECKED_RELEASE_HEAP,
                          .name = s->data.call.callee,
                          .span = s->span,
                          .type = nl_semantic_unit_type(check->context),
                          .first_argument = array,
                          .argument_count = 1});
}

static NLCheckedNodeId call(Check *check, const NLSyntaxView *syntax,
                            NLTypeId expected_parameter)
{
    const Exchange *const exchange = check->exchange;
    if (exchange && syntax == &exchange->read.view)
        return ordinary_copy_read(check, syntax);
    if (exchange &&
        (syntax == &exchange->replace.view || syntax == &exchange->store.view))
        return call_resolved(
            check, syntax, expected_parameter,
            core_operation(check->context, syntax == &exchange->store.view
                                               ? NL_CHECKED_STORE
                                               : NL_CHECKED_REPLACE));
    const bool assertion =
        equal_name(check, syntax->data.call.callee, "assert");
    const bool reading = equal_name(check, syntax->data.call.callee, "read");
    const bool array_read =
        check->array4_read &&
        syntax == nl_syntax_node_view(check->array4_read->syntax.read);
    const bool copy_read = reading && (check->allocated_slice || !array_read);
    if ((assertion || copy_read) &&
        !unshadowed_call_name(check, syntax->data.call.callee))
        return 0;
    if (qualified_active(check) && !reading) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "UNCHECKED-LOAN-CONFLICT",
             "unknown active referent cannot certify a mutating/call effect");
        return 0;
    }
    NLSemanticContext *const c = check->context;
    if (equal_name(check, syntax->data.call.callee, "deallocate"))
        return allocated_raw(check, syntax, NL_RAW_DEALLOCATE);
    if (syntax->data.call.type)
        return try_heap_array(check, syntax);
    if (equal_name(check, syntax->data.call.callee, "lifetime_domain")) {
        if (syntax->data.call.argument_count != 0) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "ALLOCATED-SOURCE-PROFILE",
                 "lifetime_domain takes no argument");
            return 0;
        }
        NLCheckedNodeId id =
            add(check, (NLCheckedNodeView){.kind = NL_CHECKED_DOMAIN_CREATE,
                                           .span = syntax->span});
        return id != 0 && primitive(check, id, NULL) ? id : 0;
    }
    size_t function_id = 0;
    for (size_t i = 0; i < c->function_count; ++i) {
        if (equal_name(check, syntax->data.call.callee, c->functions[i].name)) {
            function_id = i + 1;
            break;
        }
    }
    if (function_id == 0) {
        if (assertion)
            return core_assertion(check, syntax);
        if (copy_read)
            return ordinary_copy_read(check, syntax);
        const struct {
            const char *name;
            NLCheckedKind kind;
        } spans[] = {{"array_span", NL_CHECKED_ARRAY_SPAN},
                     {"len", NL_CHECKED_SPAN_LENGTH},
                     {"subspan", NL_CHECKED_SUBSPAN},
                     {"element", NL_CHECKED_SPAN_ELEMENT}};
        for (size_t i = 0; i < sizeof(spans) / sizeof(*spans); ++i)
            if (equal_name(check, syntax->data.call.callee, spans[i].name)) {
                if (!unshadowed_call_name(check, syntax->data.call.callee))
                    return 0;
                return array_intrinsic(check, syntax, spans[i].kind);
            }
        if (equal_name(check, syntax->data.call.callee, "copy_elements")) {
            if (!unshadowed_call_name(check, syntax->data.call.callee))
                return 0;
            return copy_elements(check, syntax);
        }
        const struct {
            const char *name;
            NLCheckedKind kind;
        } raw[] = {{"storage_len", NL_CHECKED_STORAGE_LEN},
                   {"storage_read_byte", NL_CHECKED_STORAGE_READ_BYTE},
                   {"storage_write_byte", NL_CHECKED_STORAGE_WRITE_BYTE},
                   {"copy_raw_bytes", NL_CHECKED_COPY_RAW_BYTES}};
        for (size_t i = 0; i < sizeof(raw) / sizeof(*raw); ++i)
            if (equal_name(check, syntax->data.call.callee, raw[i].name)) {
                if (!unshadowed_call_name(check, syntax->data.call.callee))
                    return 0;
                return raw_bytes(check, syntax, raw[i].kind);
            }
        if (equal_name(check, syntax->data.call.callee, "release_heap")) {
            if (!unshadowed_call_name(check, syntax->data.call.callee))
                return 0;
            return release_heap(check, syntax);
        }
        const bool to_byte =
            equal_name(check, syntax->data.call.callee, "byte");
        const bool to_address =
            equal_name(check, syntax->data.call.callee, "addr");
        const bool to_coordinate =
            equal_name(check, syntax->data.call.callee, "uintptr");
        const NLIntegerType *integer =
            nl_integer_type_name(check->source, syntax->data.call.callee);
        if ((integer || to_byte || to_address || to_coordinate) &&
            !unshadowed_call_name(check, syntax->data.call.callee))
            return 0;
        if (to_byte) {
            if (syntax->data.call.argument_count != 1) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->data.call.callee,
                     "P3-ARITY", "byte conversion requires one operand");
                return 0;
            }
            const NLCheckedNodeId arg =
                expression(check, syntax->data.call.arguments);
            if (!arg || check->terminated)
                return arg;
            return local_conversion_result(check, syntax->span, arg,
                                           NL_TYPE_BYTE, true);
        }
        if ((to_address || to_coordinate) && local_address_context(check))
            return local_address(check, syntax, to_address);
        if (nl_integer_representation(integer))
            return ordinary_integer_conversion(check, syntax, integer);
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->data.call.callee,
             "P3-UNKNOWN-CALLEE", "unknown semantic callee");
        return 0;
    }
    const NLCheckedKind operation = c->functions[function_id - 1].kind;
    if ((operation == NL_CHECKED_STORE || operation == NL_CHECKED_REPLACE ||
         operation == NL_CHECKED_SWAP ||
         (check->in_function_body &&
          (operation == NL_CHECKED_INITIALIZE || operation == NL_CHECKED_TAKE ||
           operation == NL_CHECKED_DESTROY))) &&
        !unshadowed_call_name(check, syntax->data.call.callee))
        return 0;
    if (operation == NL_CHECKED_SWAP && syntax->data.call.argument_count == 2 &&
        !other_ref_operand(check, syntax->data.call.arguments))
        return exchange_copies(check, syntax);
    return call_resolved(check, syntax, expected_parameter, function_id);
}

static NLCheckedNodeId source_binding(Check *, const NLSyntaxView *);
static NLCheckedNodeId source_statement(Check *, const NLSyntaxView *);
static NLCheckedNodeId source_block(Check *, const NLSyntaxView *);
static bool avs_type(const NLSemanticContext *c, NLTypeId type)
{
    if (c->types[type - 1].recursive_header && !c->types[type - 1].incomplete)
        return true; /* exactly completed declaration profile, not general
                        aggregate */
    const NLSemanticTypeView t = c->types[type - 1].view;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    return t.kind == NL_TYPE_NOMINAL && t.field_count == 2 && t.is_copy &&
           t.is_discardable && c->types[type - 1].field_types[0] == u8 &&
           c->types[type - 1].field_types[1] == u8;
}

static NLCheckedNodeId aggregate(Check *, const NLSyntaxView *);
static NLCheckedNodeId sum_constructor(Check *, const NLSyntaxView *);
static NLCheckedNodeId array4_constructor(Check *, const NLSyntaxView *);
static NLCheckedNodeId sum_match(Check *, const NLSyntaxView *);
static NLCheckedNodeId source_if(Check *, const NLSyntaxView *);
static NLCheckedNodeId source_loop(Check *, const NLSyntaxView *);
static NLCheckedNodeId source_local_loan(Check *, const NLSyntaxView *);
static NLCheckedNodeId loan(Check *, const NLSyntaxView *);
static NLCheckedNodeId allocated_domain_loan(Check *, const NLSyntaxView *);
static NLCheckedNodeId source_control(Check *, const NLSyntaxView *);

static bool fixed_selection(Check *check, const NLSyntaxView *s,
                            NLAccessSyntax access, NLCheckedField *out)
{
    NLSemanticContext *c = check->context;
    const NLSymbolId symbol =
        lexical_binding(check, s->data.field_designator.base);
    if (symbol == 0 || !nl_fixed_type(c, c->bindings[symbol - 1].view.type) ||
        c->types[c->bindings[symbol - 1].view.type - 1].view.kind ==
            NL_TYPE_ARRAY) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span, "FIELD-PROFILE",
             "field base requires a direct completed product or recursive "
             "local");
        return false;
    }
    const NLSemanticBindingView b = c->bindings[symbol - 1].view;
    const NLSemanticPlaceView p = c->places[b.place - 1];
    if (b.availability != NL_AVAILABLE || !p.live || !p.implicit_local ||
        !p.independent_root || p.parent_aggregate != 0 || p.parent_sum != 0) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-STALE-BASE",
             "field base is not a current live direct lexical local");
        return false;
    }
    size_t index = p.fixed_field_count;
    for (size_t i = 0; i < p.fixed_field_count; ++i)
        if (equal_name(check, s->data.field_designator.field,
                       c->types[b.type - 1].field_names[i]))
            index = i;
    if (index == p.fixed_field_count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-UNKNOWN-FIELD",
             "field is not declared by the selected nominal");
        return false;
    }
    if (nl_recursive_local_type(c, b.type) &&
        index >= c->types[b.type - 1].view.field_count - 1) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "NODE-LINK-FIELD-PROFILE",
             "bounded recursive field surface selects only its declared link");
        return false;
    }
    const NLPlaceId child = p.fixed_fields[index];
    if (!nl_fixed_live(c, child)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-STALE-CHILD",
             "fixed field incarnation has ended");
        return false;
    }
    const NLSemanticPlaceView f = c->places[child - 1];
    *out = (NLCheckedField){.present = true,
                            .dependency_compatible = true,
                            .base = symbol,
                            .nominal = b.type,
                            .type = f.type,
                            .index = index,
                            .parent = b.place,
                            .child = child,
                            .parent_incarnation = p.incarnation,
                            .child_incarnation = f.incarnation,
                            .parent_fact = p.current_fact,
                            .child_fact = f.current_fact,
                            .access = access,
                            .old_value = f.current_value,
                            .payload_occurrence = f.payload_occurrence};
    return true;
}

/* The static projection key is (completed nominal, declaration index), never
 * a C offset. The current fixed-child place is its incarnation-specific site.
 * A ref base is selected before its field label and remains a separate route
 * from a lexical value read. No ptr, implicit dereference or mode promotion. */
/* Draft17.35 selects only the already registered one-link H + two-u8 T
 * unit. This is a source-category check, not a new root or read authority. */
static bool scalar_h_source(const NLSemanticContext *c, NLTypeId h)
{
    if (!nl_recursive_local_type(c, h) || c->types[h - 1].view.field_count != 2)
        return false;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    size_t count = 0;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLTypeEntry *t = &c->types[i];
        if (t->view.kind == NL_TYPE_NOMINAL && !t->incomplete &&
            !t->recursive_header && t->view.field_count == 2 &&
            t->view.is_copy && t->view.is_discardable &&
            t->field_types[0] == u8 && t->field_types[1] == u8)
            ++count;
    }
    return count == 1;
}

/* The declaration index of the label that a projection of a product names. */
static bool product_label(Check *check, const NLSyntaxView *s, NLTypeId product,
                          size_t *index)
{
    const NLTypeEntry *const entry = &check->context->types[product - 1];
    for (*index = 0; *index < entry->view.field_count; ++*index)
        if (equal_name(check, s->data.field_designator.field,
                       entry->field_names[*index]))
            return true;
    fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-UNKNOWN",
         "projection must select a declared field of the referent");
    return false;
}

/* An index that is not a constant leaves several elements that a ref can name.
 * All of them lie in one Array. */
static bool one_of_elements(const NLSemanticContext *c, NLValueId ref)
{
    const NLSemanticValueView v = c->values[ref - 1];
    if (!v.reference_count || c->types[v.type - 1].view.kind != NL_TYPE_REF)
        return false;
    const NLPlaceId root = array_child_root(c, v.references[0].place);
    for (size_t i = 0; i < v.reference_count; ++i)
        if (!root || array_child_root(c, v.references[i].place) != root ||
            v.references[i].scope != v.references[0].scope ||
            v.references[i].occurrence_dependency)
            return false;
    return true;
}

static bool ref_field_selection(Check *check, const NLSyntaxView *s,
                                bool scalar_read, NLCheckedField *out,
                                NLValueId *parent)
{
    NLSemanticContext *c = check->context;
    const NLSymbolId symbol = available(check, s->data.field_designator.base);
    if (symbol == 0)
        return false;
    const NLSemanticBindingView b = c->bindings[symbol - 1].view;
    const NLSemanticTypeView t = c->types[b.type - 1].view;
    const bool product = ordinary_product_ref(c, b.type);
    if (!product && (!check->allocated_slice || t.kind != NL_TYPE_REF ||
                     t.is_exclusive || !nl_recursive_local_type(c, t.target))) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "HEAP-LINK-REF-PROFILE",
             "projection requires an ordinary scoped completed H root ref");
        return false;
    }
    if (!concrete_ref(check, b.value, s->span) ||
        !reference_live(check, b.value, s->span))
        return false;
    const NLSemanticValueView v = c->values[b.value - 1];
    if (!host(check, nl_fixed_dependencies(c), s->span))
        return false;
    const NLSemanticPlaceView p = c->places[v.reference.place - 1];
    /* A product keeps its fields wherever another aggregate holds it. */
    if ((!product && (!p.independent_root || p.parent_aggregate != 0)) ||
        p.parent_sum != 0 ||
        (!product && (!p.placement.region || !p.governing_domain ||
                      !c->regions[p.placement.region - 1].view.live ||
                      !c->domains[p.governing_domain - 1].live)) ||
        p.fixed_field_count != c->types[t.target - 1].view.field_count) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "HEAP-LINK-ROOT-PROFILE",
             "projection requires the current allocated H root");
        return false;
    }
    size_t index = p.fixed_field_count;
    const size_t selectable =
        product ? p.fixed_field_count : p.fixed_field_count - 1;
    for (size_t i = 0; i < selectable; ++i)
        if (equal_name(check, s->data.field_designator.field,
                       c->types[t.target - 1].field_names[i]))
            index = i;
    NLSemanticValueView picked, allocation;
    const bool selected_original =
        check->owner_choice && p.fixed_field_count == 2 &&
        nl_semantic_value_view(c, check->owner_choice->selected, &picked) &&
        picked.field_count == 2 &&
        nl_semantic_value_view(c, picked.fields[0], &allocation) &&
        p.placement.region == allocation.allocation_region &&
        c->types[t.target - 1].field_types[1] ==
            nl_semantic_core_type(c, NL_TYPE_U8);
    /* The exception is an operand of read only. In particular field_read
     * must not expose a naked scalar ref, nor weaken ref<write,H> here. */
    if (!product && index == p.fixed_field_count && scalar_read &&
        t.access == NL_ACCESS_READ &&
        (selected_original || scalar_h_source(c, t.target)) &&
        equal_name(check, s->data.field_designator.field,
                   c->types[t.target - 1].field_names[1]))
        index = 1;
    if (index == p.fixed_field_count) {
        if (product) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-UNKNOWN",
                 "projection must select a declared field of the referent");
            return false;
        }
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "HEAP-LINK-FIELD-PROFILE",
             "projection selects only H's committed recursive link");
        return false;
    }
    const NLPlaceId child = p.fixed_fields[index];
    if (!nl_fixed_live(c, child)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-STALE-CHILD",
             "projected fixed child incarnation has ended");
        return false;
    }
    const NLSemanticPlaceView f = c->places[child - 1];
    *parent = b.value;
    *out = (NLCheckedField){.present = true,
                            .dependency_compatible = true,
                            .base = symbol,
                            .nominal = t.target,
                            .type = f.type,
                            .index = index,
                            .parent = v.reference.place,
                            .child = child,
                            .parent_incarnation = p.incarnation,
                            .child_incarnation = f.incarnation,
                            .parent_fact = p.current_fact,
                            .child_fact = f.current_fact,
                            .access = t.access,
                            .old_value = f.current_value,
                            .payload_occurrence = f.payload_occurrence};
    return true;
}

/* Project a ref that can name one of several products: roots under one Domain
 * that a link reaches, or elements of one Array. */
static NLCheckedNodeId joined_field(Check *check, const NLSyntaxView *s,
                                    NLSemanticBindingView binding,
                                    NLSymbolId symbol)
{
    NLSemanticContext *c = check->context;
    const NLSemanticTypeView parent = c->types[binding.type - 1].view;
    const NLSemanticValueView base = c->values[binding.value - 1];
    if (!reference_live(check, binding.value, s->span) ||
        !host(check, nl_fixed_dependencies(c), s->span))
        return 0;
    size_t index;
    if (!product_label(check, s, parent.target, &index))
        return 0;
    const bool elements = one_of_elements(c, binding.value);
    const NLAccessSyntax access = elements ? parent.access : NL_ACCESS_READ;
    const NLTypeId element = c->types[parent.target - 1].field_types[index];
    NLSemanticValueView projected = {.reference_count = base.reference_count};
    NLReferenceFacts *const alternatives =
        nl_list_draft_references(c, base.reference_count);
    if (!alternatives) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, s->span);
        return 0;
    }
    projected.references = alternatives;
    NLDomainId domain = 0;
    for (size_t i = 0; i < base.reference_count; ++i) {
        NLReferenceFacts ref = base.references[i];
        const NLSemanticPlaceView root = c->places[ref.place - 1];
        const NLDomainId common = elements ? 0 : link_read_origin(c, ref);
        if ((!elements && !common) || (domain && common != domain) ||
            ref.scope != base.references[0].scope ||
            index >= root.fixed_field_count) {
            (void)concrete_ref(check, binding.value, s->span);
            return 0;
        }
        domain = common;
        const NLPlaceId child = root.fixed_fields[index];
        if (!nl_fixed_live(c, child) || c->places[child - 1].type != element) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "FIELD-STALE-CHILD",
                 "projected fixed child incarnation has ended");
            return 0;
        }
        if (conflicts(check, child, PLACE_ACCESS, binding.value, s->span))
            return 0;
        ref.place = child;
        ref.incarnation = c->places[child - 1].incarnation;
        alternatives[i] = ref;
    }
    projected.type =
        compound(check, NL_TYPE_REF, element, access, false, s->span);
    if (!projected.type)
        return 0;
    const NLCheckedNodeId arg =
        binding_argument(check, symbol, 0, s->data.field_designator.base,
                         s->data.field_designator.base);
    if (!arg)
        return 0;
    const NLValueId value = new_value(check, projected, s->span);
    if (!value)
        return 0;
    end_temporary(check, one_result(check, arg));
    return add(check,
               (NLCheckedNodeView){.kind = NL_CHECKED_FIELD_REF,
                                   .span = s->span,
                                   .type = projected.type,
                                   .symbol = symbol,
                                   .first_argument = arg,
                                   .argument_count = 1,
                                   .field = {.present = true,
                                             .dependency_compatible = true,
                                             .base = symbol,
                                             .nominal = parent.target,
                                             .type = element,
                                             .index = index,
                                             .access = access},
                                   .has_reference_result = true,
                                   .lifetime_domain = domain,
                                   .result_count = 1,
                                   .results = {{projected.type, value}}});
}

static NLCheckedNodeId field_ref(Check *check, const NLSyntaxView *s,
                                 bool scalar_read)
{
    NLSemanticContext *c = check->context;
    const NLSymbolId symbol =
        lexical_binding(check, s->data.field_designator.base);
    if (symbol) {
        const NLSemanticBindingView binding = c->bindings[symbol - 1].view;
        if (binding.availability == NL_AVAILABLE &&
            ordinary_product_ref(c, binding.type) &&
            one_of_elements(c, binding.value))
            return joined_field(check, s, binding, symbol);
        if (binding.availability == NL_AVAILABLE && !check->loop &&
            ordinary_product_ref(c, binding.type) &&
            c->types[binding.type - 1].view.access == NL_ACCESS_READ) {
            const NLSemanticValueView value = c->values[binding.value - 1];
            const NLPlaceId first = nl_sem_ref_fact(value, 0).place;
            if (value.reference_count && first && first <= c->place_count &&
                allocated_copy_root(check, c->places[first - 1]))
                return joined_field(check, s, binding, symbol);
        }
    }
    NLCheckedField field;
    NLValueId parent;
    if (!ref_field_selection(check, s, scalar_read, &field, &parent) ||
        conflicts(check, field.child, PLACE_ACCESS, parent, s->span))
        return 0;
    /* Copy exactly the parent's dependency evidence. Fixed projection changes
     * the referent site/type, not scope, permission or authority. Ordinary refs
     * do not implicitly depend on the mutable current ValueFact. */
    NLSemanticValueView projected = c->values[parent - 1];
    projected.type =
        compound(check, NL_TYPE_REF, field.type, field.access, false, s->span);
    if (projected.type == 0)
        return 0;
    projected.reference.place = field.child;
    projected.reference.incarnation = field.child_incarnation;
    const NLCheckedNodeId arg =
        binding_argument(check, field.base, 0, s->data.field_designator.base,
                         s->data.field_designator.base);
    if (arg == 0)
        return 0;
    const NLValueId value = new_value(check, projected, s->span);
    if (value == 0)
        return 0;
    end_temporary(check, one_result(check, arg));
    const NLSemanticPlaceView root = c->places[field.parent - 1];
    return add(check, (NLCheckedNodeView){
                          .kind = NL_CHECKED_FIELD_REF,
                          .span = s->span,
                          .type = projected.type,
                          .symbol = field.base,
                          .first_argument = arg,
                          .argument_count = 1,
                          .field = field,
                          .has_reference_result = true,
                          .reference_result = projected.reference,
                          .lifetime_place = field.parent,
                          .lifetime_incarnation = field.parent_incarnation,
                          .lifetime_domain = root.governing_domain,
                          .lifetime_range = root.placement,
                          .result_count = 1,
                          .results = {{projected.type, value}}});
}

static NLCheckedNodeId unchecked_link_read(Check *check, const NLSyntaxView *s,
                                           const NLSyntaxView *operand)
{
    NLUncheckedProof *p = nl_h_unchecked_build(check->artifact);
    if (!p || !p->has_pointer || !p->has_read || !p->read.assumed_conditions)
        return 0;
    const NLSymbolId symbol =
        available(check, operand->data.field_designator.base);
    if (!symbol)
        return 0;
    NLSemanticContext *c = check->context;
    const NLValueId ref = c->bindings[symbol - 1].view.value;
    if (ref != p->read.reference_value)
        return 0;
    if (!qualified_active(check) || p->read.read ||
        !scope_active(c, p->read.scope)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "UNCHECKED-READ-SCOPE",
             "qualified read needs its real live loan");
        return 0;
    }
    NLPlaceId target = 0;
    const NLCheckStatus event = nl_unchecked_domain_target(
        c, p->read.target_type, p->read.domain, &target);
    if (event != NL_CHECK_OK || target != p->read.conditional_target ||
        c->places[target - 1].incarnation != p->read.conditional_incarnation) {
        fail(check, event == NL_CHECK_OK ? NL_CHECK_SEMANTIC_ERROR : event,
             s->span, "UNCHECKED-READ-EVENT", "conditional anchor changed");
        return 0;
    }
    const NLTypeEntry *type = &c->types[p->read.target_type - 1];
    size_t index = type->view.field_count;
    for (size_t i = 0; i < type->view.field_count; ++i)
        if (equal_name(check, operand->data.field_designator.field,
                       type->field_names[i]))
            index = i;
    if (index >= type->view.field_count ||
        (index != 0 &&
         !(index == 1 && scalar_h_source(c, p->read.target_type)))) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand->span,
             "UNCHECKED-READ-FIELD", "only selected H read projections");
        return 0;
    }
    const NLTypeId field_type = type->field_types[index];
    if (!c->types[field_type - 1].view.is_copy ||
        !c->types[field_type - 1].view.is_discardable) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand->span,
             "UNCHECKED-READ-COPY", "read result must be a selected free Copy");
        return 0;
    }
    NLValueId actual_copy = 0;
    if (!host(check, nl_sem_copy_value(c, ref, &actual_copy), operand->span))
        return 0;
    const NLCheckedNodeId arg =
        add(check, (NLCheckedNodeView){
                       .kind = NL_CHECKED_IDENTIFIER,
                       .span = operand->data.field_designator.base,
                       .type = c->values[ref - 1].type,
                       .symbol = symbol,
                       .value_use = NL_VALUE_COPIED,
                       .result_count = 1,
                       .results = {{c->values[ref - 1].type, actual_copy}}});
    if (!arg)
        return 0;
    const NLTypeId projected_type = compound(check, NL_TYPE_REF, field_type,
                                             NL_ACCESS_READ, false, s->span);
    if (!projected_type)
        return 0;
    const NLValueId projection =
        new_value(check,
                  (NLSemanticValueView){.type = projected_type,
                                        .reference = {.scope = p->read.scope}},
                  operand->span);
    if (!projection)
        return 0;
    /* Only type/index/access shape is public here. present/parent/old_value
     * remain absent: conditional target is NOT a normal checked field fact. */
    const NLCheckedField shape = {.base = symbol,
                                  .nominal = p->read.target_type,
                                  .type = field_type,
                                  .index = index,
                                  .access = NL_ACCESS_READ};
    const NLCheckedNodeId projected = add(
        check, (NLCheckedNodeView){.kind = NL_CHECKED_FIELD_REF,
                                   .span = operand->span,
                                   .type = projected_type,
                                   .symbol = symbol,
                                   .field = shape,
                                   .first_argument = arg,
                                   .argument_count = 1,
                                   .result_count = 1,
                                   .results = {{projected_type, projection}}});
    if (!projected)
        return 0;
    const NLValueId value =
        new_value(check, (NLSemanticValueView){.type = field_type}, s->span);
    if (!value)
        return 0;
    end_temporary(check, actual_copy);
    end_temporary(check, projection);
    const NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_LINK_READ,
                                       .span = s->span,
                                       .type = field_type,
                                       .field = shape,
                                       .first_argument = projected,
                                       .argument_count = 1,
                                       .value_use = NL_VALUE_COPIED,
                                       .result_count = 1,
                                       .results = {{field_type, value}}});
    if (id) {
        p->read.projection = projected;
        p->read.read = id;
        p->read.read_value = value;
    }
    return id;
}

static NLCheckedNodeId link_read(Check *check, const NLSyntaxView *s,
                                 const NLSyntaxView *operand)
{
    const NLCheckedNodeId qualified = unchecked_link_read(check, s, operand);
    if (qualified || check->status != NL_CHECK_OK)
        return qualified;
    const NLCheckedNodeId projected = field_ref(check, operand, true);
    if (projected == 0)
        return 0;
    const NLCheckedNodeView ref = *view(check, projected);
    const NLTypeId expected = compound(check, NL_TYPE_REF, ref.field.type,
                                       NL_ACCESS_READ, false, s->span);
    if (expected == 0 || parameter_match(check, projected, expected) == 0)
        return 0;
    NLSemanticContext *c = check->context;
    const bool capture = captured_nodes(check) &&
                         c->types[ref.field.nominal - 1].view.field_count == 4;
    if (capture &&
        !host(check,
              nl_captured_read_begin(check->artifact, NL_CHECKED_LINK_READ, c),
              s->span))
        return 0;
    NLValueId copy = 0;
    if (ref.reference_result.assumed)
        copy = unknown_product_member(check, ref.field.type, s->span, 0);
    else if (!host(check, nl_sem_copy_value(c, ref.field.old_value, &copy),
                   s->span))
        return 0;
    if (!copy)
        return 0;
    end_temporary(check, ref.results[0].value);
    const NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_LINK_READ,
                                       .span = s->span,
                                       .type = ref.field.type,
                                       .first_argument = projected,
                                       .argument_count = 1,
                                       .field = ref.field,
                                       .value_use = NL_VALUE_COPIED,
                                       .result_count = 1,
                                       .results = {{ref.field.type, copy}}});
    if (id && ref.field.type == nl_semantic_core_type(c, NL_TYPE_U8) &&
        check->scalar_h_read)
        *check->scalar_h_read = true;
    if (capture && id &&
        !host(check, nl_captured_read_end(check->artifact, id, c), s->span))
        return 0;
    return id;
}

/* Definition checking can inspect the declared formal and the referent it
 * stands for. Invocation replay must still verify the actual scoped place. */
static bool caller_formal(const Check *check, size_t index,
                          NLSemanticValueView *formal)
{
    const NLSemanticContext *c = check->context;
    NLSemanticBindingView binding;
    if (!nl_semantic_binding_view(c, check->function_binding_floor + index + 1,
                                  &binding) ||
        !nl_semantic_value_view(c, binding.value, formal))
        return false;
    const NLReferenceFacts first = nl_sem_ref_fact(*formal, 0);
    return first.place != 0 && first.place <= check->function_place_floor &&
           first.scope <= check->function_scope_floor;
}

static bool scoped_formal(const Check *check, size_t index,
                          NLSemanticValueView *formal)
{
    const NLSemanticContext *c = check->context;
    NLSemanticBindingView binding;
    if (nl_semantic_binding_view(c, check->function_binding_floor + index + 1,
                                 &binding) &&
        nl_span_option_type(c, binding.type))
        return nl_semantic_value_view(
            c, nl_span_option_payload(c->values[binding.value - 1]), formal);
    return caller_formal(check, index, formal) &&
           !formal->reference.occurrence_dependency;
}

static bool symbolic_ref_formal(const Check *check, NLTypeId type,
                                NLReferenceFacts reference)
{
    const NLSemanticContext *c = check->context;
    if (!check->definition || !check->body_function ||
        check->body_function > c->function_count ||
        reference.occurrence_dependency)
        return false;
    const NLFunctionEntry *function = &c->functions[check->body_function - 1];
    for (size_t i = 0; i < function->count; ++i) {
        NLSemanticValueView formal;
        if (function->parameters[i] == type &&
            scoped_formal(check, i, &formal) &&
            formal.reference.place == reference.place &&
            formal.reference.incarnation == reference.incarnation &&
            formal.reference.scope == reference.scope)
            return true;
    }
    return false;
}

/* An abstract definition and an actual body both have their own formals.
 * A span or a Copy of a formal retains the formal's source loan. */
static bool aggregate_formal_loan(const Check *check, NLTypeId target,
                                  NLAccessSyntax access, NLReferenceFacts ref)
{
    const NLSemanticContext *c = check->context;
    if (!check->body_function || check->body_function > c->function_count ||
        !ref.scope || ref.occurrence_dependency)
        return false;
    const NLFunctionEntry *function = &c->functions[check->body_function - 1];
    for (size_t i = 0; i < function->count; ++i) {
        NLTypeId type = function->parameters[i];
        if (nl_span_option_type(c, type))
            type = c->types[type - 1].option_target;
        const NLSemanticTypeView parameter = c->types[type - 1].view;
        NLSemanticValueView formal;
        const bool whole =
            ordinary_aggregate_ref(c, type) && parameter.target == target;
        const bool part = span_type(c, type) &&
                          nl_fixed_array_type(c, target) &&
                          c->types[target - 1].view.target == parameter.target;
        if ((whole || part) && parameter.access == access &&
            scoped_formal(check, i, &formal) && !formal.reference_count &&
            formal.reference.place == ref.place &&
            formal.reference.incarnation == ref.incarnation &&
            formal.reference.scope == ref.scope)
            return true;
    }
    return false;
}

/* A heap array in a product is lent with the product. */
static bool heap_field_place(const NLSemanticContext *c,
                             NLSemanticPlaceView place)
{
    if (!nl_heap_array_type(c, place.type) || !place.parent_aggregate)
        return false;
    const NLSemanticPlaceView whole = c->places[place.parent_aggregate - 1];
    return whole.independent_root && !whole.parent_aggregate &&
           !whole.parent_sum && nl_ordinary_copy_product_type(c, whole.type);
}

static bool array_formal_loan(const Check *check, NLTypeId backing,
                              NLAccessSyntax access, NLReferenceFacts ref)
{
    const NLSemanticContext *c = check->context;
    const NLSemanticPlaceView place = c->places[ref.place - 1];
    if (aggregate_formal_loan(check, backing, access, ref))
        return true;
    if (!heap_field_place(c, place))
        return false;
    ref.place = place.parent_aggregate;
    ref.incarnation = place.parent_incarnation;
    return aggregate_formal_loan(check, c->places[ref.place - 1].type, access,
                                 ref);
}

static int ref_order(NLReferenceFacts, NLReferenceFacts);

/* The caller lent this very element, or the one around this field. It is one
 * of several where the caller could not tell which. */
static bool element_formal(const Check *check, NLReferenceFacts ref)
{
    const NLSemanticContext *c = check->context;
    if (!check->body_function || check->body_function > c->function_count)
        return false;
    const NLFunctionEntry *function = &c->functions[check->body_function - 1];
    for (NLSemanticPlaceView place = c->places[ref.place - 1];;
         place = c->places[ref.place - 1]) {
        for (size_t i = 0; i < function->count; ++i) {
            NLSemanticValueView formal;
            if (c->types[function->parameters[i] - 1].view.kind !=
                    NL_TYPE_REF ||
                !scoped_formal(check, i, &formal))
                continue;
            for (size_t k = 0; k < nl_sem_ref_count(formal); ++k)
                if (ref_order(nl_sem_ref_fact(formal, k), ref) == 0)
                    return true;
        }
        if (!place.parent_aggregate)
            return false;
        ref.place = place.parent_aggregate;
        ref.incarnation = place.parent_incarnation;
    }
}

/* A payload ref can enter a function as a formal. Follow the already
 * validated payload chain to the exact capability that the caller passed. */
static bool payload_formal_loan(const Check *check, NLReferenceFacts ref,
                                NLAccessSyntax access)
{
    const NLSemanticContext *c = check->context;
    if (!check->body_function || check->body_function > c->function_count)
        return false;
    const NLFunctionEntry *function = &c->functions[check->body_function - 1];
    while (c->places[ref.place - 1].parent_sum) {
        for (size_t i = 0; i < function->count; ++i) {
            const NLSemanticTypeView type =
                c->types[function->parameters[i] - 1].view;
            NLSemanticValueView formal;
            if (type.kind == NL_TYPE_REF && !type.is_exclusive &&
                type.access == access && caller_formal(check, i, &formal) &&
                !formal.reference_count &&
                formal.reference.place == ref.place &&
                formal.reference.incarnation ==
                    c->places[ref.place - 1].incarnation &&
                formal.reference.scope == ref.scope &&
                formal.reference.occurrence_dependency ==
                    c->places[c->places[ref.place - 1].parent_sum - 1]
                        .payload_occurrence)
                return true;
        }
        ref.place = c->places[ref.place - 1].parent_sum;
        ref.scope = c->scopes[ref.scope - 1].parent;
    }
    return false;
}

static NLPlaceId ordinary_sum_loan_root(const Check *check,
                                        NLReferenceFacts ref,
                                        NLAccessSyntax access)
{
    const NLSemanticContext *c = check->context;
    NLReferenceFacts origin;
    if (!nl_ordinary_sum_loan_origin(c, ref, &origin))
        return 0;
    const NLSemanticPlaceView root = c->places[origin.place - 1];
    if ((root.implicit_local && check->in_source_loan) ||
        payload_formal_loan(check, ref, access))
        return origin.place;
    return (root.implicit_local || check->definition) &&
                   aggregate_formal_loan(check, root.type, access, origin)
               ? origin.place
               : 0;
}

static bool symbolic_scalar_writer(const Check *check, NLPlaceId place)
{
    const NLSemanticContext *c = check->context;
    if (!check->definition || !check->body_function ||
        check->body_function > c->function_count ||
        place > check->function_place_floor)
        return false;
    const NLFunctionEntry *function = &c->functions[check->body_function - 1];
    for (size_t i = 0; i < function->count; ++i) {
        const NLTypeId type = function->parameters[i];
        NLSemanticValueView formal;
        if (ordinary_scalar_ref(c, type) &&
            c->types[type - 1].view.access == NL_ACCESS_WRITE &&
            scoped_formal(check, i, &formal) && formal.reference.writable &&
            formal.reference.place == place &&
            formal.reference.incarnation == c->places[place - 1].incarnation)
            return true;
    }
    return false;
}

static NLValueId join_read_candidates(Check *, const NLSemanticValueView *,
                                      NLSourceSpan);

/* Nobody can take a heap array out of its place or exchange it there. */
static bool heap_array_stays(Check *check, NLTypeId place, NLSourceSpan span)
{
    if (!check->context->types[place - 1].view.owns_heap)
        return true;
    fail(check, NL_CHECK_SEMANTIC_ERROR, span, "HEAP-ARRAY-EXCHANGE",
         "a heap array cannot be read, replaced, stored or swapped in place");
    return false;
}

static bool shared_payload(Check *check, NLValueId ref, NLSourceSpan span)
{
    const NLSemanticContext *c = check->context;
    const NLSemanticTypeView type = c->types[c->values[ref - 1].type - 1].view;
    return type.kind != NL_TYPE_REF ||
           heap_array_stays(check, type.target, span);
}

static NLCheckedNodeId ordinary_copy_read(Check *check, const NLSyntaxView *s)
{
    if (s->data.call.argument_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P3-ARITY",
             "read requires one reference operand");
        return 0;
    }
    const NLSyntaxView *operand = nl_syntax_node_view(s->data.call.arguments);
    /* The legacy link projection supplies its own checked field evidence. */
    if (check->allocated_slice && operand &&
        operand->kind == NL_SYNTAX_FIELD_DESIGNATOR &&
        !ordinary_product_ref_field(check, operand))
        return link_read(check, s, operand);

    /* Keep this operand as the read's single checked argument, including
     * any effects of evaluating a temporary ref. */
    const NLCheckedNodeId arg = expression(check, s->data.call.arguments);
    if (!arg || check->terminated)
        return arg;
    const NLValueId ref = one_result(check, arg);
    if (!ref)
        return 0;
    NLSemanticContext *c = check->context;
    const NLSemanticTypeView type = c->types[c->values[ref - 1].type - 1].view;
    const NLSourceSpan span = view(check, arg)->span;
    if (type.kind != NL_TYPE_REF || type.is_exclusive) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P3-READ-REF-REQUIRED",
             "read requires an ordinary ref with read access");
        return 0;
    }
    if (!reference_live(check, ref, span) || !shared_payload(check, ref, span))
        return 0;
    const NLSemanticValueView capability = c->values[ref - 1];
    const NLReferenceFacts reference = nl_sem_ref_fact(capability, 0);
    const NLPlaceId referent = reference.place;
    const NLSemanticPlaceView place = c->places[referent - 1];
    const bool allocated_copy = allocated_copy_root(check, place);
    const bool ordinary_product = ordinary_product_place(c, place);
    NLPlaceId array_root = array_child_root(c, referent);
    if (array_root && !check->in_source_loan) {
        NLReferenceFacts root = reference;
        root.place = array_root;
        root.incarnation = c->places[array_root - 1].incarnation;
        if (!array_formal_loan(check, c->places[array_root - 1].type,
                               type.access, root) &&
            !element_formal(check, reference))
            array_root = 0;
    }
    NLDomainId link_domain = 0;
    bool linked_read = type.access == NL_ACCESS_READ &&
                       capability.reference_count && !check->loop &&
                       !array_root;
    for (size_t i = 0; linked_read && i < capability.reference_count; ++i) {
        const NLReferenceFacts origin = capability.references[i];
        const NLDomainId domain = link_read_origin(c, origin);
        linked_read = domain && (!link_domain || link_domain == domain) &&
                      origin.scope == reference.scope;
        link_domain = domain;
    }
    if (!array_root && !linked_read && !concrete_ref(check, ref, span))
        return 0;
    for (size_t i = 1; i < capability.reference_count; ++i) {
        const NLReferenceFacts other = capability.references[i];
        if ((!linked_read && array_child_root(c, other.place) != array_root) ||
            other.scope != reference.scope ||
            conflicts(check, other.place, PLACE_ACCESS, ref, span)) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
                 "SPAN-READ-IDENTITY",
                 "element may refer to a different Array loan");
            return 0;
        }
    }
    const bool sum_loan = ordinary_sum_loan_root(check, reference, type.access);
    if (!array_root && !sum_loan && !allocated_copy && !ordinary_product &&
        !linked_read && !lexical_scalar_root(c, place) &&
        !symbolic_domain_root(check, place) &&
        !(unplaced_independent_root(place) &&
          ordinary_scalar_ref(c, capability.type) &&
          symbolic_ref_formal(check, capability.type, reference))) {
        if (check->allocated_slice)
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                 "HEAP-LINK-READ-PROFILE",
                 "allocated read requires a Copy root ref or a supported link "
                 "projection");
        else
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                 "LOCAL-READ-PROFILE",
                 "ordinary integer read requires a current lexical root");
        return 0;
    }
    if (conflicts(check, referent, PLACE_ACCESS, ref, span))
        return 0;
    NLValueId copy = 0;
    if (linked_read && !reference.assumed)
        copy = join_read_candidates(check, &capability, s->span);
    else if (capability.reference_count || reference.assumed)
        copy = unknown_product_member(check, place.type, s->span, 0);
    else if (!host(check, nl_sem_copy_value(c, place.current_value, &copy),
                   s->span))
        return 0;
    if (!copy)
        return 0;
    bool found = false;
    for (size_t i = 0;
         !linked_read && !reference.assumed && i < capability.reference_count;
         ++i)
        if (!fold_bounds(
                check, copy, &found, c,
                c->places[capability.references[i].place - 1].current_value,
                s->span))
            return 0;
    const NLSemanticValueView value = c->values[copy - 1];
    end_temporary(check, ref);
    return add(check, (NLCheckedNodeView){
                          .kind = NL_CHECKED_LINK_READ,
                          .span = s->span,
                          .name = s->data.call.callee,
                          .type = place.type,
                          .first_argument = arg,
                          .argument_count = 1,
                          .value_use = NL_VALUE_COPIED,
                          .result_count = 1,
                          .results = {{place.type, copy}},
                          .has_scalar_result = value.scalar_known,
                          .scalar_result = {place.type, value.scalar_known,
                                            value.scalar_value}});
}

static NLCheckedNodeId field_read(Check *check, const NLSyntaxView *s)
{
    NLSemanticContext *c = check->context;
    const NLSymbolId base =
        lexical_binding(check, s->data.field_designator.base);
    if (base != 0 &&
        (ordinary_product_ref(c, c->bindings[base - 1].view.type) ||
         (check->allocated_slice &&
          c->types[c->bindings[base - 1].view.type - 1].view.kind ==
              NL_TYPE_REF)))
        return field_ref(check, s, false);
    NLCheckedField evidence;
    if (!fixed_selection(check, s, NL_ACCESS_READ, &evidence))
        return 0;
    if (conflicts(check, evidence.child, PLACE_ACCESS, 0, s->span) ||
        !heap_array_stays(check, evidence.type, s->span))
        return 0;
    NLValueId copy;
    if (!host(check, nl_sem_copy_value(c, evidence.old_value, &copy), s->span))
        return 0;
    const NLSemanticValueView v = c->values[copy - 1];
    const NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_FIELD_READ,
                                       .span = s->span,
                                       .type = evidence.type,
                                       .symbol = evidence.base,
                                       .value_use = NL_VALUE_COPIED,
                                       .field = evidence,
                                       .result_count = 1,
                                       .results = {{evidence.type, copy}},
                                       .has_scalar_result = v.scalar_known,
                                       .scalar_result = {v.type, v.scalar_known,
                                                         v.scalar_value}});
    if (id != 0 &&
        !host(check, nl_if_field_event(check->artifact, id, c), s->span))
        return 0;
    if (id != 0 && check->capture_copy_body &&
        !host(check, nl_copy_body_event(check->artifact, id, c, false),
              s->span))
        return 0;
    return id;
}

/* Parse the mathematical decimal payload against its exact type's range
 * before multiplying or adding. */
static NLCheckedNodeId typed_literal(Check *check, const NLSyntaxView *syntax)
{
    const bool quantity = syntax->kind == NL_SYNTAX_USIZE_LITERAL;
    const bool wide = syntax->kind == NL_SYNTAX_U16_LITERAL;
    const bool general = syntax->kind == NL_SYNTAX_INTEGER_LITERAL;
    const bool negative = general && syntax->data.integer_literal.negative;
    const NLIntegerType *integer =
        general ? nl_integer_type_name(check->source,
                                       syntax->data.integer_literal.type)
                : nl_integer_kind(quantity ? NL_TYPE_USIZE
                                  : wide   ? NL_TYPE_U16
                                           : NL_TYPE_U8);
    const NLSourceSpan payload = general ? syntax->data.integer_literal.digits
                                 : quantity ? syntax->data.usize_digits
                                 : wide     ? syntax->data.u16_digits
                                            : syntax->data.u8_digits;
    if (!integer) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, syntax->span);
        return 0;
    }
    const NLTypeId type = integer_type(check, integer, syntax->span);
    size_t value;
    if (!type)
        return 0;
    if (!nl_integer_payload(integer, check->source, payload, negative,
                            &value)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             general    ? "INTEGER-LITERAL-RANGE"
             : quantity ? "USIZE-LITERAL-RANGE"
             : wide     ? "U16-LITERAL-RANGE"
                        : "V1-U8-LITERAL-RANGE",
             "decimal literal is outside the specified integer type's range");
        return 0;
    }
    const NLValueId package = new_value(
        check,
        (NLSemanticValueView){
            .type = type, .scalar_known = true, .scalar_value = value},
        syntax->span);
    if (!package)
        return 0;
    return add(check,
               (NLCheckedNodeView){.kind = general ? NL_CHECKED_INTEGER_LITERAL
                                           : quantity ? NL_CHECKED_USIZE_LITERAL
                                           : wide     ? NL_CHECKED_U16_LITERAL
                                                      : NL_CHECKED_U8_LITERAL,
                                   .span = syntax->span,
                                   .type = type,
                                   .result_count = 1,
                                   .results = {{type, package}},
                                   .has_scalar_result = true,
                                   .scalar_result = {type, true, value}});
}

static const NLIntegerType *checked_integer(const NLSemanticContext *c,
                                            NLTypeId type)
{
    NLSemanticTypeView t;
    return nl_semantic_type_view(c, type, &t) ? nl_integer_kind(t.kind) : NULL;
}

/* The older quantity consumers share the usize diagnostics and receipts.
 * Fixed-width operators have their own exact-type check. */
static bool fixed_width_operands(const NLSemanticContext *c, NLTypeId left,
                                 NLTypeId right)
{
    const NLTypeId quantity = nl_semantic_core_type(c, NL_TYPE_USIZE);
    return left != quantity && right != quantity &&
           (checked_integer(c, left) || checked_integer(c, right));
}

static bool quantity_atom(const NLCheckedNodeView *value)
{
    return value->kind == NL_CHECKED_IDENTIFIER ||
           value->kind == NL_CHECKED_USIZE_LITERAL;
}

static const NLIntegerGuard *excluding_guard(const Check *check,
                                             const NLCheckedNodeView *operand,
                                             size_t excluded)
{
    for (const IntegerGuardPath *p = check->integer_guard_path; p; p = p->outer)
        if (nl_integer_guard_excludes(&p->guard, check->artifact,
                                      check->context, operand, excluded))
            return &p->guard;
    return NULL;
}

static bool integer_excluded(Check *check, NLCheckedNodeId operand,
                             NLSemanticValueView value,
                             const NLIntegerType *type, uint64_t excluded)
{
    return nl_integer_carried_exclusion(type, value, (size_t)excluded) ||
           excluding_guard(check, view(check, operand), (size_t)excluded);
}

static bool logical_right_not_evaluated(const Check *check)
{
    for (const IntegerGuardPath *p = check->integer_guard_path; p; p = p->outer)
        if (nl_integer_guard_unentered(&p->guard, check->context))
            return true;
    return false;
}

static bool ordinary_usize_arithmetic_entry(const Check *check)
{
    const LoopControl *loop = check->loop;
    /* The selected arithmetic entry excludes the separate unit and memory
     * loop profiles. An eligible expression still needs its own facts. */
    return !loop || (ordinary_loop_entry(loop) && !check->recursive_grant);
}

static bool integer_interval_precondition(Check *check,
                                          const NLIntegerType *type,
                                          NLIntegerOp op, NLCheckedNodeId left,
                                          NLCheckedNodeId right,
                                          NLSemanticValueView a,
                                          NLSemanticValueView b)
{
    NLIntegerRange lhs = nl_integer_type_range(type), rhs = lhs;
    const NLCheckedFragment *owner = check->artifact;
    const NLSemanticContext *world = check->context;
    const NLCheckedNodeView *lhs_node = view(check, left);
    const NLCheckedNodeView *rhs_node = view(check, right);
    if (!integer_range_on_path(check, owner, lhs_node, NULL, &lhs) ||
        !integer_range_on_path(check, owner, rhs_node, NULL, &rhs))
        return false;

    if (nl_integer_arithmetic_range_fits(type, op,
                                         nl_integer_value_range(type, a, lhs),
                                         nl_integer_value_range(type, b, rhs)))
        return true;
    if (op == NL_INTEGER_SUB && type->family == NL_INTEGER_UNSIGNED &&
        integer_order_on_path(check, rhs_node, lhs_node, false))
        return true;
    if (check->status != NL_CHECK_OK)
        return false;
    if (!nl_integer_expression_range(owner, world, left, type,
                                     checked_expression_range, check, &lhs) ||
        !nl_integer_expression_range(owner, world, right, type,
                                     checked_expression_range, check, &rhs)) {
        return host(check, NL_CHECK_OUT_OF_MEMORY, lhs_node->span);
    }
    if (nl_integer_arithmetic_range_fits(type, op,
                                         nl_integer_value_range(type, a, lhs),
                                         nl_integer_value_range(type, b, rhs)))
        return true;
    bool fits;
    if (check->status != NL_CHECK_OK)
        return false;
    if (!nl_integer_linear_arithmetic(owner, world, type, op, left, right,
                                      checked_path(check), &fits))
        return host(check, NL_CHECK_OUT_OF_MEMORY, lhs_node->span);
    return fits;
}

static bool
integer_precondition_on_path(Check *check, const NLIntegerType *type,
                             NLIntegerOp op, NLIntegerEvaluation status,
                             NLCheckedNodeId left, NLCheckedNodeId right,
                             NLSemanticValueView a, NLSemanticValueView b)
{
    if (status == NL_INTEGER_PROVEN || status == NL_INTEGER_FORBIDDEN ||
        !nl_integer_arithmetic(op) || !nl_integer_operand_bits_fit(type, a) ||
        !nl_integer_operand_bits_fit(type, b))
        return false;
    if (nl_integer_unentered(a) || nl_integer_unentered(b) ||
        logical_right_not_evaluated(check))
        return true;
    const bool bounded = nl_integer_bounded_arithmetic(op);
    const bool usize = type->kind == NL_TYPE_USIZE;
    if (usize && !ordinary_usize_arithmetic_entry(check))
        return false;
    if (bounded || usize) {
        if (integer_interval_precondition(check, type, op, left, right, a, b))
            return true;
        if (bounded || check->status != NL_CHECK_OK)
            return false;
    }
    /* The legacy exclusion fallback keeps its function-body scope. An
     * ordinary source fragment can already prove the interval above. */
    if (usize && (!check->in_function_body || check->recursive_grant))
        return false;
    return nl_integer_divrem_can_use_guard(type, op, status, a, b) &&
           ((b.scalar_known && b.scalar_value) ||
            integer_excluded(check, right, b, type, 0)) &&
           (!nl_integer_needs_quotient_guard(type, op, a, b) ||
            integer_excluded(check, left, a, type, nl_integer_sign(type)) ||
            integer_excluded(check, right, b, type, nl_integer_mask(type)));
}

static NLCheckedNodeId usize_division_failure(Check *check, NLSourceSpan span,
                                              bool remainder, bool zero)
{
    if (zero)
        fail(check, NL_CHECK_SEMANTIC_ERROR, span,
             remainder ? "USIZE-REMAINDER-ZERO" : "USIZE-DIVISION-ZERO",
             "usize divisor must be nonzero");
    else
        unproved(check, span, "USIZE-DIVISION-NONZERO",
                 "the evaluated divisor needs a nonzero proof");
    return 0;
}

static NLCheckedNodeId
integer_binary_result(Check *check, const NLSyntaxView *syntax,
                      NLCheckedNodeId left, NLCheckedNodeId right,
                      NLTypeId type, bool known, size_t bits)
{
    const NLSourceSpan operator= syntax->data.equality.operator_span;
    const NLValueId value = new_value(
        check,
        (NLSemanticValueView){
            .type = type, .scalar_known = known, .scalar_value = bits},
        syntax->span);
    if (!value)
        return 0;
    end_temporary(check, view(check, left)->results[0].value);
    end_temporary(check, view(check, right)->results[0].value);
    view(check, left)->next_argument = right;
    return add(check,
               (NLCheckedNodeView){.kind = NL_CHECKED_INTEGER_BINARY,
                                   .span = syntax->span,
                                   .name = operator,
                                   .type = type,
                                   .first_argument = left,
                                   .argument_count = 2,
                                   .result_count = 1,
                                   .results = {{type, value}},
                                   .has_scalar_result = true,
                                   .scalar_result = {type, known, bits}});
}

static NLCheckedNodeId integer_binary(Check *check, const NLSyntaxView *syntax,
                                      NLCheckedNodeId left,
                                      NLCheckedNodeId right)
{
    const NLSourceSpan operator= syntax->data.equality.operator_span;
    const NLCheckedNodeView lhs = *view(check, left), rhs = *view(check, right);
    NLSemanticContext *c = check->context;
    const NLIntegerType *integer = checked_integer(c, lhs.type);
    if (check->terminated || !integer || lhs.type != rhs.type ||
        lhs.result_count != 1 || rhs.result_count != 1 ||
        lhs.results[0].type != lhs.type || rhs.results[0].type != rhs.type) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, operator, "INTEGER-OPERAND-TYPE",
             "integer operands must have the same exact type");
        return 0;
    }
    const NLSemanticValueView a = c->values[lhs.results[0].value - 1];
    const NLSemanticValueView b = c->values[rhs.results[0].value - 1];
    if (a.dependencies != NL_DEPENDENCY_FREE ||
        b.dependencies != NL_DEPENDENCY_FREE || a.value_dependency_count ||
        b.value_dependency_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operator,
             "INTEGER-DEPENDENCY-PRECISION",
             "integer operands need dependency-free values");
        return 0;
    }
    const NLIntegerOp op = nl_integer_read_op(check->source, operator);
    bool known;
    size_t bits;
    check->proof_limited = false;
    NLIntegerEvaluation result =
        nl_integer_eval(integer, op, a, b, &known, &bits);
    if (integer_precondition_on_path(check, integer, op, result, left, right, a,
                                     b)) {
        known = false;
        bits = 0;
        result = NL_INTEGER_PROVEN;
    }
    if (check->status != NL_CHECK_OK)
        return 0;
    if (result != NL_INTEGER_PROVEN) {
        if (integer->kind == NL_TYPE_USIZE && nl_integer_divrem(op) &&
            (result == NL_INTEGER_UNPROVEN ||
             result == NL_INTEGER_ZERO_DIVISOR))
            return usize_division_failure(check, operator, op == NL_INTEGER_REM,
                                          result == NL_INTEGER_ZERO_DIVISOR);
        if (result == NL_INTEGER_UNPROVEN) {
            unproved(check, operator, "INTEGER-ARITHMETIC-PRECISION",
                     "the integer arithmetic precondition cannot be proved");
            return 0;
        }
        fail(check, NL_CHECK_SEMANTIC_ERROR, operator,
             result == NL_INTEGER_FORBIDDEN      ? "INTEGER-OPERATOR-TYPE"
             : result == NL_INTEGER_ZERO_DIVISOR ? "INTEGER-DIVISOR-ZERO"
                                                 : "INTEGER-ARITHMETIC-RANGE",
             result == NL_INTEGER_FORBIDDEN
                 ? "operation is not selected for this integer type"
             : result == NL_INTEGER_ZERO_DIVISOR
                 ? "the divisor must be nonzero"
                 : "the mathematical result is outside the integer type's "
                   "range");
        return 0;
    }
    return integer_binary_result(check, syntax, left, right,
                                 nl_integer_comparison(op)
                                     ? nl_semantic_core_type(c, NL_TYPE_BOOL)
                                     : lhs.type,
                                 known, bits);
}

/* The left operand is a fixed-width unsigned value and the count a usize
 * below its width. The count is never converted to the other type. */
static NLCheckedNodeId integer_shift(Check *check, const NLSyntaxView *syntax)
{
    const NLSourceSpan operator= syntax->data.equality.operator_span;
    const NLIntegerOp op = nl_integer_read_op(check->source, operator);
    const NLCheckedNodeId left = expression(check, syntax->data.equality.left);
    const NLCheckedNodeId right =
        left ? expression(check, syntax->data.equality.right) : 0;
    if (!right)
        return 0;
    const NLSemanticContext *const c = check->context;
    const NLCheckedNodeView lhs = *view(check, left), rhs = *view(check, right);
    const NLIntegerType *const type = checked_integer(c, lhs.type);
    if (check->terminated || !type || type->family != NL_INTEGER_UNSIGNED ||
        type->kind == NL_TYPE_USIZE ||
        rhs.type != nl_semantic_core_type(c, NL_TYPE_USIZE) ||
        lhs.result_count != 1 || rhs.result_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, operator, "INTEGER-SHIFT-TYPE",
             "a shift takes a u8, u16, u32 or u64 and a usize count");
        return 0;
    }
    const NLSemanticValueView a = c->values[lhs.results[0].value - 1];
    const NLSemanticValueView b = c->values[rhs.results[0].value - 1];
    if (a.dependencies != NL_DEPENDENCY_FREE ||
        b.dependencies != NL_DEPENDENCY_FREE || a.value_dependency_count ||
        b.value_dependency_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operator,
             "INTEGER-DEPENDENCY-PRECISION",
             "integer operands need dependency-free values");
        return 0;
    }
    bool known = false;
    size_t bits = 0;
    check->proof_limited = false;
    const NLIntegerEvaluation result =
        nl_integer_shift_eval(type, op, a, b, &known, &bits);
    if (result != NL_INTEGER_PROVEN) {
        bool fits = nl_integer_unentered(a) || nl_integer_unentered(b) ||
                    logical_right_not_evaluated(check);
        if (!fits &&
            !nl_integer_linear_arithmetic(check->artifact, c, type, op, left,
                                          right, checked_path(check), &fits)) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
            return 0;
        }
        if (!fits) {
            const char *const message =
                "the count must be proved less than the operand's width";
            if (result == NL_INTEGER_UNPROVEN)
                unproved(check, operator, "INTEGER-SHIFT-PRECISION", message);
            else
                fail(check, NL_CHECK_SEMANTIC_ERROR, operator,
                     "INTEGER-SHIFT-RANGE", message);
            return 0;
        }
    }
    return integer_binary_result(check, syntax, left, right, lhs.type, known,
                                 bits);
}

/* Section 5.3: zero minus the operand, modulo the width. */
static NLCheckedNodeId integer_negation(Check *check,
                                        const NLSyntaxView *syntax)
{
    const NLSourceSpan operator= syntax->data.equality.operator_span;
    const NLCheckedNodeId id = expression(check, syntax->data.equality.right);
    if (!id || check->terminated)
        return id;
    const NLValueId operand = one_result(check, id);
    if (!operand)
        return 0;
    const NLSemanticContext *const c = check->context;
    const NLSemanticValueView value = c->values[operand - 1];
    const NLIntegerType *const type = checked_integer(c, value.type);
    if (!type || type->family != NL_INTEGER_MODULAR) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operator,
             "P5-EXPECTED-EXPRESSION",
             "unary - takes an m8, m16, m32 or m64; subtract from zero for "
             "another integer type");
        return 0;
    }
    if (value.dependencies != NL_DEPENDENCY_FREE ||
        value.value_dependency_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operator,
             "INTEGER-DEPENDENCY-PRECISION",
             "integer operands need dependency-free values");
        return 0;
    }
    const NLCheckedNodeId result = local_scalar_result(
        check, syntax->span, id, 0, NL_CHECKED_INTEGER_NEGATION,
        (NLScalarValue){value.type, value.scalar_known,
                        nl_integer_negated(type, value.scalar_value)});
    if (result)
        view(check, result)->name = operator;
    return result;
}

/* Numeric comparison never proves root identity or memory access. Unknown
 * dependency-free operands produce an ordinary unknown Bool; dependent
 * operands still require a richer dependency representation. */
static NLCheckedNodeId scalar_comparison(Check *check,
                                         const NLSyntaxView *syntax)
{
    const NLSourceSpan operator_span = syntax->data.equality.operator_span;
    const NLScalarComparison op =
        nl_comparison_read(check->source, operator_span);
    const bool less = op == NL_COMPARE_LESS;
    const bool equal = op == NL_COMPARE_EQUAL;
    const bool unequal = op == NL_COMPARE_UNEQUAL;
    const bool ordering = op == NL_COMPARE_LESS_EQUAL ||
                          op == NL_COMPARE_GREATER ||
                          op == NL_COMPARE_GREATER_EQUAL;
    if (!((syntax->kind == NL_SYNTAX_USIZE_LESS_THAN && less) ||
          (syntax->kind == NL_SYNTAX_USIZE_EQUALITY && equal) ||
          (syntax->kind == NL_SYNTAX_ADDR_INEQUALITY && unequal) ||
          (syntax->kind == NL_SYNTAX_USIZE_ORDERING && ordering))) {
        fail(check, NL_CHECK_INTERNAL_ERROR, operator_span, "P3-INTERNAL",
             "comparison kind and operator do not match");
        return 0;
    }
    const NLCheckedNodeId left = expression(check, syntax->data.equality.left);
    if (left == 0)
        return 0;
    const NLCheckedNodeId right =
        expression(check, syntax->data.equality.right);
    if (right == 0)
        return 0;
    const NLCheckedNodeView lhs = *view(check, left), rhs = *view(check, right);
    NLSemanticContext *const c = check->context;
    const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    if (lhs.type == boolean && rhs.type == boolean) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operator_span,
             "BOOL-COMPARISON-UNSUPPORTED",
             "compare integer values or use a bool directly as a condition");
        return 0;
    }
    if (fixed_width_operands(c, lhs.type, rhs.type))
        return integer_binary(check, syntax, left, right);
    const NLTypeId quantity = nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (lhs.type == quantity && rhs.type == quantity &&
        (!quantity_atom(&lhs) || !quantity_atom(&rhs)))
        return integer_binary(check, syntax, left, right);
    const NLTypeId addr = nl_semantic_core_type(c, NL_TYPE_ADDR);
    const NLTypeId coordinate = nl_semantic_core_type(c, NL_TYPE_UINTPTR);
    const bool point = coordinate != 0 && (equal || unequal) &&
                       (lhs.type == coordinate || rhs.type == coordinate);
    const bool quantities = lhs.type == quantity && rhs.type == quantity;
    const bool address =
        !point && ((unequal && !quantities) ||
                   (equal && (lhs.type == addr || rhs.type == addr)));
    const NLTypeId operand_type = point     ? coordinate
                                  : address ? addr
                                            : quantity;
    if (check->terminated || lhs.result_count != 1 || rhs.result_count != 1 ||
        lhs.type != operand_type || rhs.type != operand_type ||
        lhs.results[0].type != operand_type ||
        rhs.results[0].type != operand_type) {
        fail(check, NL_CHECK_SEMANTIC_ERROR,
             syntax->data.equality.operator_span,
             point     ? "UINTPTR-COMPARISON-TYPE"
             : address ? "ADDR-COMPARISON-TYPE"
             : less    ? "USIZE-LESS-THAN-TYPE"
             : equal   ? "USIZE-EQUALITY-TYPE"
                       : "USIZE-COMPARISON-TYPE",
             point ? "coordinate comparison requires two exact uintptr operands"
             : address
                 ? "address comparison requires two exact core addr operands"
             : less  ? "< requires two exact core usize operands"
             : equal ? "== requires two exact core usize operands"
                     : "comparison requires two exact core usize operands");
        return 0;
    }
    if ((address || point) && !local_address_context(check)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "ADDR-LOCAL-PROFILE", "address comparison requires lexical main");
        return 0;
    }
    const NLSemanticValueView a = c->values[lhs.results[0].value - 1];
    const NLSemanticValueView b = c->values[rhs.results[0].value - 1];
    if (a.dependencies != NL_DEPENDENCY_FREE ||
        b.dependencies != NL_DEPENDENCY_FREE || a.value_dependency_count != 0 ||
        b.value_dependency_count != 0) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
             syntax->data.equality.operator_span,
             point     ? "UINTPTR-COMPARISON-PRECISION"
             : address ? "ADDR-COMPARISON-PRECISION"
             : less    ? "USIZE-LESS-THAN-PRECISION"
             : equal   ? "USIZE-EQUALITY-PRECISION"
                       : "USIZE-COMPARISON-PRECISION",
             (address || point)
                 ? "address comparison requires dependency-free operands"
             : less  ? "less-than needs dependency-free quantity operands in "
                       "this profile"
             : equal ? "equality needs dependency-free quantity operands in "
                       "this profile"
                     : "comparison needs dependency-free quantity operands");
        return 0;
    }
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_BOOL);
    const bool known = a.scalar_known && b.scalar_known;
    const size_t truth =
        known && nl_comparison_truth(op, a.scalar_value, b.scalar_value);
    const NLValueId value = new_value(
        check,
        (NLSemanticValueView){
            .type = type, .scalar_known = known, .scalar_value = truth},
        syntax->span);
    if (value == 0)
        return 0;
    end_temporary(check, lhs.results[0].value);
    end_temporary(check, rhs.results[0].value);
    view(check, left)->next_argument = right;
    const NLCheckedKind kind = point ? (unequal ? NL_CHECKED_UINTPTR_INEQUALITY
                                                : NL_CHECKED_UINTPTR_EQUALITY)
                               : address ? (unequal ? NL_CHECKED_ADDR_INEQUALITY
                                                    : NL_CHECKED_ADDR_EQUALITY)
                               : less    ? NL_CHECKED_USIZE_LESS_THAN
                               : equal   ? NL_CHECKED_USIZE_EQUALITY
                                         : NL_CHECKED_USIZE_COMPARISON;
    return add(check,
               (NLCheckedNodeView){.kind = kind,
                                   .span = syntax->span,
                                   .name = syntax->data.equality.operator_span,
                                   .type = type,
                                   .first_argument = left,
                                   .argument_count = 2,
                                   .result_count = 1,
                                   .results = {{type, value}},
                                   .has_scalar_result = true,
                                   .scalar_result = {type, known, truth}});
}

static bool stutter_quantity(Check *, const NLSyntaxNode *, NLCheckedNodeId,
                             NLCheckedNodeId);
static void stutter_quantity_record(Check *, NLCheckedNodeId);
static bool current_quantity(Check *, const NLSyntaxNode *, NLCheckedNodeId,
                             NLCheckedNodeId);
static void current_quantity_record(Check *, NLCheckedNodeId);
static bool finite_add_bound(size_t limit, size_t step)
{
    return limit && step <= SIZE_MAX - (limit - 1);
}

static NLCheckedNodeId local_coordinate_arithmetic(Check *check,
                                                   const NLSyntaxView *syntax,
                                                   NLCheckedNodeId left,
                                                   NLCheckedNodeId right,
                                                   NLCheckedKind kind)
{
    const NLSemanticContext *c = check->context;
    const NLTypeId quantity = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLCheckedNodeView lhs = *view(check, left);
    const NLCheckedNodeView rhs = *view(check, right);
    const bool remainder = kind == NL_CHECKED_UINTPTR_REMAINDER;
    if (check->terminated || lhs.kind != NL_CHECKED_IDENTIFIER ||
        lhs.value_use != NL_VALUE_COPIED || lhs.result_count != 1 ||
        rhs.type != quantity || rhs.result_count != 1 ||
        (remainder && rhs.kind != NL_CHECKED_USIZE_LITERAL)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             "UINTPTR-ARITHMETIC-TYPE",
             "coordinate arithmetic requires a named point and a usize");
        return 0;
    }
    const NLSemanticValueView a = c->values[lhs.results[0].value - 1];
    const NLSemanticValueView b = c->values[rhs.results[0].value - 1];
    if (a.dependencies != NL_DEPENDENCY_FREE || a.value_dependency_count ||
        b.dependencies != NL_DEPENDENCY_FREE || b.value_dependency_count) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "UINTPTR-ARITHMETIC-PRECISION",
             "coordinate arithmetic requires independent scalar data");
        return 0;
    }
    NLScalarValue result = {.type = remainder ? quantity : lhs.type};
    const NLCheckStatus status = nl_coordinate_arithmetic(
        kind, (NLScalarValue){lhs.type, a.scalar_known, a.scalar_value},
        (NLScalarValue){rhs.type, b.scalar_known, b.scalar_value}, &result);
    if (status != NL_CHECK_OK) {
        fail(check, status, syntax->data.equality.operator_span,
             status == NL_CHECK_ANALYSIS_PRECISION_LIMIT
                 ? "UINTPTR-ARITHMETIC-PRECISION"
             : remainder ? "UINTPTR-REMAINDER-ZERO"
                         : "UINTPTR-OFFSET-RANGE",
             status == NL_CHECK_ANALYSIS_PRECISION_LIMIT
                 ? "coordinate operation lacks an established scalar bound"
             : remainder ? "coordinate period must be nonzero"
                         : "coordinate offset is outside target range");
        return 0;
    }
    return local_scalar_result(check, syntax->span, left, right, kind, result);
}

/* Both division operators retain the checked operands and their proof of
 * nonzero. The historical literal receipts keep their public contract. */
static NLCheckedNodeId usize_divisor(Check *check, const NLSyntaxNode *source)
{
    const NLSyntaxView *s = nl_syntax_node_view(source);
    const bool remainder = s->kind == NL_SYNTAX_USIZE_REMAINDER;
    const NLCheckedNodeId left = expression(check, s->data.equality.left);
    if (!left)
        return 0;
    const NLCheckedNodeId right = expression(check, s->data.equality.right);
    if (!right)
        return 0;
    const NLCheckedNodeView a = *view(check, left), b = *view(check, right);
    NLSemanticContext *c = check->context;
    if (fixed_width_operands(c, a.type, b.type))
        return integer_binary(check, s, left, right);
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLTypeId coordinate = nl_semantic_core_type(c, NL_TYPE_UINTPTR);
    if (remainder && coordinate != 0 && a.type == coordinate &&
        local_address_context(check))
        return local_coordinate_arithmetic(check, s, left, right,
                                           NL_CHECKED_UINTPTR_REMAINDER);
    if (check->terminated || a.type != type || b.type != type ||
        a.result_count != 1 || b.result_count != 1 ||
        a.results[0].type != type || b.results[0].type != type) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->data.equality.operator_span,
             remainder ? "USIZE-REMAINDER-TYPE" : "USIZE-DIVISION-TYPE",
             remainder ? "% requires exact core usize operands"
                       : "/ requires exact core usize operands");
        return 0;
    }
    if (logical_right_not_evaluated(check))
        return integer_binary(check, s, left, right);
    const bool ordinary =
        b.kind != NL_CHECKED_USIZE_LITERAL ||
        (a.kind != NL_CHECKED_IDENTIFIER && a.kind != NL_CHECKED_USIZE_LITERAL);
    const bool valid =
        ordinary    ? nl_ordinary_division_operands(check->artifact, c, source,
                                                    left, right)
        : remainder ? nl_usize_remainder_operands(check->artifact, c, source,
                                                  left, right)
                    : nl_usize_division_operands(check->artifact, c, source,
                                                 left, right);
    if (!valid) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
             s->data.equality.operator_span,
             remainder ? "USIZE-REMAINDER-PRECISION"
                       : "USIZE-DIVISION-PRECISION",
             ordinary ? "quotient operands need exact dependency-free usize "
                        "values"
                      : "operation requires a dependency-free usize Copy or "
                        "literal numerator and a typed literal divisor");
        return 0;
    }
    /* The selected iteration uses ordinary integer nodes. Historical
     * function-body receipts belong to their original emission profile. */
    if (check->loop && check->loop->replay_body)
        return integer_binary(check, s, left, right);
    const NLIntegerGuard *guard = ordinary && check->in_function_body &&
                                          !check->recursive_grant &&
                                          ordinary_usize_arithmetic_entry(check)
                                      ? excluding_guard(check, &b, 0)
                                      : NULL;
    const NLSemanticValueView numerator = c->values[a.results[0].value - 1];
    const NLSemanticValueView divisor = c->values[b.results[0].value - 1];
    if (!guard && (!divisor.scalar_known || !divisor.scalar_value))
        return integer_binary(check, s, left, right);
    /* A concrete zero caller can still have a hypothetical normal edge. Its
     * quotient has no concrete value in that world. */
    const bool known = numerator.scalar_known && divisor.scalar_known &&
                       divisor.scalar_value != 0;
    const size_t answer = !known ? 0
                          : remainder
                              ? numerator.scalar_value % divisor.scalar_value
                              : numerator.scalar_value / divisor.scalar_value;
    const NLValueId value = new_value(
        check,
        (NLSemanticValueView){
            .type = type, .scalar_known = known, .scalar_value = answer},
        s->span);
    if (!value)
        return 0;
    end_temporary(check, a.results[0].value);
    end_temporary(check, b.results[0].value);
    view(check, left)->next_argument = right;
    const NLCheckedNodeId id =
        add(check,
            (NLCheckedNodeView){.kind = remainder ? NL_CHECKED_USIZE_REMAINDER
                                                  : NL_CHECKED_USIZE_DIVISION,
                                .span = s->span,
                                .name = s->data.equality.operator_span,
                                .type = type,
                                .first_argument = left,
                                .argument_count = 2,
                                .result_count = 1,
                                .results = {{type, value}},
                                .has_scalar_result = true,
                                .scalar_result = {type, known, answer}});
    if (id && !host(check,
                    ordinary ? nl_ordinary_division_capture(check->artifact, id,
                                                            source, c, guard)
                             : nl_usize_arithmetic_capture(check->artifact, id,
                                                           source, c),
                    s->span))
        return 0;
    return id;
}

static NLCheckedNodeId usize_arithmetic(Check *check,
                                        const NLSyntaxNode *source)
{
    const NLSyntaxView *syntax = nl_syntax_node_view(source);
    const bool subtraction = syntax->kind == NL_SYNTAX_USIZE_SUBTRACTION;
    const bool multiplication = syntax->kind == NL_SYNTAX_USIZE_MULTIPLICATION;
    const NLCheckedNodeId left = expression(check, syntax->data.equality.left);
    if (left == 0)
        return 0;
    const NLCheckedNodeId right =
        expression(check, syntax->data.equality.right);
    if (right == 0)
        return 0;
    const NLCheckedNodeView lhs = *view(check, left), rhs = *view(check, right);
    NLSemanticContext *const c = check->context;
    if (fixed_width_operands(c, lhs.type, rhs.type))
        return integer_binary(check, syntax, left, right);
    const NLTypeId quantity = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLTypeId coordinate = nl_semantic_core_type(c, NL_TYPE_UINTPTR);
    if (!multiplication && coordinate != 0 && lhs.type == coordinate &&
        local_address_context(check))
        return local_coordinate_arithmetic(check, syntax, left, right,
                                           subtraction
                                               ? NL_CHECKED_UINTPTR_SUBTRACTION
                                               : NL_CHECKED_UINTPTR_ADDITION);
    if (check->terminated || lhs.result_count != 1 || rhs.result_count != 1 ||
        lhs.type != quantity || rhs.type != quantity ||
        lhs.results[0].type != quantity || rhs.results[0].type != quantity) {
        fail(check, NL_CHECK_SEMANTIC_ERROR,
             syntax->data.equality.operator_span,
             multiplication ? "USIZE-MULTIPLICATION-TYPE"
             : subtraction  ? "USIZE-SUBTRACTION-TYPE"
                            : "USIZE-ADDITION-TYPE",
             multiplication ? "* requires two exact core usize operands"
             : subtraction  ? "- requires two exact core usize operands"
                            : "+ requires two exact core usize operands");
        return 0;
    }
    const NLSemanticValueView a = c->values[lhs.results[0].value - 1];
    const NLSemanticValueView b = c->values[rhs.results[0].value - 1];
    /* A bound proves a conditional operation for every input, not a concrete
     * successor. Keep even concrete replays conservative: CHECK visits both
     * arms, including the unselected x==MAX true arm. */
    const NLSymbolId formal = check->function_binding_floor + 1;
    const bool guarded =
        !subtraction && !check->loop && check->in_function_body &&
        nl_guarded_usize_permitted(check->artifact, c, check->guard_entry,
                                   check->body_function, formal, source, left,
                                   right);
    const bool dependent = a.dependencies != NL_DEPENDENCY_FREE ||
                           b.dependencies != NL_DEPENDENCY_FREE ||
                           a.value_dependency_count || b.value_dependency_count;
    const bool known = !guarded && a.scalar_known && b.scalar_known;
    const bool legacy_operands = quantity_atom(&lhs) && quantity_atom(&rhs);
    check->proof_limited = false;
    if (!guarded && !legacy_operands)
        return integer_binary(check, syntax, left, right);
    const bool loop_proof = !dependent && !known && !guarded &&
                            !multiplication &&
                            (stutter_quantity(check, source, left, right) ||
                             current_quantity(check, source, left, right));
    if (!dependent && !guarded && !loop_proof &&
        (!known || check->integer_guard_path)) {
        const NLIntegerType *integer = nl_integer_kind(NL_TYPE_USIZE);
        bool known_result;
        size_t bits;
        const NLIntegerOp op = multiplication ? NL_INTEGER_MUL
                               : subtraction  ? NL_INTEGER_SUB
                                              : NL_INTEGER_ADD;
        const NLIntegerEvaluation status =
            nl_integer_eval(integer, op, a, b, &known_result, &bits);
        if ((!known && status == NL_INTEGER_PROVEN) ||
            integer_precondition_on_path(check, integer, op, status, left,
                                         right, a, b))
            return integer_binary(check, syntax, left, right);
        if (check->status != NL_CHECK_OK)
            return 0;
    }
    if (dependent || (!known && !guarded && !loop_proof)) {
        unproved(check, syntax->data.equality.operator_span,
                 multiplication ? "USIZE-MULTIPLICATION-PRECISION"
                 : subtraction  ? "USIZE-SUBTRACTION-PRECISION"
                                : "USIZE-ADDITION-PRECISION",
                 multiplication ? "multiplication needs known dependency-free "
                                  "quantity operands in this profile"
                 : subtraction
                     ? "subtraction needs known dependency-free "
                       "quantity operands in this profile"
                     : "addition needs known dependency-free quantity "
                       "operands in this profile");
        return 0;
    }
    if (multiplication &&
        !nl_usize_product_fits(a.scalar_value, b.scalar_value)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR,
             syntax->data.equality.operator_span,
             "USIZE-MULTIPLICATION-OVERFLOW",
             "mathematical usize product is outside target range");
        return 0;
    }
    if (known && !multiplication &&
        (subtraction ? a.scalar_value < b.scalar_value
                     : b.scalar_value > SIZE_MAX - a.scalar_value)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR,
             syntax->data.equality.operator_span,
             subtraction ? "USIZE-SUBTRACTION-UNDERFLOW"
                         : "USIZE-ADDITION-OVERFLOW",
             subtraction
                 ? "mathematical usize difference is outside target range"
                 : "mathematical usize sum is outside target range");
        return 0;
    }
    if (known && check->loop && check->loop->replay_body)
        return integer_binary(check, syntax, left, right);
    const NLTypeId type = quantity;
    const size_t answer = !known           ? 0
                          : multiplication ? a.scalar_value * b.scalar_value
                          : subtraction    ? a.scalar_value - b.scalar_value
                                           : a.scalar_value + b.scalar_value;
    const NLCheckedKind kind = multiplication ? NL_CHECKED_USIZE_MULTIPLICATION
                               : subtraction  ? NL_CHECKED_USIZE_SUBTRACTION
                                              : NL_CHECKED_USIZE_ADDITION;
    const NLValueId value = new_value(
        check,
        (NLSemanticValueView){
            .type = type, .scalar_known = known, .scalar_value = answer},
        syntax->span);
    if (value == 0)
        return 0;
    end_temporary(check, lhs.results[0].value);
    end_temporary(check, rhs.results[0].value);
    view(check, left)->next_argument = right;
    const NLCheckedNodeId id = add(
        check, (NLCheckedNodeView){.kind = kind,
                                   .span = syntax->span,
                                   .name = syntax->data.equality.operator_span,
                                   .type = type,
                                   .first_argument = left,
                                   .argument_count = 2,
                                   .result_count = 1,
                                   .results = {{type, value}},
                                   .has_scalar_result = true,
                                   .scalar_result = {type, known, answer}});
    if (id && known &&
        !host(check,
              nl_usize_arithmetic_capture(check->artifact, id, source, c),
              syntax->span))
        return 0;
    if (id && guarded &&
        !host(check,
              nl_guarded_usize_capture(check->artifact, id, source, c,
                                       check->guard_entry, check->body_function,
                                       formal),
              syntax->span))
        return 0;
    if (id && loop_proof) {
        if (check->loop && check->loop->current)
            current_quantity_record(check, id);
        else
            stutter_quantity_record(check, id);
    }
    return id;
}

static bool array4_ordinary_name(Check *check, const NLSyntaxNode *call_node)
{
    const NLSourceSpan name = nl_syntax_node_view(call_node)->data.call.callee;
    if (lexical_binding(check, name))
        return true;
    const NLSemanticContext *c = check->context;
    for (size_t i = 0; i < c->function_count; ++i)
        if (c->functions[i].kind == NL_CHECKED_REGISTERED_CALL &&
            equal_name(check, name, c->functions[i].name))
            return true;
    return false;
}

static bool array_subscript(Check *check, NLCheckedNodeId operand)
{
    const NLCheckedNodeView *node = view(check, operand);
    if (node->type != nl_semantic_core_type(check->context, NL_TYPE_USIZE) ||
        node->result_count != 1 ||
        !nl_guard_scalar_value(check->context, node->results[0].value,
                               node->type, NULL)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, node->span, "SPAN-INDEX-TYPE",
             "span bounds require ordinary usize values");
        return false;
    }
    return true;
}

/* The value is a current loan of one Array: the whole one, or a span of it. */
static bool scoped_array(Check *check, NLValueId value, bool full,
                         NLSourceSpan operand, NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    const NLSemanticValueView base = c->values[value - 1];
    const NLSemanticTypeView type = c->types[base.type - 1].view;
    const bool capability =
        type.kind == (full ? NL_TYPE_REF : NL_TYPE_SPAN) && !type.is_exclusive;
    if (full && capability && nl_fixed_array_type(c, type.target) &&
        array_child_root(c, nl_sem_ref_fact(base, 0).place)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand,
             "SPAN-ELEMENT-ARRAY",
             "a span of an Array inside an element is not supported here; "
             "pass the ref to a function that takes the span");
        return false;
    }
    const NLTypeId backing = capability && base.reference.place
                                 ? c->places[base.reference.place - 1].type
                                 : 0;
    const bool formal =
        backing && (!check->in_source_loan || check->definition) &&
        array_formal_loan(check, backing, type.access, base.reference);
    if (!backing || (!check->in_source_loan && !formal) ||
        !nl_fixed_array_type(c, full ? type.target : backing) ||
        !base.reference.scope || base.reference.occurrence_dependency) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, operand, "SPAN-LOAN-REQUIRED",
             "span requires a current lexical Array loan");
        return false;
    }
    if (!concrete_ref(check, value, span) ||
        !reference_live(check, value, span))
        return false;
    const NLSemanticPlaceView root = c->places[base.reference.place - 1];
    const bool field = heap_field_place(c, root);
    if ((!field && (!root.independent_root || root.parent_aggregate)) ||
        root.parent_sum ||
        (!field && !root.implicit_local && !root.placement.region &&
         !(check->definition && formal)))
        return host(check, NL_CHECK_INTERNAL_ERROR, span);
    return true;
}

/* Section 25.6a. The new values are those of the source before the copy, and
 * nothing is kept of them. */
static NLCheckedNodeId copy_elements(Check *check, const NLSyntaxView *s)
{
    if (s->data.call.argument_count != 2) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P3-ARITY",
             "copy_elements requires a destination and a source span");
        return 0;
    }
    NLSemanticContext *const c = check->context;
    NLCheckedNodeId args[2] = {0};
    NLValueId values[2] = {0};
    const NLSyntaxNode *arg = s->data.call.arguments;
    for (size_t i = 0; i < 2; ++i, arg = nl_syntax_next_argument(arg)) {
        args[i] = expression(check, arg);
        if (!args[i] || check->terminated)
            return args[i];
        values[i] = one_result(check, args[i]);
        if (!values[i])
            return 0;
    }
    view(check, args[0])->next_argument = args[1];
    for (size_t i = 0; i < 2; ++i)
        if (!scoped_array(check, values[i], false, view(check, args[i])->span,
                          s->span))
            return 0;
    const NLSemanticValueView to = c->values[values[0] - 1];
    const NLSemanticTypeView target = c->types[to.type - 1].view;
    if (target.access != NL_ACCESS_WRITE) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[0])->span,
             "SPAN-COPY-WRITE",
             "copy_elements requires a span<write,T> destination");
        return 0;
    }
    if (c->types[c->values[values[1] - 1].type - 1].view.target !=
        target.target) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, args[1])->span,
             "P3-TYPE-MISMATCH",
             "copy_elements requires one element type for both spans");
        return 0;
    }
    if (!span_parameter_element(c, target.target, 0)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span, "SPAN-COPY-ELEMENT",
             "copy_elements requires elements without a sum or an address");
        return 0;
    }
    bool same;
    if (!nl_integer_same_length(check->artifact, c, args[0], args[1],
                                checked_path(check), &same)) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, s->span);
        return 0;
    }
    if (!same) {
        unproved(check, s->span, "SPAN-COPY-LENGTH",
                 "copy_elements needs proved equal lengths");
        return 0;
    }
    /* No position tells the elements of an unknown Array apart. */
    const NLPlaceId backing = to.reference.place;
    const bool unknown =
        c->types[c->places[backing - 1].type - 1].view.unknown_extent;
    const size_t count =
        unknown ? c->places[backing - 1].fixed_field_count : to.span_length;
    const NLPlaceId *const children =
        c->places[backing - 1].fixed_fields + (unknown ? 0 : to.span_start);
    for (size_t i = 0; i < count; ++i)
        if (!element_change_allowed(check, children[i], values[0],
                                    view(check, args[0])->span))
            return 0;
    for (size_t i = 0; i < count; ++i)
        if (!forget_element(check, children[i], target.target, s->span))
            return 0;
    if (count)
        refresh_bindings(check, backing);
    end_temporary(check, values[0]);
    end_temporary(check, values[1]);
    return add(check, (NLCheckedNodeView){.kind = NL_CHECKED_COPY_ELEMENTS,
                                          .name = s->data.call.callee,
                                          .span = s->span,
                                          .type = nl_semantic_unit_type(c),
                                          .first_argument = args[0],
                                          .argument_count = 2});
}

/* The current claim of the Storage that a ref names. */
static bool raw_claim(Check *check, NLCheckedNodeId ref, bool writes,
                      bool reads, NLBackingRange *claim)
{
    const NLSemanticContext *const c = check->context;
    const NLSourceSpan span = view(check, ref)->span;
    const NLValueId value = view(check, ref)->results[0].value;
    if (!concrete_ref(check, value, span) ||
        !reference_live(check, value, span))
        return false;
    const NLPlaceId place = c->values[value - 1].reference.place;
    if (conflicts(check, place, PLACE_ACCESS, value, span))
        return false;
    *claim = c->values[c->places[place - 1].current_value - 1].occupancy;
    if (!claim->region || claim->region > c->region_count ||
        !c->regions[claim->region - 1].view.live)
        return host(check, NL_CHECK_INTERNAL_ERROR, span);
    const NLSemanticBackingView backing = c->regions[claim->region - 1].view;
    if ((writes && !backing.ordinary_write) ||
        (reads && !backing.ordinary_read)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P4-BACKING-ACCESS",
             "backing does not permit the requested ordinary raw access");
        return false;
    }
    return true;
}

/* The values up to the limit that this path leaves to a proved operand. */
static bool raw_selection(Check *check, NLCheckedNodeId operand, size_t limit,
                          NLRawSelection *out)
{
    const NLIntegerType *const usize = nl_integer_kind(NL_TYPE_USIZE);
    const NLIntegerPath path = checked_path(check);
    NLIntegerRange range = nl_integer_type_range(usize);
    if (!host(check,
              nl_integer_expression_range(check->artifact, check->context,
                                          operand, usize, path.refine,
                                          path.context, &range)
                  ? NL_CHECK_OK
                  : NL_CHECK_OUT_OF_MEMORY,
              view(check, operand)->span))
        return false;
    *out = (NLRawSelection){
        0, limit,
        nl_integer_value_origin(check->artifact, check->context, operand)};
    /* Contradictory facts select nothing here, so every value stands for it. */
    if (range.lower <= range.upper && range.lower <= limit) {
        out->lower = (size_t)range.lower;
        if (range.upper < limit)
            out->upper = (size_t)range.upper;
    }
    return true;
}

static bool raw_bounds(Check *check, NLCheckedNodeId offset,
                       NLCheckedNodeId count, NLBackingRange claim)
{
    bool fits;
    if (!nl_integer_raw_range(check->artifact, check->context, offset, count,
                              claim.length, checked_path(check), &fits)) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, view(check, offset)->span);
        return false;
    }
    if (!fits)
        unproved(check, view(check, offset)->span, "RAW-BOUNDS",
                 count ? "copy_raw_bytes needs a proved range in each Storage"
                       : "a raw byte needs a proved offset below storage_len");
    return fits;
}

/* Sections 24.1, 24.1b and 24.2. No operation changes the claim or the
 * Storage that holds it. */
static NLCheckedNodeId raw_bytes(Check *check, const NLSyntaxView *s,
                                 NLCheckedKind kind)
{
    NLSemanticContext *const c = check->context;
    const NLTypeId storage = nl_semantic_core_type(c, NL_TYPE_STORAGE);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLTypeId byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    const bool copy = kind == NL_CHECKED_COPY_RAW_BYTES;
    const bool write = kind == NL_CHECKED_STORAGE_WRITE_BYTE;
    const bool read = kind == NL_CHECKED_STORAGE_READ_BYTE;
    const size_t count = copy ? 5 : write ? 3 : read ? 2 : 1;
    if (s->data.call.argument_count != count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P3-ARITY",
             "wrong number of raw byte operands");
        return 0;
    }
    const NLTypeId ref =
        compound(check, NL_TYPE_REF, storage, NL_ACCESS_READ, false, s->span);
    if (!ref)
        return 0;
    const NLTypeId types[] = {ref, usize, copy ? ref : byte, usize, usize};
    NLCheckedNodeId args[5] = {0};
    const NLSyntaxNode *arg = s->data.call.arguments;
    for (size_t i = 0; i < count; ++i, arg = nl_syntax_next_argument(arg)) {
        args[i] = argument(check, arg, types[i]);
        if (!args[i] || check->terminated)
            return args[i];
        if (!one_result(check, args[i]))
            return 0;
        if (i)
            view(check, args[i - 1])->next_argument = args[i];
    }
    NLBackingRange claim, source;
    if (!raw_claim(check, args[0], copy || write, read, &claim) ||
        (copy && !raw_claim(check, args[2], false, true, &source)))
        return 0;
    NLCheckedNodeView node = {.kind = kind,
                              .name = s->data.call.callee,
                              .span = s->span,
                              .type = read ? byte
                                      : kind == NL_CHECKED_STORAGE_LEN
                                          ? usize
                                          : nl_semantic_unit_type(c),
                              .first_argument = args[0],
                              .argument_count = count};
    if (copy) {
        NLRawSelection to, from, length;
        const size_t longest =
            claim.length < source.length ? claim.length : source.length;
        if (!raw_bounds(check, args[1], args[4], claim) ||
            !raw_bounds(check, args[3], args[4], source) ||
            !raw_selection(check, args[1], claim.length, &to) ||
            !raw_selection(check, args[3], source.length, &from) ||
            !raw_selection(check, args[4], longest, &length) ||
            !host(check, nl_raw_copy_at(c, claim, to, source, from, length),
                  s->span))
            return 0;
    } else if (read || write) {
        NLRawSelection offset;
        if (!raw_bounds(check, args[1], 0, claim) ||
            !raw_selection(check, args[1], claim.length - 1, &offset))
            return 0;
        if (write &&
            !host(check,
                  nl_raw_write_at(c, claim, offset,
                                  (NLRawRepView){NL_RAW_DEFINED, false, 0}),
                  s->span))
            return 0;
        if (read && !nl_raw_defined_at(c, claim, offset)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P4-UNSPECIFIED-READ",
                 "storage_read_byte needs a byte that is written on every path "
                 "to it");
            return 0;
        }
    }
    if (node.type != nl_semantic_unit_type(c)) {
        const bool known = !read;
        const size_t length = known ? claim.length : 0;
        const NLValueId value =
            new_value(check,
                      (NLSemanticValueView){.type = node.type,
                                            .scalar_known = known,
                                            .scalar_value = length},
                      s->span);
        if (!value)
            return 0;
        node.has_scalar_result = known;
        node.scalar_result = (NLScalarValue){node.type, known, length};
        node.result_count = 1;
        node.results[0] = (NLCheckedResult){node.type, value};
    }
    for (size_t i = 0; i < count; ++i)
        end_temporary(check, view(check, args[i])->results[0].value);
    return add(check, node);
}

/* The range that an argument passes to C: elements of one Array, or a whole
 * place. An argument whose range is not known at every call has none here. */
typedef struct {
    NLPlaceId place;           /* for an object of C, that of its first byte */
    const NLPlaceId *children; /* NULL for the whole place */
    size_t count;
    bool writable;
} ForeignRange;

static ForeignRange foreign_range(const NLSemanticContext *c, NLValueId id)
{
    const NLSemanticValueView v = c->values[id - 1];
    const NLSemanticTypeView t = c->types[v.type - 1].view;
    if (t.kind == NL_TYPE_SUM && v.variant == 2 && v.sum_payload)
        return foreign_range(c, v.sum_payload);
    if ((t.kind != NL_TYPE_REF && t.kind != NL_TYPE_SPAN) ||
        v.reference_count || !v.reference.place)
        return (ForeignRange){0};
    const NLSemanticPlaceView place = c->places[v.reference.place - 1];
    ForeignRange range = {.place = v.reference.place};
    /* One place stands for every element of an Array of unknown length. */
    const NLTypeId owner = t.kind == NL_TYPE_SPAN ? place.type
                           : place.parent_aggregate
                               ? c->places[place.parent_aggregate - 1].type
                               : 0;
    if (owner && c->types[owner - 1].view.unknown_extent)
        return (ForeignRange){0};
    if (t.kind == NL_TYPE_SPAN) {
        if (v.span_open || v.span_formal || !v.span_length ||
            v.span_start > place.fixed_field_count ||
            v.span_length > place.fixed_field_count - v.span_start)
            return (ForeignRange){0};
        range.children = place.fixed_fields + v.span_start;
        range.count = v.span_length;
    }
    return range;
}

/* The span of an Option of one, or the type itself. */
static NLTypeId foreign_carrier(const NLSemanticContext *c, NLTypeId parameter)
{
    return c->types[parameter - 1].view.kind == NL_TYPE_SUM
               ? c->types[parameter - 1].option_target
               : parameter;
}

static bool foreign_ranges_meet(const NLSemanticContext *c, ForeignRange a,
                                ForeignRange b)
{
    if (!a.place || !b.place || !(a.writable || b.writable))
        return false;
    const size_t left = a.children ? a.count : 1;
    const size_t right = b.children ? b.count : 1;
    for (size_t i = 0; i < left; ++i)
        for (size_t j = 0; j < right; ++j)
            if (nl_fixed_overlap(c, a.children ? a.children[i] : a.place,
                                 b.children ? b.children[j] : b.place))
                return true;
    return false;
}

/* Section 31.2 refuses an overlap that every call has. The generated C stops
 * the others. */
static bool foreign_arguments_apart(Check *check, NLCheckedNodeId call,
                                    const NLFunctionEntry *function,
                                    const NLCheckedNodeId *arguments)
{
    const NLSemanticContext *const c = check->context;
    ForeignRange ranges[NL_SEMANTIC_MAX_PARAMETERS] = {{0}};
    for (size_t i = 0; i < function->count; ++i) {
        const NLCheckedNodeView *const a = view(check, arguments[i]);
        if (a->result_count == 1)
            ranges[i] = foreign_range(c, a->results[0].value);
        /* A ref or span to write can be passed where C only reads. */
        ranges[i].writable =
            c->types[foreign_carrier(c, function->parameters[i]) - 1]
                .view.access == NL_ACCESS_WRITE;
        for (size_t j = 0; j < i; ++j)
            if (foreign_ranges_meet(c, ranges[i], ranges[j])) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, call)->span,
                     "EXTERN-OVERLAP",
                     "C would write a range that another argument also passes");
                return false;
            }
    }
    return true;
}

/* C can have written the whole place, and nothing is known of what it wrote. */
static bool forget_place(Check *check, NLPlaceId place, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticPlaceView old = c->places[place - 1];
    if (old.parent_aggregate)
        return forget_element(check, place, old.type, span);
    NLValueFactId fact;
    const NLValueId unknown = unknown_product_member(check, old.type, span, 0);
    if (!unknown || !host(check, nl_sem_fresh_fact(c, &fact), span))
        return false;
    nl_sum_detach(c, place);
    c->places[place - 1].current_value = unknown;
    c->places[place - 1].current_fact = fact;
    c->values[unknown - 1].carrier = NL_CARRIER_PLACE;
    c->values[unknown - 1].owner_place = place;
    c->values[old.current_value - 1].carrier = NL_CARRIER_ENDED;
    c->values[old.current_value - 1].owner_place = 0;
    c->values[old.current_value - 1].sum_owner = 0;
    nl_sem_end_value(c, old.current_value);
    return host(check, nl_sum_attach(c, place), span) &&
           host(check, nl_sum_payload_changed(c, place), span);
}

/* The effect of C on one argument. What C receives to read keeps its facts: the
 * author of the declaration promises that C does not write it. */
static bool foreign_effect(Check *check, NLValueId argument, NLTypeId parameter,
                           NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    if (c->types[foreign_carrier(c, parameter) - 1].view.access !=
        NL_ACCESS_WRITE)
        return true;
    NLSemanticValueView v = c->values[argument - 1];
    if (nl_span_option_type(c, v.type)) {
        argument = nl_span_option_payload(v);
        if (!argument)
            return true;
        v = c->values[argument - 1];
    }
    const NLSemanticTypeView t = c->types[v.type - 1].view;
    if ((t.kind != NL_TYPE_REF && t.kind != NL_TYPE_SPAN) ||
        c->types[t.target - 1].foreign)
        return true;
    if ((t.kind == NL_TYPE_SPAN && !concrete_ref(check, argument, span)) ||
        !reference_live(check, argument, span))
        return false;
    /* C can write one of the places that the ref can have. */
    for (size_t pass = 0; pass < 2; ++pass)
        for (size_t k = 0; k < nl_sem_ref_count(v); ++k) {
            const NLPlaceId root = nl_sem_ref_fact(v, k).place;
            const NLSemanticPlaceView place = c->places[root - 1];
            const bool array = nl_fixed_array_type(c, place.type);
            const bool part = t.kind == NL_TYPE_SPAN &&
                              !c->types[place.type - 1].view.unknown_extent;
            const size_t count = part    ? v.span_length
                                 : array ? place.fixed_field_count
                                         : 1;
            for (size_t i = 0; i < count; ++i) {
                const NLPlaceId target =
                    array ? c->places[root - 1]
                                .fixed_fields[i + (part ? v.span_start : 0)]
                          : root;
                if (!(pass ? forget_place(check, target, span)
                           : element_change_allowed(check, target, argument,
                                                    span)))
                    return false;
            }
            if (pass && count)
                refresh_sum_bindings(check, root);
        }
    return true;
}

/* Section 31.2. The arguments are the parameters of the function whose body
 * this is. The result can be every value of its type. */
static NLCheckedNodeId foreign_call(Check *check, const NLSyntaxView *s)
{
    NLSemanticContext *const c = check->context;
    const size_t function = check->body_function;
    const size_t count = s->data.call.argument_count;
    const NLTypeId type = c->functions[function - 1].result;
    NLCheckedNodeId first = 0, last = 0;
    NLValueId values[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    const NLSyntaxNode *n = s->data.call.arguments;
    for (size_t i = 0; i < count; ++i, n = nl_syntax_next_argument(n)) {
        const NLCheckedNodeId id =
            argument(check, n, c->functions[function - 1].parameters[i]);
        if (!id || !(values[i] = one_result(check, id)))
            return 0;
        if (last)
            view(check, last)->next_argument = id;
        else
            first = id;
        last = id;
    }
    for (size_t i = 0; i < count; ++i)
        if (!foreign_effect(check, values[i],
                            c->functions[function - 1].parameters[i], s->span))
            return 0;
    for (size_t i = 0; i < count; ++i)
        end_temporary(check, values[i]);
    NLCheckedNodeView node = {.kind = NL_CHECKED_FOREIGN_CALL,
                              .name = s->data.call.callee,
                              .span = s->span,
                              .type = type,
                              .function = function,
                              .first_argument = first,
                              .argument_count = count};
    if (type != nl_semantic_unit_type(c)) {
        const NLValueId result =
            new_value(check, (NLSemanticValueView){.type = type}, s->span);
        if (!result)
            return 0;
        node.result_count = 1;
        node.results[0] = (NLCheckedResult){type, result};
    }
    return add(check, node);
}

static NLCheckedNodeId array_intrinsic(Check *check, const NLSyntaxView *s,
                                       NLCheckedKind kind)
{
    const size_t count = kind == NL_CHECKED_SUBSPAN        ? 3
                         : kind == NL_CHECKED_SPAN_ELEMENT ? 2
                                                           : 1;
    if (s->data.call.argument_count != count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P3-ARITY",
             "wrong number of scoped span operands");
        return 0;
    }
    NLSemanticContext *c = check->context;
    NLCheckedNodeId args[3] = {0};
    NLValueId values[3] = {0};
    const NLSyntaxNode *arg = s->data.call.arguments;
    for (size_t i = 0; i < count; ++i, arg = nl_syntax_next_argument(arg)) {
        args[i] = expression(check, arg);
        if (!args[i] || check->terminated)
            return args[i];
        values[i] = one_result(check, args[i]);
        if (!values[i])
            return 0;
        if (i)
            view(check, args[i - 1])->next_argument = args[i];
    }
    const NLSemanticValueView base = c->values[values[0] - 1];
    const NLSemanticTypeView type = c->types[base.type - 1].view;
    const bool full = kind == NL_CHECKED_ARRAY_SPAN;
    const NLIntegerType *const usize = nl_integer_kind(NL_TYPE_USIZE);
    if (!scoped_array(check, values[0], full, view(check, args[0])->span,
                      s->span))
        return 0;
    const NLSemanticPlaceView root = c->places[base.reference.place - 1];
    const NLSemanticTypeView array = c->types[root.type - 1].view;
    const size_t length = !full             ? base.span_length
                          : array.owns_heap ? SIZE_MAX
                                            : array.element_count;
    const size_t start = full ? 0 : base.span_start;
    const bool unknown = array.unknown_extent;
    if ((!unknown && (start > array.element_count ||
                      length > array.element_count - start)) ||
        root.fixed_field_count != array.element_count)
        return host(check, NL_CHECK_INTERNAL_ERROR, s->span) ? args[0] : 0;

    NLSemanticValueView result = base;
    result.span_start = start;
    result.span_length = length;
    result.span_open = full ? array.owns_heap : base.span_open;
    if (full && array.owns_heap)
        result.length_value = c->values[root.current_value - 1].length_value;
    if (!full)
        result.length_value = 0;
    if (full) {
        result.type = compound(check, NL_TYPE_SPAN, array.target, type.access,
                               false, s->span);
    } else if (kind == NL_CHECKED_SPAN_LENGTH) {
        result = (NLSemanticValueView){
            .type = nl_semantic_core_type(c, NL_TYPE_USIZE),
            .scalar_known = !base.span_open,
            .scalar_value = base.span_open ? 0 : length,
            .scalar_bounds = {.present = base.span_open,
                              .upper = base.span_formal ? SIZE_MAX : length}};
    } else if (kind == NL_CHECKED_SUBSPAN) {
        bool fits;
        if (!array_subscript(check, args[1]) ||
            !array_subscript(check, args[2]))
            return 0;
        if (!nl_integer_subspan(check->artifact, c, args[0],
                                checked_path(check), &result, &fits)) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, s->span);
            return 0;
        }
        if (!fits) {
            unproved(check, s->span, "SPAN-SUBSPAN-BOUNDS",
                     "subspan needs proved start and extent");
            return 0;
        }
        if (unknown)
            result.span_start = 0;
    } else {
        NLIntegerRange index = nl_integer_type_range(usize);
        if (!array_subscript(check, args[1]))
            return 0;
        if (!nl_integer_span_element_range(check->artifact, c, args[0], args[1],
                                           checked_path(check), &index)) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, s->span);
            return 0;
        }
        if (nl_integer_range_empty(index) || index.upper >= length) {
            unproved(check, s->span, "SPAN-ELEMENT-BOUNDS",
                     "element needs an index below the span length");
            return 0;
        }
        /* No position tells the elements of an unknown Array apart. */
        if (unknown)
            index = (NLIntegerRange){0, array.element_count - 1};
        const size_t alternatives = (size_t)(index.upper - index.lower + 1);
        result = (NLSemanticValueView){
            .type = compound(check, NL_TYPE_REF, array.target, type.access,
                             false, s->span),
            .dependencies = base.dependencies,
            .value_dependency_count = base.value_dependency_count};
        memcpy(result.value_dependencies, base.value_dependencies,
               sizeof(result.value_dependencies));
        NLReferenceFacts *const elements =
            nl_list_draft_references(c, alternatives);
        if (!elements) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, s->span);
            return 0;
        }
        result.references = elements;
        for (size_t i = 0; i < alternatives; ++i) {
            const NLPlaceId child = root.fixed_fields[start + index.lower + i];
            if (!nl_fixed_live(c, child) ||
                c->places[child - 1].type != array.target)
                return host(check, NL_CHECK_INTERNAL_ERROR, s->span) ? args[0]
                                                                     : 0;
            NLReferenceFacts ref = base.reference;
            ref.place = child;
            ref.incarnation = c->places[child - 1].incarnation;
            if (alternatives == 1)
                result.reference = ref;
            else
                elements[result.reference_count++] = ref;
        }
    }
    if (!result.type)
        return 0;
    const NLValueId value = new_value(check, result, s->span);
    if (!value)
        return 0;
    for (size_t i = 0; i < count; ++i)
        end_temporary(check, values[i]);
    return add(check, (NLCheckedNodeView){
                          .kind = kind,
                          .name = s->data.call.callee,
                          .span = s->span,
                          .type = result.type,
                          .first_argument = args[0],
                          .argument_count = count,
                          .copied_from =
                              full && array.owns_heap ? root.current_value : 0,
                          .has_scalar_result = kind == NL_CHECKED_SPAN_LENGTH,
                          .scalar_result = {result.type, result.scalar_known,
                                            result.scalar_value},
                          .result_count = 1,
                          .results = {{result.type, value}}});
}

static NLCheckedNodeId array4_read(Check *check, const Array4ReadCheck *active)
{
    const NLArray4ReadSource *s = &active->syntax;
    const NLSourceSpan span = nl_syntax_node_view(s->read)->span;
    const NLSourceSpan projection_span =
        nl_syntax_node_view(s->projection)->span;
    NLSemanticContext *c = check->context;
    NLCheckedFragment *f = check->artifact;
    const NLCheckedLoanPlan loan = view(check, active->loan)->loan;
    if (f->array4_read) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, span);
        return 0;
    }

    const NLCheckedNodeId base = expression(check, s->base);
    const NLValueId parent_value = base ? one_result(check, base) : 0;
    if (!parent_value)
        return 0;
    const NLSemanticValueView parent_ref = c->values[parent_value - 1];
    const NLSemanticTypeView parent_type = c->types[parent_ref.type - 1].view;
    if (parent_type.kind != NL_TYPE_REF || parent_type.is_exclusive ||
        parent_type.access != NL_ACCESS_READ ||
        !nl_array4_type(c, parent_type.target)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, base)->span,
             "ARRAY4-PARENT-TYPE",
             "array_element requires the ordinary read ref to Array4");
        return 0;
    }

    const NLCheckedNodeId index = expression(check, s->index);
    const NLValueId index_value = index ? one_result(check, index) : 0;
    if (!index_value)
        return 0;
    const NLSemanticValueView number = c->values[index_value - 1];
    if (number.type != nl_semantic_core_type(c, NL_TYPE_USIZE)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, index)->span,
             "ARRAY4-INDEX-TYPE", "array_element requires a usize index");
        return 0;
    }
    if (nl_syntax_node_view(s->index)->kind != NL_SYNTAX_USIZE_LITERAL) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, view(check, index)->span,
             "ARRAY4-INDEX-PROFILE",
             "the selected Array4 read uses an explicit usize literal");
        return 0;
    }
    if (nl_syntax_node_view(s->base)->kind != NL_SYNTAX_EXPR_NAME ||
        view(check, base)->symbol != loan.ref_symbol) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, view(check, base)->span,
             "ARRAY4-PARENT-PROFILE",
             "the selected Array4 read uses its own loan binding");
        return 0;
    }
    if (!concrete_ref(check, parent_value, projection_span) ||
        !reference_live(check, parent_value, projection_span))
        return 0;
    if (parent_ref.reference.place != loan.place ||
        parent_ref.reference.incarnation != loan.incarnation ||
        parent_ref.reference.scope != loan.scope ||
        parent_ref.reference.writable || !number.scalar_known) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, projection_span);
        return 0;
    }
    const NLSemanticTypeView array = c->types[parent_type.target - 1].view;
    const size_t k = number.scalar_value;
    if (k >= array.element_count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, index)->span,
             "ARRAY4-INDEX-BOUNDS", "usize index is outside the actual Array4");
        return 0;
    }
    const NLSemanticPlaceView root = c->places[loan.place - 1];
    const NLPlaceId child = root.fixed_fields[k];
    if (root.fixed_field_count != array.element_count ||
        !nl_fixed_live(c, child)) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, projection_span);
        return 0;
    }
    const NLSemanticPlaceView current = c->places[child - 1];
    if (current.parent_aggregate != loan.place ||
        current.parent_incarnation != loan.incarnation ||
        current.parent_field_index != k || current.type != array.target ||
        !current.current_value || current.current_value > c->value_count) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, projection_span);
        return 0;
    }
    if (conflicts(check, child, PLACE_ACCESS, parent_value, projection_span))
        return 0;

    const NLCheckedField field = {
        .present = true,
        .dependency_compatible = true,
        .base = loan.ref_symbol,
        .nominal = root.type,
        .type = current.type,
        .index = k,
        .parent = loan.place,
        .child = child,
        .parent_incarnation = root.incarnation,
        .child_incarnation = current.incarnation,
        .parent_fact = root.current_fact,
        .child_fact = current.current_fact,
        .access = NL_ACCESS_READ,
        .old_value = current.current_value,
    };
    /* Keep the actual parent's dependencies and scope while selecting the
     * existing child referent. The ref stays temporary inside this read. */
    NLSemanticValueView projected = parent_ref;
    projected.type = compound(check, NL_TYPE_REF, current.type, NL_ACCESS_READ,
                              false, projection_span);
    if (!projected.type)
        return 0;
    projected.reference.place = child;
    projected.reference.incarnation = current.incarnation;
    const NLValueId reference = new_value(check, projected, projection_span);
    if (!reference)
        return 0;
    view(check, base)->next_argument = index;
    const NLCheckedNodeId projection = add(
        check, (NLCheckedNodeView){.kind = NL_CHECKED_FIELD_REF,
                                   .span = projection_span,
                                   .type = projected.type,
                                   .symbol = loan.ref_symbol,
                                   .first_argument = base,
                                   .argument_count = 2,
                                   .field = field,
                                   .has_reference_result = true,
                                   .reference_result = projected.reference,
                                   .lifetime_place = loan.place,
                                   .lifetime_incarnation = root.incarnation,
                                   .lifetime_domain = root.governing_domain,
                                   .lifetime_range = root.placement,
                                   .result_count = 1,
                                   .results = {{projected.type, reference}}});
    NLValueId copy = 0;
    if (!projection ||
        !host(check, nl_sem_copy_value(c, current.current_value, &copy), span))
        return 0;
    const NLCheckedNodeId read =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_LINK_READ,
                                       .span = span,
                                       .type = current.type,
                                       .first_argument = projection,
                                       .argument_count = 1,
                                       .field = field,
                                       .value_use = NL_VALUE_COPIED,
                                       .result_count = 1,
                                       .results = {{current.type, copy}}});
    if (!read)
        return 0;
    end_temporary(check, reference);
    end_temporary(check, index_value);
    end_temporary(check, parent_value);
    /* The read result stays loose. Capture the exact prefix inherited by a
     * consumer after the three operands' last use, while the loan is active. */
    if ((!check->definition || active->destination) &&
        !host(check, nl_sem_clone(c, &f->array4_read_world), span))
        return 0;
    f->array4_read = read;
    return read;
}

/* An evaluated integer takes the facts of its path with it. Every later use,
 * after a join, a store, or a call, then asks the value and not its source.
 * A called body was already proved for every actual. There, facts that
 * contradict each other mark a value that this call does not evaluate. */
static bool retain_integer_proof(Check *check, NLCheckedNodeId id)
{
    const NLCheckedNodeView *node = view(check, id);
    NLSemanticContext *c = check->context;
    if (node->terminates || node->result_count != 1 ||
        (node->kind == NL_CHECKED_REGISTERED_CALL && called_from_c(check)))
        return true;
    const NLIntegerType *type = checked_integer(c, node->type);
    const NLValueId value = node->results[0].value;
    if (!type || !nl_integer_representation(type) ||
        !nl_guard_scalar_value(c, value, node->type, NULL))
        return true;
    const NLIntegerRange all = nl_integer_type_range(type);
    NLIntegerRange range = all;
    bool contradictory;
    if (!nl_integer_retained_range(check->artifact, c, id, type,
                                   checked_expression_range, check, &range,
                                   &contradictory))
        return host(check, NL_CHECK_OUT_OF_MEMORY, node->span);
    NLSemanticValueView *const v = &c->values[value - 1];
    /* The new range can exclude a pattern by itself. Record that now, so that
     * a caller that retains the same value again finds nothing to add. The
     * entry result is already sealed by then. */
    NLSemanticValueView bounded = *v;
    bounded.scalar_bounds = (NLScalarBounds){
        .present = true, .lower = range.lower, .upper = range.upper};
    const uint64_t mask = nl_integer_mask(type);
    const bool zero = nl_integer_carried_exclusion(type, bounded, 0) ||
                      integer_excluded(check, id, *v, type, 0);
    const bool ones = nl_integer_carried_exclusion(type, bounded, mask) ||
                      integer_excluded(check, id, *v, type, mask);
    const bool unentered = contradictory && check->caller;
    v->scalar_bounds = (NLScalarBounds){.present = unentered || zero || ones ||
                                                   range.lower != all.lower ||
                                                   range.upper != all.upper,
                                        .excludes_zero = zero,
                                        .excludes_ones = ones,
                                        .unentered = unentered,
                                        .lower = range.lower,
                                        .upper = range.upper};
    return true;
}

static NLCheckedNodeId evaluated_expression(Check *, const NLSyntaxNode *,
                                            NLTypeId);

static NLCheckedNodeId expression(Check *check, const NLSyntaxNode *syntax)
{
    return expression_for_parameter(check, syntax, 0);
}

static NLCheckedNodeId expression_for_parameter(Check *check,
                                                const NLSyntaxNode *syntax,
                                                NLTypeId expected_parameter)
{
    const NLCheckedNodeId id =
        evaluated_expression(check, syntax, expected_parameter);
    return id && !check->terminated && !retain_integer_proof(check, id) ? 0
                                                                        : id;
}

static NLCheckedNodeId constant_bool(Check *check, NLCheckedKind kind,
                                     NLSourceSpan span, bool bit)
{
    const NLTypeId type = nl_semantic_core_type(check->context, NL_TYPE_BOOL);
    const NLValueId value =
        new_value(check,
                  (NLSemanticValueView){
                      .type = type, .scalar_known = true, .scalar_value = bit},
                  span);
    return value ? add(check,
                       (NLCheckedNodeView){.kind = kind,
                                           .span = span,
                                           .type = type,
                                           .result_count = 1,
                                           .results = {{type, value}},
                                           .has_scalar_result = true,
                                           .scalar_result = {type, true, bit}})
                 : 0;
}

static bool assertion_operand_syntax(const NLSyntaxView *node)
{
    switch (node->kind) {
    case NL_SYNTAX_EXPR_NAME:
    case NL_SYNTAX_FIELD_DESIGNATOR:
    case NL_SYNTAX_BOOL_LITERAL:
    case NL_SYNTAX_U8_LITERAL:
    case NL_SYNTAX_U16_LITERAL:
    case NL_SYNTAX_INTEGER_LITERAL:
    case NL_SYNTAX_USIZE_LITERAL:
    case NL_SYNTAX_USIZE_EQUALITY:
    case NL_SYNTAX_ADDR_INEQUALITY:
    case NL_SYNTAX_USIZE_LESS_THAN:
    case NL_SYNTAX_USIZE_ORDERING:
    case NL_SYNTAX_LOGICAL_IF:
    case NL_SYNTAX_SHORT_CIRCUIT_BOOL:
        return true;
    case NL_SYNTAX_BLOCK:
        return !node->data.block.items && node->data.block.tail;
    default:
        return false;
    }
}

static size_t allocation_sites(const Check *);

/* One path of a call, checked apart from the world that goes on. It
 * closes there when it passed, went on normally, and left what it began with
 * in the same state as `first`, if one is given. */
static bool closed_trial(Check *check, const NLSyntaxView *node,
                         NLTypeId expected_parameter, Paths *paths,
                         NLSemanticContext **first, NLCheckedResult *result,
                         bool *closed)
{
    const NLHCustodyMark mark = nl_h_custody_mark(check->artifact);
    size_t sites = allocation_sites(check);
    /* The work of a trial counts, unlike its allocation sites. */
    if (!check->branch_budget)
        check->branch_budget = &check->branch_steps;
    if (!check->body_budget)
        check->body_budget = &check->body_steps;
    Check branch = *check;
    branch.paths = paths;
    branch.normal_integer_guard = NULL;
    branch.allocation_budget = &sites;
    branch.context = NULL;
    branch.artifact = calloc(1, sizeof(*branch.artifact));
    *closed = false;
    NLCheckStatus status =
        branch.artifact ? NL_CHECK_OK : NL_CHECK_OUT_OF_MEMORY;
    if (status == NL_CHECK_OK)
        status = nl_sem_clone(check->context, &branch.context);
    if (status != NL_CHECK_OK) {
        free(branch.artifact);
        return host(check, status, node->span);
    }
    *branch.artifact =
        (NLCheckedFragment){.source = check->source,
                            .context = branch.context,
                            .destroy_context = nl_semantic_destroy};
    status = nl_h_custody_attach(check->artifact, branch.artifact);
    if (status == NL_CHECK_OK) {
        const NLCheckedNodeId id = call(&branch, node, expected_parameter);
        const NLCheckedNodeView *const end = id ? view(&branch, id) : NULL;
        if (branch.status == NL_CHECK_OUT_OF_MEMORY)
            status = branch.status;
        else if (end && branch.status == NL_CHECK_OK && !branch.terminated &&
                 !paths->limited && !paths->sites->changed &&
                 end->result_count <= 1 &&
                 !nl_control_exits_count(branch.artifact->exits) &&
                 !nl_control_exits_count(branch.artifact->loop_returns)) {
            const NLCheckedResult left =
                end->result_count ? end->results[0]
                                  : (NLCheckedResult){.type = end->type};
            if (*first) {
                status = nl_sem_same_continuation(check->context, *first,
                                                  result->value, branch.context,
                                                  left.value, closed);
                *closed &= result->type == left.type;
            } else {
                *result = left;
                status = nl_sem_clone(branch.context, first);
                *closed = status == NL_CHECK_OK;
            }
        }
    }
    nl_h_custody_discard(check->artifact, branch.artifact, &mark);
    return host(check, status, node->span);
}

/* Check every path of a call from here. When all of them end alike,
 * the caller goes on along the first, and no choice made inside is left. */
static bool close_paths(Check *check, const NLSyntaxView *node,
                        NLTypeId expected_parameter, Paths *first,
                        NLSemanticContext **end, NLCheckedResult *result,
                        bool *closed)
{
    PathSites *const sites = check->paths->sites;
    Paths paths = {.sites = sites, .impossible = check->paths->impossible};
    for (size_t worlds = 1;; ++worlds) {
        if (sites->trials == PATH_TRIALS) {
            check->paths->limited = true;
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, node->span,
                 "CONTROL-PATH-LIMIT",
                 "too many paths of single calls are checked");
            return false;
        }
        ++sites->trials;
        if (!closed_trial(check, node, expected_parameter, &paths, end, result,
                          closed))
            return false;
        if (worlds == 1)
            *first = paths;
        if (!*closed || !next_path(&paths))
            return true;
        if (worlds == PATH_WORLDS) {
            *closed = false;
            return true;
        }
        paths.used = 0;
        paths.impossible = check->paths->impossible;
    }
}

static NLCheckedNodeId closed_call(Check *check, const NLSyntaxView *node,
                                   NLTypeId expected_parameter)
{
    Paths *const outer = check->paths;
    const bool closing = check->closing_call;
    PathSites *const sites = outer->sites;
    Paths first;
    NLSemanticContext *entry = NULL, *end = NULL;
    NLCheckedResult result = {0};
    bool closed = false;
    NLCheckedNodeId id = 0;
    check->closing_call = true;
    if (!close_paths(check, node, expected_parameter, &first, &end, &result,
                     &closed))
        goto done;
    if (!closed) {
        if (!sites->changed) {
            /* A pass that still learns takes the choices for its own. */
            if (sites->rounds < PATH_ROUNDS)
                learn_site(sites, node, SITE_SPLIT);
            else
                outer->limited = true;
        }
        check->closing_call = closing;
        id = call(check, node, expected_parameter);
        goto done;
    }
    if (!host(check, nl_sem_clone(check->context, &entry), node->span))
        goto done;
    first.used = 0;
    first.impossible = outer->impossible;
    check->paths = &first;
    id = call(check, node, expected_parameter);
    check->paths = outer;
    if (!id)
        goto done;
    /* The world that goes on is the one that the others were compared with. */
    const NLCheckedNodeView *const node_end = view(check, id);
    bool same = false;
    if (!host(check,
              nl_sem_same_continuation(
                  entry, end, result.value, check->context,
                  node_end->result_count ? node_end->results[0].value : 0,
                  &same),
              node->span)) {
        id = 0;
    } else if (!same || first.limited || first.used != first.known) {
        outer->limited = true;
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, node->span,
             "CONTROL-PATH-LIMIT", "a repeated call ends differently");
        id = 0;
    }
done:
    check->closing_call = closing;
    nl_semantic_destroy(entry);
    nl_semantic_destroy(end);
    return id;
}

static NLCheckedNodeId path_call(Check *check, const NLSyntaxView *node,
                                 NLTypeId expected_parameter)
{
    if (!open_paths(check))
        return call(check, node, expected_parameter);
    PathSites *const sites = check->paths->sites;
    const PathCall active = {.site = node, .outer = sites->call};
    sites->call = &active;
    const NLCheckedNodeId id =
        path_site(sites, node) == SITE_CLOSED && !sites->changed &&
                !check->owner_choice
            ? closed_call(check, node, expected_parameter)
            : call(check, node, expected_parameter);
    sites->call = active.outer;
    return id;
}

/* The type is one of C, or the type of an address of one. */
static bool names_foreign(const NLSemanticContext *c, NLTypeId type)
{
    if (!type)
        return false;
    const NLSemanticTypeView t = c->types[type - 1].view;
    return c->types[type - 1].foreign ||
           ((t.kind == NL_TYPE_REF || t.kind == NL_TYPE_PTR) &&
            c->types[t.target - 1].foreign);
}

static NLCheckedNodeId evaluated_expression(Check *check,
                                            const NLSyntaxNode *syntax,
                                            NLTypeId expected_parameter)
{
    /* Seed before any branch copies Check, so distinct syntactic trials in
     * sibling worlds share the finite source-profile counter. */
    if (check->allocation_budget == NULL)
        check->allocation_budget = &check->allocation_sites;
    const NLSyntaxView *const node = nl_syntax_node_view(syntax);
    if (!enter(check, node->span)) {
        return 0;
    }
    NLCheckedNodeId result = 0;
    if (check->assertion_condition && !assertion_operand_syntax(node)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, node->span,
             "ASSERT-CONDITION-PROFILE",
             "assert condition requires selected comparisons, logical "
             "operators, literals or local Copy reads");
        --check->depth;
        return 0;
    }
    if (check->in_function_body && node->kind != NL_SYNTAX_EXPR_NAME &&
        node->kind != NL_SYNTAX_EXPR_CALL && node->kind != NL_SYNTAX_BLOCK &&
        node->kind != NL_SYNTAX_FOREIGN_CALL &&
        node->kind != NL_SYNTAX_SUM_CONSTRUCTOR &&
        node->kind != NL_SYNTAX_FIELD_DESIGNATOR &&
        node->kind != NL_SYNTAX_MATCH && node->kind != NL_SYNTAX_IF &&
        node->kind != NL_SYNTAX_LOGICAL_IF &&
        node->kind != NL_SYNTAX_BOOL_LITERAL &&
        node->kind != NL_SYNTAX_SHORT_CIRCUIT_BOOL &&
        node->kind != NL_SYNTAX_LOOP && node->kind != NL_SYNTAX_U8_LITERAL &&
        node->kind != NL_SYNTAX_U16_LITERAL &&
        node->kind != NL_SYNTAX_INTEGER_LITERAL &&
        node->kind != NL_SYNTAX_USIZE_LITERAL &&
        node->kind != NL_SYNTAX_USIZE_EQUALITY &&
        node->kind != NL_SYNTAX_ADDR_INEQUALITY &&
        node->kind != NL_SYNTAX_USIZE_LESS_THAN &&
        node->kind != NL_SYNTAX_USIZE_ORDERING &&
        node->kind != NL_SYNTAX_USIZE_ADDITION &&
        node->kind != NL_SYNTAX_USIZE_SUBTRACTION &&
        node->kind != NL_SYNTAX_USIZE_MULTIPLICATION &&
        node->kind != NL_SYNTAX_USIZE_DIVISION &&
        node->kind != NL_SYNTAX_USIZE_REMAINDER &&
        node->kind != NL_SYNTAX_SHIFT && node->kind != NL_SYNTAX_NEGATION &&
        node->kind != NL_SYNTAX_ARRAY4_CONSTRUCTOR &&
        node->kind != NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR &&
        node->kind != NL_SYNTAX_AGGREGATE &&
        node->kind != NL_SYNTAX_LOCAL_READ_LOAN &&
        node->kind != NL_SYNTAX_LOCAL_WRITE_LOAN &&
        node->kind != NL_SYNTAX_ALLOCATED_INTO_SLOT &&
        node->kind != NL_SYNTAX_ALLOCATED_ERASE_SLOT &&
        node->kind != NL_SYNTAX_ALLOCATED_REF &&
        node->kind != NL_SYNTAX_ALLOCATED_TRY) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, node->span,
             "P8-BODY-PROFILE",
             "expression needs a richer relative body analysis");
        --check->depth;
        return 0;
    }
    if (node->kind == NL_SYNTAX_MATCH || node->kind == NL_SYNTAX_IF ||
        node->kind == NL_SYNTAX_LOGICAL_IF || node->kind == NL_SYNTAX_LOOP) {
        for (size_t i = 0; i < check->context->value_count; ++i)
            if (check->context->values[i].carrier != NL_CARRIER_ENDED &&
                check->context->values[i].dependencies ==
                    NL_EXACT_VALUE_DEPENDENCIES) {
                fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, node->span,
                     "FIELD-DEPENDENCY-CONTROL-PRECISION",
                     "exact ValueFact evidence is not admitted by this control "
                     "join");
                --check->depth;
                return 0;
            }
    }
    const bool span_option = check->span_option;
    check->span_option = false;
    if (node->kind == NL_SYNTAX_EXPR_NAME) {
        result = equal_name(check, node->data.name, "unit")
                     ? add(check, (NLCheckedNodeView){.kind = NL_CHECKED_UNIT,
                                                      .span = node->span,
                                                      .type = 1})
                     : identifier(check, node);
    } else if (node->kind == NL_SYNTAX_USIZE_EQUALITY ||
               node->kind == NL_SYNTAX_ADDR_INEQUALITY ||
               node->kind == NL_SYNTAX_USIZE_LESS_THAN ||
               node->kind == NL_SYNTAX_USIZE_ORDERING) {
        result = scalar_comparison(check, node);
    } else if (node->kind == NL_SYNTAX_USIZE_DIVISION ||
               node->kind == NL_SYNTAX_USIZE_REMAINDER) {
        result = usize_divisor(check, syntax);
    } else if (node->kind == NL_SYNTAX_USIZE_ADDITION ||
               node->kind == NL_SYNTAX_USIZE_SUBTRACTION ||
               node->kind == NL_SYNTAX_USIZE_MULTIPLICATION) {
        result = usize_arithmetic(check, syntax);
    } else if (node->kind == NL_SYNTAX_SHIFT) {
        result = integer_shift(check, node);
    } else if (node->kind == NL_SYNTAX_NEGATION) {
        result = integer_negation(check, node);
    } else if (node->kind == NL_SYNTAX_U8_LITERAL ||
               node->kind == NL_SYNTAX_U16_LITERAL ||
               node->kind == NL_SYNTAX_INTEGER_LITERAL ||
               node->kind == NL_SYNTAX_USIZE_LITERAL) {
        result = typed_literal(check, node);
    } else if (node->kind == NL_SYNTAX_ALLOCATED_INTO_SLOT ||
               node->kind == NL_SYNTAX_ALLOCATED_ERASE_SLOT) {
        result = allocated_raw(check, node,
                               node->kind == NL_SYNTAX_ALLOCATED_INTO_SLOT
                                   ? NL_RAW_INTO_SLOT
                                   : NL_RAW_ERASE_SLOT);
    } else if (node->kind == NL_SYNTAX_ALLOCATED_REF) {
        result = allocated_ref(check, syntax);
    } else if (node->kind == NL_SYNTAX_ALLOCATED_TRY) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, node->span,
             "ALLOCATED-OUTCOME-PRECISION",
             "fallible allocation requires direct consuming outcome match in "
             "this slice");
    } else if (node->kind == NL_SYNTAX_EXPR_CALL) {
        const Array4ReadCheck *active = check->array4_read;
        if (active && syntax == active->syntax.read &&
            !array4_ordinary_name(check, syntax) &&
            !array4_ordinary_name(check, active->syntax.projection))
            result = array4_read(check, active);
        else
            result = path_call(check, node, expected_parameter);
    } else if (node->kind == NL_SYNTAX_BLOCK) {
        result = source_block(check, node);
    } else if (node->kind == NL_SYNTAX_SUM_CONSTRUCTOR) {
        result = sum_constructor(check, node);
    } else if (node->kind == NL_SYNTAX_ARRAY4_CONSTRUCTOR ||
               node->kind == NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR) {
        result = array4_constructor(check, node);
    } else if (node->kind == NL_SYNTAX_FIELD_DESIGNATOR) {
        result = field_read(check, node);
    } else if (node->kind == NL_SYNTAX_MATCH) {
        result = sum_match(check, node);
    } else if (node->kind == NL_SYNTAX_BOOL_LITERAL) {
        result = constant_bool(check, NL_CHECKED_BOOL_LITERAL, node->span,
                               equal_name(check, node->span, "true"));
    } else if (node->kind == NL_SYNTAX_SHORT_CIRCUIT_BOOL) {
        const size_t arm = nl_logical_decisive_arm(check->source, node->span);
        if (arm >= 2) {
            fail(check, NL_CHECK_INTERNAL_ERROR, node->span, "LOGICAL-OPERATOR",
                 "invalid short-circuit origin");
        } else {
            result = constant_bool(check, NL_CHECKED_SHORT_CIRCUIT_BOOL,
                                   node->span, arm == 0);
        }
    } else if (node->kind == NL_SYNTAX_IF ||
               node->kind == NL_SYNTAX_LOGICAL_IF) {
        result = source_if(check, node);
    } else if (node->kind == NL_SYNTAX_LOOP) {
        result = source_loop(check, node);
    } else if (node->kind == NL_SYNTAX_LOCAL_READ_LOAN ||
               node->kind == NL_SYNTAX_LOCAL_WRITE_LOAN) {
        result = source_local_loan(check, node);
    } else if (node->kind == NL_SYNTAX_AGGREGATE) {
        result = aggregate(check, node);
    } else if (node->kind == NL_SYNTAX_FOREIGN_CALL) {
        result = foreign_call(check, node);
    } else {
        fail(check, NL_CHECK_INTERNAL_ERROR, node->span, "P3-INTERNAL",
             "expected expression syntax");
    }
    if (result && check->assertion_condition &&
        (node->kind == NL_SYNTAX_EXPR_NAME ||
         node->kind == NL_SYNTAX_FIELD_DESIGNATOR) &&
        (view(check, result)->value_use != NL_VALUE_COPIED ||
         (node->kind == NL_SYNTAX_FIELD_DESIGNATOR &&
          view(check, result)->kind != NL_CHECKED_FIELD_READ))) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, node->span,
             "ASSERT-CONDITION-PROFILE",
             "assert can only read a lexical Copy value or fixed Copy field");
        result = 0;
    }
    if (result && !span_option &&
        nl_span_option_type(check->context, view(check, result)->type)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, node->span, "SPAN-OPTION-POSITION",
             "an Option of a span is only an argument or a match scrutinee");
        result = 0;
    }
    if (result && names_foreign(check->context, view(check, result)->type)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, node->span, "EXTERN-TYPE-USE",
             "a ref to a type of C is only an argument of a function");
        result = 0;
    }
    --check->depth;
    return result;
}

static NLCheckedNodeId binding(Check *check, const NLSyntaxView *syntax)
{
    if (!lexical_source_name(check, syntax->data.binding.name))
        return 0;
    /* Resolve names from spans, not tokens or reparsed text. This sole name
     * copy becomes registry ownership; lexemes elsewhere remain borrowed. */
    NLSourceView name;
    if (!nl_source_view(check->source, syntax->data.binding.name, &name)) {
        fail(check, NL_CHECK_INTERNAL_ERROR, syntax->span, "P3-INTERNAL",
             "invalid binding span");
        return 0;
    }
    char *const owned_name = malloc(name.length + 1);
    if (owned_name == NULL) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->data.binding.name);
        return 0;
    }
    memcpy(owned_name, name.bytes, name.length);
    owned_name[name.length] = 0;
    if (nl_semantic_find_binding(check->context, owned_name) != 0) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->data.binding.name,
             "P3-DUPLICATE-BINDING",
             "binding is single-assignment in this semantic scope");
        free(owned_name);
        return 0;
    }
    const NLCheckedNodeId initializer =
        expression(check, syntax->data.binding.initializer);
    if (initializer == 0) {
        free(owned_name);
        return 0;
    }
    const NLCheckedNodeView initialized = *view(check, initializer);
    if (initialized.result_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->data.binding.name,
             "P3-DIRECT-RECEIVING-UNSUPPORTED",
             "single-name binding needs one value; direct multi-result "
             "receiving is outside P2/P3");
        free(owned_name);
        return 0;
    }
    NLSymbolId symbol;
    const NLCheckStatus status = nl_sem_bind(
        check->context, owned_name, initialized.results[0].value, &symbol);
    free(owned_name);
    if (!host(check, status, syntax->data.binding.name)) {
        return 0;
    }
    return add(check, (NLCheckedNodeView){.kind = NL_CHECKED_BINDING,
                                          .span = syntax->span,
                                          .name = syntax->data.binding.name,
                                          .type = initialized.type,
                                          .symbol = symbol,
                                          .initializer = initializer});
}

static char *source_name_copy(Check *check, NLSourceSpan span)
{
    NLSourceView bytes;
    if (!nl_source_view(check->source, span, &bytes)) {
        (void)host(check, NL_CHECK_INTERNAL_ERROR, span);
        return NULL;
    }
    char *name = malloc(bytes.length + 1);
    if (name == NULL) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, span);
        return NULL;
    }
    memcpy(name, bytes.bytes, bytes.length);
    name[bytes.length] = 0;
    return name;
}

static bool fresh_name(Check *check, const char *name, NLSourceSpan span)
{
    if (!lexical_name(check, name, strlen(name), span))
        return false;
    for (size_t i = check->binding_floor; i < check->context->binding_count;
         ++i) {
        if (!check->context->bindings[i].hidden &&
            strcmp(name, check->context->bindings[i].name) == 0) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P5-DUPLICATE-BINDING",
                 "binding name already exists in current lexical scope");
            return false;
        }
    }
    return true;
}

static NLTypeId nominal_application(Check *check, const NLSyntaxView *use,
                                    bool establish)
{
    NLSemanticContext *c = check->context;
    const NLSyntaxNode *argument = use->data.aggregate.type_arguments;
    NLSourceSpan name = use->data.aggregate.type_name;
    if (!c->nominal_family ||
        !equal_name(check, name, c->nominal_family->name)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, name, "NOMINAL-UNKNOWN-FAMILY",
             "unknown nominal family");
        return 0;
    }
    if (argument == NULL || nl_syntax_next_argument(argument) != NULL) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, use->span, "NOMINAL-ARITY",
             "explicit type arguments must match the family arity");
        return 0;
    }
    const NLTypeId actual = check_type(check, argument);
    if (!actual)
        return 0;
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (actual != nl_semantic_core_type(c, NL_TYPE_U8) &&
        actual != nl_semantic_core_type(c, NL_TYPE_BYTE) && actual != usize) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, use->span,
             "NOMINAL-ARGUMENT-PROFILE",
             "type argument is outside the selected nominal source profile");
        return 0;
    }
    NLTypeId instance = nl_nominal_lookup(c, actual);
    if (actual == usize && (establish || instance)) {
        /* Bind the native target at the first concrete usize application.
         * Registration owns the candidate; replay validates its bound facts. */
        NLNominalUsizeTarget *target = &c->nominal_family->usize_target;
        bool ready;
        if (establish && !target->size)
            ready = nl_nominal_prepare_usize_target(c, target);
        else
            ready = nl_nominal_usize_target(c) != NULL;
        if (!ready) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, use->span,
                 "NOMINAL-USIZE-TARGET",
                 "nominal usize requires the native size_t target facts");
            return 0;
        }
    }
    if (establish && !instance &&
        !host(check, nl_nominal_instantiate(c, actual, &instance), use->span))
        return 0;
    if (!instance) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, use->span,
             "NOMINAL-UNIT-PROFILE",
             "this nominal application needs its completed source unit");
    }
    return instance;
}

static NLTypeId aggregate_type(Check *check, const NLSyntaxView *use)
{
    if (use->data.aggregate.type_arguments)
        return nominal_application(check, use, false);
    const NLSourceSpan name = use->data.aggregate.type_name;
    if (check->context->nominal_family &&
        equal_name(check, name, check->context->nominal_family->name))
        return nominal_application(check, use, false);
    for (size_t i = 0; i < check->context->type_count; ++i) {
        const NLTypeEntry *entry = &check->context->types[i];
        if (entry->name != NULL && equal_name(check, name, entry->name)) {
            if (entry->incomplete) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, name,
                     "REC-INCOMPLETE-TYPE",
                     "aggregate construction needs completion");
                return 0;
            }
            if (entry->view.field_count == 0) {
                fail(
                    check, NL_CHECK_SEMANTIC_UNSUPPORTED, name,
                    "P5-AGGREGATE-SHAPE-UNSUPPORTED",
                    "type has no registered aggregate shape in selected slice");
                return 0;
            }
            return i + 1;
        }
    }
    /* A pattern may name the core grant before its value is checked. */
    if (use->kind == NL_SYNTAX_AGGREGATE_BINDING &&
        equal_name(check, name, "OneBacking"))
        return core_grant_type(check, name);
    fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P5-UNKNOWN-AGGREGATE",
         "unknown registered aggregate type");
    return 0;
}

static bool aggregate_fields(Check *check, NLTypeId type,
                             const NLSyntaxNode *fields, size_t count,
                             bool construction,
                             size_t indices[NL_SEMANTIC_MAX_FIELDS])
{
    const NLTypeEntry *entry = &check->context->types[type - 1];
    bool seen[NL_SEMANTIC_MAX_FIELDS] = {false};
    size_t n = 0;
    for (const NLSyntaxNode *f = fields; f != NULL;
         f = nl_syntax_next_argument(f)) {
        const NLSyntaxView *v = nl_syntax_node_view(f);
        const NLSourceSpan name =
            construction ? v->data.binding.name : v->data.receiver.field;
        size_t index = entry->view.field_count;
        bool reversed = false;
        for (size_t j = 0; j < entry->view.field_count; ++j) {
            if (equal_name(check, name, entry->field_names[j])) {
                index = j;
                break;
            }
            reversed |=
                !construction &&
                equal_name(check, v->data.receiver.name, entry->field_names[j]);
        }
        if (index == entry->view.field_count && reversed) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P5-AGGREGATE-FIELD",
                 "unknown aggregate field; a pattern is written field: name");
            return false;
        }
        if (index == entry->view.field_count || seen[index]) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P5-AGGREGATE-FIELD",
                 "unknown or duplicate aggregate field");
            return false;
        }
        seen[index] = true;
        indices[n++] = index;
    }
    if (count != entry->view.field_count || n != count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR,
             fields == NULL ? (NLSourceSpan){0, 0}
                            : nl_syntax_node_view(fields)->span,
             "P5-AGGREGATE-FIELD-COUNT",
             "all aggregate fields must occur exactly once");
        return false;
    }
    return true;
}

static NLValueId *draft_ids(Check *check, size_t count, NLSourceSpan span)
{
    NLValueId *const ids = nl_list_draft_ids(check->context, count);
    if (!ids)
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, span);
    return ids;
}

static NLValueId receive_aggregate_members(Check *check,
                                           NLSemanticValueView package,
                                           NLSourceSpan span)
{
    const NLValueId value = new_value(check, package, span);
    if (value == 0)
        return 0;
    NLSemanticContext *c = check->context;
    for (size_t i = 0; i < package.field_count; ++i) {
        NLSemanticValueView *member = &c->values[package.fields[i] - 1];
        member->carrier = NL_CARRIER_AGGREGATE;
        member->aggregate_owner = value;
        member->owner_place = 0;
    }
    return value;
}

/* The parts of an owning formal are as unknown as separate formals would be.
 * EVERY call checks the relation of the actual pointer, owner and Domain. */
static NLValueId unknown_owner_product(Check *definition, NLTypeId type,
                                       NLSourceSpan span)
{
    NLSemanticContext *c = definition->context;
    NLSemanticValueView package = {
        .type = type, .field_count = c->types[type - 1].view.field_count};
    NLValueId members[NL_SEMANTIC_MAX_FIELDS] = {0};
    package.fields = members;
    for (size_t i = 0; i < package.field_count; ++i) {
        const NLTypeId member = c->types[type - 1].field_types[i];
        if (member == nl_semantic_domain_type(c)) {
            NLDomainId identity;
            if (!host(definition, nl_sem_new_domain(c, &identity, &members[i]),
                      span))
                return 0;
            definition->symbolic_domains = identity;
        } else if (c->types[member - 1].view.kind == NL_TYPE_PTR) {
            const NLTypeId target = c->types[member - 1].view.target;
            NLSemanticValueView pointer = {.type = member};
            NLPlaceId place;
            /* The caller's allocation has already settled this layout. */
            const NLCheckStatus layout = nl_allocated_prepare_layout(c, target);
            const NLValueId referent =
                unknown_product_member(definition, target, span, 0);
            if (!referent ||
                (layout != NL_CHECK_SEMANTIC_UNSUPPORTED &&
                 !host(definition, layout, span)) ||
                !host(definition,
                      nl_sem_new_place(c, target, 0, true, referent, &place),
                      span))
                return 0;
            pointer.reference = (NLReferenceFacts){
                .place = place,
                .incarnation = c->places[place - 1].incarnation,
                .provenance = NL_PROVENANCE_VALID,
                .readable = true,
                .writable = true};
            members[i] = new_value(definition, pointer, span);
        } else {
            members[i] = unknown_product_member(definition, member, span, 0);
        }
        if (!members[i])
            return 0;
    }
    return receive_aggregate_members(definition, package, span);
}

/* Definitions own symbolic packages and never borrow an actual's placement. */
static NLValueId unknown_product_member(Check *check, NLTypeId type,
                                        NLSourceSpan span, size_t depth)
{
    if (depth >= NL_SEMANTIC_MAX_DEPTH) {
        (void)host(check, NL_CHECK_RESOURCE_LIMIT, span);
        return 0;
    }
    NLSemanticValueView package = {.type = type};
    const NLTypeEntry *t = &check->context->types[type - 1];
    if (!nl_ordinary_copy_product_type(check->context, type) &&
        !nl_fixed_array_type(check->context, type))
        return new_value(check, package, span);
    package.field_count = t->view.field_count;
    const NLTypeId *const types = t->field_types;
    NLValueId *const members = draft_ids(check, package.field_count, span);
    if (!members)
        return 0;
    package.fields = members;
    for (size_t i = 0; i < package.field_count; ++i) {
        members[i] = unknown_product_member(check, types[i], span, depth + 1);
        if (!members[i])
            return 0;
    }
    return receive_aggregate_members(check, package, span);
}

static void retain_entry_world(const Check *, bool *);

static NLCheckedNodeId aggregate(Check *check, const NLSyntaxView *syntax)
{
    const NLTypeId type = aggregate_type(check, syntax);
    if (type == 0)
        return 0;
    const bool ordinary = nl_ordinary_copy_product_type(check->context, type);
    if (check->result_world && ordinary &&
        (nl_nominal_instance(check->context, type) ||
         !nl_c17_pair_type(check->context, type,
                           nl_semantic_core_type(check->context, NL_TYPE_U8))))
        retain_entry_world(check, check->result_world);
    /* Only a successful allocation issues a core grant (section 3.2a). */
    const bool owning = nl_owner_product_type(check->context, type) &&
                        !check->context->types[type - 1].one_backing_target;
    if (check->result_world && owning)
        retain_entry_world(check, check->result_world);
    const NLNominalFamily *family = check->context->nominal_family;
    const bool closed_instance = family && family->function &&
                                 family->function == check->body_function &&
                                 nl_nominal_instance(check->context, type);
    if (check->in_function_body && !avs_type(check->context, type) &&
        !ordinary && !owning) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "P8-BODY-PROFILE",
             "function-body construction needs an eligible completed product");
        return 0;
    }
    size_t indices[NL_SEMANTIC_MAX_FIELDS];
    if (!aggregate_fields(check, type, syntax->data.aggregate.fields,
                          syntax->data.aggregate.count, true, indices))
        return 0;
    NLSemanticContext *c = check->context;
    NLSemanticValueView package = {.type = type,
                                   .field_count = syntax->data.aggregate.count};
    NLValueId members[NL_SEMANTIC_MAX_FIELDS] = {0};
    package.fields = members;
    const NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_AGGREGATE,
                                       .span = syntax->span,
                                       .name = syntax->data.aggregate.type_name,
                                       .type = type});
    if (id == 0)
        return 0;
    NLCheckedNodeId previous = 0;
    size_t n = 0;
    for (const NLSyntaxNode *f = syntax->data.aggregate.fields; f != NULL;
         f = nl_syntax_next_argument(f), ++n) {
        const NLSyntaxView *field = nl_syntax_node_view(f);
        const NLCheckedNodeId init =
            expression(check, field->data.binding.initializer);
        if (init == 0)
            return 0;
        const size_t index = indices[n];
        const NLTypeId member = c->types[type - 1].field_types[index];
        const NLValueId value =
            storage_operand(check, init, ordinary || owning ? member : 0);
        if (value == 0)
            return 0;
        if (c->values[value - 1].type !=
            c->types[type - 1].field_types[index]) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, init)->span,
                 "P5-FIELD-TYPE",
                 "aggregate initializer type differs from registered field");
            return 0;
        }
        if (closed_instance && c->values[value - 1].type ==
                                   nl_semantic_core_type(c, NL_TYPE_BYTE)) {
            const NLCheckedNodeView *actual = view(check, init);
            if (!check->nominal_octet_symbol ||
                actual->kind != NL_CHECKED_IDENTIFIER ||
                actual->symbol != check->nominal_octet_symbol ||
                actual->value_use != NL_VALUE_COPIED) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, actual->span,
                     "NOMINAL-BYTE-INITIALIZER",
                     "byte field needs a Copy of the selected local producer");
                return 0;
            }
        }
        if (closed_instance &&
            c->values[value - 1].type ==
                nl_semantic_core_type(c, NL_TYPE_USIZE) &&
            view(check, init)->kind != NL_CHECKED_USIZE_LITERAL) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, view(check, init)->span,
                 "NOMINAL-USIZE-INITIALIZER",
                 "usize field needs a direct typed decimal literal");
            return 0;
        }
        members[index] = value;
        const NLCheckedNodeId field_id =
            add(check, (NLCheckedNodeView){.kind = NL_CHECKED_AGGREGATE_FIELD,
                                           .span = field->span,
                                           .name = field->data.binding.name,
                                           .initializer = init,
                                           .field_index = index,
                                           .type = c->values[value - 1].type});
        if (field_id == 0)
            return 0;
        if (previous == 0)
            view(check, id)->first_argument = field_id;
        else
            view(check, previous)->next_argument = field_id;
        previous = field_id;
        ++view(check, id)->argument_count;
    }
    const NLValueId value =
        receive_aggregate_members(check, package, syntax->span);
    if (value == 0)
        return 0;
    view(check, id)->result_count = 1;
    view(check, id)->results[0] = (NLCheckedResult){type, value};
    return id;
}

static NLCheckedNodeId source_binding(Check *check, const NLSyntaxView *syntax)
{
    const bool multi = syntax->kind == NL_SYNTAX_MULTI_BINDING;
    const bool destructure = syntax->kind == NL_SYNTAX_AGGREGATE_BINDING;
    const size_t count = multi         ? syntax->data.multi_binding.count
                         : destructure ? syntax->data.aggregate.count
                                       : 1;
    if (count > NL_SEMANTIC_MAX_FIELDS) {
        fail(check, NL_CHECK_RESOURCE_LIMIT, syntax->span, "P5-RECEIVER-LIMIT",
             "P5 receiver budget exceeded");
        return 0;
    }
    const NLSyntaxNode *receivers = multi ? syntax->data.multi_binding.receivers
                                    : destructure
                                        ? syntax->data.aggregate.fields
                                        : NULL;
    const NLSyntaxNode *initializer =
        multi         ? syntax->data.multi_binding.initializer
        : destructure ? syntax->data.aggregate.initializer
                      : syntax->data.binding.initializer;
    NLTypeId type = 0;
    size_t indices[NL_SEMANTIC_MAX_FIELDS] = {0};
    if (destructure) {
        type = aggregate_type(check, syntax);
        if (type == 0 ||
            !aggregate_fields(check, type, receivers, count, false, indices))
            return 0;
        if (check->in_function_body && !avs_type(check->context, type) &&
            !nl_ordinary_copy_product_type(check->context, type) &&
            !nl_owner_product_type(check->context, type) &&
            !(check->allocated_slice &&
              check->context->types[type - 1].one_backing_target != 0)) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "P8-BODY-PROFILE",
                 "function-body destructuring needs an eligible completed "
                 "product");
            return 0;
        }
    }
    char *names[NL_SEMANTIC_MAX_FIELDS] = {NULL};
    NLSourceSpan spans[NL_SEMANTIC_MAX_FIELDS];
    NLCheckedNodeId result = 0;
    const NLSyntaxNode *r = receivers;
    for (size_t i = 0; i < count; ++i) {
        spans[i] = receivers == NULL
                       ? syntax->data.binding.name
                       : nl_syntax_node_view(r)->data.receiver.name;
        names[i] = source_name_copy(check, spans[i]);
        if (names[i] == NULL || !fresh_name(check, names[i], spans[i]))
            goto cleanup;
        for (size_t j = 0; j < i; ++j) {
            if (strcmp(names[i], names[j]) == 0) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, spans[i],
                     "P5-DUPLICATE-RECEIVER",
                     "result receivers must be distinct");
                goto cleanup;
            }
        }
        if (r != NULL)
            r = nl_syntax_next_argument(r);
    }
    const NLSyntaxView *saved_initializer = check->simple_initializer;
    check->simple_initializer =
        !multi && !destructure ? nl_syntax_node_view(initializer) : NULL;
    const NLCheckedNodeId init = expression(check, initializer);
    check->simple_initializer = saved_initializer;
    if (init == 0)
        goto cleanup;
    if (check->terminated) {
        result = init;
        goto cleanup;
    }
    NLCheckedNodeView rhs = *view(check, init);
    const bool nominal_producer = !multi && !destructure &&
                                  check->context->nominal_family &&
                                  check->context->nominal_family->producer ==
                                      nl_syntax_node_view(initializer);
    if (nominal_producer &&
        (rhs.kind != NL_CHECKED_NUMERIC_CONVERSION ||
         rhs.type != nl_semantic_core_type(check->context, NL_TYPE_BYTE))) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, rhs.span, "NOMINAL-BYTE-PRODUCER",
             "selected byte producer needs the existing explicit conversion");
        goto cleanup;
    }
    NLValueId values[NL_SEMANTIC_MAX_FIELDS] = {0};
    if (destructure) {
        if (rhs.result_count != 1 || rhs.results[0].type != type) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, init)->span,
                 "P5-DESTRUCTURE-TYPE",
                 "destructuring RHS must be the selected aggregate");
            goto cleanup;
        }
        const NLValueId aggregate_value = rhs.results[0].value;
        const NLSemanticValueView original =
            check->context->values[aggregate_value - 1];
        if (original.field_count != count) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "P5-AGGREGATE-VALUE-UNSUPPORTED",
                 "aggregate member packages are unavailable");
            goto cleanup;
        }
        /* Complete whole-value destruction, not a partial-move binding state.
         */
        check->context->values[aggregate_value - 1].carrier = NL_CARRIER_ENDED;
        for (size_t i = 0; i < count; ++i) {
            values[i] = original.fields[indices[i]];
            check->context->values[values[i] - 1].carrier = NL_CARRIER_LOOSE;
            check->context->values[values[i] - 1].aggregate_owner = 0;
        }
    } else if (!multi && rhs.result_count == 0 && rhs.type == 1) {
        values[0] =
            new_value(check, (NLSemanticValueView){.type = 1}, syntax->span);
        if (values[0] == 0)
            goto cleanup;
    } else {
        if (rhs.result_count != count) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                 "P5-RESULT-ARITY",
                 "receiver count must exactly match independent checked "
                 "results");
            goto cleanup;
        }
        if (multi && check->in_function_body && rhs.kind != NL_CHECKED_TAKE) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, rhs.span,
                 "P8-BODY-PROFILE",
                 "receive both results where take is called");
            goto cleanup;
        }
        for (size_t i = 0; i < count; ++i)
            values[i] = rhs.results[i].value;
    }
    result = add(check, (NLCheckedNodeView){
                            .kind = multi         ? NL_CHECKED_MULTI_BINDING
                                    : destructure ? NL_CHECKED_AGGREGATE_BINDING
                                                  : NL_CHECKED_BINDING,
                            .span = syntax->span,
                            .initializer = init,
                            .type = 1});
    if (result == 0)
        goto cleanup;
    NLCheckedNodeId previous = 0;
    for (size_t i = 0; i < count; ++i) {
        NLSymbolId symbol = 0;
        if (!host(check,
                  nl_sem_bind_in_scope(check->context, names[i], values[i],
                                       check->binding_floor, &symbol),
                  spans[i])) {
            result = 0;
            goto cleanup;
        }
        if (nominal_producer)
            check->nominal_octet_symbol = symbol;
        const NLTypeId received = check->context->values[values[i] - 1].type;
        const bool product_receiver =
            destructure &&
            (nl_ordinary_copy_product_type(check->context, type) ||
             nl_owner_product_type(check->context, type)) &&
            (nl_ordinary_copy_product_type(check->context, received) ||
             nl_heap_array_type(check->context, received));
        if (product_receiver ||
            (!destructure &&
             (nl_ordinary_integer_loan_type(check->context, received) ||
              nl_fixed_type(check->context, received) ||
              nl_ordinary_sum_type(check->context, received) ||
              nl_owner_product_type(check->context, received) ||
              (check->allocated_slice && received == 2))))
            check->context
                ->places[check->context->bindings[symbol - 1].view.place - 1]
                .implicit_local = true;
        const NLCheckedNodeId receiver =
            add(check, (NLCheckedNodeView){
                           .kind = NL_CHECKED_RECEIVER,
                           .span = spans[i],
                           .name = spans[i],
                           .value_use = NL_VALUE_RECEIVED,
                           .symbol = symbol,
                           .type = check->context->values[values[i] - 1].type,
                           .field_index = indices[i]});
        if (receiver == 0) {
            result = 0;
            goto cleanup;
        }
        if (previous == 0)
            view(check, result)->first_argument = receiver;
        else
            view(check, previous)->next_argument = receiver;
        previous = receiver;
        ++view(check, result)->argument_count;
        if (!multi && !destructure) {
            view(check, result)->symbol = symbol;
            view(check, result)->name = spans[i];
        }
    }
    if (result != 0 && check->capture_copy_body &&
        !host(check,
              nl_copy_body_event(check->artifact, result, check->context, true),
              syntax->span))
        result = 0;
    if (result != 0 && rhs.kind == NL_CHECKED_ARRAY4_CONSTRUCTOR &&
        !host(check, nl_array4_capture(check->artifact, result, check->context),
              syntax->span))
        result = 0;
cleanup:
    for (size_t i = 0; i < count; ++i)
        free(names[i]);
    return result;
}

static bool discard_results(Check *check, NLCheckedNodeId id)
{
    const NLCheckedNodeView node = *view(check, id);
    for (size_t r = 0; r < node.result_count; ++r) {
        if (!check->context->types[node.results[r].type - 1]
                 .view.is_discardable) {
            fail(
                check, NL_CHECK_SEMANTIC_ERROR, node.span,
                "P5-DISCARDABLE-REQUIRED",
                "expression statement cannot discard a non-Discardable result");
            return false;
        }
    }
    for (size_t r = 0; r < node.result_count; ++r)
        end_temporary(check, node.results[r].value);
    return true;
}

static NLCheckedNodeId source_statement(Check *check,
                                        const NLSyntaxView *syntax)
{
    const NLCheckedNodeId init =
        expression(check, syntax->data.statement.expression);
    if (init == 0)
        return 0;
    if (check->terminated)
        return init;
    if (!discard_results(check, init))
        return 0;
    return add(check, (NLCheckedNodeView){.kind = NL_CHECKED_STATEMENT,
                                          .span = syntax->span,
                                          .initializer = init,
                                          .type = 1});
}

static bool end_bindings(Check *check, size_t floor, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLUncheckedProof *qualified = nl_h_unchecked_data(check->artifact);
    if (check->in_source_loan && qualified && qualified->has_pointer &&
        qualified->has_read && qualified->read.assumed_conditions) {
        /* Release the confined borrow package before its stability carrier.
         * This ends only a local ref value, NEVER its conditional H target.
         * No surviving unknown ref may escape this lexical teardown. */
        for (size_t i = floor; i < c->binding_count; ++i) {
            NLBindingEntry *entry = &c->bindings[i];
            if (entry->hidden || entry->view.availability != NL_AVAILABLE ||
                entry->view.value != qualified->read.reference_value)
                continue;
            const NLSemanticValueView borrow = c->values[entry->view.value - 1];
            const NLSemanticTypeView borrow_type =
                c->types[entry->view.type - 1].view;
            if (borrow_type.kind != NL_TYPE_REF || borrow_type.is_exclusive ||
                borrow_type.access != NL_ACCESS_READ ||
                borrow.reference.provenance != NL_PROVENANCE_UNKNOWN ||
                borrow.reference.place ||
                borrow.reference.scope != qualified->read.scope) {
                fail(check, NL_CHECK_INTERNAL_ERROR, span,
                     "UNCHECKED-BORROW-STORAGE",
                     "invalid qualified local package");
                return false;
            }
            for (size_t j = 0; j < c->value_count; ++j) {
                const NLSemanticValueView v = c->values[j];
                if (j + 1 != entry->view.value &&
                    v.carrier != NL_CARRIER_ENDED &&
                    c->types[v.type - 1].view.kind == NL_TYPE_REF &&
                    v.reference.provenance == NL_PROVENANCE_UNKNOWN &&
                    v.reference.scope == qualified->read.scope) {
                    fail(check, NL_CHECK_SEMANTIC_ERROR, span,
                         "UNCHECKED-SCOPE-ESCAPE",
                         "qualified child outlives borrow");
                    return false;
                }
            }
            const NLCheckStatus ending =
                nl_fixed_end_dependencies(c, entry->view.place, floor);
            if (!host(check, ending, span) ||
                conflicts(check, entry->view.place, PLACE_END,
                          entry->view.value, span))
                return false;
            end_temporary(check, entry->view.value);
            c->places[entry->view.place - 1].live = false;
            c->places[entry->view.place - 1].current_value = 0;
            c->places[entry->view.place - 1].current_fact = 0;
            c->places[entry->view.place - 1].governing_domain = 0;
            entry->view.availability = NL_CONSUMED;
        }
    }
    for (size_t i = floor; i < c->binding_count; ++i) {
        NLBindingEntry *entry = &c->bindings[i];
        if (entry->hidden)
            continue;
        if (entry->view.availability == NL_AVAILABLE) {
            if (!c->types[entry->view.type - 1].view.is_discardable) {
                /* The end of the block is where the action is missing. */
                const size_t end = span.end_byte;
                fail(check, NL_CHECK_SEMANTIC_ERROR,
                     (NLSourceSpan){end - (end > span.start_byte), end},
                     "P5-SCOPE-OBLIGATION",
                     "non-Discardable local remains available at block exit");
                return false;
            }
            const NLCheckStatus ending =
                nl_fixed_end_dependencies(c, entry->view.place, floor);
            if (ending != NL_CHECK_OK) {
                fail(check, ending, span, "FIELD-END-DEPENDENCY",
                     "surviving value depends on ending local");
                return false;
            }
            if (conflicts(check, entry->view.place, PLACE_END, 0, span))
                return false;
            nl_sum_detach(c, entry->view.place);
            nl_fixed_detach(c, entry->view.place);
            end_temporary(check, entry->view.value);
            c->places[entry->view.place - 1].live = false;
            c->places[entry->view.place - 1].current_value = 0;
            c->places[entry->view.place - 1].current_fact = 0;
            c->places[entry->view.place - 1].governing_domain = 0;
            entry->view.availability = NL_CONSUMED;
        }
        entry->hidden = true;
    }
    return true;
}

/* The one common return boundary; unit has no package, not a synthetic result.
 */
/* A binding from the floor on holds this value, or once held it. */
static bool binding_of(const NLSemanticContext *c, size_t floor, NLValueId id,
                       bool available)
{
    for (size_t i = floor; i < c->binding_count; ++i)
        if (c->bindings[i].view.value == id &&
            (!available || c->bindings[i].view.availability == NL_AVAILABLE))
            return true;
    return false;
}

/* An edge that leaves early drops the operands evaluated before it. An owner
 * among them has no binding any more, so the end of the scopes does not see
 * it. What the target itself waits for stays with the target. */
static bool end_operands(Check *check, const LoopControl *loop,
                         const NLCheckedResult *results, size_t count,
                         NLSourceSpan span)
{
    const NLSemanticContext *const c = check->context;
    const NLSemanticContext *const entry =
        loop ? nl_control_state_context(loop->entry) : NULL;
    for (size_t i = 0; i < c->value_count; ++i) {
        const NLSemanticValueView *const v = &c->values[i];
        if (v->carrier != NL_CARRIER_LOOSE || v->owner_place ||
            v->aggregate_owner || v->sum_owner ||
            c->types[v->type - 1].view.is_discardable)
            continue;
        bool kept = binding_of(c, 0, i + 1, true);
        for (size_t j = 0; j < count; ++j)
            kept |= results[j].value == i + 1;
        /* This one stands beside the formal Allocation, which is seen itself.
         */
        for (size_t j = 0; j < c->region_count; ++j)
            kept |= c->regions[j].definition_allocation == i + 1;
        if (kept || (loop ? i < entry->value_count &&
                                entry->values[i].carrier == NL_CARRIER_LOOSE &&
                                !binding_of(entry, 0, i + 1, true)
                          : i < check->function_value_prefix &&
                                !binding_of(c, check->function_binding_floor,
                                            i + 1, false)))
            continue;
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P5-OPERAND-OBLIGATION",
             "an operand evaluated before this exit still has to be ended");
        return false;
    }
    return true;
}

static NLCheckedNodeId source_return(Check *check, const NLSyntaxView *syntax)
{
    if (!check->in_function_body || check->in_source_loan) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "P9-RETURN-CONTEXT",
             "return requires a registered ordinary function body");
        return 0;
    }
    NLCheckedNodeId expression_id =
        expression(check, syntax->data.statement.expression);
    if (expression_id == 0 || check->terminated)
        return expression_id;
    const NLCheckedNodeView value = *view(check, expression_id);
    if (value.type != 0 &&
        check->context->types[value.type - 1].view.kind == NL_TYPE_REF) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "P9-REF-RETURN",
             "ordinary ref cannot escape as a function result");
        return 0;
    }
    if (value.type != check->function_result || value.result_count > 1 ||
        (value.result_count == 0 && value.type != 1)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "P9-RETURN-TYPE",
             "return expression must exactly match the function result");
        return 0;
    }
    if (check->capture_copy_body &&
        !host(check,
              nl_copy_body_exit(check->artifact, check->context,
                                value.results[0]),
              syntax->span))
        return 0;
    if (!host(check,
              nl_if_return_before(check->artifact, check->context,
                                  check->function_binding_floor,
                                  check->function_place_floor,
                                  check->function_scope_floor),
              syntax->span))
        return 0;
    if (!end_bindings(check, check->function_binding_floor, syntax->span) ||
        !end_operands(check, NULL, value.results, value.result_count,
                      syntax->span))
        return 0;
    leave_borrowed_arms(check, NULL);
    forget_assumed(check->context, check->function_place_floor);
    NLCheckStatus status =
        nl_sem_function_exit(check->context, check->function_scope_floor,
                             check->function_place_floor);
    if (status != NL_CHECK_OK) {
        fail(check, status, syntax->span, "P9-RETURN-DEPENDENCY",
             "return state depends on an ending function-local scope/place");
        return 0;
    }
    check->returned = value.result_count == 0 ? (NLCheckedResult){.type = 1}
                                              : value.results[0];
    NLControlState *post = NULL;
    /* Every Return says this of its own state. A loop repeats its code, so
     * nothing there is left out. */
    const Paths *const paths = open_paths(check);
    check->context->unreached_return = paths && paths->impossible;
    if (!host(check,
              nl_control_state_capture(check->loop == NULL ? NULL
                                                           : check->loop->entry,
                                       check->context, &post),
              syntax->span))
        return 0;
    const NLCheckStatus recorded = nl_control_exit_append(
        &check->artifact->exits, NL_EXIT_RETURN, check->function_target, post,
        &check->returned, 1);
    nl_control_state_destroy(post);
    if (!host(check, recorded, syntax->span))
        return 0;
    check->terminated = true;
    NLCheckedNodeId returned_node =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_RETURN,
                                       .span = syntax->span,
                                       .initializer = expression_id,
                                       .terminates = true,
                                       .returned = check->returned});
    if (returned_node &&
        !host(
            check,
            nl_if_return_after(check->artifact, returned_node, check->context),
            syntax->span))
        return 0;
    return returned_node;
}

static bool same_source_name(Check *check, NLSourceSpan a, NLSourceSpan b)
{
    NLSourceView x, y;
    return nl_source_view(check->source, a, &x) &&
           nl_source_view(check->source, b, &y) && x.length == y.length &&
           !memcmp(x.bytes, y.bytes, x.length);
}
static bool unchecked_demand(Check *, const NLSyntaxNode *,
                             const NLSourceSpan *, size_t, size_t);
static bool unchecked_demand_items(Check *check, const NLSyntaxNode *items,
                                   const NLSyntaxNode *tail,
                                   const NLSourceSpan *names, size_t count,
                                   size_t depth)
{
    if (depth > NL_UNCHECKED_COPY_LIMIT || count > NL_UNCHECKED_COPY_LIMIT)
        return false;
    NLSourceSpan aliases[NL_UNCHECKED_COPY_LIMIT];
    memcpy(aliases, names, count * sizeof(*names));
    for (const NLSyntaxNode *n = items; n; n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *v = nl_syntax_node_view(n);
        if (unchecked_demand(check, n, aliases, count, depth + 1))
            return true;
        if (v->kind == NL_SYNTAX_BINDING) {
            const NLSyntaxView *init =
                nl_syntax_node_view(v->data.binding.initializer);
            bool copy = false;
            for (size_t i = 0; i < count; ++i)
                copy |= init && init->kind == NL_SYNTAX_EXPR_NAME &&
                        same_source_name(check, aliases[i], init->span);
            for (size_t i = 0; i < count;)
                if (same_source_name(check, aliases[i], v->data.binding.name))
                    aliases[i] = aliases[--count];
                else
                    ++i;
            if (copy) {
                if (count == NL_UNCHECKED_COPY_LIMIT)
                    return false;
                aliases[count++] = v->data.binding.name;
            }
        }
    }
    return unchecked_demand(check, tail, aliases, count, depth + 1);
}
/* This bounded lexical demand controls value precision only. The actual
 * operand must later resolve to the issued Copy lineage; spelling is never
 * proof of a pointer, Domain, authority, or branch reachability. */
static bool unchecked_demand(Check *check, const NLSyntaxNode *node,
                             const NLSourceSpan *names, size_t count,
                             size_t depth)
{
    if (!node || depth > NL_UNCHECKED_COPY_LIMIT)
        return false;
    const NLSyntaxView *v = nl_syntax_node_view(node);
    if (v->kind == NL_SYNTAX_ALLOCATED_REF && node->unchecked_read) {
        const NLSyntaxView *ptr = nl_syntax_node_view(v->data.call.arguments);
        for (size_t i = 0; ptr && i < count; ++i)
            if (same_source_name(check, names[i], ptr->span))
                return true;
    } else if (v->kind == NL_SYNTAX_BINDING) {
        return unchecked_demand(check, v->data.binding.initializer, names,
                                count, depth + 1);
    } else if (v->kind == NL_SYNTAX_STATEMENT) {
        return unchecked_demand(check, v->data.statement.expression, names,
                                count, depth + 1);
    } else if (v->kind == NL_SYNTAX_BLOCK) {
        return unchecked_demand_items(check, v->data.block.items,
                                      v->data.block.tail, names, count,
                                      depth + 1);
    } else if (v->kind == NL_SYNTAX_LOCAL_READ_LOAN ||
               v->kind == NL_SYNTAX_LOAN) {
        NLSourceSpan aliases[NL_UNCHECKED_COPY_LIMIT];
        size_t kept = 0;
        for (size_t i = 0; i < count; ++i)
            if (!same_source_name(check, names[i], v->data.loan.binding))
                aliases[kept++] = names[i];
        return unchecked_demand(check, v->data.loan.body, aliases, kept,
                                depth + 1);
    }
    return false;
}

static const NLSyntaxView *allocation_consumer(Check *check,
                                               const NLSyntaxView *expression,
                                               NLSourceSpan name)
{
    if (!expression || expression->kind != NL_SYNTAX_MATCH)
        return NULL;
    const NLSyntaxView *input =
        nl_syntax_node_view(expression->data.match.scrutinee);
    return input->kind == NL_SYNTAX_EXPR_NAME &&
                   same_source_name(check, name, input->data.name)
               ? expression
               : NULL;
}

static const NLSyntaxView *bound_allocation_match(Check *check,
                                                  const NLSyntaxNode *item,
                                                  const NLSyntaxNode *tail)
{
    NLSourceSpan name = nl_syntax_node_view(item)->data.binding.name;
    for (const NLSyntaxNode *next = nl_syntax_next_argument(item); next;
         next = nl_syntax_next_argument(next)) {
        const NLSyntaxView *v = nl_syntax_node_view(next);
        const NLSyntaxView *expression = NULL;
        if (v->kind == NL_SYNTAX_BINDING) {
            expression = nl_syntax_node_view(v->data.binding.initializer);
            if (expression->kind == NL_SYNTAX_EXPR_NAME &&
                same_source_name(check, name, expression->data.name))
                name = v->data.binding.name;
        } else if (v->kind == NL_SYNTAX_STATEMENT ||
                   v->kind == NL_SYNTAX_RETURN) {
            expression = nl_syntax_node_view(v->data.statement.expression);
        }
        const NLSyntaxView *match =
            allocation_consumer(check, expression, name);
        if (match)
            return match;
        if (v->kind == NL_SYNTAX_RETURN || v->kind == NL_SYNTAX_BREAK ||
            v->kind == NL_SYNTAX_CONTINUE)
            return NULL;
    }
    return allocation_consumer(check, nl_syntax_node_view(tail), name);
}

static NLTypeId allocation_option(Check *check, NLTypeId target,
                                  NLSourceSpan span)
{
    NLTypeId option;
    const NLCheckStatus status =
        nl_allocated_registry(check->context, target, &option);
    if (status == NL_CHECK_SEMANTIC_UNSUPPORTED) {
        fail(check, status, span, "ALLOCATED-TARGET-PROFILE",
             "allocation requires a complete supported target layout");
        return 0;
    }
    return host(check, status, span) ? option : 0;
}

static NLCheckedNodeId allocation_trial(Check *check, NLSourceSpan span,
                                        NLTypeId target, NLTypeId option,
                                        NLSymbolId binding)
{
    const NLSemanticTypeView t = check->context->types[target - 1].view;
    return add(check, (NLCheckedNodeView){.kind = NL_CHECKED_TRY_ALLOCATE_ONE,
                                          .span = span,
                                          .type = option,
                                          .symbol = binding,
                                          .allocation_trial = true,
                                          .allocation_target = target,
                                          .allocation_size = t.size,
                                          .allocation_alignment = t.alignment});
}

/* A whole move forwards the recorded outcome. The ordinary allocation match
 * owns the conditional grant, so these names expose no live payload. */
static bool bind_trial_name(Check *check, NLTypeId option, NLSourceSpan span)
{
    char *name = source_name_copy(check, span);
    if (!name)
        return false;
    const bool bound = fresh_name(check, name, span) &&
                       host(check,
                            nl_sem_bind_consumed(check->context, name, option,
                                                 check->binding_floor),
                            span);
    free(name);
    return bound;
}

static NLCheckedNodeId start_bound_allocation(Check *check,
                                              BoundAllocation *pending,
                                              const NLSyntaxView *binding)
{
    const NLSyntaxView *trial =
        nl_syntax_node_view(binding->data.binding.initializer);
    const NLTypeId type = check_type(check, trial->data.call.type);
    if (!type)
        return 0;
    if (check->closure_probe || nl_recursive_local_type(check->context, type)) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, trial->span,
             "ALLOCATED-OUTCOME-PRECISION",
             "bound allocation outcome requires an ordinary grant");
        return 0;
    }
    const NLTypeId option = allocation_option(check, type, trial->span);
    if (!option || !bind_trial_name(check, option, binding->data.binding.name))
        return 0;
    pending->name = binding->data.binding.name;
    pending->trial = allocation_trial(check, trial->span, type, option,
                                      check->context->binding_count);
    if (!pending->trial)
        return 0;
    if (!check->allocation_budget)
        check->allocation_budget = &check->allocation_sites;
    ++*check->allocation_budget;
    check->bound_allocation = pending;
    return add(check, (NLCheckedNodeView){.kind = NL_CHECKED_STATEMENT,
                                          .span = binding->span,
                                          .type = 1,
                                          .initializer = pending->trial});
}

static NLCheckedNodeId source_block(Check *check, const NLSyntaxView *syntax)
{
    NLSemanticContext *c = check->context;
    const size_t previous_floor = check->binding_floor;
    const NLSyntaxView *saved_block = check->current_block;
    const NLCheckedNodeId saved_previous = check->block_previous;
    IntegerGuardPath *const saved_integer_guard = check->integer_guard_path;
    const NLSyntaxView *const saved_item = check->integer_guard_item;
    NLIntegerGuard *const saved_normal = check->normal_integer_guard;
    BoundAllocation *const enclosing_allocation = check->bound_allocation;
    BoundAllocation pending = {0};
    check->current_block = syntax;
    check->block_previous = 0;
    check->integer_guard_item = NULL;
    check->normal_integer_guard = NULL;
    const size_t floor =
        check->has_arm_floor ? check->arm_floor : c->binding_count;
    check->has_arm_floor = false;
    check->binding_floor = floor;
    const NLCheckedNodeId id = add(
        check, (NLCheckedNodeView){
                   .kind = NL_CHECKED_BLOCK, .span = syntax->span, .type = 1});
    if (id == 0)
        goto cleanup;
    NLCheckedNodeId previous = 0;
    for (const NLSyntaxNode *item = syntax->data.block.items; item != NULL;
         item = nl_syntax_next_argument(item)) {
        const NLSyntaxView *v = nl_syntax_node_view(item);
        const NLSyntaxView *init =
            v->kind == NL_SYNTAX_BINDING
                ? nl_syntax_node_view(v->data.binding.initializer)
                : NULL;
        if (init && check->bound_allocation == &pending &&
            init->kind == NL_SYNTAX_EXPR_NAME &&
            same_source_name(check, pending.name, init->data.name)) {
            if (!bind_trial_name(check, view(check, pending.trial)->type,
                                 v->data.binding.name))
                goto cleanup;
            pending.name = v->data.binding.name;
            continue;
        }
        const bool starts_trial = check->in_function_body &&
                                  !check->bound_allocation && init &&
                                  init->kind == NL_SYNTAX_ALLOCATED_TRY;
        if (starts_trial)
            pending.match =
                bound_allocation_match(check, item, syntax->data.block.tail);
        if (check->in_function_body && v->kind != NL_SYNTAX_BINDING &&
            v->kind != NL_SYNTAX_AGGREGATE_BINDING &&
            v->kind != NL_SYNTAX_MULTI_BINDING &&
            v->kind != NL_SYNTAX_STATEMENT && v->kind != NL_SYNTAX_RETURN &&
            v->kind != NL_SYNTAX_CONTINUE && v->kind != NL_SYNTAX_BREAK) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, v->span,
                 "P8-BODY-PROFILE",
                 "body receiving pattern needs richer relative analysis");
            goto cleanup;
        }
        const NLSyntaxView *saved_demand = check->ptr_value_demand;
        if (v->kind == NL_SYNTAX_BINDING &&
            nl_syntax_node_view(v->data.binding.initializer)->kind ==
                NL_SYNTAX_IF &&
            unchecked_demand_items(check, nl_syntax_next_argument(item),
                                   syntax->data.block.tail,
                                   &v->data.binding.name, 1, 0))
            check->ptr_value_demand =
                nl_syntax_node_view(v->data.binding.initializer);
        NLIntegerGuard guard = {0};
        check->integer_guard_item =
            v->kind == NL_SYNTAX_BINDING
                ? nl_syntax_node_view(v->data.binding.initializer)
            : v->kind == NL_SYNTAX_STATEMENT
                ? nl_syntax_node_view(v->data.statement.expression)
                : NULL;
        check->normal_integer_guard = &guard;
        const size_t exits = nl_control_exits_count(check->artifact->exits);
        const size_t loop_returns =
            nl_control_exits_count(check->artifact->loop_returns);
        const NLCheckedNodeId child =
            starts_trial && pending.match
                ? start_bound_allocation(check, &pending, v)
            : v->kind == NL_SYNTAX_CONTINUE || v->kind == NL_SYNTAX_BREAK
                ? source_control(check, v)
            : v->kind == NL_SYNTAX_RETURN    ? source_return(check, v)
            : v->kind == NL_SYNTAX_STATEMENT ? source_statement(check, v)
                                             : source_binding(check, v);
        check->ptr_value_demand = saved_demand;
        check->integer_guard_item = NULL;
        check->normal_integer_guard = NULL;
        if (child == 0)
            goto cleanup;
        if (check->bound_allocation &&
            (check->terminated ||
             exits != nl_control_exits_count(check->artifact->exits) ||
             loop_returns !=
                 nl_control_exits_count(check->artifact->loop_returns))) {
            fail(
                check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, v->span,
                "ALLOCATED-LIVE-OUTCOME",
                "consume the held allocation outcome before leaving its block");
            goto cleanup;
        }
        if (previous == 0)
            view(check, id)->first_item = child;
        else
            view(check, previous)->next_item = child;
        previous = child;
        check->block_previous = child;
        ++view(check, id)->item_count;
        /* The continuation can use sequenced assertions or facts established
         * on every normal edge of the completed item. */
        const NLCheckedNodeView *completed = view(check, child);
        if (completed->kind == NL_CHECKED_STATEMENT ||
            completed->kind == NL_CHECKED_BINDING) {
            const NLCheckedNodeView *init =
                nl_checked_node_view(check->artifact, completed->initializer);
            if (init && (init->kind == NL_CHECKED_ASSERT ||
                         init->kind == NL_CHECKED_BLOCK))
                (void)nl_integer_guard_at(check->artifact, c,
                                          completed->initializer, 0, &guard);
            else if (init && (init->kind == NL_CHECKED_IF ||
                              init->kind == NL_CHECKED_MATCH))
                (void)nl_integer_guard_at(check->artifact, c,
                                          completed->initializer,
                                          NL_INTEGER_GUARD_JOIN, &guard);
        }
        if (guard.owner) {
            IntegerGuardPath *path = malloc(sizeof(*path));
            if (!path) {
                (void)host(check, NL_CHECK_OUT_OF_MEMORY, v->span);
                goto cleanup;
            }
            guard.continuation_block = id;
            *path = (IntegerGuardPath){guard, c, check->integer_guard_path};
            check->integer_guard_path = path;
        }
        if (check->terminated)
            break;
    }
    if (!check->terminated && syntax->data.block.tail != NULL) {
        const NLCheckedNodeId tail = expression(check, syntax->data.block.tail);
        if (tail == 0)
            goto cleanup;
        const NLCheckedNodeView result = *view(check, tail);
        view(check, id)->tail = tail;
        view(check, id)->type = result.type;
        view(check, id)->result_count = result.result_count;
        memcpy(view(check, id)->results, result.results,
               sizeof(result.results));
    }
    if (!check->terminated && check->capture_copy_body &&
        check->artifact->body_owner != NULL &&
        syntax == nl_syntax_node_view(nl_syntax_tree_root(
                      check->artifact->body_owner->syntax)) &&
        !host(
            check,
            nl_copy_body_exit(check->artifact, c, view(check, id)->results[0]),
            syntax->span))
        goto cleanup;
    if (!check->terminated && !end_bindings(check, floor, syntax->span))
        goto cleanup;
    if (check->terminated) {
        view(check, id)->type = 0;
        view(check, id)->result_count = 0;
        view(check, id)->terminates = true;
        view(check, id)->returned = check->returned;
    }
cleanup:
    if (check->status == NL_CHECK_OK && check->bound_allocation == &pending)
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "ALLOCATED-LIVE-OUTCOME",
             "consume the held allocation outcome before leaving its block");
    check->bound_allocation = enclosing_allocation;
    while (check->integer_guard_path != saved_integer_guard) {
        IntegerGuardPath *path = check->integer_guard_path;
        check->integer_guard_path = path->outer;
        free(path);
    }
    check->integer_guard_item = saved_item;
    check->normal_integer_guard = saved_normal;
    check->binding_floor = previous_floor;
    check->current_block = saved_block;
    check->block_previous = saved_previous;
    return check->status == NL_CHECK_OK ? id : 0;
}

/* A finite alternative can combine divergence with real Return edges. The
 * caller frame and each Copy result are checked from the actual exits before
 * constructing the function's result and post-state summary. */
static bool zero_normal_returns(Check *check, NLTypeId declared,
                                NLCheckedNodeId body, NLSourceSpan span);

/* Each way out hands one allocation back and has released what the others
 * hand back. No joined state describes that, so one path takes one way. */
static bool separate_owner_exits(const Check *check)
{
    return open_paths(check) &&
           owner_package(check->context, check->function_result) &&
           !nl_control_exits_count(check->artifact->loop_returns);
}

static bool body_result(Check *check, NLTypeId declared, NLCheckedNodeId body,
                        NLSourceSpan span)
{
    const NLCheckedNodeView result = *view(check, body);
    bool five_tail_writer = false;
    if (check->caller != NULL && check->allocated_slice &&
        check->context->functions != NULL && check->body_function != 0 &&
        check->body_function <= check->context->function_count) {
        const NLFunctionEntry *function =
            &check->context->functions[check->body_function - 1];
        five_tail_writer = nl_five_tail_writer_signature(
            check->context, function->parameters, function->count, declared);
    }
    for (size_t i = 0; !five_tail_writer && i < check->context->type_count; ++i)
        if (check->context->types[i].recursive_header &&
            check->context->types[i].view.field_count == 4 &&
            (check->allocation_budget == NULL ||
             *check->allocation_budget != 5)) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                 "FIVE-ROOT-SOURCE-PROFILE",
                 "three-link main requires exactly five nested allocation "
                 "sites");
            return false;
        }
    if (!host(check,
              nl_control_function_boundary(
                  check->artifact->exits, check->function_target, declared,
                  check->function_scope_floor, check->function_place_floor),
              span))
        return false;
    if (check->terminated) {
        if (nl_control_exits_count(check->artifact->exits) == 0)
            return true;
        if (check->returned.type == declared)
            return true;
        /* The function exit follows one Return and takes its result. */
        if (separate_owner_exits(check))
            return true;
        return zero_normal_returns(check, declared, body, span);
    }
    if (result.type != declared || result.result_count > 1 ||
        (result.result_count == 0 && declared != 1)) {
        fail(
            check, NL_CHECK_SEMANTIC_ERROR, span, "P8-BODY-RESULT",
            "normal body result must exactly match the declared single result");
        return false;
    }
    return true;
}

/* Both registered plans and trusted host-known body fixtures use the same
 * source control/result/exit path. Call-site publication remains transactional.
 */
static bool join_if_function_exits(Check *);
static void if_precision(Check *, NLSourceSpan);

static bool function_block(Check *check, const NLSyntaxView *syntax)
{
    if (!host(check,
              nl_control_target_create(NL_TARGET_FUNCTION,
                                       &check->artifact->function_target),
              syntax->span))
        return false;
    const bool impossible = check->paths && check->paths->impossible;
    check->function_target = check->artifact->function_target;
    check->function_value_prefix = check->context->value_count;
    check->function_fact_prefix = check->context->last_value_fact;
    check->function_domain_floor = check->context->domain_count;
    check->function_region_floor = check->context->region_count;
    const size_t places = check->context->place_count;
    check->artifact->root = source_block(check, syntax);
    forget_assumed(check->context, places);
    if (check->artifact->root == 0 ||
        !body_result(check, check->function_result, check->artifact->root,
                     syntax->span))
        return false;
    /* Divergence has no function-exit post-state to validate or clean up. */
    if (check->terminated &&
        nl_control_exits_count(check->artifact->exits) == 0)
        return true;
    const NLCheckStatus status =
        nl_sem_function_exit(check->context, check->function_scope_floor,
                             check->function_place_floor);
    if (status != NL_CHECK_OK) {
        fail(check, status, syntax->span, "P8-EXIT-DEPENDENCY",
             "surviving state depends on an ending function-local scope/place");
        return false;
    }
    if (!join_if_function_exits(check))
        return false;
    if (check->terminated && !check->returned.type) {
        if_precision(check, syntax->span);
        return false;
    }
    if (check->paths)
        check->paths->impossible = impossible;
    for (size_t i = check->function_scope_floor;
         i < check->context->scope_count; ++i)
        check->context->scopes[i].active = false;
    return true;
}

NLCheckStatus nl_sem_check_function_block(NLSemanticContext *context,
                                          const NLSyntaxTree *tree,
                                          NLFunctionBoundary boundary,
                                          NLCheckedFragment **out,
                                          NLCheckDiagnostic *diagnostic)
{
    if (context == NULL || tree == NULL || out == NULL || *out != NULL ||
        boundary.result == 0 || boundary.result > context->type_count ||
        boundary.bindings > context->binding_count ||
        boundary.scopes > context->scope_count ||
        boundary.places > context->place_count)
        return NL_CHECK_INTERNAL_ERROR;
    const NLSyntaxView *syntax = nl_syntax_node_view(nl_syntax_tree_root(tree));
    if (syntax == NULL || syntax->kind != NL_SYNTAX_BLOCK)
        return NL_CHECK_INTERNAL_ERROR;
    Check check = {.source = nl_syntax_tree_source(tree),
                   .in_function_body = true,
                   .function_result = boundary.result,
                   .binding_floor = boundary.bindings,
                   .namespace_floor = boundary.bindings,
                   .arm_floor = boundary.bindings,
                   .has_arm_floor = true,
                   .function_binding_floor = boundary.bindings,
                   .function_scope_floor = boundary.scopes,
                   .function_place_floor = boundary.places};
    if (!host(&check, nl_sem_clone(context, &check.context), syntax->span))
        goto failure;
    check.artifact = malloc(sizeof(*check.artifact));
    if (check.artifact == NULL) {
        (void)host(&check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
        goto failure;
    }
    *check.artifact =
        (NLCheckedFragment){.source = check.source, .context = context};
    check.origin_root = check.artifact;
    if (!host(&check, nl_h_custody_attach(NULL, check.artifact), syntax->span))
        goto failure;
    if (!function_block(&check, syntax) ||
        !host(&check, nl_sem_validate(check.context), syntax->span) ||
        !host(&check, nl_raw_validate(check.context), syntax->span))
        goto failure;
    nl_sem_commit(context, check.context);
    nl_h_origin_close(check.artifact);
    *out = check.artifact;
    return NL_CHECK_OK;
failure:
    nl_semantic_destroy(check.context);
    nl_checked_destroy(check.artifact);
    if (diagnostic != NULL)
        *diagnostic = check.diagnostic;
    return check.status;
}

static bool readonly_loop_body(const NLFunctionEntry *fn,
                               const NLSemanticContext *c)
{
    if (fn->count != 1 || !fn->parameters ||
        fn->parameters[0] != nl_semantic_core_type(c, NL_TYPE_U8) ||
        fn->result != fn->parameters[0] || !fn->body)
        return false;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    if (!root || root->kind != NL_SYNTAX_BLOCK)
        return false;
    for (const NLSyntaxNode *n = root->data.block.items; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *v = nl_syntax_node_view(n);
        const NLSyntaxView *init =
            v->kind == NL_SYNTAX_BINDING
                ? nl_syntax_node_view(v->data.binding.initializer)
                : NULL;
        if (init && init->kind == NL_SYNTAX_LOOP)
            return true;
    }
    return false;
}

/* Capture the same scalar entry for one forwarding frame. This syntax check
 * is only a constructor filter: the actual child, original frame, current
 * record and final Copy seal still supply every validation obligation. */
static bool readonly_current_body(const NLFunctionEntry *fn,
                                  const NLSemanticContext *c)
{
    if (readonly_loop_body(fn, c))
        return true;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    if (fn->count != 1 || !fn->parameters || fn->parameters[0] != u8 ||
        fn->result != u8 || !fn->body)
        return false;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    if (!root || root->kind != NL_SYNTAX_BLOCK)
        return false;
    size_t calls = 0;
    bool current = false;
    for (const NLSyntaxNode *n = root->data.block.items; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *v = nl_syntax_node_view(n);
        const NLSyntaxView *call =
            v->kind == NL_SYNTAX_BINDING
                ? nl_syntax_node_view(v->data.binding.initializer)
                : NULL;
        if (!call || call->kind != NL_SYNTAX_EXPR_CALL)
            continue;
        ++calls;
        NLSourceView name;
        if (call->data.call.argument_count != 1 ||
            !nl_source_view(fn->body->source, call->data.call.callee, &name))
            return false;
        for (size_t i = 0; i < c->function_count; ++i) {
            const NLFunctionEntry *child = &c->functions[i];
            if (child != fn && child->name &&
                strlen(child->name) == name.length &&
                !memcmp(child->name, name.bytes, name.length) &&
                readonly_loop_body(child, c))
                current = true;
        }
    }
    return calls == 1 && current;
}

/* Constructor classification only. The common owned-graph walk consumes
 * every actual formal/alias/result node, and publication requires the same
 * finished-result custody receipt as the existing scalar predicate family.
 * This does not classify a plain helper as a current-loop CopyBody. */
static bool readonly_copy_body(const NLFunctionEntry *fn,
                               const NLSemanticContext *c)
{
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    if (fn->count != 1 || !fn->parameters || fn->parameters[0] != u8 ||
        fn->result != u8 || !fn->body || !fn->body->syntax)
        return false;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    const NLSyntaxView *tail = root && root->kind == NL_SYNTAX_BLOCK
                                   ? nl_syntax_node_view(root->data.block.tail)
                                   : NULL;
    if (!tail || tail->kind != NL_SYNTAX_EXPR_NAME)
        return false;
    for (const NLSyntaxNode *n = root->data.block.items; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *v = nl_syntax_node_view(n);
        const NLSyntaxView *init =
            v && v->kind == NL_SYNTAX_BINDING
                ? nl_syntax_node_view(v->data.binding.initializer)
                : NULL;
        if (!init || init->kind != NL_SYNTAX_EXPR_NAME)
            return false;
    }
    return true;
}

/* Constructor classification only; the existing result seal and common
 * scalar walk authenticate actual formals, both normal arms and final value. */
static bool readonly_selection_body(const NLFunctionEntry *fn,
                                    const NLSemanticContext *c)
{
    if (fn->count != 2 || !fn->parameters ||
        fn->parameters[0] != nl_semantic_core_type(c, NL_TYPE_BOOL) ||
        fn->parameters[1] != nl_semantic_core_type(c, NL_TYPE_U8) ||
        fn->result != nl_semantic_core_type(c, NL_TYPE_U8) || !fn->body ||
        !fn->body->syntax)
        return false;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    const NLSyntaxView *tail = root && root->kind == NL_SYNTAX_BLOCK
                                   ? nl_syntax_node_view(root->data.block.tail)
                                   : NULL;
    return tail && tail->kind == NL_SYNTAX_IF;
}

/* Constructor filter only. The existing Copy event replay, not this syntax
 * classification, proves the local original, Change, old tail and endings. */
static bool readonly_local_body(const NLFunctionEntry *fn,
                                const NLSemanticContext *c)
{
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    if (fn->count != 1 || !fn->parameters || fn->parameters[0] != u8 ||
        fn->result != u8 || !fn->body || !fn->body->syntax)
        return false;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    const NLSyntaxView *tail = root && root->kind == NL_SYNTAX_BLOCK
                                   ? nl_syntax_node_view(root->data.block.tail)
                                   : NULL;
    if (!tail || tail->kind != NL_SYNTAX_EXPR_NAME)
        return false;
    size_t originals = 0;
    for (const NLSyntaxNode *n = root->data.block.items; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *v = nl_syntax_node_view(n);
        if (!v)
            return false;
        const NLSyntaxView *init =
            v->kind == NL_SYNTAX_BINDING
                ? nl_syntax_node_view(v->data.binding.initializer)
            : v->kind == NL_SYNTAX_STATEMENT
                ? nl_syntax_node_view(v->data.statement.expression)
                : NULL;
        if (!init)
            return false;
        if (init->kind == NL_SYNTAX_AGGREGATE)
            ++originals;
        else if (init->kind != NL_SYNTAX_EXPR_NAME &&
                 init->kind != NL_SYNTAX_FIELD_DESIGNATOR &&
                 init->kind != NL_SYNTAX_LOCAL_WRITE_LOAN)
            return false;
    }
    return originals == 1;
}

/* Use the existing outer result-world seal for the actual graph, including
 * nested calls. Definition-only checking has no caller world to retain. */
static void retain_entry_world(const Check *caller, bool *result_world)
{
    for (const Check *frame = caller; frame; frame = frame->caller)
        if (frame->result_world)
            result_world = frame->result_world;
    *result_world = true;
}

static bool owner_choice_frame(Check *, const NLSemanticContext *,
                               const NLSemanticContext *, NLValueId, bool,
                               NLSourceSpan);

static bool owner_call_actuals(Check *caller, const NLFunctionEntry *function,
                               const NLCheckedNodeId *arguments)
{
    const OwnerChoice *choice = caller->owner_choice;
    if (!choice || choice->selected || caller->in_source_loan || caller->loop)
        return false;
    bool seen[2] = {false, false};
    for (size_t i = 0; i < function->count; ++i) {
        if (function->parameters[i] != function->result)
            continue;
        const NLValueId input = one_result(caller, arguments[i]);
        if (input == choice->original[0])
            seen[0] = true;
        else if (input == choice->original[1])
            seen[1] = true;
        else
            return false;
    }
    return seen[0] && seen[1];
}

static bool owner_function_result(Check *body, const NLSemanticContext *before,
                                  NLSourceSpan span)
{
    const OwnerChoice *choice = body->owner_choice;
    const NLCheckedNodeView *root = view(body, body->artifact->root);
    const NLCheckedResult result =
        body->terminated ? body->returned : root->results[0];
    if (choice->selected && result.type == body->function_result &&
        result.value == choice->selected &&
        (body->terminated
             ? (nl_control_exits_count(body->artifact->exits) == 1 &&
                nl_control_exits_only_return(body->artifact->exits,
                                             body->function_target))
             : (root->result_count == 1 &&
                !nl_control_exits_count(body->artifact->exits))) &&
        owner_choice_frame(body, before, body->context, result.value, true,
                           span))
        return true;
    if (body->status == NL_CHECK_OK)
        fail(body, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "OWNER-CHOICE-RESULT",
             "the actual function exit must transfer the selected original");
    return false;
}

/* A parameter names some part of some Array. All spans of one element type
 * share that Array here, because two actual spans can overlap. Its place comes
 * after the first ones. */
static bool unknown_span(Check *check, size_t first, NLSemanticValueView *span,
                         NLSourceSpan at)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticTypeView type = c->types[span->type - 1].view;
    NLTypeId array;
    NLScopeId scope;
    if (!host(check, nl_unknown_array_registry(c, type.target, &array), at) ||
        !host(check, nl_sem_new_scope(c, 0, true, &scope), at))
        return false;
    NLPlaceId place = 0;
    for (size_t i = first; !place && i < c->place_count; ++i)
        if (c->places[i].type == array && c->places[i].independent_root)
            place = i + 1;
    if (!place) {
        const NLValueId package = unknown_product_member(check, array, at, 0);
        if (!package ||
            !host(check, nl_sem_new_place(c, array, 0, true, package, &place),
                  at))
            return false;
        c->places[place - 1].implicit_local = true;
    }
    span->reference =
        (NLReferenceFacts){.place = place,
                           .incarnation = c->places[place - 1].incarnation,
                           .scope = scope,
                           .provenance = NL_PROVENANCE_VALID,
                           .readable = true,
                           .writable = type.access == NL_ACCESS_WRITE};
    span->span_length = SIZE_MAX;
    span->span_open = true;
    span->span_formal = true;
    return true;
}

/* The body sees a span that its caller passed. An Array without elements has
 * none to stand for them, so a fresh unknown span takes its place. */
static bool formal_span(Check *check, size_t first, NLSemanticValueView *span,
                        NLSourceSpan at, bool *fresh)
{
    nl_formal_span(check->context, span);
    *fresh = !span->span_length;
    return !*fresh || unknown_span(check, first, span, at);
}

/* The parameter keeps the actual case, but its span is as unknown as a direct
 * parameter. For None, some span that nobody passed fills the other arm. */
static NLValueId formal_span_option(Check *check, size_t first,
                                    NLValueId actual, NLSourceSpan at,
                                    bool *fresh)
{
    NLSemanticContext *const c = check->context;
    NLSemanticValueView option = c->values[actual - 1];
    const NLValueId given = nl_span_option_payload(option);
    NLSemanticValueView span = {.type =
                                    c->types[option.type - 1].option_target};
    if (given) {
        span = c->values[given - 1];
        span.owner_place = 0;
        span.sum_owner = 0;
    }
    *fresh = !given;
    if (!(given ? formal_span(check, first, &span, at, fresh)
                : unknown_span(check, first, &span, at)))
        return 0;
    span.carrier = option.variant == 2 ? NL_CARRIER_SUM : NL_CARRIER_ENDED;
    const NLValueId part = new_value(check, span, at);
    if (!part)
        return 0;
    const NLValueId bounds[NL_SEMANTIC_MAX_VARIANTS] = {[1] = part};
    if (option.variant == 2)
        option.sum_payload = part;
    else if (!host(check, nl_sem_set_payload_bounds(c, &option, bounds), at))
        return 0;
    const NLValueId value = new_value(check, option, at);
    if (value && option.variant == 2)
        c->values[part - 1].sum_owner = value;
    return value;
}

/* Nothing can hold the span that the call made up. */
static void end_unknown_span(NLSemanticContext *c, NLValueId formal)
{
    const NLSemanticValueView value = c->values[formal - 1];
    const NLValueId span = nl_span_option_type(c, value.type)
                               ? nl_span_option_payload(value)
                               : formal;
    const NLScopeId scope = c->values[span - 1].reference.scope;
    const NLPlaceId place = c->values[span - 1].reference.place;
    c->scopes[scope - 1].active = false;
    for (NLValueId i = 1; i <= c->value_count; ++i)
        if (c->values[i - 1].reference.scope == scope)
            nl_sem_end_value(c, i);
    nl_sem_end_value(c, c->places[place - 1].current_value);
    for (NLPlaceId i = 1; i <= c->place_count; ++i)
        if (nl_fixed_contains(c, place, i))
            c->places[i - 1].live = false;
}

/* Whether a package holds a ref, a span or a pointer to one of the places. */
static bool value_reaches(const NLSemanticContext *c, NLValueId id,
                          const NLSemanticValueView *places, bool writes,
                          size_t depth)
{
    if (!id)
        return false;
    if (depth > NL_SEMANTIC_MAX_DEPTH)
        return true;
    const NLSemanticValueView v = c->values[id - 1];
    const NLSemanticTypeView type = c->types[v.type - 1].view;
    if (writes || type.kind == NL_TYPE_PTR || type.access == NL_ACCESS_WRITE)
        for (size_t i = 0; i < nl_sem_ref_count(v); ++i)
            for (size_t j = 0; j < nl_sem_ref_count(*places); ++j) {
                const NLPlaceId held = nl_sem_ref_fact(v, i).place;
                if (held && nl_fixed_overlap(c, held,
                                             nl_sem_ref_fact(*places, j).place))
                    return true;
            }
    if (value_reaches(c, v.sum_payload, places, writes, depth + 1))
        return true;
    for (size_t i = 0; i < v.field_count; ++i)
        if (value_reaches(c, v.fields[i], places, writes, depth + 1))
            return true;
    return false;
}

/* The body reads and writes one element, but nobody knows which. A fresh local
 * with unknown contents stands for it, as it does for the definition. Where
 * another argument can reach the same element, the ref keeps all its possible
 * referents instead, and a write through either is seen by both. */
static bool element_stand_in(Check *check, const NLFunctionEntry *function,
                             const NLCheckedNodeId *arguments, size_t index,
                             NLValueId *formal)
{
    NLSemanticContext *const c = check->context;
    const NLCheckedNodeView actual = *view(check, arguments[index]);
    const NLSemanticTypeView type =
        c->types[function->parameters[index] - 1].view;
    if (type.kind != NL_TYPE_REF || type.is_exclusive ||
        actual.result_count != 1)
        return true;
    const NLValueId given = actual.results[0].value;
    const NLSemanticValueView ref = c->values[given - 1];
    const NLReferenceFacts first = nl_sem_ref_fact(ref, 0);
    const bool array = nl_fixed_array_type(c, type.target) &&
                       !nl_heap_array_type(c, type.target);
    if (!first.place || !first.scope || first.occurrence_dependency ||
        c->places[first.place - 1].type != type.target ||
        !(array || nl_ordinary_copy_member_type(c, type.target)) ||
        !(ref.reference_count
              ? one_of_elements(c, given)
              : array && c->places[first.place - 1].parent_aggregate) ||
        !unplaced_independent_root(
            c->places[outermost_place(c, first.place) - 1]))
        return true;
    const bool writes = type.access == NL_ACCESS_WRITE;
    for (size_t i = 0; i < function->count; ++i) {
        const NLCheckedNodeView *const other = view(check, arguments[i]);
        if (i != index && other->result_count == 1 &&
            value_reaches(c, other->results[0].value, &ref, writes, 0))
            return true;
    }
    NLIntegerSpanPoint point = {.bounded = true};
    if (writes && ref.reference_count &&
        !selected_point(check, arguments[index], &point))
        return host(check, NL_CHECK_OUT_OF_MEMORY, actual.span);
    if (!point.bounded)
        return true;
    check->retained_array_skip |= point.skipped;
    if (!reference_live(check, given, actual.span))
        return false;
    for (size_t i = 0; i < nl_sem_ref_count(ref); ++i)
        if (conflicts(check, nl_sem_ref_fact(ref, i).place, PLACE_ACCESS, given,
                      actual.span))
            return false;
    NLSemanticValueView value = {.type = function->parameters[index]};
    const NLValueId package =
        unknown_product_member(check, type.target, actual.span, 0);
    if (!package ||
        !host(check, nl_sem_new_scope(c, 0, true, &value.reference.scope),
              actual.span) ||
        !host(check,
              nl_sem_new_place(c, type.target, 0, true, package,
                               &value.reference.place),
              actual.span))
        return false;
    NLSemanticPlaceView *const place = &c->places[value.reference.place - 1];
    place->implicit_local = true;
    place->stand_in = true;
    value.reference.incarnation = place->incarnation;
    value.reference.provenance = NL_PROVENANCE_VALID;
    value.reference.readable = true;
    value.reference.writable = writes;
    *formal = new_value(check, value, actual.span);
    return *formal != 0;
}

/* What the body wrote to its stand-in is now in one of the elements. */
static bool element_written(Check *check, NLValueId given, NLSourceSpan span)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticValueView ref = c->values[given - 1];
    for (size_t pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < nl_sem_ref_count(ref); ++i) {
            const NLPlaceId place = nl_sem_ref_fact(ref, i).place;
            if (!(pass ? forget_element(check, place, c->places[place - 1].type,
                                        span)
                       : element_change_allowed(check, place, given, span)))
                return false;
        }
    refresh_bindings(check, nl_sem_ref_fact(ref, 0).place);
    return true;
}

static bool run_body(Check *caller, NLCheckedNodeId call_id,
                     const NLFunctionEntry *function,
                     const NLCheckedNodeId *arguments,
                     NLTypeId expected_parameter)
{
    if (caller->branch_budget == NULL)
        caller->branch_budget = &caller->branch_steps;
    if (caller->body_budget == NULL)
        caller->body_budget = &caller->body_steps;
    if (*caller->body_budget >= NL_SEMANTIC_MAX_ENTRIES) {
        fail(caller, NL_CHECK_RESOURCE_LIMIT, view(caller, call_id)->span,
             "P11-BODY-WORK-LIMIT", "bounded body-call work budget exceeded");
        return false;
    }
    ++*caller->body_budget;
    NLSemanticContext *c = caller->context;
    const NLFunctionBody *const source = function->body;
    NLValueId spans[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    bool fresh[NL_SEMANTIC_MAX_PARAMETERS] = {false};
    NLValueFactId entry_facts[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    const size_t first_place = c->place_count;
    for (size_t i = 0; i < function->count; ++i) {
        const NLCheckedNodeView *const actual = view(caller, arguments[i]);
        if (nl_span_option_type(c, function->parameters[i])) {
            spans[i] = formal_span_option(caller, first_place,
                                          actual->results[0].value,
                                          actual->span, &fresh[i]);
            if (!spans[i])
                return false;
        } else if (span_type(c, function->parameters[i])) {
            const NLValueId given = one_result(caller, arguments[i]);
            if (!given || !concrete_ref(caller, given, actual->span) ||
                !reference_live(caller, given, actual->span))
                return false;
            NLSemanticValueView span = c->values[given - 1];
            if (span.type == function->parameters[i] && span.span_formal)
                continue;
            span.type = function->parameters[i];
            if (!formal_span(caller, first_place, &span, actual->span,
                             &fresh[i]) ||
                !(spans[i] = new_value(caller, span, actual->span)))
                return false;
        } else if (!element_stand_in(caller, function, arguments, i,
                                     &spans[i])) {
            return false;
        } else if (spans[i]) {
            fresh[i] = true;
            entry_facts[i] =
                c->places[c->values[spans[i] - 1].reference.place - 1]
                    .current_fact;
        }
    }
    const size_t binding_floor = c->binding_count, scope_floor = c->scope_count,
                 place_floor = c->place_count;
    const NLSourceSpan call_span = view(caller, call_id)->span;
    bool structured = copy_call_aggregate_type(c, function->result);
    for (size_t i = 0; i < function->count; ++i)
        structured |= copy_call_aggregate_type(c, function->parameters[i]);
    for (size_t i = 0; i < function->count; ++i) {
        NLTypeId expected = function->parameters[i];
        NLValueId option = 0;
        if (nl_span_option_type(c, expected)) {
            const NLValueId given = one_result(caller, arguments[i]);
            if (!given)
                return false;
            if (c->values[given - 1].variant != 2)
                continue;
            option = c->values[given - 1].sum_payload;
            expected = c->types[expected - 1].option_target;
        }
        if (ordinary_domain_read_ref(c, expected)) {
            const NLCheckedNodeView *actual = view(caller, arguments[i]);
            const NLValueId value = one_result(caller, arguments[i]);
            if (!value ||
                !domain_reference(caller, value, false, false, actual->span))
                return false;
            continue;
        }
        const bool lexical =
            span_type(c, expected) || (ordinary_aggregate_ref(c, expected) &&
                                       !ordinary_product_ref(c, expected));
        if (!lexical && !(structured && ordinary_scalar_ref(c, expected)))
            continue;
        const NLCheckedNodeView *actual = view(caller, arguments[i]);
        const NLValueId id = option ? option : actual->results[0].value;
        if (!span_type(c, expected) && !option && spans[i])
            continue;
        if (!lexical && one_of_elements(c, id)) {
            if (!reference_live(caller, id, actual->span))
                return false;
            continue;
        }
        if (one_of_elements(c, id) &&
            nl_fixed_array_type(c, c->types[expected - 1].view.target)) {
            fail(caller, NL_CHECK_ANALYSIS_PRECISION_LIMIT, actual->span,
                 "CALL-ELEMENT-ALIAS",
                 "another argument can name the same element, and one of them "
                 "is written; read the source element into a local first and "
                 "pass a loan of that local");
            return false;
        }
        if (!concrete_ref(caller, id, actual->span) ||
            !reference_live(caller, id, actual->span))
            return false;
        const NLReferenceFacts ref = c->values[id - 1].reference;
        const NLSemanticPlaceView place = c->places[ref.place - 1];
        const NLSemanticTypeView type = c->types[actual->type - 1].view;
        if (place.parent_sum &&
            ordinary_sum_loan_root(caller, ref, type.access))
            continue;
        if (lexical) {
            if (unplaced_independent_root(place) && ref.scope &&
                !ref.occurrence_dependency &&
                (place.implicit_local ||
                 (caller->definition &&
                  aggregate_formal_loan(caller, place.type, type.access, ref))))
                continue;
            if (nl_fixed_array_type(c, place.type) && ref.scope &&
                !ref.occurrence_dependency &&
                allocated_copy_root(caller, place))
                continue;
            if (span_type(c, expected) && heap_field_place(c, place) &&
                ref.scope && !ref.occurrence_dependency)
                continue;
            if (nl_link_type(c, type.target) && place.parent_aggregate &&
                ordinary_product_place(c, place))
                continue;
            fail(caller, NL_CHECK_ANALYSIS_PRECISION_LIMIT, actual->span,
                 "P8-SCOPED-COPY-ACTUAL",
                 "cannot relate the Copy ref to its current lexical root");
            return false;
        }
        const bool fixed_child =
            place.parent_aggregate && ordinary_product_place(c, place);
        if (!fixed_child && !lexical_scalar_root(c, place) &&
            !allocated_copy_root(caller, place) &&
            !symbolic_ref_formal(caller, actual->type, ref)) {
            fail(caller, NL_CHECK_ANALYSIS_PRECISION_LIMIT, actual->span,
                 "P8-SCOPED-SCALAR-ACTUAL",
                 "cannot relate the scalar ref to an ordinary lexical "
                 "root or Copy product field");
            return false;
        }
    }
    const bool five_tail_writer = nl_five_tail_writer_signature(
        c, function->parameters, function->count, function->result);
    if (five_tail_writer &&
        (!caller->allocated_slice || caller->allocation_depth != 5 ||
         !caller->in_source_loan || caller->body_function == 0 ||
         strcmp(c->functions[caller->body_function - 1].name, "main") != 0 ||
         view(caller, arguments[0])->kind != NL_CHECKED_IDENTIFIER ||
         view(caller, arguments[1])->kind != NL_CHECKED_IDENTIFIER)) {
        fail(caller, NL_CHECK_SEMANTIC_UNSUPPORTED, call_span,
             "FIVE-ROOT-WRITER-CALL",
             "shared writer requires the selected original scoped actuals");
        return false;
    }
    const bool owner_selector = nl_owner_choice_signature(
        c, function->parameters, function->count, function->result);
    if (owner_selector && !owner_call_actuals(caller, function, arguments)) {
        fail(caller, NL_CHECK_ANALYSIS_PRECISION_LIMIT, call_span,
             "OWNER-CHOICE-ACTUALS",
             "requires both current original allocation packages");
        return false;
    }
    NLSemanticContext *owner_before = NULL;
    bool scalar_h_read = false, result_world = false;
    Check body = {.caller = caller,
                  .paths = caller->paths,
                  .scalar_h_read = &scalar_h_read,
                  .result_world = &result_world,
                  .body_budget = caller->body_budget,
                  .branch_budget = caller->branch_budget,
                  .depth = caller->depth,
                  .definition = caller->definition,
                  .symbolic_domains =
                      caller->definition ? caller->symbolic_domains : 0,
                  .symbolic_owner_values =
                      caller->definition ? caller->symbolic_owner_values : 0,
                  .symbolic_owner_places =
                      caller->definition ? caller->symbolic_owner_places : 0,
                  .closure_probe = caller->closure_probe,
                  .iterating = caller->iterating,
                  .loop_routes = caller->loop_routes,
                  .context = c,
                  .source = function->body->source,
                  .binding_floor = binding_floor,
                  .namespace_floor = binding_floor,
                  .arm_floor = binding_floor,
                  .has_arm_floor = true,
                  .in_function_body = true,
                  .function_result = function->result,
                  .function_binding_floor = binding_floor,
                  .function_scope_floor = scope_floor,
                  .function_place_floor = place_floor,
                  .body_function = view(caller, call_id)->function};
    const bool resource_owner = ordinary_resource_body(c, function);
    if (!body.definition && called_from_c(caller))
        retain_entry_world(caller, &result_world);
    if (!body.definition &&
        (resource_owner || has_domain_ref_parameter(c, function)))
        retain_entry_world(caller, &result_world);
    if (!body.definition &&
        (nl_ordinary_copy_product_type(c, function->result) ||
         nl_fixed_array_type(c, function->result)))
        retain_entry_world(caller, &result_world);
    body.body_call = call_id;
    if (owner_selector) {
        body.owner_choice = caller->owner_choice;
        if (!body.definition)
            retain_entry_world(caller, &result_world);
    }
    body.allocated_slice = owner_selector || five_tail_writer ||
                           (function->owner_receiver &&
                            view(caller, call_id)->owner_call.entry_proved);
    body.recursive_grant = body.allocated_slice;
    body.allocated_slice |= resource_owner;
    body.artifact = malloc(sizeof(*body.artifact));
    if (body.artifact == NULL) {
        (void)host(caller, NL_CHECK_OUT_OF_MEMORY, call_span);
        return false;
    }
    *body.artifact = (NLCheckedFragment){.source = body.source,
                                         .context = caller->artifact->context,
                                         .value_caller = caller->artifact,
                                         .caller_values = c->value_count,
                                         .paths_closed = caller->closing_call};
    if (!host(&body, nl_h_custody_attach(caller->artifact, body.artifact),
              call_span))
        goto failure;
    if (!host(&body, nl_body_retain(function->body), (NLSourceSpan){0}))
        goto failure;
    body.artifact->body_owner = function->body;
    body.artifact->release_body = nl_body_release;
    body.origin_root = caller->origin_root;
    body.origin_invocation = caller->origin_invocation;
    body.origin_call = caller->origin_call;
    if (!caller->definition && caller->artifact == caller->origin_root) {
        body.origin_invocation = body.artifact;
        body.origin_call = call_id;
    }
    const bool local_copy = readonly_local_body(function, c);
    body.capture_copy_body =
        ((!body.definition &&
          (function->count == 0 || readonly_current_body(function, c))) ||
         local_copy) &&
        function->result == nl_semantic_core_type(c, NL_TYPE_U8);
    /* The signature arrays belong to the current semantic world.  Checking a
     * body may commit a successor world and release those arrays, so retain
     * only this authenticated scalar classification across function_block().
     */
    const bool predicate_result =
        !body.definition && function->kind == NL_CHECKED_REGISTERED_CALL &&
        ((function->count == 1 && function->parameters &&
          (function->parameters[0] == nl_semantic_core_type(c, NL_TYPE_USIZE) ||
           readonly_copy_body(function, c))) ||
         readonly_selection_body(function, c)) &&
        function->result == nl_semantic_core_type(c, NL_TYPE_U8) &&
        !function->caller_effects && !function->hidden_dependencies &&
        !function->owner_receiver;
    const bool widening_candidate =
        !body.definition && nl_pure_widening_function(c, function);
    const NLCheckedNodeView *unit_actual = nl_pure_u8_unit_function(c, function)
                                               ? view(caller, arguments[0])
                                               : NULL;
    const bool scalar_unit_candidate =
        !body.definition && caller->artifact == caller->origin_invocation &&
        !caller->allocated_slice && !caller->in_source_loan && !caller->loop &&
        unit_actual && unit_actual->kind == NL_CHECKED_IDENTIFIER &&
        unit_actual->value_use == NL_VALUE_COPIED;
    NLSymbolId copy_parameters[2] = {0};
    bool exact_formals = !body.definition && function->count != 0;
    const NLTypeId unit = nl_semantic_unit_type(c);
    for (size_t i = 0; i < function->count; ++i) {
        const NLCheckedNodeView argument = *view(caller, arguments[i]);
        const bool materialized_unit =
            !argument.result_count && !argument.terminates &&
            !argument.results[0].value && argument.type == unit &&
            argument.parameter_type == unit && function->parameters[i] == unit;
        NLValueId value =
            argument.result_count == 1 ? argument.results[0].value : 0;
        if (value == 0) {
            value = new_value(&body, (NLSemanticValueView){.type = unit},
                              (NLSourceSpan){0});
            if (value == 0)
                goto failure;
        }
        bool scoped_read_adaptation = false;
        /* Contextual ordinary write->read compatibility produces a fresh
         * parameter capability, retaining all facts and the caller package. */
        if (!spans[i] && c->values[value - 1].type != function->parameters[i]) {
            NLSemanticValueView weakened = c->values[value - 1];
            scoped_read_adaptation = argument.contextually_weakened;
            weakened.type = function->parameters[i];
            value = new_value(&body, weakened, (NLSourceSpan){0});
            if (value == 0)
                goto failure;
        }
        if (spans[i]) {
            value = spans[i];
            scoped_read_adaptation = true;
        }
        NLSymbolId symbol;
        if (!host(&body,
                  nl_sem_bind_in_scope(c, function->body->parameter_names[i],
                                       value, binding_floor, &symbol),
                  (NLSourceSpan){0}))
            goto failure;
        /* The receipt keeps the exact formal position. Unit gets its own
         * package here, as does an adapted read capability. */
        exact_formals &=
            symbol == binding_floor + i + 1 &&
            (materialized_unit || scoped_read_adaptation ||
             (argument.result_count == 1 &&
              argument.results[0].value == value &&
              argument.results[0].type == function->parameters[i]));
        if (nl_ordinary_copy_product_type(c, argument.type) ||
            nl_fixed_array_type(c, argument.type) ||
            nl_ordinary_copy_sum_type(c, argument.type) ||
            nl_owner_product_type(c, argument.type)) {
            c->places[c->bindings[symbol - 1].view.place - 1].implicit_local =
                true;
            if (!body.definition)
                retain_entry_world(caller, &result_world);
        }
        if (!body.definition &&
            (span_type(c, function->parameters[i]) ||
             ordinary_aggregate_ref(c, function->parameters[i]) ||
             (ordinary_scalar_ref(c, function->parameters[i]) &&
              (structured || scoped_read_adaptation))))
            retain_entry_world(caller, &result_world);
        if (i < 2)
            copy_parameters[i] = symbol;
        if (i == 0 && (readonly_current_body(function, c) || local_copy)) {
            body.readonly_u8_parameter = symbol;
            body.readonly_binding = c->bindings[symbol - 1].view;
            body.readonly_place = c->places[body.readonly_binding.place - 1];
        }
        if (function->owner_receiver) {
            view(caller, call_id)->owner_call.parameters[i] = symbol;
            if (i == 2)
                c->places[c->bindings[symbol - 1].view.place - 1]
                    .implicit_local = true;
        }
    }
    if (exact_formals)
        nl_h_custody_record_exact_formals(body.artifact, binding_floor + 1);
    if (body.capture_copy_body && body.readonly_u8_parameter &&
        !host(&body,
              local_copy ? nl_copy_body_local_entry(
                               body.artifact, caller->artifact, call_id,
                               body.readonly_u8_parameter, c, binding_floor,
                               place_floor, scope_floor)
                         : nl_copy_body_readonly(body.artifact,
                                                 caller->artifact, call_id,
                                                 body.readonly_u8_parameter, c),
              call_span))
        goto failure;
    /* A concrete lexical T in a nested allocation definition has the same
     * real scoped actual/formal call as its later entry check. Record it with
     * the existing factory; do not turn the definition into an actual world
     * or infer a formal_write capability from the signature alone. */
    const bool allocated_definition_copy =
        body.definition && caller->allocated_slice &&
        caller->allocation_depth == 2 && caller->in_source_loan &&
        caller->binding_floor == caller->arm_floor && !caller->loop;
    if (function->count == 2 &&
        (((!body.definition || allocated_definition_copy) &&
          function->result == nl_semantic_core_type(c, NL_TYPE_U8)) ||
         function->result == 1)) {
        if (!host(&body,
                  nl_copy_body_parameters(body.artifact, caller->artifact,
                                          call_id, copy_parameters, c),
                  call_span))
            goto failure;
        body.capture_copy_body = body.artifact->copy_body != NULL;
    }
    const bool relay = affine_sum_relay_signature(
        c, function->parameters, function->count, function->result);
    if (relay && !body.definition)
        retain_entry_world(caller, &result_world);
    if (owner_selector &&
        !host(&body, nl_sem_clone(c, &owner_before), call_span))
        goto failure;
    if (!function_block(&body, nl_syntax_node_view(nl_syntax_tree_root(
                                   function->body->syntax))) ||
        (owner_selector &&
         !owner_function_result(&body, owner_before, call_span)))
        goto failure;
    for (size_t i = 0; i < function->count; ++i) {
        if (!fresh[i])
            continue;
        if (entry_facts[i] &&
            entry_facts[i] !=
                c->places[c->values[spans[i] - 1].reference.place - 1]
                    .current_fact &&
            !element_written(&body, one_result(caller, arguments[i]),
                             call_span))
            goto failure;
        end_unknown_span(c, spans[i]);
    }
    nl_semantic_destroy(owner_before);
    owner_before = NULL;
    if (relay) {
        const NLCheckedResult result =
            body.terminated ? body.returned
                            : view(&body, body.artifact->root)->results[0];
        const NLValueId actual = one_result(caller, arguments[0]);
        if (!actual || result.value != actual ||
            result.type != function->result ||
            c->values[actual - 1].carrier != NL_CARRIER_LOOSE) {
            fail(&body, NL_CHECK_SEMANTIC_ERROR, call_span, "TRANSPORT-RESULT",
                 "relay must return its actual complete incoming package");
            goto failure;
        }
    }
    if (function->owner_receiver) {
        const NLCheckedNodeView proof = *view(caller, call_id);
        const NLSemanticPlaceView root = c->places[proof.owner_call.root - 1];
        bool closed =
            !root.live && root.current_value == 0 && root.current_fact == 0 &&
            root.placement.region == 0 && root.governing_domain == 0 &&
            root.incarnation == proof.owner_call.incarnation &&
            !c->regions[proof.owner_call.range.region - 1].view.live &&
            !c->domains[proof.owner_call.domain - 1].live;
        for (size_t i = 1; i < 3; ++i)
            closed =
                closed &&
                c->values[proof.owner_call.inputs[i] - 1].carrier ==
                    NL_CARRIER_ENDED &&
                c->bindings[proof.owner_call.donor[i] - 1].view.availability ==
                    NL_CONSUMED &&
                c->bindings[proof.owner_call.parameters[i] - 1]
                        .view.availability == NL_CONSUMED;
        if (!closed) {
            fail(&body, NL_CHECK_SEMANTIC_ERROR, (NLSourceSpan){0},
                 "P193-CALL-POSTSTATE",
                 "receiver did not establish exact closed post-state");
            goto failure;
        }
        view(caller, call_id)->owner_call.post_proved = true;
    }
    /* Save owned checked body evidence; no source expansion into caller nodes.
     */
    const size_t count = caller->artifact->body_count;
    if (!host(&body,
              nl_h_custody_reserve(caller->artifact, body.artifact,
                                   NL_CUSTODY_BODY, call_id, count),
              call_span))
        goto failure;
    const NLCheckedNodeView result = *view(&body, body.artifact->root);
    const bool no_exit =
        body.terminated && nl_control_exits_count(body.artifact->exits) == 0;
    if (no_exit) {
        caller->terminated = true;
        caller->returned = (NLCheckedResult){0};
        view(caller, call_id)->terminates = true;
    }
    view(caller, call_id)->type = no_exit ? 0 : function->result;
    view(caller, call_id)->result_count =
        body.terminated ? (body.returned.value != 0 ? 1 : 0)
                        : result.result_count;
    if (body.terminated)
        view(caller, call_id)->results[0] = body.returned;
    else
        memcpy(view(caller, call_id)->results, result.results,
               sizeof(result.results));
    if (!host(&body, nl_if_field_seal(body.artifact), call_span))
        goto failure;
    if (!host(&body,
              nl_copy_body_seal(body.artifact, caller->artifact, call_id,
                                body.body_function, c),
              call_span))
        goto failure;
    if (!host(&body,
              nl_control_quantity_return_receipt_issue(
                  body.artifact, caller->artifact, call_id, c),
              call_span))
        goto failure;
    bool current_result =
        body.artifact->copy_body && (body.artifact->copy_body->current_loop ||
                                     body.artifact->copy_body->current_call ||
                                     body.artifact->copy_body->readonly_local);
    for (size_t i = 0; !current_result && i < body.artifact->body_count; ++i)
        current_result = body.artifact->bodies[i]->copy_body &&
                         (body.artifact->bodies[i]->copy_body->current_loop ||
                          body.artifact->bodies[i]->copy_body->current_call);
    NLGuardedUsizePlan quantity_plan;
    NLDivisionUsizePlan division_plan;
    const bool entry_body = caller->artifact == caller->origin_root;
    bool ordinary_control = false;
    if (entry_body && !body.definition &&
        function->result == nl_semantic_unit_type(c)) {
        NLOrdinaryControlProfile profile;
        if (!host(&body, nl_control_profile(body.artifact, c, &profile),
                  call_span))
            goto failure;
        ordinary_control = c->ordinary_only || profile.guarded_formal ||
                           nl_control_profile_needs_world(profile);
    }
    const bool quantity_result =
        !ordinary_control && !body.definition &&
        (nl_guarded_usize_body_at(body.artifact, c, body.body_function,
                                  &quantity_plan) ||
         nl_quantity_usize_body_at(body.artifact, c, body.body_function,
                                   entry_body, &division_plan));
    /* A direct quantity actual has an exact contextual type. Complete that
     * annotation before the existing seal snapshots this call node. The later
     * parameter check still verifies the result and writes the same type. */
    NLCheckedNodeView *call_view = view(caller, call_id);
    if (quantity_result && expected_parameter &&
        expected_parameter == nl_semantic_core_type(c, NL_TYPE_USIZE) &&
        call_view->type == expected_parameter && call_view->result_count == 1)
        call_view->parameter_type = expected_parameter;
    const bool widening_result =
        widening_candidate &&
        nl_pure_widening_body_at(body.artifact, copy_parameters[0], c);
    const bool scalar_unit_result =
        scalar_unit_candidate &&
        nl_pure_u8_unit_body_at(body.artifact, copy_parameters[0], c);
    const bool array_update_result =
        entry_body && !body.definition && body.artifact->array4_read &&
        nl_array4_update_body(body.source,
                              nl_syntax_node_view(nl_syntax_tree_root(
                                  body.artifact->body_owner->syntax)),
                              NL_ARRAY4_UPDATE_REQUIRE_COVERAGE, NULL);
    const bool nominal_result =
        entry_body && !body.definition && c->nominal_family &&
        c->nominal_family->function == body.body_function;
    /* The grant consumer needs the existing machine-proved entry seal even
     * when no product value or scalar control triggers an ordinary profile. */
    const bool grant_result =
        entry_body && !body.definition && body.function_result == unit &&
        (nl_h_origin_has_sites(caller->artifact)
             ? nl_allocated_copy_body(body.artifact, c)
             : c->domain_count > body.function_domain_floor);
    /* A nested invocation in an isolated symbolic definition never seals
     * that world as a result. The entry walk starts with no symbolic IDs and
     * reruns the same body under each call's real ordered actuals. */
    if (!body.symbolic_domains && !body.symbolic_owner_values &&
        (predicate_result || widening_result || scalar_unit_result ||
         scalar_h_read || current_result || result_world || ordinary_control ||
         quantity_result || nominal_result || five_tail_writer ||
         array_update_result || grant_result) &&
        !host(&body,
              nl_h_custody_seal_result(
                  caller->artifact, body.artifact, call_id,
                  result_world || ordinary_control ||
                          (quantity_result && entry_body) ||
                          array_update_result || nominal_result || grant_result
                      ? c
                      : NULL),
              call_span))
        goto failure;
    if (body.artifact->copy_body && body.artifact->copy_body->current_loop &&
        caller->capture_copy_body && caller->artifact->copy_body &&
        !caller->artifact->copy_body->formal_write &&
        !host(&body,
              nl_copy_body_forward_current(caller->artifact, body.artifact,
                                           call_id),
              call_span))
        goto failure;
    nl_h_custody_commit(caller->artifact, body.artifact, NL_CUSTODY_BODY,
                        count);
    nl_h_origin_take_body(caller->artifact, body.artifact, call_id, count);
    return true;
failure:
    nl_semantic_destroy(owner_before);
    /* Keep the call span. Registration resolves the lines of the retained
     * bodies in the same input. */
    if (caller->status == NL_CHECK_OK) {
        fail(caller, body.status, call_span, body.diagnostic.diagnostic.code,
             body.diagnostic.diagnostic.message);
        BodyDiagnosticPath path = body.diagnostic_path;
        if (path.count == NL_DIAGNOSTIC_PATH)
            --path.count;
        path.steps[path.count].body = source;
        path.steps[path.count++].span = body.diagnostic.span;
        caller->diagnostic_path = path;
    }
    nl_checked_destroy(body.artifact);
    return false;
}

/* P6 is a finite branch checker, not a general CFG/relational solver. Arm
 * contexts own hypothetical cases; their IDs never enter the committed state.
 */
static size_t sum_variant(Check *check, NLTypeId type, NLSourceSpan name)
{
    const NLTypeEntry *e = &check->context->types[type - 1];
    for (size_t i = 0; i < e->view.variant_count; ++i)
        if (equal_name(check, name, e->variant_names[i]))
            return i + 1;
    fail(check, NL_CHECK_SEMANTIC_ERROR, name, "P6-UNKNOWN-VARIANT",
         "variant is not in the exact nominal sum type");
    return 0;
}

static NLTypeId ordinary_sum_payload_type(Check *check,
                                          const NLSyntaxNode *syntax,
                                          const char *code)
{
    const NLSyntaxView *type = nl_syntax_node_view(syntax);
    const bool ref = type->kind == NL_SYNTAX_TYPE_REF;
    if (!ref && type->kind != NL_SYNTAX_TYPE_PTR)
        return check_type(check, syntax);
    /* A capability's referent is not a by-value containment edge. Neither
     * capability qualifies for this carrier. The selected recursive
     * Option<ptr<H>> has its own registration path. */
    fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, type->span, code,
         ref ? "ref is not a storable sum payload"
             : "ptr is outside the ordinary Copy sum payload profile");
    return 0;
}

static NLTypeId result_application(Check *check, const NLSyntaxView *s)
{
    const NLSyntaxNode *ok = s->data.aggregate.type_arguments;
    const NLSyntaxNode *err = nl_syntax_next_argument(ok);
    if (!ok || !err || nl_syntax_next_argument(err)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "RESULT-TYPE-ARITY",
             "Result requires exactly two type arguments");
        return 0;
    }
    const char *const code = "RESULT-TYPE-PROFILE";
    const NLTypeId success = ordinary_sum_payload_type(check, ok, code);
    const NLTypeId failure =
        success ? ordinary_sum_payload_type(check, err, code) : 0;
    if (!failure)
        return 0;
    NLTypeId type;
    const NLCheckStatus status =
        nl_ordinary_result_registry(check->context, success, failure, &type);
    if (status == NL_CHECK_SEMANTIC_UNSUPPORTED)
        fail(check, status, s->span, code,
             "ordinary Result needs completed Copy payload carriers");
    else if (host(check, status, s->span))
        return type;
    return 0;
}

static NLTypeId scalar_option_application(Check *check, const NLSyntaxView *s)
{
    const NLSyntaxNode *argument = s->data.aggregate.type_arguments;
    if (!argument || nl_syntax_next_argument(argument)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "OPTION-TYPE-ARITY",
             "Option requires exactly one type argument");
        return 0;
    }
    const char *const code = "OPTION-TYPE-PROFILE";
    const NLTypeId payload = ordinary_sum_payload_type(check, argument, code);
    if (!payload)
        return 0;
    NLTypeId type = 0;
    const NLCheckStatus status =
        nl_ordinary_option_registry(check->context, payload, &type);
    if (status == NL_CHECK_SEMANTIC_UNSUPPORTED)
        fail(check, status, s->span, code,
             "ordinary Option needs a completed Copy payload or one owner "
             "of heap arrays");
    else if (host(check, status, s->span))
        return type;
    return 0;
}

static NLCheckedNodeId sum_constructor(Check *check, const NLSyntaxView *s)
{
    NLSemanticContext *c = check->context;
    NLTypeId type = 0;
    const NLSyntaxView *qualifier =
        nl_syntax_node_view(s->data.constructor.type);
    if (qualifier) {
        check->span_position = true;
        type = check_type(check, s->data.constructor.type);
        if (type == 0)
            return 0;
    }
    if (qualifier && !nl_ordinary_sum_type(c, type)) {
        const NLTypeId ptr = c->types[type - 1].option_target;
        if (ptr == 0 ||
            c->types[c->types[ptr - 1].view.target - 1].incomplete) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "REC-INCOMPLETE-TYPE",
                 "Option value construction needs header completion");
            return 0;
        }
    }
    for (size_t i = 0; type == 0 && i < c->type_count; ++i)
        if (c->types[i].name != NULL &&
            equal_name(check, s->data.constructor.qualifier,
                       c->types[i].name)) {
            type = i + 1;
            break;
        }
    if (type == 0 || c->types[type - 1].view.kind != NL_TYPE_SUM) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->data.constructor.qualifier,
             "P6-SUM-QUALIFIER",
             "constructor requires a registered nominal sum qualifier");
        return 0;
    }
    size_t variant = sum_variant(check, type, s->data.constructor.variant);
    if (variant == 0)
        return 0;
    NLTypeId payload_type = c->types[type - 1].variant_types[variant - 1];
    if ((payload_type == 0 && s->data.constructor.parentheses) ||
        (payload_type != 0 && (!s->data.constructor.parentheses ||
                               s->data.constructor.argument_count != 1))) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->data.constructor.variant,
             "P6-CONSTRUCTOR-SHAPE",
             "constructor payload shape/arity does not match variant");
        return 0;
    }
    NLCheckedNodeId init = 0;
    NLValueId payload = 0;
    if (payload_type != 0) {
        init = expression(check, s->data.constructor.arguments);
        if (check->terminated) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, s->span,
                 "P9-OPERAND-TERMINATION",
                 "termination with a pending constructor is outside P9");
            return 0;
        }
        if (!init)
            return 0;
        const NLCheckedNodeView *operand = view(check, init);
        if (operand->type == payload_type) {
            if (nl_ordinary_copy_sum_type(c, type) &&
                payload_type == nl_semantic_unit_type(c) &&
                !operand->result_count)
                payload = new_value(check,
                                    (NLSemanticValueView){.type = payload_type},
                                    operand->span);
            else
                payload = one_result(check, init);
            if (!payload)
                return 0;
        }
        if (!payload || c->values[payload - 1].type != payload_type) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, init)->span,
                 "P6-PAYLOAD-TYPE",
                 "constructor payload type differs from registered variant");
            return 0;
        }
    }
    NLValueId value =
        new_value(check,
                  (NLSemanticValueView){
                      .type = type, .variant = variant, .sum_payload = payload},
                  s->span);
    if (value == 0)
        return 0;
    if (payload != 0) {
        c->values[payload - 1].carrier = NL_CARRIER_SUM;
        c->values[payload - 1].sum_owner = value;
    }
    return add(check,
               (NLCheckedNodeView){.kind = NL_CHECKED_SUM_CONSTRUCTOR,
                                   .span = s->span,
                                   .qualifier = s->data.constructor.qualifier,
                                   .name = s->data.constructor.variant,
                                   .variant = variant,
                                   .type = type,
                                   .initializer = init,
                                   .result_count = 1,
                                   .results = {{type, value}}});
}

static NLCheckedNodeId array4_constructor(Check *check, const NLSyntaxView *s)
{
    NLSemanticContext *c = check->context;
    const bool legacy = s->kind == NL_SYNTAX_ARRAY4_CONSTRUCTOR;
    const NLSyntaxView *declared = nl_syntax_node_view(s->data.array4.type);
    const size_t extent = declared->data.array4.count;
    if (s->data.array4.count != extent) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span,
             legacy ? "ARRAY4-INITIALIZER-ARITY" : "ARRAY-INITIALIZER-ARITY",
             "Array initializer count must match the declared extent");
        return 0;
    }
    const NLTypeId type = check_type(check, s->data.array4.type);
    if (!type)
        return 0;
    /* Each direct lexical receiver gets a fresh original placement from the
     * existing bind/fixed-child kernel. Its own source event is captured only
     * after receiving; the collection validator closes every original. */
    const NLTypeId member = c->types[type - 1].view.target;
    NLSemanticValueView package = {.type = type, .field_count = extent};
    const NLCheckedKind kind = legacy ? NL_CHECKED_ARRAY4_CONSTRUCTOR
                                      : NL_CHECKED_FIXED_ARRAY_CONSTRUCTOR;
    NLCheckedNodeId id =
        add(check,
            (NLCheckedNodeView){.kind = kind, .span = s->span, .type = type});
    if (!id)
        return 0;
    NLValueId *const members = draft_ids(check, extent, s->span);
    if (!members)
        return 0;
    package.fields = members;
    const NLSyntaxNode *element = s->data.array4.elements;
    NLCheckedNodeId previous = 0;
    bool has_some = false;
    for (size_t i = 0; i < extent; ++i) {
        const NLSyntaxView *syntax = nl_syntax_node_view(element);
        /* Check the ordinary constructor, then enforce the Array4 profile on
         * its already resolved type and direct source form. */
        NLCheckedNodeId child = expression(check, element);
        if (!child)
            return 0;
        const NLCheckedNodeView *init = view(check, child);
        const NLValueId value =
            member == nl_semantic_unit_type(c) && init->type == member &&
                    !init->result_count && !init->terminates
                ? new_value(check, (NLSemanticValueView){.type = member},
                            init->span)
                : one_result(check, child);
        if (!value || c->values[value - 1].type != member) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, child)->span,
                 nl_array4_type(c, type) ? "ARRAY4-ELEMENT-TYPE"
                                         : "ARRAY-ELEMENT-TYPE",
                 "initializer must have the exact declared element type");
            return 0;
        }
        if (legacy &&
            (syntax->kind != NL_SYNTAX_SUM_CONSTRUCTOR ||
             !syntax->data.constructor.type ||
             view(check, child)->kind != NL_CHECKED_SUM_CONSTRUCTOR)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, view(check, child)->span,
                 "ARRAY4-ELEMENT-CONSTRUCTOR",
                 "each initializer must directly construct Option<u8>");
            return 0;
        }
        if (legacy && c->values[value - 1].variant == 2) {
            const NLSyntaxView *payload =
                nl_syntax_node_view(syntax->data.constructor.arguments);
            if (has_some || !payload || payload->kind != NL_SYNTAX_U8_LITERAL) {
                fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                     "ARRAY4-SOME-INITIALIZER",
                     "Array4 permits at most one Some with an immediate u8 "
                     "literal in each constructor");
                return 0;
            }
            has_some = true;
        }
        members[i] = value;
        if (previous)
            view(check, previous)->next_argument = child;
        else
            view(check, id)->first_argument = child;
        previous = child;
        ++view(check, id)->argument_count;
        element = nl_syntax_next_argument(element);
    }
    const NLValueId value = receive_aggregate_members(check, package, s->span);
    if (!value)
        return 0;
    view(check, id)->result_count = 1;
    view(check, id)->results[0] = (NLCheckedResult){type, value};
    if (!legacy && check->result_world)
        retain_entry_world(check, check->result_world);
    return id;
}

static bool flat_copy(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeView t = c->types[type - 1].view;
    return t.is_copy && t.field_count == 0 &&
           (t.kind == NL_TYPE_NOMINAL || t.kind == NL_TYPE_BOOL ||
            t.kind == NL_TYPE_UNIT || t.kind == NL_TYPE_BYTE ||
            nl_integer_kind(t.kind) || t.kind == NL_TYPE_ADDR);
}

static void match_precision(Check *check, NLSourceSpan span)
{
    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "P6-JOIN-PRECISION",
         "branch post-state/result needs a richer relational join than P6 "
         "supports");
}

static bool same_place_frame(NLSemanticPlaceView a, NLSemanticPlaceView b)
{
    return nl_fixed_frame_same(a, b) && a.type == b.type && a.live == b.live &&
           a.incarnation == b.incarnation &&
           a.independent_root == b.independent_root &&
           a.parent_sum == b.parent_sum &&
           a.governing_domain == b.governing_domain &&
           a.implicit_local == b.implicit_local &&
           a.placement.region == b.placement.region &&
           a.placement.start == b.placement.start &&
           a.placement.length == b.placement.length;
}

static bool same_region(const NLRawRegionEntry *a, const NLRawRegionEntry *b)
{
    return nl_raw_same_backing(a, b) && nl_raw_same_bytes(a, b);
}

/* An arm keeps every Domain and backing of its entry and has already ended
 * those that it made itself. */
static bool arm_resources_closed(const NLSemanticContext *before,
                                 const NLSemanticContext *after)
{
    if (before->domain_count > after->domain_count ||
        before->region_count > after->region_count)
        return false;
    for (size_t i = 0; i < after->domain_count; ++i)
        if (after->domains[i].live !=
            (i < before->domain_count && before->domains[i].live))
            return false;
    for (size_t i = before->region_count; i < after->region_count; ++i)
        if (after->regions[i].view.live)
            return false;
    return true;
}

static bool arm_frame_with_field(Check *check, const NLSemanticContext *before,
                                 const NLSemanticContext *after, NLPlaceId root,
                                 size_t persistent_places,
                                 size_t persistent_scopes,
                                 bool changed[NL_SEMANTIC_MAX_ENTRIES],
                                 NLSourceSpan span, NLPlaceId aggregate)
{
    /* Existing scopes, domains, raw backing facts cannot silently diverge.
     * New local scopes/packages remain arm-owned. */
    if (!arm_resources_closed(before, after))
        goto precision;
    for (size_t i = 0; i < persistent_scopes; ++i)
        if (before->scopes[i].active != after->scopes[i].active)
            goto precision;
    for (size_t i = 0; i < before->region_count; ++i)
        if (!same_region(&before->regions[i], &after->regions[i]))
            goto precision;
    for (size_t i = 0; i < persistent_places; ++i) {
        const NLSemanticPlaceView a = before->places[i], b = after->places[i];
        if ((aggregate &&
             nl_if_field_join_place(check->artifact, aggregate, i + 1)) ||
            i + 1 == root || (root != 0 && a.parent_sum == root) ||
            /* The arms can have put another root there before its end. */
            (!a.live && !b.live))
            continue;
        if (!same_place_frame(a, b)) {
            /* Ordinary outer affine consumption is joined separately below. */
            bool consumed = false;
            for (size_t j = 0; j < before->binding_count; ++j)
                if (before->bindings[j].view.place == i + 1 &&
                    before->bindings[j].view.availability == NL_AVAILABLE &&
                    after->bindings[j].view.availability == NL_CONSUMED &&
                    !nl_sum_authority(before, a.type) && a.parent_sum == 0 &&
                    before->types[a.type - 1].view.kind != NL_TYPE_SUM &&
                    a.placement.region == 0)
                    consumed = true;
            if (!consumed)
                goto precision;
        } else if (a.current_fact != b.current_fact ||
                   a.current_value != b.current_value) {
            if (!flat_copy(before, a.type))
                goto precision;
            changed[i] = true;
        }
    }
    return true;
precision:
    match_precision(check, span);
    return false;
}

static bool arm_frame(Check *check, const NLSemanticContext *before,
                      const NLSemanticContext *after, NLPlaceId root,
                      size_t places, size_t scopes,
                      bool changed[NL_SEMANTIC_MAX_ENTRIES], NLSourceSpan span)
{
    return arm_frame_with_field(check, before, after, root, places, scopes,
                                changed, span, 0);
}

#define MAX_ARMS 64

static bool save_arm(Check *check, NLCheckedNodeId match,
                     NLCheckedFragment *arm, NLSourceSpan span)
{
    if (check->artifact->arm_count == MAX_ARMS) {
        too_many(check, span,
                 "one body has more than " LIMIT_TEXT(
                     MAX_ARMS) " arms of if and match; move some of them to "
                               "another function");
        return false;
    }
    const size_t slot = check->artifact->arm_count;
    if (!host(check,
              nl_h_custody_reserve(check->artifact, arm, NL_CUSTODY_ARM, match,
                                   slot),
              span))
        return false;
    nl_h_custody_commit(check->artifact, arm, NL_CUSTODY_ARM, slot);
    return true;
}

/* P7 keeps complete facts as a finite may-set. Sorting/deduplication is only
 * canonicalization, never a choice of one incoming referent. */
static int ref_order(NLReferenceFacts a, NLReferenceFacts b)
{
    const size_t left[] = {
        a.place,    a.incarnation,           a.scope,  a.provenance, a.readable,
        a.writable, a.occurrence_dependency, a.assumed};
    const size_t right[] = {
        b.place,    b.incarnation,           b.scope,  b.provenance, b.readable,
        b.writable, b.occurrence_dependency, b.assumed};
    for (size_t i = 0; i < sizeof(left) / sizeof(left[0]); ++i)
        if (left[i] != right[i])
            return left[i] < right[i] ? -1 : 1;
    return 0;
}

/* The elements of one Array are bounded by its length. Every use joins the
 * separate originals one by one. */
enum {
    MAX_SEPARATE_ORIGINALS = 16
};

static bool ref_alternative(Check *check, NLSemanticValueView *join,
                            NLReferenceFacts fact, NLSourceSpan span)
{
    const NLSemanticContext *c = check->context;
    size_t i = 0, separate = 0;
    while (i < join->reference_count &&
           ref_order(join->references[i], fact) < 0)
        ++i;
    if (i < join->reference_count && ref_order(join->references[i], fact) == 0)
        return true;
    for (size_t j = 0; j < join->reference_count; ++j)
        separate += !array_child_root(c, join->references[j].place);
    if (separate >= MAX_SEPARATE_ORIGINALS &&
        !array_child_root(c, fact.place)) {
        (void)host(check, NL_CHECK_RESOURCE_LIMIT, span);
        return false;
    }
    NLReferenceFacts *const list =
        nl_list_room(check->context, join->references, join->reference_count);
    if (!list) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, span);
        return false;
    }
    for (size_t j = join->reference_count; j > i; --j)
        list[j] = list[j - 1];
    list[i] = fact;
    join->references = list;
    ++join->reference_count;
    return true;
}

static bool join_ref_type(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeView t = c->types[type - 1].view;
    if (t.kind != NL_TYPE_REF || t.is_exclusive)
        return false;
    const NLSemanticTypeView target = c->types[t.target - 1].view;
    return target.field_count == 0 && t.target != 2 &&
           (target.kind == NL_TYPE_NOMINAL || target.kind == NL_TYPE_BOOL ||
            target.kind == NL_TYPE_BYTE || target.kind == NL_TYPE_U8 ||
            target.kind == NL_TYPE_USIZE || target.kind == NL_TYPE_ADDR);
}

static bool ref_join_precision(Check *check, NLSourceSpan span)
{
    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
         "P7-REF-JOIN-PRECISION",
         "ref join cannot prove public stable origin/scope or unchanged "
         "incoming state");
    return false;
}

static bool same_scope(NLSemanticScopeView a, NLSemanticScopeView b)
{
    return a.active == b.active && a.parent == b.parent &&
           a.parent_authority == b.parent_authority;
}

static bool closed_copy_arm_frame(const NLSemanticContext *,
                                  const NLSemanticContext *, NLValueId,
                                  const NLCheckedField *);
static bool matched_package(const NLSemanticContext *, NLValueId, NLValueId,
                            NLValueId, bool *, size_t);

typedef struct {
    const NLSemanticContext *world;
    NLValueId value;
} CopyIncoming;

/* The arms of a MATCH, or the edges that meet at the head of a loop. */
enum {
    COPY_JOIN_EDGES = NL_CONTROL_MAX_EXITS + 1
};

static bool absent_variant(const NLSemanticValueView *sum, size_t variant)
{
    return sum->variant ? sum->variant != variant
                        : sum->absent_variants >> (variant - 1) & 1;
}

/* An incoming link may mention only originals already present in the common
 * world. The same numeric IDs can otherwise refer to separate branch-local
 * allocations. Preserve the whole set and never infer a writable loan. */
static NLDomainId live_link_origin(const NLSemanticContext *c, NLTypeId target,
                                   NLReferenceFacts ref, NLBackingRange *range)
{
    if (!ref.place || ref.place > c->place_count ||
        ref.provenance != NL_PROVENANCE_VALID || !ref.readable || ref.scope ||
        ref.occurrence_dependency)
        return 0;
    const NLSemanticPlaceView p = c->places[ref.place - 1];
    const NLDomainId domain = p.governing_domain;
    *range = p.placement;
    if (!p.live || !p.independent_root || p.implicit_local || p.unreached ||
        p.parent_aggregate || p.parent_sum || p.type != target ||
        p.incarnation != ref.incarnation || !domain ||
        domain > c->domain_count || !c->domains[domain - 1].live ||
        !range->region || range->region > c->region_count || !range->length ||
        range->length != c->types[target - 1].view.size)
        return 0;
    const NLSemanticBackingView backing = c->regions[range->region - 1].view;
    return backing.live && backing.ordinary_read &&
                   range->start <= backing.size &&
                   range->length <= backing.size - range->start
               ? domain
               : 0;
}

/* An original that ended before the paths split has ended on each of them. */
static bool ended_link_origin(const NLSemanticContext *c, NLTypeId target,
                              NLReferenceFacts ref)
{
    if (!ref.place || ref.place > c->place_count ||
        ref.provenance != NL_PROVENANCE_VALID || !ref.readable || ref.scope ||
        ref.occurrence_dependency)
        return false;
    const NLSemanticPlaceView p = c->places[ref.place - 1];
    return !p.live && p.independent_root && !p.implicit_local && !p.unreached &&
           !p.parent_aggregate && !p.parent_sum && p.type == target &&
           p.incarnation == ref.incarnation;
}

/* The candidates can belong to different Domains. Each use checks its own
 * against all of them. */
static bool join_read_links(Check *check, NLSemanticValueView *joined,
                            const CopyIncoming *incoming, size_t count,
                            NLSourceSpan span)
{
    const NLSemanticContext *c = check->context;
    const NLTypeId target = c->types[joined->type - 1].view.target;
    if (!nl_allocated_copy_type(c, target))
        return true;
    NLSemanticValueView result = {.type = joined->type};
    for (size_t edge = 0; edge < count; ++edge) {
        const CopyIncoming in = incoming[edge];
        const NLSemanticValueView value = in.world->values[in.value - 1];
        if (value.type != joined->type ||
            !nl_link_pointer_package(in.world, value.type, value))
            return true;
        for (size_t i = 0; i < nl_sem_ref_count(value); ++i) {
            const NLReferenceFacts ref = nl_sem_ref_fact(value, i);
            NLBackingRange original, arrived;
            const NLDomainId common =
                live_link_origin(c, target, ref, &original);
            const bool ended = ended_link_origin(c, target, ref) &&
                               ended_link_origin(in.world, target, ref);
            if (!ended &&
                (!common ||
                 common != live_link_origin(in.world, target, ref, &arrived) ||
                 original.region != arrived.region ||
                 original.start != arrived.start ||
                 original.length != arrived.length))
                return true;
            if (!ref_alternative(check, &result, ref, span))
                return false;
        }
    }
    /* An exact pointer can have different written access in the incoming
     * worlds. Keep only access common to the facts for that same origin. */
    size_t distinct = 0;
    NLReferenceFacts *const originals =
        nl_list_draft_references(check->context, result.reference_count);
    if (!originals)
        return host(check, NL_CHECK_OUT_OF_MEMORY, span);
    for (size_t i = 0; i < result.reference_count; ++i) {
        const NLReferenceFacts ref = result.references[i];
        if (distinct && originals[distinct - 1].place == ref.place)
            originals[distinct - 1].writable &= ref.writable;
        else
            originals[distinct++] = ref;
    }
    result.references = originals;
    result.reference_count = distinct;
    if (distinct == 1) {
        result.reference = result.references[0];
        result.reference_count = 0;
    }
    *joined = result;
    return true;
}

/* The edges that can supply this payload. False when one of them proves
 * nothing of it. */
static bool incoming_payload(const CopyIncoming *incoming, size_t count,
                             size_t variant, CopyIncoming *members,
                             size_t *supplied)
{
    *supplied = 0;
    for (size_t edge = 0; edge < count; ++edge) {
        const CopyIncoming in = incoming[edge];
        const NLSemanticValueView *sum = &in.world->values[in.value - 1];
        if (absent_variant(sum, variant))
            continue;
        const NLValueId member = sum->variant
                                     ? sum->sum_payload
                                     : nl_sem_payload_bounds(sum, variant);
        if (!member)
            return false;
        members[(*supplied)++] = (CopyIncoming){in.world, member};
    }
    return *supplied != 0;
}

static NLReferenceFacts join_link_target(const NLSemanticContext *,
                                         const CopyIncoming *, size_t);

/* Import the link origins of a choice. The state that a loop carries keeps
 * its own rule. */
static NLValueId join_link_result(Check *check, const CopyIncoming *incoming,
                                  size_t count, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLSemanticValueView first =
        incoming[0].world->values[incoming[0].value - 1];
    NLSemanticValueView value = {.type = first.type, .variant = first.variant};
    for (size_t i = 0; i < count; ++i) {
        const CopyIncoming in = incoming[i];
        if (in.world->values[in.value - 1].variant != value.variant)
            value.variant = 0;
    }
    const NLTypeEntry *link = &c->types[value.type - 1];
    CopyIncoming members[COPY_JOIN_EDGES];
    NLValueId bounds[NL_SEMANTIC_MAX_VARIANTS] = {0};
    for (size_t v = 1; v <= link->view.variant_count; ++v) {
        size_t i = 0;
        while (i < count &&
               absent_variant(&incoming[i].world->values[incoming[i].value - 1],
                              v))
            ++i;
        if (!value.variant && i == count)
            value.absent_variants |= UINT32_C(1) << (v - 1);
        const NLTypeId type = link->variant_types[v - 1];
        if (!type || (value.variant && value.variant != v))
            continue;
        size_t supplied;
        NLSemanticValueView proof = {.type = type};
        if (incoming_payload(incoming, count, v, members, &supplied)) {
            proof.reference = join_link_target(c, members, supplied);
            if (!proof.reference.place &&
                !join_read_links(check, &proof, members, supplied, span))
                return 0;
        }
        if (!value.variant && !proof.reference.place && !proof.reference_count)
            continue;
        const NLValueId payload = new_value(check, proof, span);
        if (!payload)
            return 0;
        if (value.variant)
            value.sum_payload = payload;
        else {
            nl_sem_end_value(c, payload);
            bounds[v - 1] = payload;
        }
    }
    if (!host(check, nl_sem_set_payload_bounds(c, &value, bounds), span))
        return 0;
    const NLValueId id = new_value(check, value, span);
    if (id && value.sum_payload) {
        c->values[value.sum_payload - 1].carrier = NL_CARRIER_SUM;
        c->values[value.sum_payload - 1].sum_owner = id;
    }
    return id;
}

static bool has_integer_bounds(const NLSemanticContext *c, NLValueId id)
{
    const NLSemanticValueView *value = &c->values[id - 1];
    bool found =
        value->scalar_bounds.present ||
        (value->sum_payload && has_integer_bounds(c, value->sum_payload));
    for (size_t i = 0; !found && i < NL_SEMANTIC_MAX_VARIANTS; ++i)
        found = nl_sem_payload_bounds(value, i + 1) &&
                has_integer_bounds(c, value->payload_bounds[i]);
    for (size_t i = 0; !found && i < value->field_count; ++i)
        found = has_integer_bounds(c, value->fields[i]);
    return found;
}

/* A joined package keeps the bounds that every incoming one proves, member by
 * member. Neither the number of edges nor the shape of the package matters. */
static bool join_bounds(Check *check, NLValueId joined,
                        const CopyIncoming *incoming, size_t count,
                        NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLSemanticValueView value = c->values[joined - 1];
    CopyIncoming members[COPY_JOIN_EDGES];
    size_t supplied;
    const NLIntegerType *integer = checked_integer(c, value.type);
    if (integer) {
        NLSemanticValueView hull =
            incoming[0].world->values[incoming[0].value - 1];
        for (size_t edge = 1; edge < count; ++edge) {
            const CopyIncoming in = incoming[edge];
            hull.scalar_bounds = nl_integer_join_bounds(
                integer, hull, in.world->values[in.value - 1]);
        }
        c->values[joined - 1].scalar_bounds = hull.scalar_bounds;
        return true;
    }
    for (size_t i = 0; i < value.field_count; ++i) {
        for (size_t edge = 0; edge < count; ++edge) {
            const CopyIncoming in = incoming[edge];
            members[edge] = (CopyIncoming){
                in.world, in.world->values[in.value - 1].fields[i]};
        }
        if (!join_bounds(check, value.fields[i], members, count, span))
            return false;
    }
    if (!nl_ordinary_copy_sum_type(c, value.type))
        return true;
    if (value.variant)
        return !value.sum_payload ||
               !incoming_payload(incoming, count, value.variant, members,
                                 &supplied) ||
               join_bounds(check, value.sum_payload, members, supplied, span);
    const size_t variants = c->types[value.type - 1].view.variant_count;
    uint32_t absent = 0;
    NLValueId bounds[NL_SEMANTIC_MAX_VARIANTS] = {0};
    for (size_t v = 1; v <= variants; ++v) {
        size_t edge = 0;
        while (edge < count &&
               absent_variant(
                   &incoming[edge].world->values[incoming[edge].value - 1], v))
            ++edge;
        absent |= (uint32_t)(edge == count) << (v - 1);
        const NLTypeId type = c->types[value.type - 1].variant_types[v - 1];
        const bool known =
            type && incoming_payload(incoming, count, v, members, &supplied);
        if (!known)
            continue;
        bool proved = true;
        for (size_t i = 0; proved && i < supplied; ++i)
            proved = has_integer_bounds(members[i].world, members[i].value);
        if (!proved)
            continue;
        const NLValueId payload = unknown_product_member(check, type, span, 0);
        if (!payload || !join_bounds(check, payload, members, supplied, span))
            return false;
        nl_sem_end_value(c, payload);
        bounds[v - 1] = payload;
    }
    if (!host(check,
              nl_sem_set_payload_bounds(c, &c->values[joined - 1], bounds),
              span))
        return false;
    c->values[joined - 1].absent_variants = absent;
    return true;
}

/* Add one edge to a join whose edges are visited one by one. */
static bool fold_bounds(Check *check, NLValueId joined, bool *found,
                        const NLSemanticContext *world, NLValueId value,
                        NLSourceSpan span)
{
    const CopyIncoming incoming[] = {{check->context, joined}, {world, value}};
    const bool first = !*found;
    *found = true;
    return join_bounds(check, joined, incoming + first, first ? 1 : 2, span);
}

/* Join the edges of a kind that leave a body with its normal completion, if
 * it has one. This is for the result, or for an outer place that some edge
 * changed. */
static bool join_exit_bounds(Check *check, NLValueId joined, NLValueId normal,
                             const NLControlExits *exits,
                             NLControlExitKind kind, NLPlaceId place,
                             NLSourceSpan span)
{
    bool found = false;
    if (normal &&
        !fold_bounds(check, joined, &found, check->context, normal, span))
        return false;
    for (size_t i = 0; i < nl_control_exits_count(exits); ++i) {
        const NLControlExitView *edge = nl_control_exit_view(exits, i);
        const NLSemanticContext *world =
            nl_control_state_context((NLControlState *)edge->state);
        if (edge->kind == kind &&
            !fold_bounds(check, joined, &found, world,
                         place ? world->places[place - 1].current_value
                               : edge->values[0].value,
                         span))
            return false;
    }
    return true;
}

/* The payload of an arm whose variant this world does not know. */
static NLValueId alternative_payload(Check *check, NLValueId sum,
                                     size_t variant, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLTypeId type =
        c->types[c->values[sum - 1].type - 1].variant_types[variant - 1];
    const NLValueId bounds =
        c->values[sum - 1].variant
            ? 0
            : nl_sem_payload_bounds(&c->values[sum - 1], variant);
    if (c->types[type - 1].view.kind == NL_TYPE_SPAN) {
        NLSemanticValueView part =
            c->values[nl_sem_payload_bounds(&c->values[sum - 1], variant) - 1];
        part.carrier = NL_CARRIER_LOOSE;
        return new_value(check, part, span);
    }
    if (bounds && nl_link_pointer_type(c, type)) {
        const NLSemanticValueView proof = c->values[bounds - 1];
        if (proof.carrier != NL_CARRIER_ENDED ||
            !nl_link_pointer_package(c, type, proof))
            return 0;
        NLSemanticValueView payload = proof;
        payload.carrier = NL_CARRIER_LOOSE;
        return new_value(check, payload, span);
    }
    const NLValueId payload = unknown_product_member(check, type, span, 0);
    if (!payload)
        return 0;
    if (bounds && nl_heap_array_type(c, type))
        c->values[payload - 1].length_value =
            c->values[bounds - 1].length_value;
    const CopyIncoming incoming = {c, bounds};
    return !bounds || join_bounds(check, payload, &incoming, 1, span) ? payload
                                                                      : 0;
}

/* Links agree when every edge names the same original of the common world.
 * An allocation of one edge is no such original, although another edge can
 * have used the same IDs for its own. */
static NLReferenceFacts join_link_target(const NLSemanticContext *c,
                                         const CopyIncoming *incoming,
                                         size_t count)
{
    const NLReferenceFacts first =
        incoming[0].world->values[incoming[0].value - 1].reference;
    for (size_t edge = 1; edge < count; ++edge)
        if (ref_order(first, incoming[edge]
                                 .world->values[incoming[edge].value - 1]
                                 .reference) != 0)
            return (NLReferenceFacts){0};
    if (!first.place || first.place > c->place_count)
        return (NLReferenceFacts){0};
    const NLSemanticPlaceView root = c->places[first.place - 1];
    return root.independent_root && root.governing_domain &&
                   root.incarnation == first.incarnation
               ? first
               : (NLReferenceFacts){0};
}

/* A link to an original of one arm alone is as good as unknown here. */
static size_t common_targets(const NLSemanticContext *c,
                             const NLSemanticValueView *link)
{
    const size_t count = nl_sem_ref_count(*link);
    for (size_t i = 0; i < count; ++i) {
        const NLReferenceFacts ref = nl_sem_ref_fact(*link, i);
        if (!ref.place || ref.place > c->place_count)
            return 0;
    }
    return count;
}

/* Would one joined value mix the links of these two packages? */
static bool different_links(const NLSemanticContext *c, CopyIncoming a,
                            CopyIncoming b)
{
    if (!a.value != !b.value)
        return true;
    if (!a.value)
        return false;
    const NLSemanticValueView *x = &a.world->values[a.value - 1],
                              *y = &b.world->values[b.value - 1];
    if (x->type != y->type || x->type > c->type_count)
        return x->type != y->type;
    if (c->types[x->type - 1].view.kind == NL_TYPE_PTR) {
        const size_t count = common_targets(c, x);
        if (count != common_targets(c, y))
            return true;
        for (size_t i = 0; i < count; ++i)
            if (ref_order(nl_sem_ref_fact(*x, i), nl_sem_ref_fact(*y, i)) != 0)
                return true;
        return false;
    }
    if (nl_link_type(c, x->type)) {
        for (size_t v = 1; v <= c->types[x->type - 1].view.variant_count; ++v) {
            const CopyIncoming edge[] = {a, b};
            CopyIncoming payload[2] = {{0}};
            for (size_t i = 0; i < 2; ++i) {
                const NLSemanticValueView *sum = i ? y : x;
                payload[i] = (CopyIncoming){
                    edge[i].world, absent_variant(sum, v) ? 0
                                   : sum->variant
                                       ? sum->sum_payload
                                       : nl_sem_payload_bounds(sum, v)};
            }
            if (absent_variant(x, v) != absent_variant(y, v) ||
                different_links(c, payload[0], payload[1]))
                return true;
        }
        return false;
    }
    for (size_t i = 0; i < x->field_count; ++i)
        if (different_links(c, (CopyIncoming){a.world, x->fields[i]},
                            (CopyIncoming){b.world, y->fields[i]}))
            return true;
    return false;
}

/* Do two edges leave the outer objects with different links or lifetimes? */
static bool different_objects(const NLSemanticContext *c,
                              const NLSemanticContext *a,
                              const NLSemanticContext *b, size_t places)
{
    for (size_t i = 0; i < places; ++i) {
        const NLSemanticPlaceView *x = &a->places[i], *y = &b->places[i];
        /* A payload place comes and goes with the variant of its sum. */
        if (x->live != y->live && (x->independent_root || y->independent_root))
            return true;
        const NLTypeId type = c->places[i].type;
        if (x->live && y->live &&
            (c->types[type - 1].view.kind == NL_TYPE_PTR ||
             nl_link_type(c, type)) &&
            different_links(c, (CopyIncoming){a, x->current_value},
                            (CopyIncoming){b, y->current_value}))
            return true;
    }
    /* An edge that left early never made the Domains that follow it. */
    for (size_t i = 0; i < a->domain_count || i < b->domain_count; ++i)
        if ((i < a->domain_count && a->domains[i].live) !=
            (i < b->domain_count && b->domains[i].live))
            return true;
    return false;
}

/* Each package was verified in its own world. Import the facts that all
 * incoming edges agree on, without carrying branch-local IDs across them. */
static NLValueId join_copy_packages(Check *check, const CopyIncoming *incoming,
                                    size_t count, NLSourceSpan span)
{
    const NLSemanticValueView *first =
        &incoming[0].world->values[incoming[0].value - 1];
    NLSemanticValueView value = {.type = first->type,
                                 .field_count = first->field_count};
    CopyIncoming members[COPY_JOIN_EDGES];
    /* A stored link keeps each original that an edge can have left there. */
    if (!check->loop && nl_link_type(check->context, value.type))
        return join_link_result(check, incoming, count, span);
    /* A common tag carries the join of its real payloads. Different tags
     * retain only the ordinary unknown sum, never one arm's private ID. */
    if (nl_ordinary_copy_sum_type(check->context, value.type)) {
        value.variant = first->variant;
        for (size_t edge = 0; edge < count; ++edge) {
            const CopyIncoming in = incoming[edge];
            const NLSemanticValueView *package =
                &in.world->values[in.value - 1];
            if (package->variant != value.variant) {
                value.variant = 0;
                break;
            }
            members[edge] = (CopyIncoming){in.world, package->sum_payload};
        }
        if (value.variant && first->sum_payload) {
            value.sum_payload = join_copy_packages(check, members, count, span);
            if (!value.sum_payload)
                return 0;
        }
        NLValueId result = new_value(check, value, span);
        if (result && value.sum_payload) {
            NLSemanticValueView *payload =
                &check->context->values[value.sum_payload - 1];
            payload->carrier = NL_CARRIER_SUM;
            payload->sum_owner = result;
        }
        if (result && !value.variant &&
            !join_bounds(check, result, incoming, count, span))
            return 0;
        return result;
    }
    if (check->context->types[value.type - 1].view.kind == NL_TYPE_PTR) {
        value.reference = join_link_target(check->context, incoming, count);
        return !value.reference.place &&
                       !join_read_links(check, &value, incoming, count, span)
                   ? 0
                   : new_value(check, value, span);
    }
    value.scalar_known = first->scalar_known;
    for (size_t edge = 1; edge < count && value.scalar_known; ++edge) {
        const CopyIncoming in = incoming[edge];
        const NLSemanticValueView *package = &in.world->values[in.value - 1];
        value.scalar_known = package->scalar_known &&
                             package->scalar_value == first->scalar_value;
    }
    if (value.scalar_known)
        value.scalar_value = first->scalar_value;
    /* A Return fold can read the destination world. Resolve each member
     * by ID because a recursive join can resize that world's value table. */
    NLValueId *const fields = draft_ids(check, value.field_count, span);
    if (!fields)
        return 0;
    value.fields = fields;
    for (size_t i = 0; i < value.field_count; ++i) {
        for (size_t edge = 0; edge < count; ++edge) {
            const CopyIncoming in = incoming[edge];
            members[edge] = (CopyIncoming){
                in.world, in.world->values[in.value - 1].fields[i]};
        }
        fields[i] = join_copy_packages(check, members, count, span);
        if (!fields[i])
            return 0;
    }
    const NLValueId result = receive_aggregate_members(check, value, span);
    return result && !value.field_count &&
                   !join_bounds(check, result, incoming, count, span)
               ? 0
               : result;
}

/* A read through one of several originals yields what each of them holds. */
static NLValueId join_read_candidates(Check *check,
                                      const NLSemanticValueView *ref,
                                      NLSourceSpan span)
{
    const NLSemanticContext *c = check->context;
    CopyIncoming held[COPY_JOIN_EDGES];
    if (ref->reference_count > COPY_JOIN_EDGES) {
        (void)host(check, NL_CHECK_RESOURCE_LIMIT, span);
        return 0;
    }
    for (size_t i = 0; i < ref->reference_count; ++i)
        held[i] = (CopyIncoming){
            c, c->places[ref->references[i].place - 1].current_value};
    return join_copy_packages(check, held, ref->reference_count, span);
}

static NLValueId join_copy_members(Check *check,
                                   const NLSemanticContext *const post[2],
                                   NLValueId left, NLValueId right,
                                   NLSourceSpan span)
{
    const CopyIncoming incoming[] = {{post[0], left}, {post[1], right}};
    return join_copy_packages(check, incoming, 2, span);
}

static bool same_current_place(NLSemanticPlaceView before,
                               NLSemanticPlaceView after)
{
    return same_place_frame(before, after) &&
           before.current_fact == after.current_fact &&
           before.current_value == after.current_value &&
           before.payload_occurrence == after.payload_occurrence;
}

enum IfPrefixValue {
    IF_STABLE,
    IF_DISPLACED,
    IF_REPARENTED
};

/* A changed direct child keeps its place and every descendant place. What
 * changed under it has a fresh package and fact in this very arm. A field that
 * did not change only moved into the new package around it. */
static bool changed_copy_tree(const NLSemanticContext *entry,
                              const NLSemanticContext *edge, NLPlaceId place,
                              enum IfPrefixValue *values)
{
    const NLSemanticPlaceView before = entry->places[place - 1],
                              after = edge->places[place - 1];
    /* A new fact is a change even where it puts the same value back. */
    if (!same_place_frame(before, after) ||
        after.current_fact <= entry->last_value_fact)
        return false;
    values[before.current_value - 1] = IF_DISPLACED;
    for (size_t i = 0; i < before.fixed_field_count; ++i) {
        const NLPlaceId child = before.fixed_fields[i];
        if (same_current_place(entry->places[child - 1],
                               edge->places[child - 1]))
            values[entry->places[child - 1].current_value - 1] = IF_REPARENTED;
        else if (!changed_copy_tree(entry, edge, child, values))
            return false;
    }
    return true;
}

static bool changed_copy_root(const Check *check, const NLSemanticContext *edge,
                              NLPlaceId place, bool *updates,
                              enum IfPrefixValue *values)
{
    const NLSemanticContext *entry = check->context;
    const NLSemanticPlaceView before = entry->places[place - 1],
                              after = edge->places[place - 1];
    const bool product = before.fixed_field_count != 0;
    /* A scalar formal has a root in the definition world. Invocation may
     * instead supply a lexical root or a child of its actual product. */
    bool eligible =
        product
            ? before.implicit_local ||
                  (check->definition && place <= check->function_place_floor &&
                   nl_ordinary_copy_product_type(entry, before.type))
            : lexical_scalar_root(entry, before) ||
                  symbolic_scalar_writer(check, place);
    const bool *replayed = check->replayed_changes;
    if (replayed) {
        eligible = replayed[place - 1];
        for (size_t i = 0; i < before.fixed_field_count; ++i)
            eligible |= replayed[before.fixed_fields[i] - 1];
    }
    /* A typed object in a live grant is a root of its own as well. */
    const bool granted = before.independent_root && before.governing_domain &&
                         before.placement.region && !before.parent_sum &&
                         nl_allocated_copy_type(entry, before.type);
    if (!before.live ||
        !(granted || symbolic_domain_root(check, before) ||
          (eligible && unplaced_independent_root(before))) ||
        !same_place_frame(before, after) ||
        after.current_fact <= entry->last_value_fact ||
        !nl_ordinary_copy_package(entry, before.type, before.current_value,
                                  place, 0) ||
        !nl_ordinary_copy_package(edge, after.type, after.current_value, place,
                                  0))
        return false;
    values[before.current_value - 1] = IF_DISPLACED;
    if (!product) {
        updates[place - 1] = true;
        return true;
    }
    bool changed = false;
    for (size_t i = 0; i < before.fixed_field_count; ++i) {
        const NLPlaceId child = before.fixed_fields[i];
        if (same_current_place(entry->places[child - 1],
                               edge->places[child - 1])) {
            values[entry->places[child - 1].current_value - 1] = IF_REPARENTED;
            continue;
        }
        if (!changed_copy_tree(entry, edge, child, values))
            return false;
        updates[child - 1] = changed = true;
    }
    return changed;
}

static bool changed_copy_sum(const Check *check, const NLSemanticContext *edge,
                             NLPlaceId place)
{
    const NLSemanticContext *entry = check->context;
    const NLSemanticPlaceView before = entry->places[place - 1],
                              after = edge->places[place - 1];
    return (check->replayed_changes
                ? check->replayed_changes[place - 1]
                : before.implicit_local ||
                      (check->definition &&
                       place <= check->function_place_floor)) &&
           unplaced_independent_root(before) &&
           same_place_frame(before, after) &&
           after.current_fact > entry->last_value_fact &&
           nl_ordinary_sum_package(entry, before.type, before.current_value) &&
           nl_ordinary_sum_package(edge, after.type, after.current_value);
}

/* A payload place of this edge can be newer than the entry world. Find the
 * place that was already there and holds it. */
static bool held_place(const NLSemanticContext *entry,
                       const NLSemanticContext *edge, const bool *holds,
                       NLPlaceId place)
{
    while (place > entry->place_count) {
        /* An exit does not carry the places of the scope that it ended. */
        if (place > edge->place_count)
            return false;
        const NLSemanticPlaceView p = edge->places[place - 1];
        place = p.parent_sum ? p.parent_sum : p.parent_aggregate;
    }
    return place && holds[place - 1];
}

/* An abstract dereference that first occurred in one definition arm has no
 * entry-world identity. Its Copy contents and occurrences stay in that arm,
 * just like a payload occurrence which exists only on one edge. */
static bool fresh_symbolic_domain_place(const Check *check,
                                        const NLSemanticContext *edge,
                                        NLPlaceId place)
{
    const size_t prefix = check->context->place_count;
    if (!check->symbolic_domains)
        return false;
    while (place > prefix) {
        const NLSemanticPlaceView p = edge->places[place - 1];
        if (symbolic_domain_root(check, p))
            return true;
        place = p.parent_sum ? p.parent_sum : p.parent_aggregate;
    }
    return false;
}

/* Compare a completed ordinary arm to its entry, allowing only independent
 * lexical Copy roots to have changed. Fixed validation relates all installed
 * packages to the actual places in this arm, including untouched siblings.
 * No equal IDs allocated after a fork are treated as shared evidence. */
/* A place from before the edge holds this package now, or its whole, or the
 * edge gives it away as its result. */
static bool edge_keeps(const NLSemanticContext *edge, size_t places,
                       NLValueId result, NLValueId id)
{
    for (size_t depth = 0; depth < NL_SEMANTIC_MAX_DEPTH; ++depth) {
        const NLSemanticValueView *const v = &edge->values[id - 1];
        if (v->owner_place)
            return v->owner_place <= places &&
                   edge->places[v->owner_place - 1].current_value == id;
        const NLValueId whole =
            v->aggregate_owner ? v->aggregate_owner : v->sum_owner;
        if (!whole)
            return id == result && v->carrier == NL_CARRIER_LOOSE;
        id = whole;
    }
    return false;
}

static bool ordinary_copy_arm_post(const Check *check,
                                   const NLSemanticContext *edge,
                                   NLValueId input, NLValueId result,
                                   bool *updates)
{
    const NLSemanticContext *entry = check->context;
    if (edge->domain_count < entry->domain_count ||
        edge->region_count < entry->region_count ||
        edge->occurrence_count < entry->occurrence_count ||
        edge->place_count < entry->place_count ||
        edge->scope_count < entry->scope_count ||
        edge->value_count < entry->value_count ||
        edge->binding_count < entry->binding_count ||
        !nl_copy_same_arm_types(edge, entry) ||
        nl_sem_validate(edge) != NL_CHECK_OK)
        return false;
    for (size_t i = 0; i < edge->domain_count; ++i)
        if (i < entry->domain_count
                ? entry->domains[i].live != edge->domains[i].live ||
                      entry->domains[i].value != edge->domains[i].value
                : edge->domains[i].live)
            return false;
    for (size_t i = 0; i < edge->region_count; ++i)
        if (i < entry->region_count
                ? !nl_raw_same_backing(&entry->regions[i], &edge->regions[i])
                : edge->regions[i].view.live)
            return false;
    enum IfPrefixValue values[NL_SEMANTIC_MAX_ENTRIES] = {IF_STABLE};
    bool consumed[NL_SEMANTIC_MAX_ENTRIES] = {false};
    if (input && !matched_package(entry, input, 0, 0, consumed, 0))
        return false;
    /* A changed sum can hold another payload place in each world. It is one
     * unit of change, joined at its own place with everything it holds. */
    bool held[NL_SEMANTIC_MAX_ENTRIES] = {false};
    for (size_t i = 0; i < entry->place_count; ++i) {
        const NLSemanticPlaceView before = entry->places[i];
        if (!before.live || before.parent_sum || before.parent_aggregate ||
            !nl_ordinary_copy_sum_type(entry, before.type) ||
            same_current_place(before, edge->places[i]))
            continue;
        if (!changed_copy_sum(check, edge, i + 1) ||
            !matched_package(entry, before.current_value, 0, 0, consumed, 0))
            return false;
        updates[i] = true;
        for (size_t j = 0; j < entry->place_count; ++j)
            held[j] |= nl_fixed_contains(entry, i + 1, j + 1);
    }
    /* A link member is joined at its own place inside its product. Only what
     * it holds can differ in number and identity between the worlds. */
    bool holds[NL_SEMANTIC_MAX_ENTRIES] = {false};
    for (size_t i = 0; i < entry->place_count; ++i) {
        const NLSemanticPlaceView before = entry->places[i];
        holds[i] = held[i];
        if (held[i] || !before.live || !before.parent_aggregate ||
            !nl_link_type(entry, before.type) ||
            same_current_place(before, edge->places[i]))
            continue;
        const NLValueId payload =
            entry->values[before.current_value - 1].sum_payload;
        if (payload && !matched_package(entry, payload, before.current_value, 0,
                                        consumed, 0))
            return false;
        holds[i] = true;
        for (size_t j = 0; j < entry->place_count; ++j)
            held[j] |= j != i && nl_fixed_contains(entry, i + 1, j + 1);
    }
    bool ended[NL_SEMANTIC_MAX_ENTRIES] = {false};
    for (size_t i = 0; i < entry->place_count; ++i) {
        const NLSemanticPlaceView before = entry->places[i],
                                  after = edge->places[i];
        /* Nothing can still ask for the last value of an ended place. */
        ended[i] = !before.live && !after.live;
        if (held[i] || ended[i])
            continue;
        if (!before.parent_aggregate && !same_current_place(before, after) &&
            !changed_copy_root(check, edge, i + 1, updates, values))
            return false;
    }
    for (size_t i = 0; i < entry->place_count; ++i) {
        const NLSemanticPlaceView before = entry->places[i];
        if (held[i] || ended[i])
            continue;
        if (!same_current_place(before, edge->places[i]) &&
            (!before.current_value ||
             values[before.current_value - 1] != IF_DISPLACED))
            return false;
    }
    for (size_t i = entry->place_count; i < edge->place_count; ++i)
        if (edge->places[i].live && !held_place(entry, edge, holds, i + 1) &&
            !fresh_symbolic_domain_place(check, edge, i + 1))
            return false;
    for (size_t i = 0; i < edge->occurrence_count; ++i)
        if (!held_place(entry, edge, holds, edge->occurrences[i].root) &&
            !fresh_symbolic_domain_place(check, edge,
                                         edge->occurrences[i].root) &&
            edge->occurrences[i].live !=
                (i < entry->occurrence_count && entry->occurrences[i].live))
            return false;
    for (size_t i = 0; i < entry->scope_count; ++i)
        if (!same_scope(entry->scopes[i], edge->scopes[i]))
            return false;
    for (size_t i = entry->scope_count; i < edge->scope_count; ++i)
        if (edge->scopes[i].active)
            return false;
    for (size_t i = 0; i < entry->binding_count; ++i) {
        const NLBindingEntry a = entry->bindings[i], b = edge->bindings[i];
        if (a.view.place != b.view.place || a.view.type != b.view.type ||
            a.hidden != b.hidden || strcmp(a.name, b.name) ||
            a.view.availability != b.view.availability ||
            (a.view.value != b.view.value &&
             !(a.view.place && ended[a.view.place - 1]) &&
             !(a.view.place && held[a.view.place - 1] &&
               b.view.value == edge->places[a.view.place - 1].current_value) &&
             (!a.view.place || !a.view.value ||
              values[a.view.value - 1] != IF_DISPLACED ||
              b.view.value != edge->places[a.view.place - 1].current_value)))
            return false;
    }
    for (size_t i = entry->binding_count; i < edge->binding_count; ++i)
        if (!edge->bindings[i].hidden)
            return false;
    for (size_t i = 0; i < entry->value_count; ++i) {
        if (consumed[i] ||
            (entry->values[i].carrier == NL_CARRIER_ENDED &&
             entry->types[entry->values[i].type - 1].view.is_discardable))
            continue;
        /* The entry has ended an original that every edge takes. This edge
         * takes it into its result. */
        if (entry->values[i].carrier == NL_CARRIER_ENDED &&
            edge->types[edge->values[i].type - 1].view.owns_heap &&
            edge_keeps(edge, 0, result, i + 1))
            continue;
        NLSemanticValueView expected = entry->values[i],
                            actual = edge->values[i];
        if (values[i] != IF_STABLE)
            expected.aggregate_owner = actual.aggregate_owner;
        if (values[i] == IF_DISPLACED) {
            expected.carrier = actual.carrier;
            expected.owner_place = actual.owner_place;
        }
        if (!nl_node_value_same(expected, actual))
            return false;
    }
    for (size_t i = entry->value_count; i < edge->value_count; ++i)
        if (edge->values[i].carrier != NL_CARRIER_ENDED &&
            !edge->types[edge->values[i].type - 1].view.is_discardable &&
            !(edge->types[edge->values[i].type - 1].view.owns_heap &&
              edge_keeps(edge, entry->place_count, result, i + 1)))
            return false;
    return true;
}

bool nl_copy_edge_changes(const NLSemanticContext *entry,
                          const NLSemanticContext *edge, const bool *allowed,
                          bool *updates)
{
    const Check frame = {.context = (NLSemanticContext *)entry,
                         .replayed_changes = allowed};
    return ordinary_copy_arm_post(&frame, edge, 0, 0, updates);
}

static bool install_joined_scalar(Check *check, size_t index, NLValueId value,
                                  NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    if (!host(check, nl_sem_fresh_fact(c, &c->places[index].current_fact),
              span))
        return false;
    nl_sem_end_value(c, c->places[index].current_value);
    c->places[index].current_value = value;
    c->values[value - 1].carrier = NL_CARRIER_PLACE;
    c->values[value - 1].owner_place = index + 1;
    refresh_bindings(check, index + 1);
    return true;
}

/* While every edge keeps the occurrence of the entry, only its payload has
 * changed. The refs that depend on that occurrence then stay current. */
static bool join_copy_sum(Check *check, NLPlaceId place,
                          const CopyIncoming *incoming, size_t count,
                          NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLOccurrenceId kept = c->places[place - 1].payload_occurrence;
    size_t same = 0;
    while (kept && same < count &&
           incoming[same].world->places[place - 1].payload_occurrence == kept)
        ++same;
    if (!kept || same != count) {
        const NLValueId next = join_copy_packages(check, incoming, count, span);
        return next && set_match_sum(check, place, next, span);
    }
    const NLPlaceId payload = c->occurrences[kept - 1].payload_place;
    CopyIncoming members[COPY_JOIN_EDGES];
    for (size_t i = 0; i < count; ++i)
        members[i] = (CopyIncoming){
            incoming[i].world,
            incoming[i].world->places[payload - 1].current_value};
    if (nl_ordinary_copy_sum_type(c, c->places[payload - 1].type))
        return join_copy_sum(check, payload, members, count, span);
    const NLValueId next = join_copy_packages(check, members, count, span);
    if (!next ||
        !host(check, nl_sem_fresh_fact(c, &c->places[payload - 1].current_fact),
              span))
        return false;
    nl_sem_end_value(c, c->places[payload - 1].current_value);
    c->places[payload - 1].current_value = next;
    c->values[next - 1].carrier = NL_CARRIER_PLACE;
    c->values[next - 1].owner_place = payload;
    if (!host(check, nl_fixed_refresh_product(c, payload), span) ||
        !host(check, nl_sum_payload_changed(c, payload), span))
        return false;
    refresh_sum_bindings(check, payload);
    return true;
}

/* No operation exchanges the heap array that a place holds, so the arrays of
 * the joined package are those from before the choice. */
static void keep_heap_lengths(NLSemanticContext *c, NLValueId before,
                              NLValueId joined)
{
    if (!before || !joined ||
        !c->types[c->values[joined - 1].type - 1].view.owns_heap)
        return;
    const NLSemanticValueView *const old = &c->values[before - 1];
    NLSemanticValueView *const value = &c->values[joined - 1];
    if (nl_heap_array_type(c, value->type)) {
        value->length_value = old->length_value;
        return;
    }
    keep_heap_lengths(c, old->sum_payload, value->sum_payload);
    for (size_t i = 0; i < value->field_count; ++i)
        keep_heap_lengths(c, old->fields[i], value->fields[i]);
}

static bool join_copy_place(Check *check, NLPlaceId place,
                            const CopyIncoming *incoming, size_t count,
                            NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    if (!c->places[place - 1].parent_aggregate &&
        nl_ordinary_copy_sum_type(c, c->places[place - 1].type))
        return join_copy_sum(check, place, incoming, count, span);
    const NLPlaceId parent = c->places[place - 1].parent_aggregate;
    if (parent && !host(check, nl_fixed_change_dependencies(c, place, 0), span))
        return false;
    const NLValueId before = c->places[place - 1].current_value;
    NLValueId member = join_copy_packages(check, incoming, count, span);
    if (!member)
        return false;
    keep_heap_lengths(c, before, member);
    if (!parent)
        return install_joined_scalar(check, place - 1, member, span);
    if (!host(check, nl_fixed_change(c, place, member, true), span))
        return false;
    refresh_bindings(check, parent);
    return true;
}

static void if_precision(Check *check, NLSourceSpan span)
{
    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "P13-JOIN-PRECISION",
         "conditional package identity or correlated state is not "
         "representable");
}

/* Some edge has changed the bytes of a raw backing of this world. */
static bool raw_bytes_changed(const NLSemanticContext *c,
                              const NLSemanticContext *const *post,
                              size_t count)
{
    for (size_t i = 0; i < c->region_count; ++i)
        for (size_t edge = 0; c->regions[i].view.live && edge < count; ++edge)
            if (!nl_raw_same_bytes(&c->regions[i], &post[edge]->regions[i]))
                return true;
    return false;
}

/* Each edge has its own values after the shared ones. */
static bool join_copy_changes(Check *check,
                              const NLSemanticContext *const *post,
                              size_t count, size_t shared_values,
                              const NLSemanticContext *selected_array_edge,
                              const bool *updates, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLCheckStatus raw = nl_raw_join(c, post, count, shared_values);
    if (raw == NL_CHECK_ANALYSIS_PRECISION_LIMIT)
        if_precision(check, span);
    else
        (void)host(check, raw, span);
    if (raw != NL_CHECK_OK)
        return false;
    for (size_t i = 0; i < c->place_count; ++i) {
        if (!updates[i])
            continue;
        const bool selected = selected_array_edge && array_child_root(c, i + 1);
        if (selected &&
            same_current_place(c->places[i], selected_array_edge->places[i]))
            continue;
        CopyIncoming incoming[COPY_JOIN_EDGES];
        for (size_t edge = 0; edge < count; ++edge) {
            const NLSemanticContext *world =
                selected ? selected_array_edge : post[edge];
            incoming[edge] =
                (CopyIncoming){world, world->places[i].current_value};
        }
        if (!join_copy_place(check, i + 1, incoming, count, span))
            return false;
    }
    return true;
}

/* Every normal edge of an IF or a MATCH leaves the outer originals with one
 * answer to who still owes them. The number of edges is no input. */
static bool same_outer_availability(Check *check,
                                    const NLSemanticContext *const *post,
                                    size_t count, NLSourceSpan span)
{
    const NLSemanticContext *c = check->context;
    for (size_t j = 0; j < c->binding_count; ++j)
        for (size_t edge = 1;
             edge < count &&
             !c->types[c->bindings[j].view.type - 1].view.is_copy;
             ++edge)
            if (post[edge]->bindings[j].view.availability !=
                post[0]->bindings[j].view.availability) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, span,
                     "P6-AVAILABILITY-JOIN",
                     "outer non-Copy availability differs between normal arms");
                return false;
            }
    return true;
}

/* End in this world the outer originals that every normal edge has ended.
 * The frame check of each edge then compares the whole prefix, so an end
 * with any other effect cannot pass as this one. */
static bool end_common_originals(Check *check,
                                 const NLSemanticContext *const *post,
                                 size_t count, NLValueId identity,
                                 bool *changed, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    for (size_t j = 0; j < c->binding_count; ++j) {
        const NLSemanticBindingView before = c->bindings[j].view;
        if (c->types[before.type - 1].view.is_copy ||
            before.availability != NL_AVAILABLE ||
            post[0]->bindings[j].view.availability != NL_CONSUMED)
            continue;
        const NLCheckedNodeId consumed = binding_use(check, j + 1, span, span);
        if (!consumed)
            return false;
        const NLValueId original = view(check, consumed)->results[0].value;
        if (original != identity)
            nl_sem_end_value(c, original);
        *changed = true;
    }
    for (size_t i = 0; i < c->place_count; ++i) {
        size_t ended = 0;
        while (ended < count && !post[ended]->places[i].live)
            ++ended;
        if (!c->places[i].live || !c->places[i].independent_root ||
            (c->places[i].implicit_local && !c->places[i].governing_domain) ||
            ended != count)
            continue;
        const NLValueId original = c->places[i].current_value;
        for (size_t j = 0; j < c->occurrence_count; ++j)
            if (nl_fixed_contains(c, i + 1, c->occurrences[j].root))
                c->occurrences[j].live = false;
        for (size_t j = c->place_count; j-- > 0;)
            if (j != i && nl_fixed_contains(c, i + 1, j + 1))
                c->places[j] = post[0]->places[j];
        c->places[i] = post[0]->places[i];
        if (original)
            nl_sem_end_value(c, original);
        *changed = true;
    }
    for (size_t i = 0; i < c->domain_count; ++i) {
        size_t ended = 0;
        while (ended < count && !post[ended]->domains[i].live)
            ++ended;
        if (!c->domains[i].live || ended != count)
            continue;
        c->domains[i].live = false;
        *changed = true;
    }
    for (size_t i = 0; i < c->region_count; ++i) {
        size_t ended = 0;
        while (ended < count && !post[ended]->regions[i].view.live)
            ++ended;
        if (!c->regions[i].view.live || ended != count)
            continue;
        nl_raw_end_region(c, i + 1);
        *changed = true;
    }
    return true;
}

/* Joins of an IF, of a loop and of a function take results of these types
 * together with what each edge wrote in the places around it. */
static bool joined_return_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_copy_member_type(c, type) ||
           nl_ordinary_copy_sum_type(c, type);
}

/* Compare each normal edge with this world and collect the outer Copy places
 * that any of them changed. Returns the index of the first edge that does
 * not fit, or their count. */
static size_t normal_edge_frames(const Check *check,
                                 const NLSemanticContext *const *post,
                                 const NLCheckedResult *results, size_t count,
                                 NLValueId input, bool *updates,
                                 NLPlaceId *first)
{
    const NLSemanticContext *c = check->context;
    size_t edge = 0;
    while (edge < count && (closed_copy_arm_frame(c, post[edge], input, NULL) ||
                            (check->in_function_body &&
                             ordinary_copy_arm_post(
                                 check, post[edge], input,
                                 results ? results[edge].value : 0, updates))))
        ++edge;
    for (size_t i = c->place_count; i-- > 0;)
        if (updates[i])
            *first = i + 1;
    return edge;
}

static bool ordinary_copy_parent(const NLSemanticContext *c, NLPlaceId parent)
{
    /* The legacy H+T fields use a separate registration without an ordinary
     * Copy product layout. Keep their existing field proof requirements. */
    return parent &&
           (nl_ordinary_copy_member_type(c, c->places[parent - 1].type) ||
            nl_fixed_array_type(c, c->places[parent - 1].type));
}

/* A write into a Copy sum always changes the place of the sum too. */
static bool has_copy_field_update(const NLSemanticContext *entry,
                                  const NLSemanticContext *post,
                                  size_t place_count)
{
    if (!post || post->place_count < place_count)
        return false;
    for (size_t i = 0; i < place_count; ++i) {
        const NLSemanticPlaceView place = entry->places[i];
        if (place.live &&
            (nl_ordinary_copy_sum_type(entry, place.type) ||
             ordinary_copy_parent(entry, place.parent_aggregate)) &&
            !same_current_place(place, post->places[i]))
            return true;
    }
    return false;
}

static bool return_updates_caller_field(const Check *check,
                                        const NLControlExits *exits)
{
    for (size_t i = 0; i < nl_control_exits_count(exits); ++i) {
        const NLControlExitView *exit = nl_control_exit_view(exits, i);
        if (exit->kind == NL_EXIT_RETURN &&
            exit->target == check->function_target &&
            has_copy_field_update(
                check->context,
                nl_control_state_context((NLControlState *)exit->state),
                check->function_place_floor))
            return true;
    }
    return false;
}

static bool rebase_ref_result(Check *public_check, Check *branch,
                              const NLSemanticContext *guard, NLValueId output,
                              NLPlaceId root, NLScopeId child_scope,
                              NLReferenceFacts parent,
                              NLSemanticValueView *join, NLSourceSpan span)
{
    const NLSemanticContext *c = public_check->context, *b = branch->context;
    const NLSemanticValueView result = b->values[output - 1];
    if (result.type > c->type_count || !join_ref_type(c, result.type))
        return ref_join_precision(branch, span);
    /* This bounded result join has no memory-state phi. Guard refinement is
     * arm-owned; operation effects on public-prefix state must be absent. */
    for (size_t i = 0; i < c->place_count; ++i) {
        const NLSemanticPlaceView before = guard->places[i],
                                  after = b->places[i];
        if (!same_place_frame(before, after) ||
            before.current_fact != after.current_fact ||
            before.payload_occurrence != after.payload_occurrence ||
            before.current_value != after.current_value)
            return ref_join_precision(branch, span);
    }
    for (size_t i = 0; i < c->scope_count; ++i)
        if (!same_scope(c->scopes[i], b->scopes[i]))
            return ref_join_precision(branch, span);
    for (size_t i = 0; i < c->binding_count; ++i)
        if (guard->bindings[i].view.availability !=
            b->bindings[i].view.availability)
            return ref_join_precision(branch, span);
    if (!reference_live(branch, output, span))
        return false;
    for (size_t k = 0; k < nl_sem_ref_count(result); ++k) {
        const NLReferenceFacts f = nl_sem_ref_fact(result, k);
        bool imported = false;
        /* Existing facts require an actual public package origin, unchanged
         * public prefix scope/place incarnation and occurrence identity. IDs
         * that merely happen to have the same number cannot pass this proof. */
        for (size_t i = 0; i < c->value_count && !imported; ++i) {
            const NLSemanticValueView old = c->values[i];
            if (old.carrier == NL_CARRIER_ENDED || old.type != result.type)
                continue;
            for (size_t j = 0; j < nl_sem_ref_count(old); ++j) {
                if (ref_order(f, nl_sem_ref_fact(old, j)) != 0)
                    continue;
                if (f.place == 0 || f.place > c->place_count || f.scope == 0 ||
                    f.scope > c->scope_count || !scope_active(c, f.scope) ||
                    !same_place_frame(c->places[f.place - 1],
                                      b->places[f.place - 1]))
                    continue;
                if (f.occurrence_dependency != 0 &&
                    (f.occurrence_dependency > c->occurrence_count ||
                     !c->occurrences[f.occurrence_dependency - 1].live ||
                     c->places[f.place - 1].parent_sum == 0 ||
                     c->places[c->places[f.place - 1].parent_sum - 1]
                             .payload_occurrence != f.occurrence_dependency))
                    continue;
                if (!ref_alternative(branch, join, f, span))
                    return false;
                imported = true;
                break;
            }
        }
        if (imported)
            continue;
        /* Borrowed pattern derivation is proven structurally against its
         * guard, then rebuilt using PUBLIC root/occurrence/place/parent scope.
         * The arm's short lexical child scope never escapes. */
        if (root == 0 || child_scope == 0 || f.scope != child_scope)
            return ref_join_precision(branch, span);
        const NLOccurrenceId guarded =
            guard->places[root - 1].payload_occurrence;
        if (guarded == 0 || f.occurrence_dependency != guarded ||
            f.place != guard->occurrences[guarded - 1].payload_place ||
            f.incarnation != guard->places[f.place - 1].incarnation ||
            f.provenance != NL_PROVENANCE_VALID ||
            f.readable != parent.readable || f.writable != parent.writable ||
            !scope_active(c, parent.scope))
            return ref_join_precision(branch, span);
        const NLSemanticPlaceView public_root = c->places[root - 1];
        const size_t actual_variant =
            c->values[public_root.current_value - 1].variant;
        if (actual_variant != guard->occurrences[guarded - 1].variant) {
            /* Exact unchanged current variant proves this payload edge
             * unreachable. No hypothetical public occurrence is minted. */
            continue;
        }
        const NLOccurrenceId public_occurrence = public_root.payload_occurrence;
        if (public_occurrence == 0 ||
            !c->occurrences[public_occurrence - 1].live)
            return ref_join_precision(branch, span);
        const NLPlaceId public_child =
            c->occurrences[public_occurrence - 1].payload_place;
        NLReferenceFacts rebased = f;
        rebased.place = public_child;
        rebased.incarnation = c->places[public_child - 1].incarnation;
        rebased.scope = parent.scope;
        rebased.occurrence_dependency = public_occurrence;
        if (!ref_alternative(branch, join, rebased, span))
            return false;
    }
    return true;
}

/* Finite IF joins reuse P6 frame/Copy widening and P7 complete ref facts.
 * Every branch is an owned hypothetical context. Public state is constructed
 * only from stable prefix identities or a proved sole continuation. */
/* A Copy use gets a fresh package in each fork. Import only a complete ptr
 * value already issued in their common prefix, never an equal numeric value
 * ID from two hypothetical worlds. This is ordinary Copy of one existing
 * original, not a pointer may-set or a join of ownership/memory effects. */
static NLValueId same_prefix_ptr(const NLSemanticContext *before,
                                 const NLSemanticContext *const after[2],
                                 const NLCheckedResult results[2])
{
    NLSemanticValueView incoming[2];
    for (size_t a = 0; a < 2; ++a) {
        if (results[a].value == 0 || results[a].value > after[a]->value_count ||
            after[a]->place_count < before->place_count ||
            after[a]->scope_count < before->scope_count ||
            after[a]->binding_count < before->binding_count)
            return 0;
        incoming[a] = after[a]->values[results[a].value - 1];
        if (incoming[a].type != results[a].type ||
            incoming[a].carrier != NL_CARRIER_LOOSE ||
            incoming[a].dependencies != NL_DEPENDENCY_FREE ||
            incoming[a].reference_count != 0 ||
            incoming[a].reference.scope != 0 ||
            incoming[a].reference.occurrence_dependency != 0)
            return 0;
        for (size_t i = 0; i < before->place_count; ++i) {
            const NLSemanticPlaceView p = before->places[i],
                                      q = after[a]->places[i];
            if (!same_place_frame(p, q) || p.current_fact != q.current_fact ||
                p.current_value != q.current_value ||
                p.payload_occurrence != q.payload_occurrence)
                return 0;
        }
        for (size_t i = 0; i < before->scope_count; ++i)
            if (!same_scope(before->scopes[i], after[a]->scopes[i]))
                return 0;
        for (size_t i = 0; i < before->binding_count; ++i)
            if (before->bindings[i].view.availability !=
                after[a]->bindings[i].view.availability)
                return 0;
    }
    if (!nl_node_value_same(incoming[0], incoming[1]))
        return 0;
    const NLReferenceFacts f = incoming[0].reference;
    if (f.place == 0 || f.place > before->place_count ||
        f.provenance != NL_PROVENANCE_VALID || !f.readable)
        return 0;
    const NLSemanticPlaceView root = before->places[f.place - 1];
    if (!root.live || !root.independent_root ||
        root.incarnation != f.incarnation ||
        root.type != before->types[incoming[0].type - 1].view.target ||
        root.governing_domain == 0 ||
        root.governing_domain > before->domain_count ||
        !before->domains[root.governing_domain - 1].live)
        return 0;
    for (size_t i = 0; i < before->value_count; ++i) {
        NLSemanticValueView old = before->values[i];
        if (old.carrier == NL_CARRIER_ENDED)
            continue;
        /* Exactly the carrier normalization performed by nl_sem_new_value
         * for an ordinary Copy. Referent/access/dependencies stay intact. */
        old.carrier = NL_CARRIER_LOOSE;
        old.owner_place = old.aggregate_owner = old.sum_owner = 0;
        if (nl_node_value_same(old, incoming[0]))
            return i + 1;
    }
    return 0;
}

static bool widen_place(Check *check, size_t index, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLSemanticPlaceView old = c->places[index];
    NLValueId next =
        new_value(check, (NLSemanticValueView){.type = old.type}, span);
    if (!next)
        return false;
    return nl_ordinary_copy_sum_type(c, old.type)
               ? set_match_sum(check, index + 1, next, span)
               : install_joined_scalar(check, index, next, span);
}

/* A place that some edge changed keeps what each edge proves of it. */
static bool join_widened_place(Check *check, size_t index,
                               const NLSemanticContext *const *post,
                               size_t count, NLSourceSpan span)
{
    CopyIncoming incoming[COPY_JOIN_EDGES];
    for (size_t edge = 0; edge < count; ++edge)
        incoming[edge] =
            (CopyIncoming){post[edge], post[edge]->places[index].current_value};
    return widen_place(check, index, span) &&
           join_bounds(check, check->context->places[index].current_value,
                       incoming, count, span);
}

static NLSymbolId owner_carrier(const NLSemanticContext *c, NLValueId value)
{
    NLSemanticValueView package;
    if (!nl_semantic_value_view(c, value, &package) ||
        package.carrier != NL_CARRIER_PLACE)
        return 0;
    for (size_t i = 0; i < c->binding_count; ++i) {
        const NLSemanticBindingView b = c->bindings[i].view;
        if (b.place == package.owner_place && b.value == value &&
            b.availability == NL_AVAILABLE)
            return i + 1;
    }
    return 0;
}

static NLCheckStatus release_whole_raw(Check *goal, NLValueId value,
                                       NLSourceSpan span)
{
    NLSemanticContext *c = goal->context;
    NLSemanticValueView package;
    const NLSymbolId donor = owner_carrier(c, value);
    if (!donor || !nl_semantic_value_view(c, value, &package) ||
        package.field_count != 2 ||
        !c->types[package.type - 1].one_backing_target)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (!binding_use(goal, donor, span, span))
        return goal->status;
    c->values[value - 1].carrier = NL_CARRIER_ENDED;
    for (size_t i = 0; i < 2; ++i) {
        NLSemanticValueView *member = &c->values[package.fields[i] - 1];
        member->carrier = NL_CARRIER_LOOSE;
        member->aggregate_owner = 0;
    }
    const NLRawOperation release = {
        .kind = NL_RAW_DEALLOCATE, .source = goal->source, .span = span};
    NLCheckedNodeView event = {.kind = NL_CHECKED_DEALLOCATE};
    return nl_raw_apply(c, &release, package.fields, &event, &goal->diagnostic);
}

static bool owner_choice_frame(Check *check, const NLSemanticContext *before,
                               const NLSemanticContext *post,
                               NLValueId selected, bool returning,
                               NLSourceSpan span)
{
    const OwnerChoice *choice = check->owner_choice;
    const NLValueId peer = selected == choice->original[0]
                               ? choice->original[1]
                               : choice->original[0];
    NLSemanticContext *expected = NULL;
    if (!host(check, nl_sem_clone(before, &expected), span))
        return false;
    NLCheckedFragment scratch = {.source = check->source, .context = expected};
    Check goal = {
        .context = expected, .artifact = &scratch, .source = check->source};
    const NLSymbolId donor = owner_carrier(expected, selected);
    const NLCheckedNodeView unit = {.type = 1};
    NLCheckStatus status = donor && binding_use(&goal, donor, span, span)
                               ? release_whole_raw(&goal, peer, span)
                               : NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (status == NL_CHECK_OK && returning) {
        if (end_bindings(&goal, check->function_binding_floor, span))
            status = nl_sem_function_exit(expected, check->function_scope_floor,
                                          check->function_place_floor);
        else
            status = goal.status;
    }
    const bool valid = status == NL_CHECK_OK &&
                       post->region_count == expected->region_count &&
                       post->domain_count == expected->domain_count &&
                       nl_allocated_post_matches(expected, post, &unit);
    free(scratch.nodes);
    nl_semantic_destroy(expected);
    if (!valid) {
        if (status == NL_CHECK_OUT_OF_MEMORY ||
            status == NL_CHECK_RESOURCE_LIMIT ||
            goal.status == NL_CHECK_OUT_OF_MEMORY ||
            goal.status == NL_CHECK_RESOURCE_LIMIT)
            return host(check, goal.status ? goal.status : status, span);
        if_precision(check, span);
    }
    return valid;
}

static NLCheckedNodeId source_owner_choice(Check *check, NLCheckedNodeId id,
                                           const NLSyntaxNode *const arms[2],
                                           NLCheckedFragment *const edges[2],
                                           size_t normal, NLSourceSpan span)
{
    OwnerChoice *choice = check->owner_choice;
    NLSemanticContext *c = check->context;
    NLCheckedResult result[2];
    size_t normal_result_arm = choice->arm;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *edge =
            nl_checked_node_view(edges[i], edges[i]->root);
        result[i] = edge->terminates ? edge->returned : edge->results[0];
        if (normal == 1 && !edge->terminates)
            normal_result_arm = i;
        const NLControlExits *exits = edges[i]->exits;
        if (!result[i].type || result[i].type > c->type_count ||
            !c->types[result[i].type - 1].one_backing_target ||
            (result[i].value != choice->original[0] &&
             result[i].value != choice->original[1]) ||
            (edge->terminates ? (nl_control_exits_count(exits) != 1 ||
                                 !nl_control_exits_only_return(
                                     exits, check->function_target))
                              : (edge->result_count != 1 ||
                                 nl_control_exits_count(exits)))) {
            if_precision(check, span);
            return 0;
        }
    }
    if (normal == 2)
        for (size_t i = 0; i < c->binding_count; ++i)
            if (!c->types[c->bindings[i].view.type - 1].view.is_copy &&
                edges[0]->context->bindings[i].view.availability !=
                    edges[1]->context->bindings[i].view.availability) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, span,
                     "P6-AVAILABILITY-JOIN",
                     "outer non-Copy availability differs between normal arms");
                return 0;
            }
    for (size_t i = 0; i < 2; ++i)
        if (!owner_choice_frame(
                check, c, edges[i]->context, result[i].value,
                nl_checked_node_view(edges[i], edges[i]->root)->terminates,
                span))
            return 0;

    /* Recheck the actual lowering path against the same incoming frame.
     * The edge graphs retain both source outcomes and their actual arity. */
    NLSemanticContext *before = NULL;
    if (!host(check, nl_sem_clone(c, &before), span))
        return 0;
    choice->selected = result[choice->arm].value;
    const NLCheckedNodeId replay = expression(check, arms[choice->arm]);
    if (!replay) {
        nl_semantic_destroy(before);
        return 0;
    }
    const NLCheckedNodeView body = *view(check, replay);
    const NLCheckedResult actual =
        body.terminates ? body.returned : body.results[0];
    const bool valid =
        actual.value == choice->selected &&
        actual.type == result[choice->arm].type &&
        body.terminates ==
            nl_checked_node_view(edges[choice->arm], edges[choice->arm]->root)
                ->terminates &&
        owner_choice_frame(check, before, c, actual.value, body.terminates,
                           span);
    nl_semantic_destroy(before);
    if (!valid) {
        if (check->status == NL_CHECK_OK)
            if_precision(check, span);
        return 0;
    }
    NLCheckedNodeView *conditional = view(check, id);
    conditional->normal_arms = normal;
    conditional->terminates = normal == 0;
    if (normal) {
        /* In a mixed IF the result belongs to its sole normal edge, even
         * when this caller world takes the Return. The owned edge exposes
         * the corresponding post-world. With two normal edges this caller
         * world has the checked result of its selected edge. */
        conditional->type = result[normal_result_arm].type;
        conditional->result_count = 1;
        conditional->results[0] = result[normal_result_arm];
    }
    return host(check,
                nl_h_owner_select(check->artifact, id,
                                  (NLOwnerReplay){choice->arm, replay}),
                span)
               ? id
               : 0;
}

static size_t allocation_sites(const Check *check)
{
    return check->allocation_budget ? *check->allocation_budget
                                    : check->allocation_sites;
}

/* The arm's own check already counted its allocation sites. A replay visits
 * the same sites again, starting from the count that its arm started from. */
static NLCheckedNodeId replay_arm_body(Check *check, const NLSyntaxNode *syntax,
                                       size_t sites)
{
    size_t *const counted = check->allocation_budget;
    check->allocation_budget = &sites;
    const NLCheckedNodeId body = expression(check, syntax);
    check->allocation_budget = counted;
    return body;
}

/* Rechecking a branch can establish a value in the parent ID space. Its
 * exits are already owned by the checked arms and must enter the function's
 * exit set only once. */
static NLCheckedNodeId
replay_branch_state(Check *check, const NLSyntaxNode *syntax, size_t sites)
{
    NLCheckedFragment *owner = check->artifact;
    NLControlExits *exits = owner->exits;
    NLControlExits *loop_returns = owner->loop_returns;
    const NLCheckedFragment *outer_replay = check->replay_exit_owner;
    owner->exits = NULL;
    owner->loop_returns = NULL;
    check->replay_exit_owner = owner;
    const NLCheckedNodeId body = replay_arm_body(check, syntax, sites);
    nl_control_exits_destroy(owner->exits);
    nl_control_exits_destroy(owner->loop_returns);
    owner->exits = exits;
    owner->loop_returns = loop_returns;
    check->replay_exit_owner = outer_replay;
    return body;
}

static NLCheckStatus merge_arm_exits(Check *check, NLCheckedNodeId choice,
                                     const NLCheckedFragment *arm)
{
    NLCheckedFragment *owner = check->artifact;
    /* While replaying into this fragment, the temporary set feeds only
     * CHECK. Fresh child fragments still own their own checked exits. */
    if (owner == check->replay_exit_owner)
        return nl_control_exits_union(&owner->exits, arm->exits);
    return nl_h_custody_merge_arm_exits(owner, choice, arm);
}

static NLCheckedNodeId source_if(Check *check, const NLSyntaxView *syntax)
{
    const bool logical = syntax->kind == NL_SYNTAX_LOGICAL_IF;
    if (check->branch_budget == NULL)
        check->branch_budget = &check->branch_steps;
    if (*check->branch_budget >= NL_SEMANTIC_MAX_ENTRIES) {
        fail(check, NL_CHECK_RESOURCE_LIMIT, syntax->span,
             "P13-BRANCH-WORK-LIMIT",
             "finite branch checking/replay work budget exceeded");
        return 0;
    }
    ++*check->branch_budget;
    NLCheckedNodeId condition =
        expression(check, syntax->data.conditional.condition);
    if (condition == 0)
        return 0;
    const NLCheckedNodeView cond = *view(check, condition);
    if (check->terminated || cond.result_count != 1 ||
        cond.type != nl_semantic_core_type(check->context, NL_TYPE_BOOL)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR,
             nl_syntax_node_view(syntax->data.conditional.condition)->span,
             logical ? "LOGICAL-OPERAND-TYPE" : "P13-IF-CONDITION",
             logical ? "a logical item requires one exact core Bool result"
                     : "if condition requires one exact core bool result");
        return 0;
    }
    end_temporary(check, cond.results[0].value);
    NLCheckedNodeId id = add(
        check,
        (NLCheckedNodeView){.kind = NL_CHECKED_IF,
                            .span = syntax->span,
                            .name = syntax->data.conditional.logical_operator,
                            .initializer = condition,
                            .item_count = 2});
    if (id == 0)
        return 0;
    NLSemanticContext *c = check->context;
    Paths *const paths = open_paths(check);
    const bool impossible = paths && paths->impossible;
    PathChoices choices[2] = {{0}};
    IntegerGuardPath guarded_edges[2] = {
        {.world = c, .outer = check->integer_guard_path},
        {.world = c, .outer = check->integer_guard_path}};
    for (size_t i = 0; i < 2; ++i)
        (void)nl_integer_guard_at(check->artifact, c, id, i,
                                  &guarded_edges[i].guard);
    if (!host(check, nl_if_field_prepare(check->artifact, id, c), syntax->span))
        return 0;
    const NLSyntaxNode *arms[] = {syntax->data.conditional.then_block,
                                  syntax->data.conditional.else_block};
    NLCheckedFragment *evidence[2] = {NULL, NULL};
    NLCheckedNodeView outcomes[2] = {{0}, {0}};
    bool retained_array_skip[2] = {false, false};
    size_t normal = 0, sole = 0, sites[2];
    for (size_t i = 0; i < 2; ++i) {
        Check branch = *check;
        branch.owner_choice = NULL;
        branch.retained_array_skip = false;
        branch.guard_entry = c;
        if (guarded_edges[i].guard.owner)
            branch.integer_guard_path = &guarded_edges[i];
        branch.context = NULL;
        branch.artifact = NULL;
        if (!host(&branch, nl_sem_clone(c, &branch.context), syntax->span))
            goto failure;
        branch.artifact = malloc(sizeof(*branch.artifact));
        if (branch.artifact == NULL) {
            (void)host(&branch, NL_CHECK_OUT_OF_MEMORY, syntax->span);
            goto failure;
        }
        *branch.artifact =
            (NLCheckedFragment){.source = check->source,
                                .context = branch.context,
                                .destroy_context = nl_semantic_destroy,
                                .if_parent = check->artifact,
                                .if_parent_node = id,
                                .if_arm_index = i,
                                .branch_value_prefix = c->value_count,
                                .branch_fact_prefix = c->last_value_fact};
        if (!host(&branch,
                  nl_h_custody_attach(check->artifact, branch.artifact),
                  syntax->span))
            goto failure;
        if (!host(&branch,
                  nl_if_field_fork(check->artifact, id, i, branch.artifact),
                  syntax->span))
            goto failure;
        sites[i] = allocation_sites(check);
        choices[i].first = paths ? paths->used : 0;
        NLCheckedNodeId body = expression(&branch, arms[i]);
        if (body == 0)
            goto failure;
        choices[i].last = paths ? paths->used : 0;
        if (paths)
            paths->impossible = impossible;
        forget_assumed(branch.context, c->place_count);
        outcomes[i] = *view(&branch, body);
        if (logical && (branch.terminated || outcomes[i].result_count != 1 ||
                        outcomes[i].type != cond.type)) {
            fail(&branch, NL_CHECK_SEMANTIC_ERROR, outcomes[i].span,
                 "LOGICAL-OPERAND-TYPE",
                 "a logical item requires one exact core Bool result");
            goto failure;
        }
        if (!branch.terminated) {
            ++normal;
            sole = i;
        }
        branch.artifact->root =
            add(&branch,
                (NLCheckedNodeView){
                    .kind = NL_CHECKED_IF_ARM,
                    .span = nl_syntax_node_view(arms[i])->span,
                    .initializer = body,
                    .type = outcomes[i].type,
                    .result_count = outcomes[i].result_count,
                    .results = {outcomes[i].results[0], outcomes[i].results[1]},
                    .terminates = branch.terminated,
                    .returned = branch.returned});
        /* This is the actual completed IF-arm graph, not the sole-normal
         * replay in the parent world. Seal its direct callees before the arm
         * is published; an allocation failure leaves no child attachments. */
        if (branch.artifact->root == 0 ||
            !host(&branch, nl_copy_body_seal_calls(branch.artifact),
                  syntax->span) ||
            !save_arm(check, id, branch.artifact, syntax->span))
            goto failure;
        evidence[i] = branch.artifact;
        retained_array_skip[i] = branch.retained_array_skip;
        continue;
    failure:
        if (branch.status != NL_CHECK_OK)
            inherit_check_diagnostic(check, &branch);
        if (branch.artifact != NULL)
            nl_checked_destroy(branch.artifact);
        else
            nl_semantic_destroy(branch.context);
        return 0;
    }
    if (check->owner_choice && !check->owner_choice->selected &&
        !check->in_source_loan && !check->loop) {
        for (size_t i = 0; i < 2; ++i) {
            const NLCheckedNodeView *edge =
                nl_checked_node_view(evidence[i], evidence[i]->root);
            const NLTypeId type =
                edge->terminates ? edge->returned.type : edge->type;
            if (type && type <= c->type_count &&
                c->types[type - 1].one_backing_target)
                return source_owner_choice(check, id, arms, evidence, normal,
                                           syntax->span);
        }
    }
    for (size_t i = 0; i < 2; ++i)
        if (!host(check, merge_arm_exits(check, id, evidence[i]), syntax->span))
            return 0;
    for (size_t i = 0; i < 2; ++i)
        if (!host(check,
                  nl_control_exits_union(&check->artifact->loop_returns,
                                         evidence[i]->loop_returns),
                  syntax->span))
            return 0;
    view(check, id)->normal_arms = normal;
    const NLSemanticContext *post[2] = {evidence[0]->context,
                                        evidence[1]->context};
    const bool returning = normal == 0;
    /* The direct join of two returned packages needs one from each arm in
     * the caller's own facts. A choice inside an arm issues none, and a
     * borrowed arm refines the tag. The function exit then joins the states. */
    const bool all_return =
        returning && !check->borrowed_arm &&
        nl_checked_node_view(evidence[0], evidence[0]->root)->returned.type &&
        nl_checked_node_view(evidence[1], evidence[1]->root)->returned.type &&
        nl_control_exits_only_return(evidence[0]->exits,
                                     check->function_target) &&
        nl_control_exits_only_return(evidence[1]->exits,
                                     check->function_target);
    const bool product_exit =
        nl_ordinary_copy_product_type(c, check->function_result) ||
        (check->function_result &&
         c->types[check->function_result - 1].view.owns_heap);
    const bool caller_copy_change =
        returning && check->in_function_body && !check->allocated_slice &&
        joined_return_type(c, check->function_result) &&
        (return_updates_caller_field(check, evidence[0]->exits) ||
         return_updates_caller_field(check, evidence[1]->exits));
    NLPlaceId field_join_root = 0;
    /* A complete all-Return field proof owns its IF result and post-state.
     * When the trace cannot supply that proof, the function exit still checks
     * the actual Return states for ordinary Copy caller changes. */
    if (all_return && caller_copy_change && !product_exit &&
        !host(check, nl_if_field_plan(check->artifact, id, c, &field_join_root),
              syntax->span))
        return 0;
    /* The function exit follows one Return where their links differ. */
    const bool separate_returns =
        paths && all_return &&
        (separate_owner_exits(check) ||
         different_objects(c, post[0], post[1], check->function_place_floor) ||
         different_links(
             c,
             (CopyIncoming){post[0],
                            nl_checked_node_view(evidence[0], evidence[0]->root)
                                ->returned.value},
             (CopyIncoming){post[1],
                            nl_checked_node_view(evidence[1], evidence[1]->root)
                                ->returned.value}));
    if (returning && (product_exit || !all_return || separate_returns ||
                      (caller_copy_change && !field_join_root))) {
        if (caller_copy_change && check->result_world)
            retain_entry_world(check, check->result_world);
        check->terminated = true;
        check->returned = (NLCheckedResult){0};
        view(check, id)->terminates = true;
        return id;
    }
    if (normal == 1) {
        /* Reapply the ONLY normal edge against candidate IDs. This is not a
         * known-condition choice: both arms and all return exits were checked.
         * Early-return evidence is also joined at the enclosing function exit.
         */
        /* Replay establishes only the public normal state. Its exit proof was
         * already retained from both forked arms; do not duplicate that set. */
        if (!host(check, nl_if_return_begin(check->artifact, id, sole),
                  syntax->span))
            return 0;
        IntegerGuardPath *const edge = &guarded_edges[sole];
        const bool guarded = edge->guard.owner != NULL;
        if (guarded)
            check->integer_guard_path = edge;
        const size_t used = begin_path_replay(paths, choices[sole], false);
        NLCheckedNodeId body =
            replay_branch_state(check, arms[sole], sites[sole]);
        end_path_replay(paths, choices[sole], used);
        check->integer_guard_path = edge->outer;
        if (body == 0)
            return 0;
        const NLCheckedNodeView result = *view(check, body);
        view(check, id)->tail = body;
        view(check, id)->type = result.type;
        view(check, id)->result_count = result.result_count;
        memcpy(view(check, id)->results, result.results,
               sizeof(result.results));
        if (!host(check, nl_if_return_finish(check->artifact, id, c),
                  syntax->span))
            return 0;
        if (guarded && check->normal_integer_guard &&
            check->integer_guard_item == syntax)
            *check->normal_integer_guard = edge->guard;
        if (check->result_world &&
            (product_exit || nl_ordinary_copy_product_type(c, result.type) ||
             nl_if_return_caller_change(check->artifact)))
            retain_entry_world(check, check->result_world);
        return id;
    }
    NLCheckedResult results[2];
    size_t counts[2];
    NLTypeId types[2];
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *arm =
            nl_checked_node_view(evidence[i], evidence[i]->root);
        results[i] = returning ? arm->returned : outcomes[i].results[0];
        counts[i] = returning ? (results[i].value != 0 ? 1 : 0)
                              : outcomes[i].result_count;
        types[i] = returning ? results[i].type : outcomes[i].type;
    }
    for (size_t i = 0; i < 2; ++i)
        if (types[i] == 1 && counts[i] <= 1) {
            counts[i] = 0;
            results[i].value = 0;
        }
    if (types[0] > c->type_count || types[1] > c->type_count) {
        if_precision(check, syntax->span);
        return 0;
    }
    if (counts[0] > 1 || counts[1] > 1 || counts[0] != counts[1] ||
        types[0] != types[1] || (counts[0] == 0 && types[0] != 1)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "P13-IF-RESULT",
             "normal if arms require the same single result type");
        return 0;
    }
    if (!same_outer_availability(check, post, 2, syntax->span))
        return 0;
    const bool owner =
        !returning && counts[0] == 1 && owner_package(c, types[0]);
    bool picked = false;
    if (paths && !returning &&
        (owner || different_objects(c, post[0], post[1], c->place_count) ||
         different_links(c, (CopyIncoming){post[0], results[0].value},
                         (CopyIncoming){post[1], results[1].value}))) {
        size_t pick;
        if (!(owner ? choose_owner : choose_path)(check, false, 2, &pick,
                                                  syntax->span))
            return 0;
        picked = true;
        post[1 - pick] = post[pick];
        evidence[1 - pick] = evidence[pick];
        results[1 - pick] = results[pick];
    }
    const bool product = !returning && counts[0] == 1 &&
                         nl_ordinary_copy_product_type(c, types[0]);
    const bool link = !returning && counts[0] == 1 && !check->loop &&
                      nl_link_type(c, types[0]);
    bool returning_field_update =
        returning && nl_ordinary_copy_member_type(c, types[0]);
    bool caller_field_changed = false;
    for (size_t i = 0;
         returning_field_update && i < check->function_place_floor; ++i)
        if (nl_ordinary_copy_product_type(c, c->places[i].type) &&
            (c->places[i].current_value != post[0]->places[i].current_value ||
             c->places[i].current_fact != post[0]->places[i].current_fact ||
             c->places[i].current_value != post[1]->places[i].current_value ||
             c->places[i].current_fact != post[1]->places[i].current_fact))
            caller_field_changed = true;
    returning_field_update &= caller_field_changed;
    if (!field_join_root && (!returning || returning_field_update) &&
        !product && !picked &&
        !host(check, nl_if_field_plan(check->artifact, id, c, &field_join_root),
              syntax->span))
        return 0;
    bool changed[NL_SEMANTIC_MAX_ENTRIES] = {false};
    NLSemanticValueView joined_ref = {.type = types[0]};
    const bool reference = c->types[types[0] - 1].view.kind == NL_TYPE_REF;
    /* The result of each edge owns its heap arrays. The joined value takes
     * over all of them. */
    const bool owning = !returning && c->types[types[0] - 1].view.owns_heap;
    const bool copying = flat_copy(c, types[0]) || owning ||
                         nl_ordinary_copy_sum_type(c, types[0]);
    const bool pointer = c->types[types[0] - 1].view.kind == NL_TYPE_PTR;
    NLValueId pointer_prefix = 0;
    NLValueId opaque_prefix[2] = {0};
    bool opaque = false, link_pointer = false;
    const bool root_pointer = pointer && ordinary_root_pointer(c, types[0]);
    bool updates[NL_SEMANTIC_MAX_ENTRIES] = {false};
    bool ordinary = product || owning;
    if (counts[0] != 0 && pointer) {
        pointer_prefix = same_prefix_ptr(c, post, results);
        /* Without one common package the result keeps the candidates. */
        link_pointer = root_pointer && pointer_prefix == 0;
        if (pointer_prefix == 0 && !link_pointer) {
            if (returning || check->ptr_value_demand != syntax ||
                !check->allocated_slice ||
                !nl_recursive_local_type(c,
                                         c->types[types[0] - 1].view.target) ||
                c->types[c->types[types[0] - 1].view.target - 1]
                        .view.field_count != 2) {
                if_precision(check, syntax->span);
                return 0;
            }
            for (size_t a = 0; a < 2; ++a) {
                const NLSemanticContext *single[2] = {post[a], post[a]};
                const NLCheckedResult same[2] = {results[a], results[a]};
                opaque_prefix[a] = same_prefix_ptr(c, single, same);
                if (!opaque_prefix[a]) {
                    if_precision(check, syntax->span);
                    return 0;
                }
            }
            opaque = true;
        }
    }
    /* Any other result, an owner too, has to be one value of the world before
     * the branch. The frame below then proves that no arm changed what it
     * owns. */
    NLValueId identity = 0;
    if (counts[0] != 0 && !copying && !product && !reference && !pointer) {
        if (results[0].value == 0 || results[0].value != results[1].value ||
            results[0].value > c->value_count ||
            post[0]->values[results[0].value - 1].dependencies !=
                NL_DEPENDENCY_FREE ||
            post[1]->values[results[1].value - 1].dependencies !=
                NL_DEPENDENCY_FREE) {
            if_precision(check, syntax->span);
            return 0;
        }
        identity = results[0].value;
    }
    bool ended = false;
    if (!end_common_originals(check, post, 2, identity, &ended, syntax->span))
        return 0;
    NLPlaceId updated = 0;
    if (!returning && !field_join_root &&
        (product || owning || link_pointer ||
         joined_return_type(c, types[0]))) {
        const size_t frames =
            normal_edge_frames(check, post, results, 2, 0, updates, &updated);
        ordinary |= frames == 2 &&
                    (updated || link_pointer || raw_bytes_changed(c, post, 2));
        if ((product || owning) && frames != 2) {
            if_precision(check, syntax->span);
            return 0;
        }
    }
    for (size_t i = 0; i < 2; ++i) {
        if (ordinary) {
            if (counts[0] && !link_pointer &&
                (results[i].type != types[0] ||
                 !(nl_ordinary_sum_type(c, types[0])
                       ? nl_ordinary_sum_package(post[i], types[0],
                                                 results[i].value)
                       : nl_ordinary_copy_package(post[i], types[0],
                                                  results[i].value, 0, 0)))) {
                if_precision(check, syntax->span);
                return 0;
            }
            continue;
        }
        Check branch = *check;
        branch.context = (NLSemanticContext *)post[i];
        branch.artifact = evidence[i];
        if (counts[i] != 0 && copying &&
            post[i]->values[results[i].value - 1].dependencies !=
                NL_DEPENDENCY_FREE) {
            if_precision(check, syntax->span);
            return 0;
        }
        if (reference && !rebase_ref_result(check, &branch, c, results[i].value,
                                            0, 0, (NLReferenceFacts){0},
                                            &joined_ref, syntax->span)) {
            inherit_check_diagnostic(check, &branch);
            return 0;
        }
        if (!arm_frame_with_field(
                check, c, post[i], 0,
                returning ? check->function_place_floor : c->place_count,
                c->scope_count, changed, syntax->span, field_join_root))
            return 0;
    }
    for (size_t j = 0; j < c->place_count; ++j)
        if (changed[j] && !join_widened_place(check, j, post, 2, syntax->span))
            return 0;
    /* Both source arms still have to satisfy the frame proof. For a known
     * condition on a by-value Array function's normal continuation, the
     * hypothetical Change in a skipped write arm must not widen this Array. */
    NLSemanticValueView observed;
    const NLSemanticContext *selected_array_edge =
        ordinary && updated && nl_fixed_array_type(c, check->function_result) &&
                nl_guard_scalar_value(c, cond.results[0].value, cond.type,
                                      &observed) &&
                observed.scalar_known && observed.scalar_value <= 1 &&
                retained_array_skip[observed.scalar_value ? 1 : 0]
            ? post[observed.scalar_value ? 0 : 1]
            : NULL;
    if (ordinary &&
        !join_copy_changes(check, post, 2, evidence[0]->branch_value_prefix,
                           selected_array_edge, updates, syntax->span))
        return 0;
    if (field_join_root) {
        if (!host(check, nl_if_field_commit(check->artifact, id, c),
                  syntax->span))
            return 0;
        refresh_bindings(check, field_join_root);
        if (returning && check->result_world)
            retain_entry_world(check, check->result_world);
    }
    NLValueId output = identity;
    if (pointer_prefix != 0 &&
        !host(check, nl_sem_copy_value(c, pointer_prefix, &output),
              syntax->span))
        return 0;
    if (counts[0] != 0 && output == 0) {
        const CopyIncoming incoming[] = {{post[0], results[0].value},
                                         {post[1], results[1].value}};
        if (link)
            output = join_link_result(check, incoming, 2, syntax->span);
        else if (ordinary)
            output = join_copy_packages(check, incoming, 2, syntax->span);
        else
            output =
                new_value(check,
                          reference ? joined_ref
                                    : (NLSemanticValueView){.type = types[0]},
                          syntax->span);
        if (output == 0 ||
            (!link && !join_bounds(check, output, incoming, 2, syntax->span)))
            return 0;
    }
    if (opaque) {
        if (!host(check, nl_h_unchecked_prepare(check->artifact), syntax->span))
            return 0;
        NLUncheckedProof *p = nl_h_unchecked_build(check->artifact);
        if (!p || p->has_pointer) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
                 "UNCHECKED-VALUE-PRECISION", "one value-only IF per fragment");
            return 0;
        }
        p->has_pointer = true;
        p->pointer_type = types[0];
        p->pointer_if = id;
        p->condition = condition;
        p->pointer_result = output;
        for (size_t a = 0; a < 2; ++a) {
            p->prefix_values[a] = opaque_prefix[a];
            p->arms[a] = evidence[a];
            const NLCheckedNodeView *arm =
                nl_checked_node_view(evidence[a], evidence[a]->root);
            p->tails[a] =
                nl_checked_node_view(evidence[a], arm->initializer)->tail;
        }
    }
    if (returning) {
        if (!end_bindings(check, check->function_binding_floor, syntax->span) ||
            !host(check,
                  nl_sem_function_exit(c, check->function_scope_floor,
                                       check->function_place_floor),
                  syntax->span))
            return 0;
        check->terminated = true;
        check->returned = (NLCheckedResult){types[0], output};
        view(check, id)->terminates = true;
        view(check, id)->returned = check->returned;
    } else {
        view(check, id)->type = types[0];
        view(check, id)->result_count = counts[0];
        if (counts[0] != 0)
            view(check, id)->results[0] = (NLCheckedResult){types[0], output};
    }
    if (!host(check, nl_if_field_finish(check->artifact, id, c), syntax->span))
        return 0;
    /* Only the completed same-original C1 proof opts this actual call into
     * the existing result seal, including its already-issued arm worlds. */
    if (!returning && ((pointer_prefix && !root_pointer) || opaque) &&
        check->result_world)
        *check->result_world = true;
    if ((ordinary || link || (root_pointer && !returning)) &&
        check->result_world)
        retain_entry_world(check, check->result_world);
    return id;
}

static NLPlaceId enclosing_root(const NLSemanticContext *c, NLPlaceId place)
{
    for (;;) {
        const NLSemanticPlaceView p = c->places[place - 1];
        if (!p.parent_sum && !p.parent_aggregate)
            return place;
        place = p.parent_sum ? p.parent_sum : p.parent_aggregate;
    }
}

/* The payload of a sum, at any depth, comes and goes with the variant that
 * the sum holds. */
static bool conditional_place(const NLSemanticContext *c, NLPlaceId place)
{
    while (!c->places[place - 1].parent_sum &&
           c->places[place - 1].parent_aggregate)
        place = c->places[place - 1].parent_aggregate;
    return c->places[place - 1].parent_sum != 0;
}

/* On a function exit, compare a Copy aggregate through its installed
 * packages in both worlds. Join only the affected direct children so the
 * fixed-place Change kernel rebuilds the parent and preserves siblings. */
static bool record_product_exit_fields(const Check *check,
                                       const NLSemanticContext *post,
                                       NLPlaceId place, size_t prefix,
                                       NLValueFactId facts, bool *fields)
{
    const NLSemanticContext *c = check->context;
    NLPlaceId root = place;
    while (c->places[root - 1].parent_aggregate)
        root = c->places[root - 1].parent_aggregate;
    const NLSemanticPlaceView a = c->places[root - 1],
                              b = post->places[root - 1];
    if (!a.live || !a.independent_root || a.parent_sum ||
        !(nl_ordinary_copy_product_type(c, a.type) ||
          nl_fixed_array_type(c, a.type)) ||
        !same_place_frame(a, b) ||
        nl_if_call_effect_place(check->artifact, root) ||
        !nl_ordinary_copy_package(c, a.type, a.current_value, root, 0) ||
        !nl_ordinary_copy_package(post, b.type, b.current_value, root, 0))
        return false;
    bool changed = false;
    for (size_t i = 0; i < a.fixed_field_count; ++i) {
        const NLPlaceId child = a.fixed_fields[i];
        if (!child || child > check->function_place_floor)
            return false;
        const NLSemanticPlaceView x = c->places[child - 1],
                                  y = post->places[child - 1];
        if (!same_place_frame(x, y))
            return false;
        if (!same_current_place(x, y) || x.current_value > prefix ||
            x.current_fact > facts) {
            fields[child - 1] = true;
            changed = true;
        }
    }
    return changed;
}

/* Exits can install different variants in one caller sum. Its conditional
 * payload places belong to the package of each world, so compare the root. */
static bool changed_sum_exit(const NLSemanticContext *c,
                             const NLSemanticContext *post, NLPlaceId place,
                             size_t prefix, NLValueFactId facts, bool *changed)
{
    const NLSemanticPlaceView a = c->places[place - 1],
                              b = post->places[place - 1];
    if (same_current_place(a, b) && a.current_value <= prefix &&
        a.current_fact <= facts)
        return true;
    *changed = true;
    return a.live && a.independent_root && !a.governing_domain &&
           !a.placement.region && same_place_frame(a, b) &&
           nl_ordinary_sum_package(c, a.type, a.current_value) &&
           nl_ordinary_sum_package(post, b.type, b.current_value);
}

/* A pointer that leaves through a loop has no joined candidates yet. */
static bool joins_exit_pointer(const Check *check, NLTypeId type)
{
    return ordinary_root_pointer(check->context, type) &&
           !nl_control_exits_count(check->artifact->loop_returns);
}

/* A result that is joined member by member. */
static bool member_package_type(const NLSemanticContext *c, NLTypeId type)
{
    return nl_ordinary_copy_product_type(c, type) ||
           nl_heap_array_type(c, type);
}

static bool check_function_return_effect(const Check *check,
                                         const NLSemanticContext *post,
                                         NLCheckedResult final,
                                         NLCheckedResult returned,
                                         size_t prefix, NLValueFactId facts,
                                         bool *changed, bool *fields)
{
    const NLSemanticContext *c = check->context;
    /* The path that leaves here takes this whole state with it. The package
     * is one that the caller had before the call. */
    if (separate_owner_exits(check))
        return post && returned.type == check->function_result &&
               returned.value && returned.value <= prefix &&
               returned.value <= check->function_value_prefix &&
               post->scope_count >= check->function_scope_floor &&
               post->place_count >= check->function_place_floor;
    if (!post || final.type != returned.type ||
        post->scope_count < check->function_scope_floor ||
        post->place_count < check->function_place_floor)
        return false;
    const bool product = member_package_type(c, final.type);
    if (!product && !flat_copy(c, final.type) &&
        !nl_ordinary_copy_sum_type(c, final.type) &&
        !joins_exit_pointer(check, final.type) &&
        (final.value == 0 || final.value != returned.value ||
         final.value > prefix))
        return false;
    if (product
            ? !nl_ordinary_copy_package(post, final.type, returned.value, 0, 0)
            : (returned.value &&
               post->values[returned.value - 1].dependencies !=
                   NL_DEPENDENCY_FREE))
        return false;
    /* One exit can pass allocations that the other never reached. What each
     * of them opened alone has to be closed there. */
    for (size_t j = 0; j < c->domain_count || j < post->domain_count; ++j)
        if ((j < c->domain_count && c->domains[j].live) !=
            (j < post->domain_count && post->domains[j].live))
            return false;
    for (size_t j = 0; j < c->region_count || j < post->region_count; ++j)
        if ((j < c->region_count && c->regions[j].view.live) !=
            (j < post->region_count && post->regions[j].view.live))
            return false;
    for (size_t j = 0; j < check->function_scope_floor; ++j)
        if (!same_scope(c->scopes[j], post->scopes[j]))
            return false;
    bool fixed_validated = false;
    for (size_t j = 0; j < check->function_place_floor; ++j) {
        const NLSemanticPlaceView a = c->places[j], b = post->places[j];
        const NLPlaceId root = enclosing_root(c, j + 1);
        if (nl_ordinary_copy_sum_type(c, c->places[root - 1].type)) {
            if (root == j + 1 &&
                !changed_sum_exit(c, post, root, prefix, facts, &changed[j]))
                return false;
            continue;
        }
        if (conditional_place(c, j + 1)) /* compared with the sum above it */
            continue;
        if (!same_place_frame(a, b))
            return false;
        /* IDs assigned on opposite sides of a fork do not identify one fact. */
        if (same_current_place(a, b) && a.current_value <= prefix &&
            a.current_fact <= facts)
            continue;
        if (nl_if_call_effect_place(check->artifact, j + 1))
            continue;
        if (flat_copy(c, a.type) && !a.parent_aggregate) {
            changed[j] = true;
        } else {
            if ((!fixed_validated &&
                 (nl_fixed_validate(c) != NL_CHECK_OK ||
                  nl_fixed_validate(post) != NL_CHECK_OK)) ||
                !record_product_exit_fields(check, post, j + 1, prefix, facts,
                                            fields))
                return false;
            fixed_validated = true;
        }
    }
    return true;
}

/* Return edges bypass the local normal join, but still contribute to the
 * enclosing function's result and caller-visible effects. Ordinary Result
 * matches use the same exit rule as IF. P9 retains its concrete-variant path.
 * Branch-local identities stay in their issuing worlds. */
static bool branch_exit_evidence(Check *check,
                                 const NLCheckedFragment *artifact,
                                 NLCheckedResult final, size_t prefix,
                                 NLValueFactId fact_prefix, bool *found,
                                 bool *changed, bool *fields)
{
    NLSemanticContext *c = check->context;
    /* The live world is newer than the one that began this body. Types that
     * the body introduced exist only here until it is published. */
    const NLSemanticContext *world =
        artifact == check->artifact ? c : artifact->context;
    for (size_t i = 0; i < artifact->arm_count; ++i) {
        const NLCheckedNodeView *parent =
            nl_checked_node_view(artifact, artifact->arms[i].match);
        const NLCheckedNodeView *input =
            parent->kind == NL_CHECKED_MATCH
                ? nl_checked_node_view(artifact, parent->initializer)
                : NULL;
        const bool grant =
            input && input->kind == NL_CHECKED_TRY_ALLOCATE_ONE &&
            nl_allocated_copy_type(world, input->allocation_target);
        NLTypeId matched = input ? input->type : 0;
        NLSemanticTypeView ref;
        if (matched && parent->borrowed_match)
            matched =
                nl_semantic_type_view(world, matched, &ref) ? ref.target : 0;
        if (parent->kind != NL_CHECKED_IF && !grant &&
            !nl_ordinary_copy_sum_type(world, matched))
            continue;
        if (nl_h_owner_replay(artifact, artifact->arms[i].match, NULL))
            continue;
        const NLCheckedFragment *arm = artifact->arms[i].artifact;
        const NLCheckedNodeView *result = nl_checked_node_view(arm, arm->root);
        const size_t arm_prefix = prefix < arm->branch_value_prefix
                                      ? prefix
                                      : arm->branch_value_prefix;
        const NLValueFactId arm_facts = fact_prefix < arm->branch_fact_prefix
                                            ? fact_prefix
                                            : arm->branch_fact_prefix;
        /* An allocation arm already holds every Return below it, each with its
         * resources checked closed. Other arms are visited one by one. */
        if (!grant && (!result->terminates || !result->returned.type ||
                       !nl_control_exits_only_return(arm->exits,
                                                     check->function_target))) {
            if (!branch_exit_evidence(check, arm, final, arm_prefix, arm_facts,
                                      found, changed, fields))
                return false;
            continue;
        }
        *found |= nl_control_exits_count(arm->exits) != 0;
        for (size_t k = 0; k < nl_control_exits_count(arm->exits); ++k) {
            const NLControlExitView *edge = nl_control_exit_view(arm->exits, k);
            const NLSemanticContext *post =
                nl_control_state_context((NLControlState *)edge->state);
            if (edge->count != 1 ||
                !check_function_return_effect(check, post, final,
                                              edge->values[0], arm_prefix,
                                              arm_facts, changed, fields)) {
                if_precision(check, parent->span);
                return false;
            }
        }
    }
    return true;
}

/* Where the ways out of this function leave different links, one path leaves
 * through one of them. The caller goes on with exactly that state. */
static bool follow_function_exit(Check *check, NLCheckedResult final,
                                 bool *followed, NLSourceSpan span)
{
    Paths *const paths = open_paths(check);
    NLSemanticContext *c = check->context;
    const NLControlExits *exits = check->artifact->exits;
    if (!paths || nl_control_exits_count(check->artifact->loop_returns))
        return true;
    CopyIncoming edges[COPY_JOIN_EDGES];
    const NLControlExitView *source[COPY_JOIN_EDGES];
    size_t count = 0;
    if (!check->terminated && !paths->impossible) {
        source[count] = NULL;
        edges[count++] = (CopyIncoming){c, final.value};
    }
    for (size_t i = 0; i < nl_control_exits_count(exits); ++i) {
        const NLControlExitView *exit = nl_control_exit_view(exits, i);
        const NLSemanticContext *edge =
            nl_control_state_context((NLControlState *)exit->state);
        if (exit->kind != NL_EXIT_RETURN || edge->unreached_return)
            continue;
        source[count] = exit;
        edges[count++] = (CopyIncoming){edge, exit->values[0].value};
    }
    if (!count) /* the whole call is on no execution of this path */
        return true;
    const bool owner = separate_owner_exits(check);
    bool differ = count == 1 || owner;
    for (size_t i = 1; i < count && !differ; ++i)
        differ = different_objects(c, edges[0].world, edges[i].world,
                                   check->function_place_floor) ||
                 different_links(c, edges[0], edges[i]);
    size_t pick = 0;
    if (count > 1 && differ &&
        !(owner ? choose_owner : choose_path)(check, true, count, &pick, span))
        return false;
    if (!differ)
        return true;
    *followed = true;
    if (!source[pick])
        return true;
    const CopyIncoming edge = edges[pick];
    NLCheckedNodeView *const root = view(check, check->artifact->root);
    if (owner) {
        NLSemanticContext *world = NULL;
        if (!host(check, nl_sem_clone(edge.world, &world), span))
            return false;
        nl_sem_commit(c, world);
        final = (NLCheckedResult){check->function_result, edge.value};
        if (check->terminated)
            check->returned = root->returned = final;
        else
            root->results[0] = final;
        return true;
    }
    bool updates[NL_SEMANTIC_MAX_ENTRIES] = {false};
    for (size_t i = 0; i < check->function_place_floor; ++i) {
        const NLSemanticPlaceView x = c->places[i], y = edge.world->places[i];
        updates[i] = x.live && !x.fixed_field_count && !x.parent_sum &&
                     (!same_current_place(x, y) ||
                      x.current_fact > check->function_fact_prefix ||
                      x.current_value > check->function_value_prefix);
    }
    if (!join_copy_changes(check, &edge.world, 1, 0, NULL, updates, span))
        return false;
    if (final.value) {
        const NLValueId old = final.value;
        final.value = join_copy_packages(check, &edge, 1, span);
        if (!final.value)
            return false;
        end_temporary(check, old);
    }
    if (check->terminated)
        check->returned = root->returned = final;
    else if (root->result_count)
        root->results[0] = final;
    return true;
}

static bool join_if_function_exits(Check *check)
{
    NLCheckedNodeView root = *view(check, check->artifact->root);
    NLCheckedResult final = check->terminated ? check->returned
                            : root.result_count == 0
                                ? (NLCheckedResult){.type = root.type}
                                : root.results[0];
    bool found = false, changed[NL_SEMANTIC_MAX_ENTRIES] = {false};
    bool fields[NL_SEMANTIC_MAX_ENTRIES] = {false};
    NLPlaceId call_root = nl_if_call_root(check->artifact);
    if (!branch_exit_evidence(
            check, check->artifact, final, check->context->value_count,
            check->context->last_value_fact, &found, changed, fields))
        return false;
    for (size_t i = 0;
         i < nl_control_exits_count(check->artifact->loop_returns); ++i) {
        const NLControlExitView *edge =
            nl_control_exit_view(check->artifact->loop_returns, i);
        const NLSemanticContext *b =
            nl_control_state_context((NLControlState *)edge->state);
        if (!check_function_return_effect(
                check, b, final, edge->values[0], check->function_value_prefix,
                check->function_fact_prefix, changed, fields)) {
            if_precision(check, root.span);
            return false;
        }
        found = true;
    }
    if (!found)
        return true;
    bool followed = false;
    if (!follow_function_exit(check, final, &followed, root.span))
        return false;
    if (followed)
        return true;
    for (size_t i = 0; i < check->function_place_floor; ++i) {
        if (!changed[i] || nl_if_call_effect_place(check->artifact, i + 1))
            continue;
        const NLValueId normal = check->context->places[i].current_value;
        if (!widen_place(check, i, root.span) ||
            !join_exit_bounds(check, check->context->places[i].current_value,
                              check->terminated ? 0 : normal,
                              check->artifact->exits, NL_EXIT_RETURN, i + 1,
                              root.span))
            return false;
    }
    if (call_root) {
        if (!host(check, nl_if_call_join(check->artifact, check->context),
                  root.span))
            return false;
        for (size_t i = 0; i < nl_if_call_target_count(check->artifact); ++i)
            refresh_bindings(check, nl_if_call_root_at(check->artifact, i));
    }
    bool joins_fields = false;
    for (size_t i = 0; i < check->function_place_floor; ++i)
        joins_fields |= fields[i];
    const NLControlExits *exits = check->artifact->exits;
    for (size_t i = 0; joins_fields && i < nl_control_exits_count(exits); ++i) {
        const NLControlExitView *exit = nl_control_exit_view(exits, i);
        const NLSemanticContext *edge =
            nl_control_state_context((NLControlState *)exit->state);
        const NLSemanticContext *c = check->context;
        if (!edge || edge->place_count < check->function_place_floor ||
            nl_fixed_validate(edge) != NL_CHECK_OK) {
            if_precision(check, root.span);
            return false;
        }
        for (size_t j = 0; j < check->function_place_floor; ++j) {
            if (!fields[j])
                continue;
            const NLPlaceId owner = c->places[j].parent_aggregate;
            const NLSemanticPlaceView a = c->places[owner - 1];
            const NLSemanticPlaceView b = edge->places[owner - 1];
            if (!same_place_frame(c->places[j], edge->places[j]) ||
                !same_place_frame(a, b) ||
                !nl_ordinary_copy_package(edge, b.type, b.current_value, owner,
                                          0)) {
                if_precision(check, root.span);
                return false;
            }
        }
        const NLSemanticContext *post[2] = {
            check->terminated && i == 0 ? edge : check->context, edge};
        if (!join_copy_changes(check, post, 2, 0, NULL, fields, root.span))
            return false;
    }
    if (member_package_type(check->context, final.type)) {
        NLSemanticContext *c = check->context;
        for (size_t i = 0; i < nl_control_exits_count(check->artifact->exits);
             ++i) {
            const NLControlExitView *exit =
                nl_control_exit_view(check->artifact->exits, i);
            const NLSemanticContext *edge =
                nl_control_state_context((NLControlState *)exit->state);
            if (!nl_ordinary_copy_package(c, final.type, final.value, 0, 0) ||
                !nl_ordinary_copy_package(edge, final.type,
                                          exit->values[0].value, 0, 0)) {
                if_precision(check, root.span);
                return false;
            }
            /* With no normal successor, seed the join from the first real
             * Return package. The entry and a cached top are not exits. */
            const bool first_return = check->terminated && i == 0;
            const NLSemanticContext *states[2] = {first_return ? edge : c,
                                                  edge};
            NLValueId joined = join_copy_members(
                check, states,
                first_return ? exit->values[0].value : final.value,
                exit->values[0].value, root.span);
            if (!joined)
                return false;
            end_temporary(check, final.value);
            final.value = joined;
        }
    } else if (final.value &&
               !nl_control_exits_count(check->artifact->loop_returns) &&
               (nl_link_type(check->context, final.type) ||
                ordinary_root_pointer(check->context, final.type))) {
        CopyIncoming edges[COPY_JOIN_EDGES];
        size_t count = 0;
        if (!check->terminated)
            edges[count++] = (CopyIncoming){check->context, final.value};
        for (size_t i = 0; i < nl_control_exits_count(exits); ++i) {
            const NLControlExitView *exit = nl_control_exit_view(exits, i);
            edges[count++] = (CopyIncoming){
                nl_control_state_context((NLControlState *)exit->state),
                exit->values[0].value};
        }
        const NLValueId old = final.value;
        final.value = join_copy_packages(check, edges, count, root.span);
        if (!final.value)
            return false;
        end_temporary(check, old);
    } else if ((flat_copy(check->context, final.type) ||
                nl_ordinary_copy_sum_type(check->context, final.type)) &&
               final.value != 0) {
        const NLValueId normal = check->terminated ? 0 : final.value;
        nl_sem_end_value(check->context, final.value);
        final.value = new_value(
            check, (NLSemanticValueView){.type = final.type}, root.span);
        if (final.value == 0 || !join_exit_bounds(check, final.value, normal,
                                                  check->artifact->exits,
                                                  NL_EXIT_RETURN, 0, root.span))
            return false;
    }
    if (check->terminated) {
        check->returned = final;
        view(check, check->artifact->root)->returned = final;
    } else if (root.result_count != 0)
        view(check, check->artifact->root)->results[0] = final;
    return true;
}

/* Every way out was a Return. Each has settled every local of its own world,
 * and some of them leave before a later local exists. Only this frame, which
 * no path reaches, is left to close. */
static bool close_returned_frame(Check *check, NLSourceSpan span)
{
    const NLSemanticContext *c = check->context;
    for (size_t j = check->function_binding_floor; j < c->binding_count; ++j)
        if (!c->bindings[j].hidden &&
            c->bindings[j].view.availability == NL_AVAILABLE &&
            !c->types[c->bindings[j].view.type - 1].view.is_copy) {
            const NLCheckedNodeId use = binding_use(check, j + 1, span, span);
            if (use == 0)
                return false;
            end_temporary(check, view(check, use)->results[0].value);
        }
    return end_bindings(check, check->function_binding_floor, span);
}

static bool zero_normal_returns(Check *check, NLTypeId declared,
                                NLCheckedNodeId body, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const bool product = member_package_type(c, declared);
    const bool pointer = joins_exit_pointer(check, declared);
    if (!product && !flat_copy(c, declared) &&
        !nl_ordinary_copy_sum_type(c, declared) && !pointer)
        goto precision;
    for (size_t k = 0; k < nl_control_exits_count(check->artifact->exits);
         ++k) {
        const NLControlExitView *e =
            nl_control_exit_view(check->artifact->exits, k);
        const NLSemanticContext *b =
            nl_control_state_context((NLControlState *)e->state);
        if (!b || b->place_count < check->function_place_floor ||
            b->scope_count < check->function_scope_floor)
            goto precision;
        bool same_frame = true;
        for (size_t j = 0; j < check->function_place_floor; ++j)
            same_frame &=
                same_current_place(c->places[j], b->places[j]) &&
                c->places[j].current_value <= check->function_value_prefix &&
                c->places[j].current_fact <= check->function_fact_prefix;
        if (!same_frame) {
            bool changed[NL_SEMANTIC_MAX_ENTRIES] = {false};
            bool fields[NL_SEMANTIC_MAX_ENTRIES] = {false};
            /* The function boundary folds the actual Return snapshots even
             * when there is no lexical normal successor to supply a frame. */
            if ((!joined_return_type(c, declared) && !pointer) ||
                e->count != 1 ||
                !check_function_return_effect(
                    check, b, (NLCheckedResult){.type = declared}, e->values[0],
                    check->function_value_prefix, check->function_fact_prefix,
                    changed, fields))
                goto precision;
            for (size_t j = 0; !product && j < check->function_place_floor; ++j)
                if (fields[j] &&
                    !ordinary_copy_parent(c, c->places[j].parent_aggregate))
                    goto precision;
        }
        for (size_t j = 0; j < check->function_scope_floor; ++j)
            if (!same_scope(c->scopes[j], b->scopes[j]))
                goto precision;
        if (c->domain_count > b->domain_count)
            goto precision;
        for (size_t j = 0; j < c->domain_count; ++j)
            if (c->domains[j].live != b->domains[j].live)
                goto precision;
        for (size_t j = c->domain_count; j < b->domain_count; ++j)
            if (b->domains[j].live)
                goto precision;
        for (size_t j = 0; j < c->region_count || j < b->region_count; ++j)
            if ((j < c->region_count && c->regions[j].view.live) !=
                (j < b->region_count && b->regions[j].view.live))
                goto precision;
    }
    if (!close_returned_frame(check, span))
        return false;
    for (size_t j = 0; j < c->value_count; ++j) {
        if (c->types[c->values[j].type - 1].view.is_copy ||
            c->values[j].carrier != NL_CARRIER_LOOSE)
            continue;
        if (j >= check->function_value_prefix)
            goto precision;
        bool ended = true;
        for (size_t k = 0; k < nl_control_exits_count(check->artifact->exits);
             ++k) {
            const NLControlExitView *e =
                nl_control_exit_view(check->artifact->exits, k);
            const NLSemanticContext *b =
                nl_control_state_context((NLControlState *)e->state);
            if (b->values[j].carrier != NL_CARRIER_ENDED)
                ended = false;
        }
        if (ended)
            nl_sem_end_value(c, j + 1);
    }
    check->returned = (NLCheckedResult){
        declared,
        product ? unknown_product_member(check, declared, span, 0)
        : declared == 1
            ? 0
            : new_value(check, (NLSemanticValueView){.type = declared}, span)};
    view(check, body)->returned = check->returned;
    return check->status == NL_CHECK_OK;
precision:
    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
         "P14-ZERO-NORMAL-RETURN-PRECISION",
         "zero-normal function Return alternatives need a richer result/frame "
         "join");
    return false;
}

/* P14: a single abstract transfer, not a concrete first iteration. Copy
 * carried slots are top; the captured outer frame is an exact invariant.
 * Closure checks every retained Continue snapshot against that same H. */
static void loop_precision(Check *check, NLSourceSpan span)
{
    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span, "P14-LOOP-PRECISION",
         "cyclic identity/dependency or memory correlation is not "
         "representable");
}
static NLCheckedResult loop_operand(Check *check, NLCheckedNodeId id,
                                    NLSourceSpan span, bool materialize_unit)
{
    const NLCheckedNodeView v = *view(check, id);
    if (v.type == 1 && v.result_count == 0) {
        NLValueId value =
            materialize_unit
                ? new_value(check, (NLSemanticValueView){.type = 1}, span)
                : 0;
        return (NLCheckedResult){1, value};
    }
    if (v.result_count != 1) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "P14-ONE-VALUE",
             "loop receiving requires exactly one normal value");
        return (NLCheckedResult){0};
    }
    return v.results[0];
}
static NLCheckedNodeId source_control(Check *check, const NLSyntaxView *syntax)
{
    const bool continuing = syntax->kind == NL_SYNTAX_CONTINUE;
    LoopControl *loop = check->loop;
    if (loop == NULL) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             "P14-CONTROL-CONTEXT",
             "continue/break requires an active lexical loop target");
        return 0;
    }
    size_t count = continuing ? syntax->data.call.argument_count : 1;
    if (continuing && count != loop->count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "P14-CONTINUE-ARITY",
             "continue arguments must match the loop parameter count");
        return 0;
    }
    /* Say this before an argument can fail for want of a loop header. */
    if (continuing && (loop->parent || check->loan_in_loop)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "P14-LOOP-NESTED", "a loop inside a loop cannot continue yet");
        return 0;
    }
    if (continuing && loop->unrepeated) {
        const NLSemanticContext *c = nl_control_state_context(loop->entry);
        bool carried = true;
        for (size_t i = 0; i < loop->count; ++i)
            carried &= flat_copy(c, loop->types[i]) ||
                       nl_ordinary_copy_member_type(c, loop->types[i]);
        if (carried)
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "P14-LOOP-STATE",
                 "a loop cannot continue yet with the values that are alive "
                 "around it");
        else
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "P14-LOOP-CARRY",
                 "a loop parameter of this type cannot take a new value yet");
        return 0;
    }
    NLCheckedResult results[NL_CONTROL_MAX_SLOTS] = {{0}};
    const NLSyntaxNode *operand = continuing
                                      ? syntax->data.call.arguments
                                      : syntax->data.statement.expression;
    NLCheckedNodeId first = 0, previous = 0;
    for (size_t i = 0; i < count; ++i) {
        NLCheckedNodeId child = expression(check, operand);
        if (child == 0 || check->terminated)
            return child;
        if (first == 0)
            first = child;
        if (loop->replay_body && previous)
            view(check, previous)->next_argument = child;
        previous = child;
        results[i] = loop_operand(
            check, child, nl_syntax_node_view(operand)->span, continuing);
        if (check->status != NL_CHECK_OK)
            return 0;
        if (continuing && results[i].type != loop->types[i]) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                 "P14-CONTINUE-TYPE",
                 "continue value must have the exact parameter static type");
            return 0;
        }
        if (continuing)
            operand = nl_syntax_next_argument(operand);
    }
    const NLSemanticContext *entry = nl_control_state_context(loop->entry);
    if (continuing)
        for (size_t i = 0; i < loop->bindings; ++i)
            if (!entry->types[entry->bindings[i].view.type - 1].view.is_copy &&
                entry->bindings[i].view.availability !=
                    check->context->bindings[i].view.availability) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                     "P14-CONTINUE-AVAILABILITY",
                     "captured outer non-Copy availability must equal loop "
                     "entry");
                return 0;
            }
    if (!end_bindings(check, loop->bindings, syntax->span) ||
        !end_operands(check, loop, results, count, syntax->span))
        return 0;
    leave_borrowed_arms(check, loop->source_entry
                                   ? loop->source_entry->borrowed_arm
                                   : check->borrowed_arm);
    NLControlState *post = NULL;
    NLCheckStatus status =
        nl_control_state_project(loop->entry, check->context, &post);
    if (status != NL_CHECK_OK) {
        if (status == NL_CHECK_OUT_OF_MEMORY ||
            status == NL_CHECK_RESOURCE_LIMIT)
            (void)host(check, status, syntax->span);
        else
            fail(check, status, syntax->span, "P14-ITERATION-ESCAPE",
                 "iteration-local responsibility/dependency cannot survive "
                 "this edge");
        return 0;
    }
    /* Bind the real Break node before the owned exit is published.
     * On add/append failure the enclosing CHECK clone is destroyed intact. */
    NLCheckedNodeId control_node = 0;
    if (!continuing) {
        control_node = add(check, (NLCheckedNodeView){.kind = NL_CHECKED_BREAK,
                                                      .span = syntax->span,
                                                      .initializer = first,
                                                      .terminates = true});
        if (control_node == 0) {
            nl_control_state_destroy(post);
            return 0;
        }
        status = nl_control_source_break_append(
            &check->artifact->exits, loop->target, post, results[0],
            check->artifact, control_node, loop->source_parent);
    } else if (loop->stuttering || loop->current || loop->replay_body ||
               (!count && ordinary_loop_control(loop))) {
        control_node =
            add(check, (NLCheckedNodeView){.kind = NL_CHECKED_CONTINUE,
                                           .span = syntax->span,
                                           .initializer = first,
                                           .argument_count = count,
                                           .terminates = true});
        status = control_node ? nl_control_source_continue_append(
                                    &check->artifact->exits, loop->target, post,
                                    results, count, check->artifact,
                                    control_node, loop->source_parent)
                              : check->status;
    } else {
        status =
            nl_control_exit_append(&check->artifact->exits, NL_EXIT_CONTINUE,
                                   loop->target, post, results, count);
    }
    nl_control_state_destroy(post);
    if (!host(check, status, syntax->span))
        return 0;
    if (loop->normal_context != NULL) {
        if (continuing || loop->normal_context != check->context ||
            loop->normal_result.type != 0) {
            (void)host(check, NL_CHECK_INTERNAL_ERROR, syntax->span);
            return 0;
        }
        loop->normal_result = results[0];
    }
    check->terminated = true;
    check->returned = (NLCheckedResult){0};
    return continuing && !control_node
               ? add(check, (NLCheckedNodeView){.kind = NL_CHECKED_CONTINUE,
                                                .span = syntax->span,
                                                .initializer = first,
                                                .terminates = true})
               : control_node;
}

static bool loop_return_frame(Check *check, const LoopControl *loop,
                              const NLControlExitView *edge, NLSourceSpan span)
{
    const NLSemanticContext *a = nl_control_state_context(loop->entry);
    const NLSemanticContext *b =
        nl_control_state_context((NLControlState *)edge->state);
    if (!nl_control_target_same(edge->target, check->function_target))
        goto precision;
    /* The function boundary joins what the Returns of an ordinary body leave
     * in the places of the caller, the same as for a Return below an IF. */
    if (ordinary_loop_control(loop) &&
        joined_return_type(a, edge->values[0].type))
        return true;
    if (!flat_copy(a, edge->values[0].type))
        goto precision;
    for (size_t i = 0; i < check->function_place_floor; ++i)
        if (!same_place_frame(a->places[i], b->places[i]) ||
            a->places[i].current_value != b->places[i].current_value ||
            a->places[i].current_fact != b->places[i].current_fact)
            goto precision;
    for (size_t i = 0; i < check->function_scope_floor; ++i)
        if (!same_scope(a->scopes[i], b->scopes[i]))
            goto precision;
    if (a->region_count != 0 || a->domain_count != b->domain_count)
        goto precision;
    for (size_t i = 0; i < a->domain_count; ++i)
        if (a->domains[i].live != b->domains[i].live)
            goto precision;
    return true;
precision:
    loop_precision(check, span);
    return false;
}

/* A single lexical Break has no backedge and needs no cross-world phi. Check
 * this narrow source path ONCE in the enclosing transaction's working world.
 * Its owned inspection body is a snapshot of that execution, not a source of
 * caller IDs. Anything outside this cohort retains the existing P6/P14 path. */
static bool linear_break_source(Check *check, const NLSyntaxView *s)
{
    if (s->data.loop.count || check->loop || check->in_source_loan ||
        check->in_match_arm || check->capture_copy_body ||
        check->allocated_slice || check->artifact->if_parent ||
        check->artifact->node_join_parent)
        return false;
    const NLSyntaxView *block = nl_syntax_node_view(s->data.loop.body);
    if (!block || block->kind != NL_SYNTAX_BLOCK)
        return false;
    const NLSyntaxNode *item = block->data.block.items;
    const NLSyntaxView *first = nl_syntax_node_view(item);
    if (!first)
        return false;
    const NLSyntaxView *loan = NULL;
    if (first->kind == NL_SYNTAX_BINDING) {
        loan = nl_syntax_node_view(first->data.binding.initializer);
        item = nl_syntax_next_argument(item);
        first = nl_syntax_node_view(item);
        if (!first || first->kind != NL_SYNTAX_BREAK)
            return false;
        const NLSyntaxView *operand =
            nl_syntax_node_view(first->data.statement.expression);
        if (!operand || operand->kind != NL_SYNTAX_EXPR_NAME)
            return false;
    } else if (first->kind == NL_SYNTAX_BREAK) {
        loan = nl_syntax_node_view(first->data.statement.expression);
    } else {
        return false;
    }
    /* Items after this direct terminator are unreachable, including Continue.
     * The actual graph below must contain exactly this one normal exit. */
    return local_field_write_tail(loan) != NULL;
}

/* The same frame predicate consumes either one actual Change or the ordered
 * pair retained by the private current-cycle relation. No intermediate world
 * is invented: the first aggregate package remains in the checked history. */
static bool linear_break_frame_changes(const NLSemanticContext *a,
                                       const NLSemanticContext *b,
                                       const NLCheckedField *fields,
                                       size_t count)
{
    if (!fields || !count || count > 2)
        return false;
    const NLCheckedField *field = &fields[0], *last = &fields[count - 1];
    const NLPlaceId root = field->parent, child = field->child;
    if (!root || root > a->place_count || !child || child > a->place_count ||
        a->binding_count > b->binding_count ||
        a->place_count > b->place_count || a->value_count > b->value_count ||
        a->scope_count > b->scope_count || a->type_count > b->type_count ||
        a->domain_count != b->domain_count ||
        a->region_count != b->region_count ||
        a->occurrence_count != b->occurrence_count ||
        a->function_count != b->function_count)
        return false;
    const NLSemanticPlaceView r = a->places[root - 1], p = a->places[child - 1];
    if (!r.live || !r.implicit_local || !r.independent_root ||
        r.governing_domain || r.placement.region || r.parent_aggregate ||
        r.parent_sum || r.fixed_field_count != 2 || !r.type ||
        r.type > a->type_count || p.parent_aggregate != root ||
        p.parent_field_index != field->index || field->index >= 2 ||
        r.fixed_fields[field->index] != child || r.type != field->nominal ||
        p.type != field->type || field->access != NL_ACCESS_WRITE ||
        r.incarnation != field->parent_incarnation ||
        p.incarnation != field->child_incarnation ||
        r.current_fact != field->parent_fact ||
        p.current_fact != field->child_fact ||
        p.current_value != field->old_value)
        return false;
    const NLSemanticTypeView type = a->types[r.type - 1].view;
    if (type.kind != NL_TYPE_NOMINAL || !type.is_copy || !type.is_discardable ||
        type.field_count != 2 || a->types[r.type - 1].recursive_header)
        return false;
    const NLTypeId u8 = nl_semantic_core_type(a, NL_TYPE_U8);
    if (a->types[r.type - 1].field_types[0] != u8 ||
        a->types[r.type - 1].field_types[1] != u8 || p.type != u8)
        return false;
    if (count == 2) {
        if (!last->present || !last->dependency_compatible ||
            last->base != field->base || last->parent != root ||
            last->nominal != field->nominal || last->type != u8 ||
            last->index >= 2 || last->index == field->index ||
            last->child != r.fixed_fields[last->index] || !last->child ||
            last->child > a->place_count || last->child == child ||
            last->access != NL_ACCESS_WRITE ||
            last->parent_incarnation != r.incarnation ||
            last->parent_fact != field->parent_post_fact ||
            last->parent_post_fact <= field->parent_post_fact ||
            last->child_post_fact <= field->parent_post_fact ||
            last->parent_post_fact == last->child_post_fact ||
            field->new_value <= a->value_count ||
            last->new_value <= a->value_count)
            return false;
        const NLSemanticPlaceView other = a->places[last->child - 1];
        if (other.parent_aggregate != root ||
            other.parent_field_index != last->index || other.type != u8 ||
            other.incarnation != last->child_incarnation ||
            other.current_fact != last->child_fact ||
            other.current_value != last->old_value ||
            b->places[last->child - 1].current_fact != last->child_post_fact ||
            b->places[last->child - 1].current_value != last->new_value)
            return false;
    }
    const NLSemanticPlaceView post = b->places[root - 1],
                              changed = b->places[child - 1];
    if (post.current_fact != last->parent_post_fact ||
        changed.current_fact != field->child_post_fact ||
        post.current_fact <= a->last_value_fact ||
        changed.current_fact <= a->last_value_fact ||
        changed.current_value != field->new_value)
        return false;
    for (size_t i = 0; i < a->place_count; ++i) {
        const NLSemanticPlaceView x = a->places[i], y = b->places[i];
        if (!same_place_frame(x, y) ||
            x.payload_occurrence != y.payload_occurrence ||
            ((i + 1 != root && i + 1 != child &&
              (count == 1 || i + 1 != last->child)) &&
             (x.current_value != y.current_value ||
              x.current_fact != y.current_fact)))
            return false;
    }
    for (size_t i = 0; i < a->binding_count; ++i) {
        const NLBindingEntry x = a->bindings[i], y = b->bindings[i];
        if (x.hidden != y.hidden || strcmp(x.name, y.name) ||
            x.view.availability != y.view.availability ||
            x.view.type != y.view.type || x.view.place != y.view.place ||
            y.view.value !=
                (x.view.place == root ? post.current_value : x.view.value))
            return false;
    }
    const NLValueId aggregate = r.current_value;
    if (!aggregate || aggregate > a->value_count)
        return false;
    const NLValueId next = post.current_value;
    if (!next || next > b->value_count ||
        b->values[next - 1].carrier != NL_CARRIER_PLACE ||
        b->values[next - 1].owner_place != root ||
        b->values[next - 1].field_count != 2 ||
        b->values[aggregate - 1].carrier != NL_CARRIER_ENDED)
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLPlaceId member = r.fixed_fields[i];
        if (!member || member > a->place_count)
            return false;
        const NLValueId old = a->places[member - 1].current_value,
                        now = b->places[member - 1].current_value;
        if (!old || old > a->value_count || !now || now > b->value_count ||
            b->values[next - 1].fields[i] != now ||
            b->values[now - 1].aggregate_owner != next ||
            b->values[now - 1].carrier != NL_CARRIER_AGGREGATE)
            return false;
        if (member != child && (count == 1 || member != last->child)) {
            NLSemanticValueView sibling = b->values[now - 1];
            sibling.aggregate_owner = aggregate;
            if (now != old || !nl_node_value_same(a->values[old - 1], sibling))
                return false;
        }
    }
    if (count == 2) {
        size_t intermediate = 0;
        for (size_t i = a->value_count; i < b->value_count; ++i) {
            const NLSemanticValueView middle = b->values[i];
            if (middle.type == r.type && middle.field_count == 2 &&
                middle.carrier == NL_CARRIER_ENDED && !middle.owner_place &&
                !middle.aggregate_owner &&
                middle.fields[field->index] == field->new_value &&
                middle.fields[last->index] == last->old_value)
                ++intermediate;
        }
        /* First store preserves the second child; the final canonical root
         * above preserves first.new while installing second.new. IDs and
         * ordered parent facts, never coincident u8 bits, connect the steps. */
        if (intermediate != 1)
            return false;
    }
    for (size_t i = 0; i < a->value_count; ++i) {
        NLSemanticValueView x = a->values[i], y = b->values[i];
        /* Only the original aggregate and its two owned scalar packages are
         * transferred by the actual Change. Every ambient package, including
         * affine A/D/Backing and Unknown dependencies, must remain exact. */
        if (i + 1 == aggregate || i + 1 == a->values[aggregate - 1].fields[0] ||
            i + 1 == a->values[aggregate - 1].fields[1])
            continue;
        if (!nl_node_value_same(x, y))
            return false;
    }
    for (size_t i = 0; i < a->scope_count; ++i)
        if (!same_scope(a->scopes[i], b->scopes[i]))
            return false;
    for (size_t i = a->scope_count; i < b->scope_count; ++i)
        if (b->scopes[i].active)
            return false;
    for (size_t i = 0; i < a->domain_count; ++i)
        if (a->domains[i].live != b->domains[i].live ||
            a->domains[i].value != b->domains[i].value)
            return false;
    for (size_t i = 0; i < a->region_count; ++i)
        if (!same_region(&a->regions[i], &b->regions[i]))
            return false;
    for (size_t i = a->binding_count; i < b->binding_count; ++i)
        if (!b->bindings[i].hidden ||
            b->bindings[i].view.availability != NL_CONSUMED)
            return false;
    for (size_t i = a->place_count; i < b->place_count; ++i)
        if (b->places[i].live)
            return false;
    return true;
}

static bool linear_break_frame(const NLSemanticContext *a,
                               const NLSemanticContext *b,
                               const NLCheckedField *field)
{
    return linear_break_frame_changes(a, b, field, 1);
}

/* The source constructor may inspect its just-checked definition body,
 * which is discarded after registration. It does not mint an actual Copy
 * receipt. Consumers (and actual invocations) require the completed actual
 * caller's existing public Copy validator, including parameter substitution.
 * Both routes use the same old-result def-use and outer frame relation. */
typedef struct {
    NLCheckedField field;
    const NLCheckedNodeView *incoming;
    NLCheckedNodeId call;
} LinearBreakEffect;
static NLCheckStatus linear_break_effect(const NLCheckedFragment *f,
                                         const NLSemanticContext *c,
                                         const NLCheckedNodeView *loan,
                                         bool definition,
                                         LinearBreakEffect *out)
{
    const NLCheckStatus invalid = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLCheckedNodeView *inner = nl_checked_node_view(f, loan->initializer);
    const NLCheckedNodeView *op =
        inner ? nl_checked_node_view(f, inner->tail) : NULL;
    const NLCheckedNodeView *ref =
        op ? nl_checked_node_view(f, op->first_argument) : NULL;
    const NLCheckedNodeView *incoming =
        ref ? nl_checked_node_view(f, ref->next_argument) : NULL;
    if (!inner || inner->kind != NL_CHECKED_BLOCK || inner->item_count || !op ||
        op->argument_count != 2 || !ref || !incoming ||
        incoming->next_argument || ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->symbol != loan->loan.ref_symbol || op->result_count != 1 ||
        op->type != nl_semantic_core_type(c, NL_TYPE_U8))
        return invalid;
    if (op->kind == NL_CHECKED_REPLACE) {
        *out = (LinearBreakEffect){.field = op->field, .incoming = incoming};
        return NL_CHECK_OK;
    }
    if (op->kind != NL_CHECKED_REGISTERED_CALL || !op->body_backed ||
        op->terminates || !c->functions || !op->function ||
        op->function > c->function_count || f->body_count != 1 || f->arm_count)
        return invalid;
    const NLCheckedFragment *body = nl_checked_call_body(f, inner->tail);
    const NLFunctionEntry *fn = &c->functions[op->function - 1];
    if (!body || !fn->body || body->body_owner != fn->body ||
        body->source != fn->body->source ||
        fn->kind != NL_CHECKED_REGISTERED_CALL || fn->result != op->type ||
        fn->count != 2 || !fn->parameters || fn->caller_effects ||
        fn->hidden_dependencies || fn->owner_receiver || body->body_count ||
        body->arm_count)
        return invalid;
    NLCopyBodyView view = {
        .body = body, .root = body->root, .result = op->results[0]};
    NLCopyBodyEventView event = {0};
    NLCopyBodyParameters parameters = {0};
    if (definition) {
        /* No actual-call issuer is enabled for a symbolic definition. Inspect
         * only this CHECK-owned, single-Change body and its ended fresh
         * formals. */
        for (size_t n = 1; n <= body->count; ++n) {
            const NLCheckedNodeView *v = nl_checked_node_view(body, n);
            if (v->kind == NL_CHECKED_REPLACE) {
                if (event.node)
                    return invalid;
                event.node = n;
                event.field = v->field;
            }
        }
    } else {
        if (!nl_checked_copy_body_view(f, inner->tail, &view) ||
            !nl_checked_copy_body_parameters(f, inner->tail, &parameters))
            return invalid;
        NLCheckStatus status =
            nl_checked_copy_body_validate(f, inner->tail, &view);
        if (status != NL_CHECK_OK)
            return status;
        if (view.event_count != 1 ||
            !nl_checked_copy_body_event(f, inner->tail, 0, &event) ||
            event.kind != NL_COPY_BODY_CHANGE ||
            parameters.arguments[0] != op->first_argument ||
            parameters.arguments[1] != ref->next_argument)
            return invalid;
    }
    const NLCheckedNodeView *change = nl_checked_node_view(body, event.node);
    const NLCheckedNodeView *formal =
        change ? nl_checked_node_view(body, change->first_argument) : NULL;
    const NLCheckedNodeView *fresh =
        formal ? nl_checked_node_view(body, formal->next_argument) : NULL;
    if (!change || change->kind != NL_CHECKED_REPLACE ||
        change->argument_count != 2 || change->result_count != 1 || !formal ||
        formal->kind != NL_CHECKED_IDENTIFIER || !fresh ||
        fresh->kind != NL_CHECKED_IDENTIFIER || fresh->next_argument ||
        !event.field.present || !copy_old_result(&view, &event, op->type))
        return invalid;
    if (definition) {
        const NLSymbolId symbols[2] = {formal->symbol, fresh->symbol};
        const NLCheckedNodeView *args[2] = {ref, incoming};
        if (fn->body->count != 2 || !fn->body->parameter_names[0] ||
            !fn->body->parameter_names[1] || !fn->parameters[0] ||
            fn->parameters[0] > c->type_count ||
            fn->parameters[1] != op->type || symbols[0] == symbols[1])
            return invalid;
        NLSemanticTypeView type = c->types[fn->parameters[0] - 1].view;
        if (type.kind != NL_TYPE_REF || type.target != op->type ||
            type.access != NL_ACCESS_WRITE || type.is_exclusive)
            return invalid;
        for (size_t j = 0; j < 2; ++j) {
            NLSymbolId id = symbols[j];
            if (!id || id > c->binding_count || args[j]->result_count != 1 ||
                c->bindings[id - 1].view.type != fn->parameters[j] ||
                c->bindings[id - 1].view.value != args[j]->results[0].value ||
                !c->bindings[id - 1].hidden ||
                c->bindings[id - 1].view.availability != NL_CONSUMED ||
                strcmp(c->bindings[id - 1].name, fn->body->parameter_names[j]))
                return invalid;
        }
    } else if (formal->symbol != parameters.parameters[0] ||
               fresh->symbol != parameters.parameters[1] ||
               event.result != change->results[0].value ||
               event.incoming != event.field.new_value) {
        return invalid;
    }
    *out = (LinearBreakEffect){
        .field = event.field, .incoming = incoming, .call = inner->tail};
    return NL_CHECK_OK;
}

static NLCheckStatus
linear_break_relation(const NLCheckedFragment *f, const NLSemanticContext *c,
                      const NLControlState *entry_state,
                      const NLControlTarget *target, NLCheckedResult result,
                      bool definition, LinearBreakEffect *effect,
                      const NLCheckedFragment *cyclic_parent)
{
    const NLSemanticContext *entry =
        nl_control_state_context((NLControlState *)entry_state);
    if (!(cyclic_parent ? nl_control_source_terminal_valid(
                              f, target, NL_EXIT_BREAK, cyclic_parent)
                        : nl_control_source_break_body_valid(f, target)))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLControlExitView *e = nl_control_exit_view(f->exits, 0);
    const NLSemanticContext *post =
        nl_control_state_context((NLControlState *)e->state);
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root),
                            *br = nl_checked_node_view(f, e->source_node),
                            *operand = nl_checked_node_view(f, br->initializer);
    if (cyclic_parent)
        root = nl_checked_node_view(f, root->initializer);
    const NLCheckedNodeView *first = nl_checked_node_view(f, root->first_item);
    const NLCheckedNodeView *loan = NULL;
    if (root->item_count == 2 && first->kind == NL_CHECKED_BINDING &&
        first->next_item == e->source_node &&
        operand->kind == NL_CHECKED_IDENTIFIER &&
        operand->symbol == first->symbol &&
        operand->value_use == NL_VALUE_COPIED) {
        loan = nl_checked_node_view(f, first->initializer);
    } else if (root->item_count == 1 && root->first_item == e->source_node) {
        loan = operand;
    }
    if (!loan || loan->kind != NL_CHECKED_LOAN_HEADER ||
        !loan->loan.implicit_local || loan->loan.from_ptr ||
        loan->loan.access != NL_ACCESS_WRITE ||
        !loan->loan.body_nonescape_proved ||
        !loan->loan.normal_result_forwarded || !loan->loan.scope ||
        loan->loan.scope > c->scope_count ||
        c->scopes[loan->loan.scope - 1].active)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLCheckedNodeView *inner = nl_checked_node_view(f, loan->initializer);
    if (!inner || inner->kind != NL_CHECKED_BLOCK || inner->item_count)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    LinearBreakEffect transfer;
    NLCheckStatus status =
        linear_break_effect(f, c, loan, definition, &transfer);
    if (status != NL_CHECK_OK)
        return status;
    const NLCheckedNodeView *op = nl_checked_node_view(f, inner->tail);
    const NLCheckedField field = transfer.field;
    if (!field.present || !field.dependency_compatible ||
        loan->loan.place != field.child || loan->field.parent != field.parent ||
        loan->field.child != field.child ||
        loan->field.parent_fact != field.parent_fact ||
        loan->field.child_fact != field.child_fact ||
        (!transfer.call && op->results[0].value != field.old_value) ||
        e->values[0].value != result.value ||
        e->values[0].type != result.type ||
        !linear_break_frame(entry, c, &field) ||
        !linear_break_frame(entry, post, &field))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    size_t loans = 0, changes = 0, breaks = 0;
    for (size_t i = 1; i <= f->count; ++i) {
        switch (nl_checked_node_view(f, i)->kind) {
        case NL_CHECKED_LOAN_HEADER:
            ++loans;
            break;
        case NL_CHECKED_REPLACE:
            if (transfer.call)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            ++changes;
            break;
        case NL_CHECKED_REGISTERED_CALL:
            if (i != transfer.call)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            ++changes;
            break;
        case NL_CHECKED_BREAK:
            ++breaks;
            break;
        case NL_CHECKED_BLOCK:
        case NL_CHECKED_IDENTIFIER:
        case NL_CHECKED_BINDING:
        case NL_CHECKED_RECEIVER:
        case NL_CHECKED_U8_LITERAL:
            break;
        case NL_CHECKED_IF_ARM:
            if (!cyclic_parent || i != f->root)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            break;
        default:
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        }
    }
    if (loans != 1 || changes != 1 || breaks != 1 ||
        result.type != nl_semantic_core_type(c, NL_TYPE_U8) || !result.value ||
        result.value > c->value_count || !field.old_value ||
        field.old_value > entry->value_count)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLSemanticValueView r = c->values[result.value - 1],
                              old = entry->values[field.old_value - 1];
    if (r.type != result.type || r.carrier != NL_CARRIER_LOOSE ||
        r.dependencies != NL_DEPENDENCY_FREE || r.value_dependency_count ||
        old.dependencies != NL_DEPENDENCY_FREE || old.value_dependency_count ||
        r.scalar_known != old.scalar_known ||
        (r.scalar_known && r.scalar_value != old.scalar_value) ||
        post->binding_count != entry->binding_count ||
        post->place_count != entry->place_count ||
        post->scope_count != entry->scope_count ||
        post->value_count != c->value_count)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    /* rho is the constructor-known prefix projection of this very execution.
     * It is checked as a relation; no caller state/result is read from post. */
    for (size_t i = 0; i < post->value_count; ++i)
        if (!nl_node_value_same(post->values[i], c->values[i]))
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    for (size_t i = 0; i < post->place_count; ++i)
        if (!same_place_frame(post->places[i], c->places[i]) ||
            post->places[i].current_value != c->places[i].current_value ||
            post->places[i].current_fact != c->places[i].current_fact)
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (effect)
        *effect = transfer;
    return NL_CHECK_OK;
}

/* Constructor obligations stay at the real source-check boundary. The
 * consumer calls the same relation directly, never fabricating Check flags. */
static NLCheckStatus linear_break_graph(Check *body, const LoopControl *loop)
{
    if (!body->terminated || body->status != NL_CHECK_OK ||
        loop->normal_context != body->context)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    return linear_break_relation(body->artifact, body->context, loop->entry,
                                 loop->target, loop->normal_result,
                                 body->definition, NULL, NULL);
}

/* Retain only evidence of the actual source CHECK transaction. These records
 * are private, owner-bound, and never reconstructed from challenged S/X IDs.
 * The existing A relation remains the single semantic kernel at issuance and
 * at consumption. Its ghost recheck emits no source operation. */
struct NLStutterProof;
static void destroy_stutter_cycle(struct NLStutterProof *);
struct NLCurrentLoopProof;
static void destroy_current_cycle(struct NLCurrentLoopProof *);
typedef struct NLLinearBreakProof {
    struct NLLinearBreakProof *next;
    const NLCheckedFragment *owner, *root, *body;
    const NLCheckedFragment *caller;
    NLCheckedNodeId outer_call;
    bool copy_callee;
    const NLSemanticContext *world;
    const NLSource *source;
    NLFunctionBody *plan;
    NLSyntaxTree *syntax;
    /* Borrowed from the actual canonical call child, never a new issuer. */
    const NLFunctionBody *callee_plan;
    const NLSyntaxTree *callee_syntax;
    const NLSource *callee_source;
    const char *callee_names[2];
    NLCheckedNodeId loop, call, parent_root, body_root, root_root;
    size_t function;
    NLControlState *entry;
    NLSemanticContext *post, *final;
    NLCopyCallAnchor post_anchor, final_anchor, exit_anchor;
    const NLControlState *exit_state; /* canonical body owns this handle */
    const NLSemanticContext *exit_world;
    NLSemanticContext exit_storage; /* nonowning origin bases/counts */
    NLCheckedResult result;
    const NLControlTarget *target; /* owned by the canonical body exit */
    NLCheckedNodeView *parent_nodes, *body_nodes, *root_nodes;
    const NLCheckedNodeView *parent_origin, *body_origin, *root_origin;
    size_t parent_count, body_count, root_count;
    NLSemanticContext final_storage, body_storage; /* nonowning bases/counts */
    bool sealed;
    struct NLStutterProof *cycle;
    struct NLCurrentLoopProof *current_cycle;
} NLLinearBreakProof;
static const NLCheckedFragment *stutter_graph(const NLLinearBreakProof *);
static bool save_stutter_graph(Check *, NLCheckedNodeId,
                               struct NLStutterProof *, NLSourceSpan);
static NLCheckStatus seal_stutter_cycle(NLLinearBreakProof *);
static NLCheckStatus validate_stutter_cycle(const NLLinearBreakProof *,
                                            NLLinearBreakView *);
static bool stutter_scalar(const NLLinearBreakProof *);
static NLCheckStatus validate_scalar_cycle(const NLLinearBreakProof *,
                                           const NLCheckedFragment *,
                                           NLLinearBreakView *);
static NLCheckStatus seal_current_cycle(NLLinearBreakProof *);
static NLCheckStatus validate_current_cycle(const NLLinearBreakProof *,
                                            const NLCheckedFragment *,
                                            NLLinearBreakView *);
static bool current_copy_cycle(const NLLinearBreakProof *);
static bool current_copy_prefix_frame(const Check *,
                                      const NLLinearBreakProof *);
static bool current_copy_pair(const NLLinearBreakProof *,
                              const NLLinearBreakProof *);
static bool current_wrapper_prefix(const Check *);
static bool current_wrapper_calls(const NLLinearBreakProof *,
                                  const NLCheckedFragment *);
static bool current_wrapper_original(const NLLinearBreakProof *,
                                     const NLCheckedFragment *);

static bool current_old_tail(const NLCheckedFragment *f, NLCheckedNodeId loop)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, f->root);
    if (!root || root->kind != NL_CHECKED_BLOCK || root->terminates)
        return false;
    NLCheckedNodeId id = root->tail;
    for (size_t step = 0; step < f->count; ++step) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        if (!n)
            return false;
        if (id == loop)
            return n->kind == NL_CHECKED_LOOP;
        if (n->kind != NL_CHECKED_IDENTIFIER || n->value_use != NL_VALUE_COPIED)
            return false;
        NLCheckedNodeId binding = 0;
        for (size_t i = 0; i < f->count; ++i)
            if (f->nodes[i].kind == NL_CHECKED_BINDING &&
                f->nodes[i].symbol == n->symbol) {
                if (binding)
                    return false;
                binding = f->nodes[i].initializer;
            }
        if (!binding)
            return false;
        id = binding;
    }
    return false;
}

static void destroy_linear_breaks(NLCheckedFragment *f)
{
    NLLinearBreakProof *p = f->linear_breaks;
    while (p) {
        NLLinearBreakProof *next = p->next;
        destroy_stutter_cycle(p->cycle);
        destroy_current_cycle(p->current_cycle);
        nl_control_state_destroy(p->entry);
        nl_semantic_destroy(p->post);
        nl_semantic_destroy(p->final);
        nl_copy_state_destroy(&p->post_anchor);
        nl_copy_state_destroy(&p->final_anchor);
        nl_copy_state_destroy(&p->exit_anchor);
        free(p->parent_nodes);
        free(p->body_nodes);
        free(p->root_nodes);
        free(p);
        p = next;
    }
    f->linear_breaks = NULL;
}

/* Producer-only prefix: the preceding actual invocation has returned a
 * dependency-free Copy and ended every local loan/original. The enclosing
 * caller is still being built, so no final current validator is called here.
 * Its real custody result seal and per-child records are already present. */
static bool current_copy_prefix(const Check *c)
{
    const NLCheckedFragment *parent = c->caller->artifact;
    if (!parent->body_count)
        return true;
    if (parent->body_count != 1 || !parent->bodies || !parent->body_calls)
        return false;
    const NLCheckedNodeId id = parent->body_calls[0];
    const NLCheckedFragment *f = nl_checked_call_body(parent, id);
    const NLCheckedNodeView *call = nl_checked_node_view(parent, id);
    if (!f || f != parent->bodies[0] || id == c->body_call || !call ||
        !nl_h_custody_result_valid(parent, id) ||
        call->kind != NL_CHECKED_REGISTERED_CALL || !call->body_backed ||
        call->function != c->body_function || call->terminates ||
        call->result_count != 1)
        return false;
    const NLCopyBodyProof *copy = f->copy_body;
    const NLLinearBreakProof *p = f->linear_breaks;
    const NLSemanticContext *w = c->context;
    const NLTypeId u8 = nl_semantic_core_type(w, NL_TYPE_U8);
    if (!copy || !copy->sealed || copy->formal_write || copy->owner != f ||
        copy->caller != parent || copy->call != id ||
        copy->view.function != c->body_function || !copy->exit ||
        !copy->first || copy->first->view.kind != NL_COPY_BODY_INITIALIZE ||
        !p || p->next || !p->copy_callee || !p->current_cycle ||
        p->owner != f || p->caller != parent || p->call != id ||
        p->root != c->origin_root || p->outer_call != c->origin_call ||
        p->loop != copy->current_loop || !current_copy_cycle(p) ||
        !current_old_tail(f, p->loop) ||
        f->body_owner != c->artifact->body_owner || call->type != u8 ||
        copy->view.result.type != u8 ||
        call->results[0].value != copy->view.result.value ||
        !nl_copy_plain(w, copy->view.result.value, u8) ||
        c->function_place_floor > w->place_count ||
        c->function_binding_floor > w->binding_count ||
        c->function_scope_floor > w->scope_count)
        return false;
    if (copy->readonly_parameter) {
        if (!c->readonly_u8_parameter || call->argument_count != 1 ||
            call->first_argument != copy->readonly_argument)
            return false;
    } else if (c->readonly_u8_parameter || call->argument_count ||
               call->first_argument)
        return false;
    const NLPlaceId original = copy->first->view.field.parent;
    if (!original || original > c->function_place_floor)
        return false;
    const NLPlaceId places[3] = {original, copy->first->post[0].fixed_fields[0],
                                 copy->first->post[0].fixed_fields[1]};
    for (size_t i = 0; i < 3; ++i) {
        if (!places[i] || places[i] > c->function_place_floor)
            return false;
        const NLSemanticPlaceView v = w->places[places[i] - 1];
        if (v.live || v.current_value || v.current_fact ||
            v.incarnation != copy->first->post[i].incarnation)
            return false;
    }
    for (size_t i = 0; i < c->function_scope_floor; ++i)
        if (w->scopes[i].active)
            return false;
    return current_copy_prefix_frame(c, p);
}

/* Actual main()->inner(), or one zero/one-u8 Copy wrapper in that path.
 * The original program root and every call slot remain unchanged. */
static bool current_copy_callee(const Check *c)
{
    if (!c->capture_copy_body || c->definition || !c->caller ||
        !c->caller->caller || c->origin_root->function_target ||
        !c->body_call ||
        c->function_result != nl_semantic_core_type(c->context, NL_TYPE_U8) ||
        !c->artifact->copy_body || c->artifact->copy_body->formal_write)
        return false;
    const Check *outer_frame = c->caller;
    const bool direct = outer_frame->caller->artifact == c->origin_root &&
                        outer_frame->artifact == c->origin_invocation &&
                        outer_frame->function_result == 1;
    const Check *main_frame = outer_frame->caller;
    const bool wrapper =
        !direct && main_frame->caller &&
        main_frame->caller->artifact == c->origin_root &&
        main_frame->artifact == c->origin_invocation &&
        main_frame->function_result == 1 &&
        outer_frame->function_result == c->function_result &&
        outer_frame->capture_copy_body && outer_frame->artifact->copy_body &&
        !outer_frame->artifact->copy_body->formal_write &&
        !outer_frame->artifact->body_count &&
        (!main_frame->artifact->body_count || current_wrapper_prefix(c));
    if (!direct && !wrapper)
        return false;
    const NLCopyBodyProof *copy = c->artifact->copy_body;
    if (copy->view.event_count != 1 || !copy->first ||
        copy->first != copy->last ||
        copy->first->view.kind != NL_COPY_BODY_INITIALIZE)
        return false;
    const NLSemanticContext *w = c->context;
    if (!w->functions || !c->body_function ||
        c->body_function > w->function_count || !c->caller->body_function ||
        c->caller->body_function > w->function_count)
        return false;
    const NLFunctionEntry *fn = &w->functions[c->body_function - 1],
                          *outer = &w->functions[c->caller->body_function - 1];
    const bool readonly = copy->readonly_parameter != 0;
    return fn->body == c->artifact->body_owner &&
           (readonly ? (fn->count == 1 && fn->parameters &&
                        fn->parameters[0] == c->function_result &&
                        copy->readonly_parameter == c->readonly_u8_parameter)
                     : (!fn->count && !fn->parameters)) &&
           !fn->caller_effects && !fn->hidden_dependencies &&
           !fn->owner_receiver &&
           outer->body == c->caller->artifact->body_owner &&
           (wrapper && outer_frame->readonly_u8_parameter
                ? (outer->count == 1 && outer->parameters &&
                   outer->parameters[0] == c->function_result &&
                   outer_frame->artifact->copy_body->readonly_parameter ==
                       outer_frame->readonly_u8_parameter)
                : (!outer->count && !outer->parameters)) &&
           outer->result == (wrapper ? c->function_result : 1) &&
           (!wrapper || readonly) && !outer->caller_effects &&
           !outer->hidden_dependencies && !outer->owner_receiver &&
           current_copy_prefix(c);
}

/* A bounded completed caller authenticates both exact BODY slots. Each child
 * retains its own current/Copy record and final seal; a common function plan
 * is only a further restriction, never a substitute for either witness. */
static bool linear_copy_calls(const NLLinearBreakProof *p, bool sealed)
{
    const NLCheckedFragment *caller = p->caller;
    if (!caller || !caller->body_count || caller->body_count > 2 ||
        !caller->bodies || !caller->body_calls)
        return false;
    bool found = false;
    const NLLinearBreakProof *previous = NULL;
    for (size_t i = 0; i < caller->body_count; ++i) {
        const NLCheckedNodeId id = caller->body_calls[i];
        const NLCheckedFragment *f = nl_checked_call_body(caller, id);
        const NLCheckedNodeView *call = nl_checked_node_view(caller, id);
        if (!f || f != caller->bodies[i] || !call ||
            !nl_h_custody_result_valid(caller, id) ||
            call->kind != NL_CHECKED_REGISTERED_CALL || !call->body_backed ||
            call->function != p->function || call->terminates ||
            call->result_count != 1)
            return false;
        const NLLinearBreakProof *q = f->linear_breaks;
        const NLCopyBodyProof *copy = f->copy_body;
        if (!copy || (copy->readonly_parameter
                          ? (call->argument_count != 1 ||
                             call->first_argument != copy->readonly_argument)
                          : (call->argument_count || call->first_argument)))
            return false;
        if (!q || q->next || !q->copy_callee || !q->current_cycle ||
            q->owner != f || q->root != p->root || q->caller != caller ||
            q->outer_call != p->outer_call || q->call != id ||
            q->function != p->function || q->plan != p->plan ||
            (sealed && !q->sealed) || !copy || !copy->sealed ||
            copy->owner != f || copy->caller != caller || copy->call != id ||
            copy->view.function != p->function ||
            copy->current_loop != q->loop ||
            copy->view.result.type != call->type ||
            copy->view.result.value != call->results[0].value ||
            (caller->body_count == 2 &&
             (!current_copy_cycle(q) || !current_old_tail(f, q->loop))))
            return false;
        for (size_t j = 0; j < i; ++j)
            if (caller->body_calls[j] == id || caller->bodies[j] == f)
                return false;
        if (previous && !current_copy_pair(previous, q))
            return false;
        previous = q;
        found |= q == p && f == p->owner && id == p->call;
    }
    return found;
}

static const NLCheckedFragment *linear_call_owner(const NLLinearBreakProof *p)
{
    if (!p->copy_callee)
        return p->root;
    if (!p->caller || p->caller == p->root || !linear_copy_calls(p, true) ||
        !nl_h_custody_result_valid(p->root, p->outer_call) ||
        !nl_h_custody_result_valid(p->caller, p->call))
        return NULL;
    const NLCheckedNodeView *outer =
        nl_checked_node_view(p->root, p->outer_call);
    const NLCheckedFragment *main =
        nl_checked_call_body(p->root, p->outer_call);
    if (main != p->caller) {
        if (!main || !nl_copy_body_forward_origin(p->caller))
            return NULL;
        const NLCopyBodyProof *wrapper = p->caller->copy_body;
        if (wrapper->caller != main || wrapper->current_call != p->call ||
            main->arm_count ||
            (main->body_count != 1 && !current_wrapper_calls(p, main)))
            return NULL;
        for (size_t i = 0; i < main->count; ++i)
            if (main->nodes[i].kind == NL_CHECKED_AGGREGATE &&
                !current_wrapper_original(p, main))
                return NULL;
    }
    return main && outer && outer->kind == NL_CHECKED_REGISTERED_CALL &&
                   outer->body_backed && !outer->argument_count &&
                   !outer->first_argument && outer->type == 1 &&
                   !outer->result_count && !outer->terminates
               ? p->caller
               : NULL;
}

static bool linear_callable(const NLLinearBreakProof *p,
                            const NLSemanticContext *c)
{
    if (!c || !c->functions || !p->function || p->function > c->function_count)
        return false;
    const NLFunctionEntry *fn = &c->functions[p->function - 1];
    return fn->kind == NL_CHECKED_REGISTERED_CALL && fn->body == p->plan &&
           (p->copy_callee && p->owner->copy_body &&
                    p->owner->copy_body->readonly_parameter
                ? (fn->count == 1 && fn->parameters)
                : (fn->count == 0 && !fn->parameters)) &&
           fn->result ==
               (p->copy_callee ? nl_semantic_core_type(c, NL_TYPE_U8) : 1) &&
           !fn->caller_effects && !fn->hidden_dependencies &&
           !fn->owner_receiver &&
           (!p->post ||
            (fn->name && p->post->functions[p->function - 1].name &&
             !strcmp(fn->name, p->post->functions[p->function - 1].name))) &&
           p->plan->syntax == p->syntax && p->plan->source == p->source &&
           p->plan->count == fn->count;
}

static NLCheckStatus retain_current_break(Check *check, LoopControl *loop,
                                          NLCheckedNodeId id,
                                          const NLCheckedFragment *body,
                                          struct NLStutterProof *cycle,
                                          NLCheckedNodeId current_pure_call,
                                          bool copy_callee)
{
    /* First native cohort: an actual direct zero-argument unit invocation,
     * ordinary local T storage. Definitions/arms/nested calls and H worlds
     * keep their existing CHECK behavior without acquiring this consumer. */
    if ((!copy_callee &&
         (check->definition || !check->caller ||
          check->origin_root->function_target ||
          check->caller->artifact != check->origin_root ||
          check->artifact != check->origin_invocation ||
          check->context->region_count || check->context->domain_count ||
          check->context->occurrence_count || check->function_result != 1)) ||
        (copy_callee && !current_copy_callee(check)))
        return NL_CHECK_OK;
    if (!check->context->functions || !check->body_function ||
        check->body_function > check->context->function_count)
        return NL_CHECK_OK;
    const NLFunctionEntry *fn =
        &check->context->functions[check->body_function - 1];
    if ((!(copy_callee && check->readonly_u8_parameter) &&
         (fn->count || fn->parameters)) ||
        fn->caller_effects || fn->hidden_dependencies || fn->owner_receiver)
        return NL_CHECK_OK;
    NLLinearBreakProof *p = calloc(1, sizeof(*p));
    if (!p)
        return NL_CHECK_OUT_OF_MEMORY;
    p->next = check->artifact->linear_breaks;
    p->cycle = cycle;
    check->artifact->linear_breaks = p;
    check->artifact->destroy_linear_breaks = destroy_linear_breaks;
    p->owner = check->artifact;
    p->root = check->origin_root;
    p->copy_callee = copy_callee;
    p->caller = check->caller->artifact;
    p->outer_call = copy_callee ? check->origin_call : 0;
    p->body = body;
    p->world = check->artifact->context;
    p->source = check->source;
    p->plan = check->artifact->body_owner;
    p->syntax = p->plan ? p->plan->syntax : NULL;
    p->function = check->body_function;
    p->call = copy_callee ? check->body_call : check->origin_call;
    p->loop = id;
    p->result = loop->normal_result;
    p->target = loop->target;
    p->entry = loop->entry;
    loop->entry = NULL; /* private record now owns the genuine E checkpoint */
    if (!p->plan || !linear_callable(p, check->context))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    for (size_t i = 1; i <= body->count; ++i) {
        const NLCheckedNodeView *call = nl_checked_node_view(body, i);
        /* Only this actual call has already passed the current relation.
         * Its complete body/arms/signatures are sealed by that relation;
         * it is not the older two-argument stateful Copy helper below. */
        if (call->kind != NL_CHECKED_REGISTERED_CALL || i == current_pure_call)
            continue;
        const NLCheckedFragment *callee = nl_checked_call_body(body, i);
        if (p->callee_plan || !callee || !callee->body_owner ||
            callee->body_owner->count != 2)
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        p->callee_plan = callee->body_owner;
        p->callee_syntax = p->callee_plan->syntax;
        p->callee_source = callee->source;
        for (size_t j = 0; j < 2; ++j) {
            p->callee_names[j] = p->callee_plan->parameter_names[j];
            if (!p->callee_names[j])
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        }
    }
    NLCheckStatus status = nl_sem_clone(check->context, &p->post);
    if (status == NL_CHECK_OK)
        status = nl_copy_state_anchor(p->post, &p->post_anchor);
    if (status == NL_CHECK_OK) {
        const NLControlExitView *e = nl_control_exit_view(body->exits, 0);
        p->exit_state = e->state;
        p->exit_world = nl_control_state_context((NLControlState *)e->state);
        p->exit_storage = *p->exit_world;
        status = nl_copy_state_anchor(p->exit_world, &p->exit_anchor);
    }
    return status;
}

static NLCheckStatus retain_linear_break(Check *check, LoopControl *loop,
                                         NLCheckedNodeId id,
                                         const NLCheckedFragment *body,
                                         struct NLStutterProof *cycle)
{
    return retain_current_break(check, loop, id, body, cycle, 0, false);
}

static NLCheckStatus linear_seal_graph(const NLCheckedFragment *f,
                                       NLCheckedNodeView **out)
{
    if (!f->count || f->count > NL_SEMANTIC_MAX_ENTRIES || !f->nodes)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    *out = malloc(f->count * sizeof(**out));
    if (!*out)
        return NL_CHECK_OUT_OF_MEMORY;
    memcpy(*out, f->nodes, f->count * sizeof(**out));
    return NL_CHECK_OK;
}

/* All allocations are before the enclosing semantic commit. Canonical
 * membership/count checks precede any display-array traversal. */
static NLCheckStatus seal_linear_tree(NLCheckedFragment *root,
                                      NLCheckedFragment *f,
                                      const NLSemanticContext *final,
                                      size_t depth)
{
    if (depth > NL_SEMANTIC_MAX_DEPTH)
        return NL_CHECK_RESOURCE_LIMIT;
    for (NLLinearBreakProof *p = f->linear_breaks; p; p = p->next) {
        if (p->copy_callee && !linear_copy_calls(p, false))
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        p->final_storage = *final;
        p->body_storage = *p->body->context;
        p->parent_origin = f->nodes;
        p->body_origin = p->body->nodes;
        p->root_origin = root->nodes;
        p->parent_count = f->count;
        p->body_count = p->body->count;
        p->root_count = root->count;
        p->parent_root = f->root;
        p->body_root = p->body->root;
        p->root_root = root->root;
        NLCheckStatus s = linear_seal_graph(f, &p->parent_nodes);
        if (s == NL_CHECK_OK)
            s = linear_seal_graph(p->body, &p->body_nodes);
        if (s == NL_CHECK_OK)
            s = linear_seal_graph(root, &p->root_nodes);
        if (s == NL_CHECK_OK)
            s = nl_sem_clone(final, &p->final);
        if (s == NL_CHECK_OK)
            s = nl_copy_state_anchor(final, &p->final_anchor);
        if (s == NL_CHECK_OK && p->cycle)
            s = seal_stutter_cycle(p);
        if (s == NL_CHECK_OK && p->current_cycle)
            s = seal_current_cycle(p);
        if (s != NL_CHECK_OK)
            return s;
        p->sealed = true;
    }
    for (size_t i = 0; i < f->body_count; ++i) {
        NLCheckStatus s =
            seal_linear_tree(root, f->bodies[i], final, depth + 1);
        if (s != NL_CHECK_OK)
            return s;
    }
    for (size_t i = 0; i < f->arm_count; ++i) {
        NLCheckStatus s =
            seal_linear_tree(root, f->arms[i].artifact, final, depth + 1);
        if (s != NL_CHECK_OK)
            return s;
    }
    return NL_CHECK_OK;
}

static NLCheckStatus seal_linear_breaks(NLCheckedFragment *root,
                                        const NLSemanticContext *final)
{
    return nl_h_custody_validate_candidate(root, final)
               ? seal_linear_tree(root, root, final, 0)
               : NL_CHECK_ANALYSIS_PRECISION_LIMIT;
}

static bool linear_graph_matches(const NLCheckedFragment *f,
                                 const NLCheckedNodeView *origin,
                                 const NLCheckedNodeView *nodes, size_t count,
                                 NLCheckedNodeId root)
{
    return f && f->nodes == origin && f->count == count && f->root == root &&
           f->nodes && nodes && count &&
           !memcmp(f->nodes, nodes, count * sizeof(*nodes));
}

/* Addresses/counts are anchors of live owner allocations, never authority
 * from numerical IDs. Reject a changed array BEFORE comparing its contents. */
static bool linear_world_origin(const NLSemanticContext *c,
                                const NLSemanticContext *storage)
{
    if (!c || !storage)
        return false;
#define SAME(member)                                                           \
    if (c->member != storage->member)                                          \
    return false
    SAME(occurrences);
    SAME(occurrence_count);
    SAME(types);
    SAME(type_count);
    SAME(bindings);
    SAME(binding_count);
    SAME(values);
    SAME(value_count);
    SAME(places);
    SAME(place_count);
    SAME(domains);
    SAME(domain_count);
    SAME(scopes);
    SAME(scope_count);
    SAME(functions);
    SAME(function_count);
    SAME(last_incarnation);
    SAME(last_value_fact);
    SAME(regions);
    SAME(region_count);
    SAME(raw_interval_count);
#undef SAME
    return true;
}

static bool linear_world_matches(const NLSemanticContext *c,
                                 const NLSemanticContext *storage,
                                 const NLSemanticContext *reference,
                                 const NLCopyCallAnchor *anchor)
{
    if (!reference || !linear_world_origin(c, storage))
        return false;
    if (!nl_copy_state_matches(c, anchor) || !nl_copy_same_types(c, reference))
        return false;
    for (size_t i = 0; i < c->type_count; ++i) {
        const NLTypeEntry *a = &c->types[i], *b = &reference->types[i];
        if (a->allocated_target != b->allocated_target ||
            a->one_backing_target != b->one_backing_target ||
            a->option_target != b->option_target ||
            a->ordinary_result != b->ordinary_result ||
            ((a->name == NULL) != (b->name == NULL)) ||
            (a->name && strcmp(a->name, b->name)))
            return false;
    }
    for (size_t i = 0; i < c->binding_count; ++i)
        if (c->bindings[i].hidden != reference->bindings[i].hidden ||
            !c->bindings[i].name || !reference->bindings[i].name ||
            strcmp(c->bindings[i].name, reference->bindings[i].name))
            return false;
    /* The enclosing current registry must still select the callable used by
     * the retained inner call. A historical LOOP world alone is insufficient.
     */
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *a = &c->functions[i],
                              *b = &reference->functions[i];
        if (a->kind != b->kind || a->body != b->body || a->count != b->count ||
            a->result != b->result || a->caller_effects != b->caller_effects ||
            a->hidden_dependencies != b->hidden_dependencies ||
            a->owner_receiver != b->owner_receiver ||
            ((a->name == NULL) != (b->name == NULL)) ||
            (a->name && strcmp(a->name, b->name)) ||
            (a->count &&
             (((a->parameters == NULL) != (b->parameters == NULL)) ||
              (a->parameters && memcmp(a->parameters, b->parameters,
                                       a->count * sizeof(*a->parameters))))))
            return false;
    }
    return true;
}

bool nl_linear_break_scalar_cycle(const NLCheckedFragment *f,
                                  NLCheckedNodeId id)
{
    for (const NLLinearBreakProof *p = f->linear_breaks; p; p = p->next)
        if (p->loop == id)
            return stutter_scalar(p);
    return false;
}

NLCheckStatus nl_linear_break_validate(const NLCheckedFragment *f,
                                       NLCheckedNodeId id,
                                       NLLinearBreakView *out)
{
    if (!f || !out)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLLinearBreakProof *p = f->linear_breaks;
    while (p && p->loop != id)
        p = p->next;
    if (p && p->current_cycle)
        return validate_current_cycle(p, f, out);
    if (p && stutter_scalar(p))
        return validate_scalar_cycle(p, f, out);
    if (!p || p->owner != f || !p->sealed || f->context != p->world ||
        f->source != p->source || f->body_owner != p->plan ||
        !nl_h_custody_validate(p->root) ||
        !linear_graph_matches(p->root, p->root_origin, p->root_nodes,
                              p->root_count, p->root_root) ||
        !linear_graph_matches(f, p->parent_origin, p->parent_nodes,
                              p->parent_count, p->parent_root) ||
        !linear_graph_matches(p->body, p->body_origin, p->body_nodes,
                              p->body_count, p->body_root) ||
        p->body->source != p->source ||
        nl_checked_loop_body(f, id) !=
            (p->cycle ? stutter_graph(p) : p->body) ||
        !linear_world_matches(f->context, &p->final_storage, p->final,
                              &p->final_anchor) ||
        !linear_world_matches(p->body->context, &p->body_storage, p->post,
                              &p->post_anchor) ||
        !linear_callable(p, f->context) || !linear_callable(p, p->post) ||
        f->context->region_count || f->context->domain_count ||
        f->context->occurrence_count ||
        f->context->function_count != p->final->function_count)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (p->callee_plan &&
        (p->callee_plan->syntax != p->callee_syntax ||
         p->callee_plan->source != p->callee_source ||
         p->callee_plan->count != 2 ||
         p->callee_plan->parameter_names[0] != p->callee_names[0] ||
         p->callee_plan->parameter_names[1] != p->callee_names[1]))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLCheckedNodeView *call = nl_checked_node_view(p->root, p->call),
                            *n = nl_checked_node_view(f, id);
    if (!call || p->call != p->root_root || !call->body_backed ||
        call->function != p->function || call->argument_count ||
        call->type != 1 || call->result_count ||
        nl_checked_call_body(p->root, p->call) != f || !n ||
        n->result_count != 1 || n->results[0].type != p->result.type ||
        n->results[0].value != p->result.value)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLControlExitView *exit = nl_control_exit_view(p->body->exits, 0);
    if (!exit || exit->state != p->exit_state ||
        nl_control_state_context((NLControlState *)exit->state) !=
            p->exit_world ||
        !linear_world_matches(p->exit_world, &p->exit_storage, p->post,
                              &p->exit_anchor) ||
        !(p->cycle ? nl_control_source_break_body_valid(p->body, p->target)
                   : nl_checked_loop_break_provenance_valid(f, id)))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    LinearBreakEffect effect;
    NLCheckStatus relation = linear_break_relation(
        p->body, p->post, p->entry, p->target, p->result, false, &effect, NULL);
    if (relation != NL_CHECK_OK)
        return relation;
    const NLCheckedNodeView *incoming = effect.incoming;
    if (!incoming || incoming->kind != NL_CHECKED_U8_LITERAL ||
        !incoming->has_scalar_result || !incoming->scalar_result.known ||
        incoming->scalar_result.type != p->result.type ||
        incoming->scalar_result.value > 255 || incoming->result_count != 1 ||
        (!effect.call && incoming->results[0].value != effect.field.new_value))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLSemanticContext *entry = nl_control_state_context(p->entry);
    const NLCheckedField field = effect.field;
    NLSymbolId base = 0;
    for (size_t i = 0; i < entry->binding_count; ++i) {
        const NLBindingEntry b = entry->bindings[i];
        if (b.view.place == field.parent && !b.hidden &&
            b.view.availability == NL_AVAILABLE) {
            if (base)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            base = i + 1;
        }
    }
    /* Parent-qualified source declaration, not the body's numerical base.
     * The backend independently checks its real aggregate constructor/layout.
     */
    const NLCheckedNodeView *decl = NULL;
    for (size_t i = 0; i < f->count; ++i)
        if (f->nodes[i].kind == NL_CHECKED_BINDING &&
            f->nodes[i].symbol == base) {
            if (decl)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            decl = &f->nodes[i];
        }
    const NLCheckedNodeView *receiver =
        decl ? nl_checked_node_view(f, decl->first_argument) : NULL;
    const NLCheckedNodeView *constructor =
        decl ? nl_checked_node_view(f, decl->initializer) : NULL;
    if (!base || !decl || !receiver || !constructor ||
        receiver->kind != NL_CHECKED_RECEIVER || receiver->symbol != base ||
        receiver->type != field.nominal ||
        constructor->kind != NL_CHECKED_AGGREGATE ||
        constructor->type != field.nominal ||
        decl->span.end_byte > n->span.start_byte ||
        entry->bindings[base - 1].view.type != field.nominal)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    *out = (NLLinearBreakView){.base = base,
                               .nominal = field.nominal,
                               .root = field.parent,
                               .child = field.child,
                               .incarnation = field.parent_incarnation,
                               .child_incarnation = field.child_incarnation,
                               .index = field.index,
                               .incoming = incoming->scalar_result.value,
                               .result = p->result,
                               .caller = effect.call ? p->body : NULL,
                               .call = effect.call};
    return p->cycle ? validate_stutter_cycle(p, out) : NL_CHECK_OK;
}

NLCheckStatus nl_linear_break_owner_validate(const NLCheckedFragment *f)
{
    if (!f || !f->linear_breaks)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    NLLinearBreakView v;
    for (const NLLinearBreakProof *p = f->linear_breaks; p; p = p->next) {
        NLCheckStatus s = nl_linear_break_validate(f, p->loop, &v);
        if (s != NL_CHECK_OK)
            return s;
    }
    return NL_CHECK_OK;
}

static NLCheckedNodeId source_linear_break(Check *check,
                                           const NLSyntaxView *syntax,
                                           struct NLStutterProof *cycle,
                                           NLControlTarget *cyclic_target)
{
    LoopControl loop = {.source_parent = check->artifact,
                        .normal_context = check->context,
                        .bindings = check->context->binding_count,
                        .places = check->context->place_count,
                        .scopes = check->context->scope_count};
    NLCheckedFragment *fragment = NULL;
    NLSemanticContext *shadow = NULL, *completed = NULL;
    NLCheckedNodeId id = 0;
    loop.target = cyclic_target;
    if ((!loop.target &&
         !host(check, nl_control_target_create(NL_TARGET_LOOP, &loop.target),
               syntax->span)) ||
        !host(check, nl_control_state_create(check->context, &loop.entry),
              syntax->span) ||
        !host(check, nl_sem_clone(check->context, &shadow), syntax->span))
        goto cleanup;
    fragment = malloc(sizeof(*fragment));
    if (!fragment) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
        goto cleanup;
    }
    *fragment = (NLCheckedFragment){.source = check->source,
                                    .context = shadow,
                                    .destroy_context = nl_semantic_destroy};
    shadow = NULL;
    if (!host(check, nl_h_custody_attach(check->artifact, fragment),
              syntax->span))
        goto cleanup;
    Check body = *check;
    body.artifact = fragment;
    body.loop = &loop;
    body.binding_floor = body.arm_floor = loop.bindings;
    body.has_arm_floor = true;
    /* This is actual source execution in the outer CHECK's isolated clone.
     * A failure must abort that whole graph/semantic transaction, never fall
     * back to the abstract checker after partially executing the body. */
    fragment->root = expression(&body, syntax->data.loop.body);
    if (!fragment->root || body.status != NL_CHECK_OK) {
        inherit_check_diagnostic(check, &body);
        if (check->status == NL_CHECK_OK)
            (void)host(check, NL_CHECK_INTERNAL_ERROR, syntax->span);
        goto cleanup;
    }
    /* Complete the separate owned caller world and graph while the outer
     * CHECK transaction is still isolated. The loan and call have executed
     * once; neither a replay nor a definition-time proof becomes an actual
     * invocation. Every failure still destroys the whole unpublished graph. */
    if (!host(check, nl_sem_validate(check->context), syntax->span) ||
        !host(check, nl_fixed_dependencies(check->context), syntax->span) ||
        !host(check, nl_raw_validate(check->context), syntax->span) ||
        !host(check, nl_sem_clone(check->context, &completed), syntax->span))
        goto cleanup;
    nl_sem_commit((NLSemanticContext *)fragment->context, completed);
    completed = NULL;
    if (!host(check, nl_copy_body_seal_calls(fragment), syntax->span))
        goto cleanup;
    NLCheckStatus relation = linear_break_graph(&body, &loop);
    if (relation != NL_CHECK_OK) {
        if (relation == NL_CHECK_ANALYSIS_PRECISION_LIMIT)
            loop_precision(check, syntax->span);
        else
            (void)host(check, relation, syntax->span);
        goto cleanup;
    }
    id = add(check, (NLCheckedNodeView){.kind = NL_CHECKED_LOOP,
                                        .span = syntax->span,
                                        .type = loop.normal_result.type,
                                        .result_count = 1,
                                        .results = {loop.normal_result},
                                        .header_inductive = true,
                                        .break_edges = 1});
    if (cycle && id && !save_stutter_graph(check, id, cycle, syntax->span))
        goto cleanup;
    if (!id || !save_arm(check, id, fragment, syntax->span))
        goto cleanup;
    const NLCheckedFragment *owned_body = fragment;
    fragment = NULL;
    if (!host(check, retain_linear_break(check, &loop, id, owned_body, cycle),
              syntax->span))
        goto cleanup;
    /* Custody now owns the body. Recheck the existing source-parent binding
     * before this enclosing CHECK can publish either the result or current.
     * Failure is still an all-or-nothing outer transaction rollback. */
    if (!cycle && !nl_checked_loop_break_provenance_valid(check->artifact, id))
        loop_precision(check, syntax->span);
cleanup:
    nl_checked_destroy(fragment);
    nl_semantic_destroy(shadow);
    nl_semantic_destroy(completed);
    nl_control_state_destroy(loop.entry);
    if (!cyclic_target)
        nl_control_target_destroy(loop.target);
    return check->status == NL_CHECK_OK ? id : 0;
}

/* These implementation includes intentionally share preceding snapshot and
 * syntax helpers. The changing-current relation never widens stutter's E. */
// clang-format off
#include "stutter_loop_check_internal.h"
#include "current_loop_check_internal.h"
// clang-format on

/* The passes over a loop body that look for the facts every iteration has.
 * Each fact can only be lost, one bound or one variant at a time. After a few
 * passes the search stops weighing them and keeps none. */
enum {
    LOOP_FACT_PASSES = 8
};

/* Keep in a joined package only the bounds that did not move since the last
 * pass. A bound that moved once would move again with the next iteration. */
static void settle_package(NLSemanticContext *c, NLValueId id,
                           const NLSemanticContext *last, NLValueId previous,
                           bool forget)
{
    NLSemanticValueView *const value = &c->values[id - 1];
    const NLSemanticValueView *const old =
        previous ? &last->values[previous - 1] : NULL;
    value->scalar_known = false;
    value->scalar_value = 0;
    const NLIntegerType *type = checked_integer(c, value->type);
    if (type && value->scalar_bounds.present) {
        NLScalarBounds *const bounds = &value->scalar_bounds;
        const NLIntegerRange all = nl_integer_type_range(type);
        if (old && bounds->lower != old->scalar_bounds.lower)
            bounds->lower = all.lower;
        if (old && bounds->upper != old->scalar_bounds.upper)
            bounds->upper = all.upper;
        if (forget ||
            (bounds->lower == all.lower && bounds->upper == all.upper &&
             !bounds->excludes_zero && !bounds->excludes_ones))
            *bounds = (NLScalarBounds){0};
    }
    for (size_t i = 0; i < value->field_count; ++i)
        settle_package(c, value->fields[i], last, old ? old->fields[i] : 0,
                       forget);
    if (value->sum_payload)
        settle_package(c, value->sum_payload, last, old ? old->sum_payload : 0,
                       forget);
    if (forget) {
        value->payload_bounds = NULL;
        value->absent_variants = 0;
    }
    for (size_t v = 1; v <= NL_SEMANTIC_MAX_VARIANTS; ++v)
        if (nl_sem_payload_bounds(value, v))
            settle_package(c, value->payload_bounds[v - 1], last,
                           !old                ? 0
                           : old->variant == v ? old->sum_payload
                                               : nl_sem_payload_bounds(old, v),
                           forget);
}

/* Move a loose package into the value that was reserved for it. */
static void fill_reserved_value(NLSemanticContext *c, NLValueId reserved,
                                NLValueId package)
{
    c->values[reserved - 1] = c->values[package - 1];
    const NLSemanticValueView *const value = &c->values[reserved - 1];
    for (size_t i = 0; i < value->field_count; ++i)
        c->values[value->fields[i] - 1].aggregate_owner = reserved;
    if (value->sum_payload)
        c->values[value->sum_payload - 1].sum_owner = reserved;
    c->values[package - 1] =
        (NLSemanticValueView){.type = value->type, .carrier = NL_CARRIER_ENDED};
}

/* The state in which every iteration starts. Its parameters and the outer
 * places that a Continue changed hold what the entry and all Continues of the
 * last pass prove, and nothing of one iteration. All other places are those of
 * the entry. */
static bool enter_iteration(Check *body, const LoopControl *loop,
                            char *const *names, const NLValueId *slots,
                            const NLSemanticContext *last,
                            const NLCheckedFragment *previous,
                            const bool *changes, bool forget, NLSourceSpan span)
{
    NLSemanticContext *const c = body->context;
    const NLSemanticContext *const entry =
        nl_control_state_context(loop->entry);
    const NLSemanticContext *posts[COPY_JOIN_EDGES] = {last ? last : entry};
    const NLControlExitView *edges[COPY_JOIN_EDGES] = {NULL};
    size_t count = 1;
    for (size_t i = 0; previous && i < nl_control_exits_count(previous->exits);
         ++i) {
        const NLControlExitView *edge =
            nl_control_exit_view(previous->exits, i);
        if (edge->kind != NL_EXIT_CONTINUE)
            continue;
        edges[count] = edge;
        posts[count++] =
            nl_control_state_context((NLControlState *)edge->state);
    }
    /* Reserve the parameters first. Their values then follow the entry's in
     * the order of the slots, whatever their packages consist of. */
    const NLValueId first = c->value_count + 1;
    NLValueId values[NL_CONTROL_MAX_SLOTS];
    for (size_t i = 0; i < loop->count; ++i) {
        const NLTypeId type = loop->types[i];
        const bool carried = flat_copy(c, type) ||
                             nl_control_carried_package(entry, type, slots[i]);
        values[i] =
            carried ? new_value(body, (NLSemanticValueView){.type = type}, span)
                    : slots[i];
        if (!values[i])
            return false;
    }
    for (size_t i = 0; i < loop->count; ++i) {
        if (values[i] < first || !loop->header || loop->types[i] == 1)
            continue;
        CopyIncoming incoming[COPY_JOIN_EDGES];
        incoming[0] = (CopyIncoming){posts[0], last ? values[i] : slots[i]};
        for (size_t edge = 1; edge < count; ++edge)
            incoming[edge] =
                (CopyIncoming){posts[edge], edges[edge]->values[i].value};
        const NLValueId package =
            join_copy_packages(body, incoming, count, span);
        if (!package)
            return false;
        fill_reserved_value(c, values[i], package);
        settle_package(c, values[i], last, last ? values[i] : 0, forget);
    }
    for (size_t i = 0; i < loop->count; ++i) {
        NLSymbolId symbol = 0;
        if (!host(body,
                  nl_sem_bind_in_scope(c, names[i], values[i], loop->bindings,
                                       &symbol),
                  span))
            return false;
        if (nl_ordinary_integer_loan_type(c, loop->types[i]) ||
            nl_control_carried_package(entry, loop->types[i], slots[i]))
            c->places[c->bindings[symbol - 1].view.place - 1].implicit_local =
                true;
    }
    if (!previous)
        return true;
    if (!join_copy_changes(body, posts, count, entry->value_count, NULL,
                           changes, span))
        return false;
    for (size_t i = 0; i < loop->places; ++i)
        if (changes[i])
            settle_package(c, c->places[i].current_value, last,
                           last->places[i].current_value, forget);
    return true;
}

/* Collect the outer places that some Continue changed. False when one of the
 * edges changed anything that an iteration cannot forget. */
static bool continue_changes(const Check *check, const NLCheckedFragment *body,
                             bool *changes)
{
    for (size_t i = 0; i < nl_control_exits_count(body->exits); ++i) {
        const NLControlExitView *edge = nl_control_exit_view(body->exits, i);
        if (edge->kind == NL_EXIT_CONTINUE &&
            !ordinary_copy_arm_post(
                check, nl_control_state_context((NLControlState *)edge->state),
                0, 0, changes))
            return false;
    }
    return true;
}

/* The conditions of this moment are those of the loop's entry. */
static bool enter_loop(const Check *check, NLCheckedFragment *body)
{
    size_t count = 0;
    const IntegerGuardPath *const path = check->integer_guard_path;
    for (const IntegerGuardPath *p = path; p; p = p->outer)
        ++count;
    body->loop_relations = nl_loop_relations_create(body, count);
    for (const IntegerGuardPath *p = path; body->loop_relations && p;
         p = p->outer)
        nl_loop_relations_enter(body->loop_relations, &p->guard);
    return body->loop_relations != NULL;
}

static NLCheckedNodeId source_loop(Check *check, const NLSyntaxView *syntax)
{
    LoopRoutes *const routes = check->loop_routes;
    if (!check->context->ordinary_only && (!routes || !routes->ordinary_only)) {
        CurrentSource current = {0};
        const bool stuttering = stutter_source_shape(check, syntax);
        const bool changing =
            !stuttering && current_source_shape(check, syntax, &current);
        const bool leaving =
            !stuttering && !changing && linear_break_source(check, syntax);
        if (routes)
            routes->shaped |= stuttering || changing || leaving;
        if (check->context->specialized)
            *check->context->specialized |= stuttering || changing || leaving;
        if (stuttering)
            return source_stutter_loop(check, syntax);
        if (changing)
            return source_current_loop(check, syntax, &current);
        if (leaving)
            return source_linear_break(check, syntax, NULL, NULL);
    }
    const size_t count = syntax->data.loop.count;
    if (count > NL_CONTROL_MAX_SLOTS) {
        too_many(check, syntax->span,
                 "a loop has more than " LIMIT_TEXT(
                     NL_CONTROL_MAX_SLOTS) " parameters; put some of them "
                                           "into a struct");
        return 0;
    }
    NLCheckedNodeId initials[NL_CONTROL_MAX_SLOTS] = {0};
    LoopControl loop = {.parent = check->loop,
                        .source_parent = check->artifact,
                        .source_entry = check,
                        .count = count};
    char *names[NL_CONTROL_MAX_SLOTS] = {NULL};
    NLValueId slots[NL_CONTROL_MAX_SLOTS] = {0};
    NLCheckedFragment *body_artifact = NULL, *previous = NULL;
    NLSemanticContext *body_context = NULL;
    NLLoopHeader *last = NULL;
    NLLoopRelations *refused = NULL;
    NLCheckedNodeId id = 0;
    size_t i = 0;
    for (const NLSyntaxNode *p = syntax->data.loop.parameters; p != NULL;
         p = nl_syntax_next_argument(p), ++i) {
        const NLSyntaxView *param = nl_syntax_node_view(p);
        if (!lexical_source_name(check, param->data.binding.name))
            goto cleanup;
        names[i] = source_name_copy(check, param->data.binding.name);
        if (names[i] == NULL)
            goto cleanup;
        for (size_t j = 0; j < i; ++j)
            if (strcmp(names[i], names[j]) == 0) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, param->span,
                     "P14-DUPLICATE-PARAMETER",
                     "loop parameters must have distinct names");
                goto cleanup;
            }
    }
    /* No parameter is introduced into the outer initializer namespace. */
    i = 0;
    for (const NLSyntaxNode *p = syntax->data.loop.parameters; p != NULL;
         p = nl_syntax_next_argument(p), ++i) {
        const NLSyntaxView *param = nl_syntax_node_view(p);
        NLCheckedNodeId init =
            expression(check, param->data.binding.initializer);
        if (init == 0)
            goto cleanup;
        if (check->terminated) {
            id = init;
            goto cleanup;
        }
        NLCheckedResult value = loop_operand(check, init, param->span, true);
        if (check->status != NL_CHECK_OK)
            goto cleanup;
        if (check->context->types[value.type - 1].view.owns_heap) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, param->span,
                 "HEAP-ARRAY-LOOP-PARAMETER",
                 "a heap array stays outside the loop parameters");
            goto cleanup;
        }
        initials[i] = init;
        loop.types[i] = value.type;
        slots[i] = value.value;
    }
    NLSemanticContext *c = check->context;
    loop.bindings = c->binding_count;
    loop.places = c->place_count;
    loop.scopes = c->scope_count;
    if (!host(check, nl_control_target_create(NL_TARGET_LOOP, &loop.target),
              syntax->span) ||
        !host(check, nl_control_state_create(c, &loop.entry), syntax->span))
        goto cleanup;
    NLCheckStatus status = nl_loop_header_create_bounded(
        loop.entry, loop.target, slots, count, true, false, &loop.header);
    /* Rich finite entries need no cyclic abstraction if no Continue exists.
     * Preserve their entry facts; never claim cyclic closure for them. */
    if (status != NL_CHECK_ANALYSIS_PRECISION_LIMIT &&
        !host(check, status, syntax->span))
        goto cleanup;
    loop.unrepeated = !loop.header;
    /* An ordinary body is checked again, each time with the facts that the
     * Continues of the pass before it left standing, until no Continue breaks
     * one. Other loops keep no fact of the entry in their parameters, unless
     * no Continue is allowed in them. */
    const bool ordinary_control = ordinary_loop_control(&loop);
    const bool start_forgetting =
        !ordinary_control && !loop.parent && !check->loan_in_loop;
    bool forget = start_forgetting;
    refused = nl_loop_relations_create(NULL, 0);
    if (!refused) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
        goto cleanup;
    }
    size_t passes = 0;
    bool changes[NL_SEMANTIC_MAX_ENTRIES] = {false};
    const NLHCustodyMark mark = nl_h_custody_mark(check->artifact);
    const size_t allocations =
        check->allocation_budget ? *check->allocation_budget : 0;
check_body:
    loop.replay_body = NULL;
    const bool retain_scalar_control = ordinary_loop_entry(&loop);
    if (!host(check, nl_sem_clone(c, &body_context), syntax->span))
        goto cleanup;
    body_artifact = malloc(sizeof(*body_artifact));
    if (body_artifact == NULL) {
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
        goto cleanup;
    }
    *body_artifact =
        (NLCheckedFragment){.source = check->source,
                            .context = body_context,
                            .destroy_context = nl_semantic_destroy};
    body_context = NULL; /* artifact owns it from here */
    if (!host(check, nl_h_custody_attach(check->artifact, body_artifact),
              syntax->span))
        goto cleanup;
    Check body = *check;
    body.context = (NLSemanticContext *)body_artifact->context;
    body.artifact = body_artifact;
    body.loop = &loop;
    body.iterating = true;
    body.normal_integer_guard = NULL; /* a body never completes normally */
    if (retain_scalar_control) {
        loop.replay_body = body_artifact;
        body_artifact->scalar_loop_owner = check->artifact;
        body_artifact->branch_value_prefix = c->value_count;
        if (!enter_loop(check, body_artifact)) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
            goto cleanup;
        }
        nl_loop_relations_start(body_artifact->loop_relations, initials, count,
                                refused);
    }
    body.binding_floor = body.arm_floor = loop.bindings;
    body.has_arm_floor = true;
    if (retain_scalar_control)
        body_artifact->scalar_loop_parameter = loop.bindings + 1;
    const NLSemanticContext *settled =
        last ? nl_loop_header_iteration(last) : NULL;
    if (!enter_iteration(&body, &loop, names, slots, settled, previous, changes,
                         forget, syntax->span) ||
        (loop.header && !host(&body,
                              nl_loop_header_open(loop.header, body.context,
                                                  previous ? changes : NULL),
                              syntax->span)))
        goto body_failure;
    nl_h_custody_discard(check->artifact, previous, &mark);
    previous = NULL;
    body.artifact->root = expression(&body, syntax->data.loop.body);
    if (ordinary_control && body.status != NL_CHECK_OUT_OF_MEMORY &&
        body.status != NL_CHECK_RESOURCE_LIMIT) {
        const bool checked = body.status == NL_CHECK_OK && body.terminated;
        const bool closed =
            checked && nl_loop_header_closure(
                           loop.header, body_artifact->exits) == NL_CHECK_OK;
        /* A body can fail on a fact of the entry alone. Without facts it fails
         * for a reason that holds for every iteration. */
        const bool again =
            checked ? !closed && passes < 4 * LOOP_FACT_PASSES &&
                          continue_changes(check, body_artifact, changes)
                    : !forget;
        if (again) {
            nl_loop_header_destroy(last);
            last = NULL;
            if (checked) {
                last = loop.header;
                previous = body_artifact;
            } else {
                nl_loop_header_destroy(loop.header);
                nl_h_custody_discard(check->artifact, body_artifact, &mark);
            }
            loop.header = NULL;
            body_artifact = NULL;
            forget |= !checked || ++passes >= LOOP_FACT_PASSES;
            if (check->allocation_budget)
                *check->allocation_budget = allocations;
            if (!host(check,
                      nl_loop_header_create_bounded(loop.entry, loop.target,
                                                    slots, count, true, false,
                                                    &loop.header),
                      syntax->span))
                goto cleanup;
            goto check_body;
        }
    }
    if (body.artifact->root == 0)
        goto body_failure;
    if (!body.terminated) {
        fail(&body, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             "P14-BODY-FALLTHROUGH",
             "loop body may not complete normally; explicit control exit "
             "required");
        goto body_failure;
    }
    bool recurrent = false;
    for (i = 0; i < nl_control_exits_count(body.artifact->exits); ++i)
        if (nl_control_exit_view(body.artifact->exits, i)->kind ==
            NL_EXIT_CONTINUE)
            recurrent = true;
    status =
        recurrent
            ? (loop.header == NULL
                   ? NL_CHECK_ANALYSIS_PRECISION_LIMIT
                   : nl_loop_header_closure(loop.header, body.artifact->exits))
            : NL_CHECK_OK;
    if (status != NL_CHECK_OK) {
        if (status == NL_CHECK_ANALYSIS_PRECISION_LIMIT)
            loop_precision(&body, syntax->span);
        else
            fail(&body, status, syntax->span, "P14-CONTINUE-INVARIANT",
                 "a continue successor fails the header's exact invariant");
        goto body_failure;
    }
    /* Without one of the relations, the body is checked from the entry. */
    status = body_artifact->loop_relations
                 ? nl_loop_relations_close(body_artifact, refused)
                 : NL_CHECK_OK;
    if (status == NL_CHECK_ANALYSIS_PRECISION_LIMIT) {
        nl_loop_header_destroy(last);
        last = NULL;
        nl_loop_header_destroy(loop.header);
        loop.header = NULL;
        nl_h_custody_discard(check->artifact, body_artifact, &mark);
        body_artifact = NULL;
        passes = 0;
        forget = start_forgetting;
        memset(changes, 0, sizeof(changes));
        if (check->allocation_budget)
            *check->allocation_budget = allocations;
        if (!host(check,
                  nl_loop_header_create_bounded(loop.entry, loop.target, slots,
                                                count, true, false,
                                                &loop.header),
                  syntax->span))
            goto cleanup;
        goto check_body;
    }
    if (!host(&body, status, syntax->span))
        goto body_failure;
    size_t breaks = 0, continues = 0, returns = 0;
    const NLControlExitView *first_break = NULL;
    for (i = 0; i < nl_control_exits_count(body.artifact->exits); ++i) {
        const NLControlExitView *edge =
            nl_control_exit_view(body.artifact->exits, i);
        if (edge->kind == NL_EXIT_CONTINUE) {
            ++continues;
        } else if (edge->kind == NL_EXIT_BREAK &&
                   nl_control_target_same(edge->target, loop.target)) {
            ++breaks;
            if (first_break == NULL)
                first_break = edge;
        } else if (edge->kind == NL_EXIT_RETURN) {
            if (!loop_return_frame(check, &loop, edge, syntax->span))
                goto cleanup;
            ++returns;
            if (!host(check,
                      nl_control_exit_append(
                          &check->artifact->exits, NL_EXIT_RETURN,
                          check->function_target, edge->state, edge->values, 1),
                      syntax->span) ||
                !host(check,
                      nl_control_exit_append(
                          &check->artifact->loop_returns, NL_EXIT_RETURN,
                          check->function_target, edge->state, edge->values, 1),
                      syntax->span))
                goto cleanup;
        } else {
            (void)host(check, NL_CHECK_INTERNAL_ERROR, syntax->span);
            goto cleanup;
        }
    }
    if ((loop.parent || check->loan_in_loop) && continues != 0) {
        loop_precision(check, syntax->span); /* no nested convergence claim */
        goto cleanup;
    }
    id = add(check, (NLCheckedNodeView){.kind = NL_CHECKED_LOOP,
                                        .span = syntax->span,
                                        .header_inductive = true,
                                        .continue_edges = continues,
                                        .break_edges = breaks,
                                        .return_edges = returns,
                                        .argument_count = count});
    if (id == 0)
        goto cleanup;
    bool package = false;
    if (breaks == 0) {
        check->terminated = true;
        check->returned = (NLCheckedResult){0};
        if (returns != 0) {
            if (!close_returned_frame(check, syntax->span))
                goto cleanup;
            /* The function boundary joins the results of ordinary Returns. */
            NLTypeId type = check->function_result;
            if (!ordinary_loop_control(&loop)) {
                check->returned = (NLCheckedResult){
                    type,
                    type == 1
                        ? 0
                        : new_value(check, (NLSemanticValueView){.type = type},
                                    syntax->span)};
                if (type != 1 && check->returned.value == 0)
                    goto cleanup;
            }
        }
        view(check, id)->terminates = true;
        view(check, id)->returned = check->returned;
    } else {
        const NLTypeId type = first_break->values[0].type;
        const NLSemanticContext *first =
            nl_control_state_context((NLControlState *)first_break->state);
        NLValueId value = first_break->values[0].value;
        bool changed[NL_SEMANTIC_MAX_ENTRIES] = {false};
        /* The outer contents after the loop are what every Break leaves. */
        const NLSemanticContext *posts[NL_CONTROL_MAX_EXITS];
        NLValueId break_values[NL_CONTROL_MAX_EXITS];
        size_t post_count = 0;
        for (i = 0; i < nl_control_exits_count(body.artifact->exits); ++i) {
            const NLControlExitView *edge =
                nl_control_exit_view(body.artifact->exits, i);
            if (edge->kind != NL_EXIT_BREAK)
                continue;
            if (edge->values[0].type != type) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                     "P14-BREAK-TYPE",
                     "all normal break results must have the same static type");
                goto cleanup;
            }
            break_values[post_count] = edge->values[0].value;
            posts[post_count++] =
                nl_control_state_context((NLControlState *)edge->state);
        }
        for (i = 1; i < post_count; ++i)
            for (size_t j = 0; j < loop.bindings; ++j)
                if (!c->types[c->bindings[j].view.type - 1].view.is_copy &&
                    first->bindings[j].view.availability !=
                        posts[i]->bindings[j].view.availability) {
                    fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                         "P14-BREAK-AVAILABILITY",
                         "break exits disagree on captured non-Copy "
                         "availability");
                    goto cleanup;
                }
        bool ended = false;
        if (!end_common_originals(check, posts, post_count, value, &ended,
                                  syntax->span))
            goto cleanup;
        bool updates[NL_SEMANTIC_MAX_ENTRIES] = {false};
        size_t ordinary = 0;
        while (ordinary < post_count &&
               ordinary_copy_arm_post(check, posts[ordinary], 0,
                                      break_values[ordinary], updates))
            ++ordinary;
        const bool copy_frame = ordinary == post_count;
        NLSemanticValueView ref_join = {.type = type};
        if (type > c->type_count) {
            loop_precision(check, syntax->span);
            goto cleanup;
        }
        const bool ref = join_ref_type(c, type);
        package =
            ordinary_loop_control(&loop) &&
            (nl_ordinary_copy_product_type(c, type) ||
             nl_heap_array_type(c, type) || nl_ordinary_copy_sum_type(c, type));
        for (i = 0; i < nl_control_exits_count(body.artifact->exits); ++i) {
            const NLControlExitView *edge =
                nl_control_exit_view(body.artifact->exits, i);
            if (edge->kind != NL_EXIT_BREAK)
                continue;
            const NLSemanticContext *post =
                nl_control_state_context((NLControlState *)edge->state);
            if (!copy_frame && !arm_frame(check, c, post, 0, loop.places,
                                          loop.scopes, changed, syntax->span))
                goto cleanup;
            if (ref) {
                Check branch = *check;
                branch.context = (NLSemanticContext *)post;
                if (edge->values[0].value == 0 ||
                    !rebase_ref_result(check, &branch, c, edge->values[0].value,
                                       0, 0, (NLReferenceFacts){0}, &ref_join,
                                       syntax->span)) {
                    if (branch.status != NL_CHECK_OK) {
                        inherit_check_diagnostic(check, &branch);
                    }
                    goto cleanup;
                }
            } else if (package) {
                const NLValueId input = edge->values[0].value;
                NLSemanticValueView v;
                if (!nl_copy_same_types(c, post) ||
                    !nl_semantic_value_view(post, input, &v) ||
                    v.carrier != NL_CARRIER_LOOSE || v.owner_place ||
                    v.sum_owner || v.aggregate_owner ||
                    !((nl_heap_array_type(post, type) &&
                       nl_ordinary_copy_package(post, type, input, 0, 0)) ||
                      nl_ordinary_copy_loose_product(post, type, input) ||
                      nl_ordinary_sum_package(post, type, input))) {
                    loop_precision(check, syntax->span);
                    goto cleanup;
                }
            } else if (!flat_copy(c, type)) {
                /* No affine phi made from static type or coincident private
                 * IDs. */
                if (value == 0 || value != edge->values[0].value ||
                    value > c->value_count ||
                    c->values[value - 1].type != type ||
                    c->values[value - 1].dependencies != NL_DEPENDENCY_FREE ||
                    post->values[value - 1].dependencies !=
                        NL_DEPENDENCY_FREE ||
                    post->values[value - 1].carrier != NL_CARRIER_LOOSE) {
                    loop_precision(check, syntax->span);
                    goto cleanup;
                }
            } else if (edge->values[0].value != 0 &&
                       post->values[edge->values[0].value - 1].dependencies !=
                           NL_DEPENDENCY_FREE) {
                loop_precision(check, syntax->span);
                goto cleanup;
            }
        }
        for (size_t j = 0; j < loop.places; ++j)
            if (changed[j] &&
                (!widen_place(check, j, syntax->span) ||
                 !join_exit_bounds(check, c->places[j].current_value, 0,
                                   body.artifact->exits, NL_EXIT_BREAK, j + 1,
                                   syntax->span)))
                goto cleanup;
        if (copy_frame && !join_copy_changes(
                              check, posts, post_count,
                              nl_control_state_context(loop.entry)->value_count,
                              NULL, updates, syntax->span))
            goto cleanup;
        /* End consumed public-prefix affine packages only when every normal
         * Break certificate proves that ending. Never duplicate a body owner.
         */
        for (size_t j = 0; j < c->value_count; ++j) {
            if (c->types[c->values[j].type - 1].view.is_copy ||
                c->values[j].carrier != NL_CARRIER_LOOSE ||
                (!package && j + 1 == value))
                continue;
            bool ended = true;
            for (size_t k = 0; k < nl_control_exits_count(body.artifact->exits);
                 ++k) {
                const NLControlExitView *e =
                    nl_control_exit_view(body.artifact->exits, k);
                if (e->kind != NL_EXIT_BREAK)
                    continue;
                const NLSemanticContext *b =
                    nl_control_state_context((NLControlState *)e->state);
                if (j >= b->value_count ||
                    (b->values[j].carrier != NL_CARRIER_ENDED &&
                     !(package && edge_keeps(b, 0, e->values[0].value, j + 1))))
                    ended = false;
            }
            if (ended)
                nl_sem_end_value(c, j + 1);
        }
        if (ref) {
            if (ref_join.reference_count == 0) {
                loop_precision(check, syntax->span);
                goto cleanup;
            }
            ref_join.reference = ref_join.references[0];
            value = new_value(check, ref_join, syntax->span);
        } else if (package) {
            /* Fold only validated Break worlds. A self-join imports the
             * first package without borrowing its iteration-local IDs. */
            value = 0;
            for (i = 0; i < nl_control_exits_count(body.artifact->exits); ++i) {
                const NLControlExitView *edge =
                    nl_control_exit_view(body.artifact->exits, i);
                if (edge->kind != NL_EXIT_BREAK)
                    continue;
                const NLSemanticContext *post =
                    nl_control_state_context((NLControlState *)edge->state);
                const NLValueId input = edge->values[0].value;
                const NLSemanticContext *states[2] = {value ? c : post, post};
                NLValueId next = join_copy_members(
                    check, states, value ? value : input, input, syntax->span);
                if (!next)
                    goto cleanup;
                if (value)
                    end_temporary(check, value);
                value = next;
            }
        } else if (flat_copy(c, type)) {
            value = type == 1
                        ? 0
                        : new_value(check, (NLSemanticValueView){.type = type},
                                    syntax->span);
            if (value &&
                !join_exit_bounds(check, value, 0, body.artifact->exits,
                                  NL_EXIT_BREAK, 0, syntax->span))
                goto cleanup;
        }
        if (check->status != NL_CHECK_OK)
            goto cleanup;
        view(check, id)->type = type;
        view(check, id)->result_count = value == 0 ? 0 : 1;
        view(check, id)->results[0] = (NLCheckedResult){type, value};
    }
    /* The source-specific append already authenticated each Break producer.
     * The public provenance observer selects a narrower graph cohort; its
     * refusal (e.g. nested loops) must not reject otherwise valid source.
     * P6's normal-current frame checks above remain mandatory. */
    const bool changing =
        loop.header && nl_loop_header_changes_place(loop.header);
    if ((changing &&
         !host(check, nl_copy_body_seal_calls(body_artifact), syntax->span)) ||
        !save_arm(check, id, body_artifact, syntax->span))
        goto cleanup;
    /* The empty header has the same source-bound exit obligations. */
    if (retain_scalar_control || package || ordinary_loop_control(&loop)) {
        for (i = 1; i < count; ++i)
            view(check, initials[i - 1])->next_argument = initials[i];
        view(check, id)->first_argument = initials[0];
        body_artifact->scalar_loop_owner = check->artifact;
        body_artifact->scalar_loop_site = id;
        body_artifact->branch_value_prefix =
            nl_control_state_context(loop.entry)->value_count;
        body_artifact->scalar_loop_header = loop.header;
        loop.header = NULL;
    }
    if (changing && check->result_world)
        retain_entry_world(check, check->result_world);
    body_artifact = NULL;
    goto cleanup;
body_failure:
    inherit_check_diagnostic(check, &body);
cleanup:
    for (i = 0; i < count; ++i)
        free(names[i]);
    nl_checked_destroy(body_artifact);
    nl_checked_destroy(previous);
    nl_semantic_destroy(body_context);
    nl_loop_header_destroy(loop.header);
    nl_loop_header_destroy(last);
    free(refused);
    nl_control_state_destroy(loop.entry);
    nl_control_target_destroy(loop.target);
    return check->status == NL_CHECK_OK ? id : 0;
}

/* P9's bounded finite function plan: zero or one normal arm. Guarded
 * snapshots prove every arm/exit; only actual plan evaluation mutates the
 * candidate. Hypothetical IDs/post-state are never imported. */
static bool function_arm(Check *check, const NLSyntaxView *arm, NLValueId input,
                         size_t variant, bool hypothetical, NLSymbolId *binder)
{
    if (binder != NULL)
        *binder = 0;
    NLSemanticContext *c = check->context;
    const NLTypeId type = c->values[input - 1].type;
    const NLTypeId payload_type = c->types[type - 1].variant_types[variant - 1];
    NLValueId sum = input, payload = c->values[sum - 1].sum_payload;
    if (c->values[sum - 1].variant != variant) {
        if (!hypothetical) {
            (void)host(check, NL_CHECK_INTERNAL_ERROR, arm->span);
            return false;
        }
        nl_sem_end_value(c, sum);
        payload = payload_type == 0
                      ? 0
                      : alternative_payload(check, sum, variant, arm->span);
        if (check->status != NL_CHECK_OK)
            return false;
        sum = new_value(check,
                        (NLSemanticValueView){.type = type,
                                              .variant = variant,
                                              .sum_payload = payload},
                        arm->span);
        if (sum == 0)
            return false;
        if (payload != 0) {
            c->values[payload - 1].carrier = NL_CARRIER_SUM;
            c->values[payload - 1].sum_owner = sum;
        }
    }
    if (payload != 0) {
        if (arm->data.arm.wildcard)
            nl_sem_end_value(c, payload);
        else {
            c->values[payload - 1].carrier = NL_CARRIER_LOOSE;
            c->values[payload - 1].sum_owner = 0;
            char *name = source_name_copy(check, arm->data.arm.binding);
            if (name == NULL)
                return false;
            NLSymbolId symbol;
            NLCheckStatus status = nl_sem_bind_in_scope(
                c, name, payload, check->binding_floor, &symbol);
            free(name);
            if (!host(check, status, arm->span))
                return false;
            if (nl_ordinary_copy_product_type(c, payload_type) ||
                nl_ordinary_copy_sum_type(c, payload_type) ||
                nl_heap_array_type(c, payload_type))
                c->places[c->bindings[symbol - 1].view.place - 1]
                    .implicit_local = true;
            if (binder != NULL)
                *binder = symbol;
        }
    }
    c->values[sum - 1].carrier = NL_CARRIER_ENDED;
    c->values[sum - 1].sum_payload = 0;
    return true;
}

/* The Node link witness needs only a unit result and an unchanged public
 * frame. Prove EVERY normal arm against the incoming prefix, then discard
 * the temporary scrutinee locally. No arm-owned IDs or state are imported.
 * Exact semantic comparison is intentionally conservative (no widening). */
static bool node_unit_value_same(NLSemanticValueView a, NLSemanticValueView b)
{
    if (a.type != b.type || a.carrier != b.carrier ||
        a.owner_place != b.owner_place ||
        a.aggregate_owner != b.aggregate_owner ||
        a.dependencies != b.dependencies ||
        a.value_dependency_count != b.value_dependency_count ||
        memcmp(a.value_dependencies, b.value_dependencies,
               sizeof(a.value_dependencies)) != 0 ||
        a.domain != b.domain || ref_order(a.reference, b.reference) != 0 ||
        a.reference_count != b.reference_count ||
        a.span_start != b.span_start || a.span_length != b.span_length ||
        a.length_value != b.length_value || a.span_open != b.span_open ||
        a.span_formal != b.span_formal || a.slot_place != b.slot_place ||
        a.allocation_region != b.allocation_region ||
        a.occupancy.region != b.occupancy.region ||
        a.occupancy.start != b.occupancy.start ||
        a.occupancy.length != b.occupancy.length ||
        a.field_count != b.field_count ||
        !nl_same_ids(a.fields, b.fields, a.field_count) ||
        a.variant != b.variant || a.sum_payload != b.sum_payload ||
        a.sum_owner != b.sum_owner || a.scalar_known != b.scalar_known ||
        a.scalar_value != b.scalar_value)
        return false;
    for (size_t i = 0; i < a.reference_count; ++i)
        if (ref_order(a.references[i], b.references[i]) != 0)
            return false;
    return true;
}

bool nl_node_value_same(NLSemanticValueView a, NLSemanticValueView b)
{
    return node_unit_value_same(a, b);
}

static bool matched_package(const NLSemanticContext *c, NLValueId id,
                            NLValueId sum, NLValueId product, bool *consumed,
                            size_t depth)
{
    if (!id || id > c->value_count || consumed[id - 1] ||
        depth >= NL_SEMANTIC_MAX_DEPTH)
        return false;
    const NLSemanticValueView v = c->values[id - 1];
    if (v.sum_owner != sum || v.aggregate_owner != product ||
        !nl_list_holds(v.fields, v.field_count))
        return false;
    consumed[id - 1] = true;
    if (v.sum_payload &&
        !matched_package(c, v.sum_payload, id, 0, consumed, depth + 1))
        return false;
    for (size_t i = 0; i < v.field_count; ++i)
        if (!matched_package(c, v.fields[i], 0, id, consumed, depth + 1))
            return false;
    return true;
}

static bool fixed_arm_frame(const NLSemanticContext *before,
                            const NLSemanticContext *after, NLValueId input,
                            const NLCheckedField *change)
{
    if (before->domain_count != after->domain_count ||
        before->region_count != after->region_count)
        return false;
    NLValueId old_root = 0, new_root = 0, sibling = 0;
    if (change) {
        if (!change->present || !change->dependency_compatible ||
            change->access != NL_ACCESS_WRITE || change->index >= 2 ||
            !change->parent || change->parent > before->place_count ||
            !change->child || change->child > before->place_count ||
            !change->base || change->base > before->binding_count ||
            before->binding_count > after->binding_count ||
            before->place_count > after->place_count ||
            before->value_count > after->value_count ||
            before->scope_count > after->scope_count ||
            before->occurrence_count != after->occurrence_count)
            return false;
        const NLSemanticPlaceView root = before->places[change->parent - 1];
        const NLSemanticPlaceView child = before->places[change->child - 1];
        const NLSemanticPlaceView updated = after->places[change->parent - 1];
        const NLSemanticPlaceView installed = after->places[change->child - 1];
        if (!root.live || !root.independent_root || !root.implicit_local ||
            root.type != change->nominal || root.fixed_field_count != 2 ||
            root.fixed_fields[change->index] != change->child ||
            root.incarnation != change->parent_incarnation ||
            child.incarnation != change->child_incarnation ||
            before->bindings[change->base - 1].view.place != change->parent ||
            root.current_fact != change->parent_fact ||
            child.current_fact != change->child_fact ||
            child.current_value != change->old_value ||
            updated.current_fact != change->parent_post_fact ||
            installed.current_fact != change->child_post_fact ||
            change->parent_fact == change->parent_post_fact ||
            change->child_fact == change->child_post_fact ||
            installed.current_value != change->new_value ||
            change->new_value <= before->value_count ||
            change->payload_occurrence || change->post_payload_occurrence)
            return false;
        old_root = root.current_value;
        new_root = updated.current_value;
        if (!old_root || old_root > before->value_count ||
            new_root <= before->value_count || new_root > after->value_count)
            return false;
        NLSemanticValueView expected = before->values[old_root - 1];
        if (expected.field_count != 2 ||
            expected.fields[change->index] != change->old_value)
            return false;
        sibling = expected.fields[1 - change->index];
        if (!sibling || sibling > before->value_count ||
            change->new_value > after->value_count)
            return false;
        NLValueId members[2];
        members[change->index] = change->new_value;
        members[1 - change->index] = sibling;
        expected.fields = members;
        if (!nl_node_value_same(expected, after->values[new_root - 1]))
            return false;
    }
    for (size_t i = 0; i < before->domain_count; ++i)
        if (before->domains[i].live != after->domains[i].live ||
            before->domains[i].value != after->domains[i].value)
            return false;
    for (size_t i = 0; i < before->region_count; ++i)
        if (!same_region(&before->regions[i], &after->regions[i]))
            return false;
    for (size_t i = 0; i < before->binding_count; ++i) {
        NLSemanticBindingView a = before->bindings[i].view;
        const NLSemanticBindingView b = after->bindings[i].view;
        if (change && i + 1 == change->base) {
            if (a.value != old_root || a.availability != NL_AVAILABLE)
                return false;
            a.value = new_root;
        }
        if (a.availability != b.availability || a.type != b.type ||
            a.value != b.value || a.place != b.place ||
            before->bindings[i].hidden != after->bindings[i].hidden)
            return false;
    }
    for (size_t i = 0; i < before->place_count; ++i) {
        NLSemanticPlaceView a = before->places[i];
        const NLSemanticPlaceView b = after->places[i];
        if (change && i + 1 == change->parent) {
            a.current_value = new_root;
            a.current_fact = change->parent_post_fact;
        } else if (change && i + 1 == change->child) {
            a.current_value = change->new_value;
            a.current_fact = change->child_post_fact;
        }
        if (!same_place_frame(a, b) || a.current_value != b.current_value ||
            a.current_fact != b.current_fact ||
            a.payload_occurrence != b.payload_occurrence)
            return false;
    }
    for (size_t i = 0; i < before->scope_count; ++i)
        if (!same_scope(before->scopes[i], after->scopes[i]))
            return false;
    for (size_t i = 0; i < before->occurrence_count; ++i) {
        const NLSemanticOccurrenceView a = before->occurrences[i],
                                       b = after->occurrences[i];
        if (a.live != b.live || a.root != b.root ||
            a.payload_place != b.payload_place || a.variant != b.variant)
            return false;
    }
    bool consumed[NL_SEMANTIC_MAX_ENTRIES] = {false};
    /* Only the matched temporary and the members it owns can leave the frame.
     */
    if (input && !matched_package(before, input, 0, 0, consumed, 0))
        return false;
    for (size_t i = 0; i < before->value_count; ++i) {
        if (consumed[i])
            continue;
        NLSemanticValueView expected = before->values[i];
        if (change && (i + 1 == old_root || i + 1 == change->old_value)) {
            expected.carrier = NL_CARRIER_ENDED;
            expected.owner_place = 0;
            expected.aggregate_owner = 0;
        } else if (change && i + 1 == sibling) {
            expected.aggregate_owner = new_root;
        }
        if (!node_unit_value_same(expected, after->values[i]))
            return false;
    }
    return true;
}

static bool unit_arm_frame(const NLSemanticContext *before,
                           const NLSemanticContext *after, NLValueId input,
                           const NLCheckedNodeView *result,
                           const NLCheckedField *change)
{
    const NLValueId value = result->results[0].value;
    return !result->terminates && result->type == 1 &&
           result->result_count <= 1 &&
           (!result->result_count ||
            (value && value <= after->value_count &&
             after->values[value - 1].dependencies == NL_DEPENDENCY_FREE)) &&
           fixed_arm_frame(before, after, input, change);
}

bool nl_node_unit_arm_frame(const NLSemanticContext *before,
                            const NLSemanticContext *after, NLValueId input,
                            const NLCheckedNodeView *result)
{
    return unit_arm_frame(before, after, input, result, NULL);
}

/* Only a plain primitive result may leave these completed source arms.
 * Its package belongs to the arm world; callers create a fresh parent value
 * instead of treating equal post-fork numeric IDs as an identity mapping. */
static bool normal_scalar_result(const NLSemanticContext *c,
                                 const NLCheckedNodeView *result,
                                 NLSemanticTypeKind kind)
{
    if (result->terminates || result->result_count != 1 || result->type == 0 ||
        result->type > c->type_count ||
        c->types[result->type - 1].view.kind != kind ||
        !c->types[result->type - 1].view.is_copy ||
        !c->types[result->type - 1].view.is_discardable ||
        result->results[0].type != result->type ||
        result->results[0].value == 0 ||
        result->results[0].value > c->value_count)
        return false;
    const NLSemanticValueView v = c->values[result->results[0].value - 1];
    return v.type == result->type && v.carrier == NL_CARRIER_LOOSE &&
           !v.owner_place && v.dependencies == NL_DEPENDENCY_FREE &&
           !v.value_dependency_count && !v.reference_count &&
           !v.reference.place && !v.reference.scope &&
           !v.reference.occurrence_dependency && !v.domain && !v.slot_place &&
           !v.allocation_region && !v.occupancy.region && !v.aggregate_owner &&
           !v.field_count && !v.variant && !v.sum_payload && !v.sum_owner;
}

/* A normal scalar-sum match arm may carry a scalar or a scalar sum by value.
 * The frame check separately accounts for the scrutinee and locals. */
static bool normal_match_value(const NLSemanticContext *c,
                               const NLCheckedNodeView *result)
{
    const NLTypeId type = result->type;
    if (type == nl_semantic_unit_type(c))
        return true;
    if (nl_ordinary_copy_product_type(c, type) || nl_heap_array_type(c, type))
        return result->result_count == 1 &&
               nl_ordinary_copy_package(c, type, result->results[0].value, 0,
                                        0);
    const bool pointer = nl_root_pointer_type(c, type);
    if (!pointer && !nl_ordinary_copy_sum_type(c, type))
        return nl_ordinary_copy_member_type(c, type) &&
               normal_scalar_result(c, result, c->types[type - 1].view.kind);
    const NLCheckedResult output = result->results[0];
    NLSemanticValueView value;
    return result->result_count == 1 && output.type == type &&
           nl_semantic_value_view(c, output.value, &value) &&
           value.carrier == NL_CARRIER_LOOSE && !value.owner_place &&
           !value.sum_owner &&
           (pointer ? nl_link_pointer_package(c, type, value)
                    : nl_ordinary_sum_package(c, type, output.value));
}

static bool normal_u8_result(const NLSemanticContext *c,
                             const NLCheckedNodeView *result)
{
    return normal_scalar_result(c, result, NL_TYPE_U8);
}

static bool normal_control_result(const NLSemanticContext *c,
                                  const NLCheckedNodeView *result)
{
    return normal_u8_result(c, result) ||
           normal_scalar_result(c, result, NL_TYPE_BOOL);
}

static bool closed_copy_arm_frame(const NLSemanticContext *before,
                                  const NLSemanticContext *after,
                                  NLValueId input, const NLCheckedField *change)
{
    if (after->place_count < before->place_count ||
        after->scope_count < before->scope_count ||
        after->value_count < before->value_count ||
        after->binding_count < before->binding_count ||
        after->occurrence_count < before->occurrence_count ||
        nl_sem_validate(after) != NL_CHECK_OK)
        return false;
    for (size_t i = before->place_count; i < after->place_count; ++i)
        if (after->places[i].live)
            return false;
    for (size_t i = before->scope_count; i < after->scope_count; ++i)
        if (after->scopes[i].active)
            return false;
    for (size_t i = before->value_count; i < after->value_count; ++i)
        if (after->values[i].carrier != NL_CARRIER_ENDED &&
            !after->types[after->values[i].type - 1].view.is_discardable)
            return false;
    return fixed_arm_frame(before, after, input, change);
}

static bool scalar_copy_arm_frame(const NLSemanticContext *before,
                                  const NLSemanticContext *after,
                                  NLValueId input,
                                  const NLCheckedNodeView *result,
                                  const NLCheckedField *change)
{
    return normal_control_result(after, result) &&
           closed_copy_arm_frame(before, after, input, change);
}

bool nl_scalar_copy_arm_frame(const NLSemanticContext *before,
                              const NLSemanticContext *after, NLValueId input,
                              const NLCheckedNodeView *result)
{
    return scalar_copy_arm_frame(before, after, input, result, NULL);
}

/* Use the ordinary checked operands and result of this one Replace. The
 * write header and all locals have already passed normal close. */
const NLCheckedField *nl_array4_update_change(const NLCheckedFragment *f,
                                              const NLSemanticContext *world,
                                              NLCheckedNodeId body,
                                              NLSymbolId payload,
                                              NLSymbolId destination,
                                              const NLArray4UpdateSource *shape)
{
    const NLCheckedNodeView *block = nl_checked_node_view(f, body);
    if (!block || block->kind != NL_CHECKED_BLOCK || block->item_count != 1)
        return NULL;
    const NLCheckedNodeView *tail = nl_checked_node_view(f, block->tail);
    const NLCheckedNodeView *item = nl_checked_node_view(f, block->first_item);
    const NLCheckedNodeView *loan =
        item && item->kind == NL_CHECKED_STATEMENT
            ? nl_checked_node_view(f, item->initializer)
            : NULL;
    if (!tail || tail->kind != NL_CHECKED_IDENTIFIER ||
        tail->symbol != payload || tail->value_use != NL_VALUE_COPIED ||
        !loan || loan->kind != NL_CHECKED_LOAN_HEADER || loan->type != 1 ||
        !nl_array4_source_site(loan->span, shape->write) ||
        !loan->loan.implicit_local || loan->loan.is_exclusive ||
        loan->loan.from_ptr || loan->loan.access != NL_ACCESS_WRITE ||
        loan->loan.source != destination || !loan->loan.body_nonescape_proved ||
        !loan->loan.normal_result_forwarded || !loan->loan.scope ||
        loan->loan.scope > world->scope_count ||
        world->scopes[loan->loan.scope - 1].active)
        return NULL;
    const NLCheckedNodeView *inner = nl_checked_node_view(f, loan->initializer);
    const NLCheckedNodeView *drop =
        inner && inner->kind == NL_CHECKED_BLOCK && inner->type == 1 &&
                inner->item_count == 1
            ? nl_checked_node_view(f, inner->first_item)
            : NULL;
    const NLCheckedNodeView *replace =
        drop && drop->kind == NL_CHECKED_STATEMENT
            ? nl_checked_node_view(f, drop->initializer)
            : NULL;
    if (!replace || replace->kind != NL_CHECKED_REPLACE ||
        !nl_array4_source_site(replace->span, shape->replace) ||
        !replace->field.present || replace->field.base != destination ||
        replace->field.parent != loan->field.parent ||
        replace->field.index != loan->field.index ||
        replace->field.child != loan->loan.place ||
        replace->field.child_incarnation != loan->loan.incarnation ||
        replace->field.child_fact != loan->field.child_fact ||
        replace->field.old_value != loan->field.old_value ||
        replace->argument_count != 2 || replace->result_count != 1 ||
        replace->results[0].value != replace->field.old_value)
        return NULL;
    const NLCheckedNodeView *ref =
        nl_checked_node_view(f, replace->first_argument);
    const NLCheckedNodeView *value =
        ref ? nl_checked_node_view(f, ref->next_argument) : NULL;
    NLSemanticValueView actual_ref;
    if (!ref || ref->kind != NL_CHECKED_IDENTIFIER ||
        ref->symbol != loan->loan.ref_symbol || ref->result_count != 1 ||
        !nl_semantic_value_view(world, ref->results[0].value, &actual_ref) ||
        !actual_ref.reference.writable ||
        actual_ref.reference.place != replace->field.child ||
        actual_ref.reference.scope != loan->loan.scope ||
        actual_ref.reference.incarnation != loan->loan.incarnation || !value ||
        value->kind != NL_CHECKED_IDENTIFIER || value->symbol != payload ||
        value->value_use != NL_VALUE_COPIED || value->result_count != 1 ||
        value->results[0].value != replace->field.new_value ||
        !nl_copy_plain(world, replace->field.new_value,
                       nl_semantic_core_type(world, NL_TYPE_U8)))
        return NULL;
    return &replace->field;
}

/* One original lexical Node link may differ across two normal unit arms.
 * Authenticate the actual replace, then compare the rest of the complete
 * incoming frame. The comparison clone is never a semantic continuation.
 * No arm-private value, fact, place or occurrence is imported. */
static bool node_join_pointer(const NLSemanticContext *before,
                              const NLSemanticContext *world, NLValueId value,
                              NLTypeId node)
{
    const NLSemanticValueView pointer = world->values[value - 1];
    if (pointer.dependencies != NL_DEPENDENCY_FREE ||
        pointer.value_dependency_count != 0 || pointer.reference_count != 0 ||
        pointer.reference.provenance != NL_PROVENANCE_VALID ||
        !pointer.reference.readable || pointer.reference.scope != 0 ||
        pointer.reference.occurrence_dependency != 0)
        return false;
    for (size_t i = 0; i < before->place_count; ++i) {
        const NLSemanticPlaceView root = before->places[i];
        if (root.live && root.independent_root && root.type == node &&
            root.placement.region == 0 && pointer.reference.place == i + 1 &&
            pointer.reference.incarnation == root.incarnation)
            return true;
    }
    return false;
}

NLCheckStatus nl_node_join_arm_check(const NLSemanticContext *before,
                                     const NLCheckedFragment *arm,
                                     NLValueId input, NLPlaceId *changed)
{
    const NLSemanticContext *after = nl_checked_context(arm);
    const NLCheckedNodeView *result =
        nl_checked_node_view(arm, nl_checked_root(arm));
    if (result == NULL || result->terminates || result->type != 1 ||
        nl_control_exits_count(arm->exits) != 0 ||
        nl_control_exits_count(arm->loop_returns) != 0 ||
        nl_sem_validate(after) != NL_CHECK_OK)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLCheckedNodeView *write = NULL;
    for (size_t i = 1; i <= nl_checked_node_count(arm); ++i) {
        const NLCheckedNodeView *op = nl_checked_node_view(arm, i);
        if (op->kind == NL_CHECKED_MATCH || op->kind == NL_CHECKED_IF ||
            op->kind == NL_CHECKED_LOOP ||
            op->kind == NL_CHECKED_REGISTERED_CALL)
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        if (op->kind == NL_CHECKED_REPLACE) {
            if (write != NULL || !op->field.present || op->field.index != 0)
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            write = op;
        }
    }
    if (write == NULL)
        return nl_node_unit_arm_frame(before, after, input, result)
                   ? NL_CHECK_OK
                   : NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLCheckedField f = write->field;
    if (f.parent == 0 || f.parent > before->place_count || f.child == 0 ||
        f.child > before->place_count || (*changed != 0 && *changed != f.child))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLSemanticPlaceView parent = before->places[f.parent - 1],
                              child = before->places[f.child - 1],
                              post = after->places[f.child - 1];
    if (!parent.live || !parent.independent_root || !parent.implicit_local ||
        parent.placement.region != 0 ||
        !nl_recursive_local_type(before, parent.type) ||
        parent.fixed_field_count != 2 || parent.fixed_fields[0] != f.child ||
        !same_place_frame(parent, after->places[f.parent - 1]) ||
        !same_place_frame(child, post) || f.old_value != child.current_value ||
        f.parent_fact != parent.current_fact ||
        f.child_fact != child.current_fact ||
        f.payload_occurrence != child.payload_occurrence ||
        f.new_value != post.current_value ||
        f.child_post_fact != post.current_fact ||
        f.parent_post_fact != after->places[f.parent - 1].current_fact ||
        f.post_payload_occurrence != post.payload_occurrence ||
        f.parent_incarnation != parent.incarnation ||
        f.child_incarnation != child.incarnation ||
        after->values[parent.current_value - 1].carrier != NL_CARRIER_ENDED ||
        after->values[child.current_value - 1].carrier != NL_CARRIER_ENDED ||
        nl_fixed_change_dependencies(before, f.child, child.current_value) !=
            NL_CHECK_OK)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLSemanticValueView prior = before->values[child.current_value - 1];
    if (prior.variant == 0 || prior.dependencies != NL_DEPENDENCY_FREE ||
        prior.value_dependency_count != 0 ||
        (prior.sum_payload != 0 &&
         !node_join_pointer(before, before, prior.sum_payload, parent.type)))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const NLSemanticValueView incoming = after->values[post.current_value - 1];
    if (incoming.dependencies != NL_DEPENDENCY_FREE ||
        incoming.value_dependency_count != 0 || incoming.variant == 0)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    if (incoming.sum_payload != 0 &&
        !node_join_pointer(before, after, incoming.sum_payload, parent.type))
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    /* Surviving occurrence refs cannot follow a conditional Reset. */
    for (size_t i = 0; i < before->value_count; ++i) {
        const NLSemanticValueView v = before->values[i];
        if (v.carrier == NL_CARRIER_ENDED ||
            before->types[v.type - 1].view.kind != NL_TYPE_REF)
            continue;
        for (size_t j = 0; j < nl_sem_ref_count(v); ++j) {
            const NLReferenceFacts r = nl_sem_ref_fact(v, j);
            if (child.payload_occurrence != 0 &&
                r.occurrence_dependency == child.payload_occurrence &&
                scope_active(before, r.scope))
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        }
    }
    const NLPlaceId payload =
        post.payload_occurrence == 0
            ? 0
            : after->occurrences[post.payload_occurrence - 1].payload_place;
    for (size_t i = before->scope_count; i < after->scope_count; ++i)
        if (after->scopes[i].active)
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    for (size_t i = before->place_count; i < after->place_count; ++i)
        if ((after->places[i].live && i + 1 != payload) ||
            nl_recursive_local_type(after, after->places[i].type))
            return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    NLSemanticContext *comparison = NULL;
    const NLCheckStatus cloned = nl_sem_clone(after, &comparison);
    if (cloned != NL_CHECK_OK)
        return cloned;
    /* Restore ONLY the ownership bookkeeping changed by the authenticated
     * replace. All semantic contents, pointer facts and dependencies still
     * compare exactly; restoration is not validation or state commitment. */
    const NLValueId old[] = {
        parent.current_value, child.current_value,
        before->values[child.current_value - 1].sum_payload};
    for (size_t i = 0; i < 3; ++i)
        if (old[i] != 0) {
            NLSemanticValueView *v = &comparison->values[old[i] - 1];
            const NLSemanticValueView original = before->values[old[i] - 1];
            v->carrier = original.carrier;
            v->owner_place = original.owner_place;
            v->aggregate_owner = original.aggregate_owner;
            v->sum_owner = original.sum_owner;
        }
    comparison->places[f.parent - 1].current_value = parent.current_value;
    comparison->places[f.parent - 1].current_fact = parent.current_fact;
    comparison->places[f.child - 1].current_value = child.current_value;
    comparison->places[f.child - 1].current_fact = child.current_fact;
    comparison->places[f.child - 1].payload_occurrence =
        child.payload_occurrence;
    const NLPlaceId sibling = parent.fixed_fields[1];
    comparison->values[before->places[sibling - 1].current_value - 1]
        .aggregate_owner = parent.current_value;
    for (size_t i = 0; i < before->binding_count; ++i)
        if (before->bindings[i].view.place == f.parent)
            comparison->bindings[i].view.value = before->bindings[i].view.value;
    if (child.payload_occurrence != 0) {
        const NLSemanticOccurrenceView occurrence =
            before->occurrences[child.payload_occurrence - 1];
        comparison->occurrences[child.payload_occurrence - 1].live =
            occurrence.live;
        NLSemanticPlaceView *p =
            &comparison->places[occurrence.payload_place - 1];
        const NLSemanticPlaceView original =
            before->places[occurrence.payload_place - 1];
        p->live = original.live;
        p->current_value = original.current_value;
        p->current_fact = original.current_fact;
    }
    const bool same = nl_node_unit_arm_frame(before, comparison, input, result);
    nl_semantic_destroy(comparison);
    if (same)
        *changed = f.child;
    return same ? NL_CHECK_OK : NL_CHECK_ANALYSIS_PRECISION_LIMIT;
}

static bool node_memory_join(Check *check, NLCheckedNodeId match,
                             NLValueId input, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    size_t roots = 0;
    if (check->allocated_slice || check->loop != NULL || check->in_source_loan)
        return false;
    const NLTypeId pointer =
        c->types[c->values[input - 1].type - 1].option_target;
    if (pointer == 0 || c->types[pointer - 1].view.kind != NL_TYPE_PTR ||
        !nl_recursive_local_type(c, c->types[pointer - 1].view.target))
        return false;
    for (size_t i = 0; i < c->place_count; ++i)
        if (c->places[i].live && c->places[i].independent_root &&
            nl_recursive_local_type(c, c->places[i].type)) {
            if (!c->places[i].implicit_local ||
                c->places[i].placement.region != 0 ||
                c->places[i].fixed_field_count != 2)
                return false;
            ++roots;
        }
    if (roots != 2)
        return false;
    NLPlaceId changed = 0;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(check->artifact, match, i);
        if (arm == NULL)
            return false;
        const NLCheckStatus status =
            nl_node_join_arm_check(c, arm, input, &changed);
        if (status != NL_CHECK_OK) {
            if (status != NL_CHECK_ANALYSIS_PRECISION_LIMIT)
                (void)host(check, status, span);
            return false;
        }
    }
    if (changed == 0)
        return false;
    /* Dependencies are empty because BOTH incoming concrete packages and
     * their Copy pointers were proved free. Content/provenance is top, not
     * a None value and not an invented pointer. Subsequent match/extraction
     * remains a precision boundary. Reuse ordinary Change/Reset bookkeeping. */
    const NLValueId unknown = new_value(
        check, (NLSemanticValueView){.type = c->places[changed - 1].type},
        span);
    if (unknown == 0 ||
        !host(check, nl_fixed_change(c, changed, unknown, true), span))
        return false;
    refresh_bindings(check, c->places[changed - 1].parent_aggregate);
    end_temporary(check, input);
    view(check, match)->normal_arms = 2;
    view(check, match)->type = 1;
    return host(check, nl_node_join_finish(check->artifact, match, changed, c),
                span);
}

/* Identity prefix is qualified only by two owned snapshots captured at the
 * actual clone boundary. Fresh post-fork facts/IDs never enter this mapping. */
bool nl_packet_same_entry(const NLSemanticContext *a,
                          const NLSemanticContext *b)
{
    const NLCheckedNodeView unit = {.type = 1};
    if (a == NULL || b == NULL || a == b || a->type_count != b->type_count ||
        a->function_count != b->function_count ||
        a->value_count != b->value_count || a->place_count != b->place_count ||
        a->binding_count != b->binding_count ||
        a->scope_count != b->scope_count ||
        a->occurrence_count != b->occurrence_count ||
        a->last_value_fact != b->last_value_fact ||
        a->last_incarnation != b->last_incarnation ||
        nl_sem_validate(a) != NL_CHECK_OK || nl_sem_validate(b) != NL_CHECK_OK)
        return false;
    for (size_t i = 0; i < a->type_count; ++i) {
        const NLTypeEntry *x = &a->types[i], *y = &b->types[i];
        const NLSemanticTypeView u = x->view, v = y->view;
        if (u.kind != v.kind || u.is_copy != v.is_copy ||
            u.is_discardable != v.is_discardable || u.target != v.target ||
            u.access != v.access || u.is_exclusive != v.is_exclusive ||
            u.layout_known != v.layout_known ||
            u.variant_count != v.variant_count ||
            u.field_count != v.field_count || u.size != v.size ||
            u.alignment != v.alignment || x->incomplete != y->incomplete ||
            x->recursive_header != y->recursive_header ||
            x->allocated_target != y->allocated_target ||
            x->one_backing_target != y->one_backing_target ||
            x->option_target != y->option_target ||
            x->ordinary_result != y->ordinary_result ||
            !nl_same_ids(x->field_types, y->field_types, u.field_count) ||
            memcmp(x->variant_types, y->variant_types,
                   sizeof(x->variant_types)) != 0)
            return false;
    }
    for (size_t i = 0; i < a->function_count; ++i)
        if (a->functions[i].body != b->functions[i].body ||
            a->functions[i].owner_receiver != b->functions[i].owner_receiver)
            return false;
    for (size_t i = 0; i < a->binding_count; ++i)
        if (strcmp(a->bindings[i].name, b->bindings[i].name) != 0)
            return false;
    return nl_node_unit_arm_frame(a, b, 0, &unit);
}

/* Exact ancestor-prefix equivalence; suffix claims must all be closed.
 * Post-fork numeric IDs are never compared across worlds or imported. */
static bool allocated_suffix_closed(const NLSemanticContext *expected,
                                    const NLSemanticContext *arm,
                                    const NLCheckedNodeView *result)
{
    if (result->result_count == 1 &&
        (result->results[0].value == 0 ||
         result->results[0].value > arm->value_count ||
         result->results[0].type != 1 ||
         arm->values[result->results[0].value - 1].type != 1))
        return false;
    if (arm->region_count < expected->region_count ||
        arm->domain_count < expected->domain_count ||
        arm->place_count < expected->place_count ||
        arm->value_count < expected->value_count ||
        arm->binding_count < expected->binding_count ||
        arm->scope_count < expected->scope_count ||
        arm->occurrence_count < expected->occurrence_count ||
        nl_sem_validate(arm) != NL_CHECK_OK)
        return false;
    for (size_t j = expected->region_count; j < arm->region_count; ++j)
        if (arm->regions[j].view.live)
            return false;
    for (size_t j = expected->domain_count; j < arm->domain_count; ++j)
        if (arm->domains[j].live)
            return false;
    for (size_t j = expected->place_count; j < arm->place_count; ++j)
        if (arm->places[j].live)
            return false;
    for (size_t j = expected->value_count; j < arm->value_count; ++j)
        if (arm->values[j].carrier != NL_CARRIER_ENDED &&
            !arm->types[arm->values[j].type - 1].view.is_discardable)
            return false;
    return true;
}

bool nl_allocated_post_matches(const NLSemanticContext *expected,
                               const NLSemanticContext *arm,
                               const NLCheckedNodeView *result)
{
    if (!allocated_suffix_closed(expected, arm, result))
        return false;
    NLSemanticContext prefix = *arm;
    prefix.region_count = expected->region_count;
    prefix.domain_count = expected->domain_count;
    return nl_node_unit_arm_frame(expected, &prefix, 0, result);
}

/* Keeping the ancestor needs exact equality of its live and ended state,
 * including current facts and owners. Arm-local loans must also be closed. */
static bool allocated_retained_post_matches(const NLSemanticContext *before,
                                            const NLSemanticContext *arm,
                                            const NLCheckedNodeView *result)
{
    if (!nl_allocated_post_matches(before, arm, result))
        return false;
    for (size_t i = before->scope_count; i < arm->scope_count; ++i)
        if (arm->scopes[i].active)
            return false;
    return true;
}

/* A terminal edge is not a normal arm. Reuse the function-exit kernel on
 * the ancestor-derived closed-H goal, then compare the actual ended world.
 * This lane has no caller-visible prefix or result package to transfer. */
static bool allocated_unit_return(Check *branch,
                                  const NLSemanticContext *expected,
                                  NLCheckedNodeId body)
{
    const NLCheckedNodeView *b = view(branch, body);
    if (!branch->in_function_body || branch->in_source_loan || branch->loop ||
        branch->function_result != 1 || branch->function_binding_floor ||
        branch->function_place_floor || branch->function_scope_floor ||
        !branch->terminated || !b || !b->terminates || b->type ||
        b->result_count || b->returned.type != 1 || b->returned.value ||
        b->kind != NL_CHECKED_BLOCK || b->tail || !b->item_count ||
        nl_control_exits_count(branch->artifact->exits) != 1 ||
        !nl_control_exits_only_return(branch->artifact->exits,
                                      branch->function_target))
        return false;
    NLCheckedNodeId last = b->first_item;
    for (size_t i = 1; i < b->item_count; ++i) {
        const NLCheckedNodeView *n = view(branch, last);
        if (!n || n->terminates || !n->next_item)
            return false;
        last = n->next_item;
    }
    const NLCheckedNodeView *ret = view(branch, last);
    const NLCheckedNodeView *operand =
        ret ? view(branch, ret->initializer) : NULL;
    const NLControlExitView *edge =
        nl_control_exit_view(branch->artifact->exits, 0);
    if (!ret || ret->kind != NL_CHECKED_RETURN || !ret->terminates ||
        ret->next_item || ret->returned.type != 1 || ret->returned.value ||
        !operand || operand->kind != NL_CHECKED_UNIT || operand->type != 1 ||
        operand->result_count || !edge || edge->count != 1 ||
        edge->values[0].type != 1 || edge->values[0].value ||
        !nl_packet_same_entry(
            branch->context,
            nl_control_state_context((NLControlState *)edge->state)))
        return false;
    Check goal = *branch;
    goal.context = NULL;
    if (!host(branch, nl_sem_clone(expected, &goal.context), b->span))
        return false;
    const bool ended =
        end_bindings(&goal, 0, b->span) &&
        host(&goal, nl_sem_function_exit(goal.context, 0, 0), b->span);
    /* Unit denotes absence of a package for this comparison only. No unit
     * normal result is issued for the terminal arm. */
    const NLCheckedNodeView unit = {.type = 1};
    const bool same = ended && nl_allocated_post_matches(
                                   goal.context, branch->context, &unit);
    nl_semantic_destroy(goal.context);
    if (goal.status != NL_CHECK_OK) {
        inherit_check_diagnostic(branch, &goal);
    }
    return same;
}

#include "allocated_current_check_internal.h"

/* The members of a grant can already have their own lexical owners.  Find
 * the current pair by the original backing and full extent, then run the
 * same move and raw deallocation checks as a source deallocation. */
static NLCheckStatus close_split_raw_prefix(Check *goal, NLSourceSpan span)
{
    NLSemanticContext *c = goal->context;
    const NLBackingRegionId region = 1;
    const NLTypeId allocation = nl_semantic_core_type(c, NL_TYPE_ALLOCATION),
                   storage = nl_semantic_core_type(c, NL_TYPE_STORAGE);
    NLSymbolId owners[2] = {0};
    for (size_t i = 0; i < c->binding_count; ++i) {
        const NLBindingEntry binding = c->bindings[i];
        if (binding.hidden || binding.view.availability != NL_AVAILABLE ||
            (binding.view.type != allocation && binding.view.type != storage))
            continue;
        const NLSemanticValueView v = c->values[binding.view.value - 1];
        if (v.carrier != NL_CARRIER_PLACE ||
            v.owner_place != binding.view.place)
            continue;
        if (v.type == allocation && v.allocation_region == region) {
            if (owners[0])
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            owners[0] = i + 1;
        }
        if (v.type == storage && v.occupancy.region == region &&
            !v.occupancy.start &&
            v.occupancy.length == c->regions[0].view.size) {
            if (owners[1])
                return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            owners[1] = i + 1;
        }
    }
    if (!owners[0] || !owners[1])
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    NLValueId moved[2] = {0};
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeId node = binding_use(goal, owners[i], span, span);
        if (!node)
            return goal->status;
        moved[i] = view(goal, node)->results[0].value;
    }
    const NLRawOperation release = {
        .kind = NL_RAW_DEALLOCATE, .source = goal->source, .span = span};
    NLCheckedNodeView event = {.kind = NL_CHECKED_DEALLOCATE};
    return nl_raw_apply(c, &release, moved, &event, &goal->diagnostic);
}

/* The first Some has already issued the whole grant. Build the same closed
 * ancestor comparison that the typed capture builds, using raw release on a
 * scratch copy. Actual arms must still prove their own cleanup. */
static NLCheckStatus allocated_raw_prefix(Check *check, NLTypeId h,
                                          NLSourceSpan span,
                                          NLSemanticContext **out,
                                          NLCheckedNodeView *certificate)
{
    NLSemanticContext *c = check->context;
    NLSemanticBindingView original = {0};
    NLSemanticValueView package, allocation, raw;
    if (c->region_count != 1 || c->domain_count || !c->regions[0].view.live)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const bool whole =
        nl_semantic_binding_view(c, check->allocation_bundle, &original) &&
        c->types[original.type - 1].one_backing_target &&
        (!h || c->types[original.type - 1].one_backing_target == h) &&
        nl_semantic_value_view(c, original.value, &package) &&
        package.field_count == 2 && package.carrier == NL_CARRIER_PLACE &&
        nl_semantic_value_view(c, package.fields[0], &allocation) &&
        nl_semantic_value_view(c, package.fields[1], &raw) &&
        allocation.allocation_region == 1 && raw.occupancy.region == 1 &&
        owner_carrier(c, original.value);
    /* The older owner-choice lane needs a whole bundle of the selected
     * target type. An ordinary Copy result does not transfer that bundle. */
    if (h && !whole)
        return NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    NLSemanticContext *closed = NULL;
    NLCheckStatus status = nl_sem_clone(c, &closed);
    if (status != NL_CHECK_OK)
        return status;
    NLCheckedFragment scratch = {.source = check->source, .context = closed};
    Check goal = {
        .context = closed, .artifact = &scratch, .source = check->source};
    status = whole ? release_whole_raw(&goal, original.value, span)
                   : close_split_raw_prefix(&goal, span);
    free(scratch.nodes);
    if (status != NL_CHECK_OK) {
        nl_semantic_destroy(closed);
        return status;
    }
    certificate->captured_frame_closed = true;
    certificate->captured_backing = 1;
    *out = closed;
    return NL_CHECK_OK;
}

static NLCheckStatus allocated_closed_goal(Check *check, NLTypeId target,
                                           NLSourceSpan span,
                                           NLSemanticContext **closed,
                                           NLCheckedNodeView *certificate,
                                           bool *raw_capture)
{
    NLCheckStatus status =
        nl_allocated_closed_prefix(check->context, closed, certificate);
    if (status == NL_CHECK_ANALYSIS_PRECISION_LIMIT) {
        status = allocated_raw_prefix(check, target, span, closed, certificate);
        *raw_capture = target && status == NL_CHECK_OK;
    }
    return status;
}

/* A Break or a Continue is compared with the frame of its loop, and the
 * function boundary joins what the Returns leave in the places of the caller.
 * What this function allocated or made has to have ended before a Return. */
static bool allocated_exits(Check *branch, NLSourceSpan span)
{
    for (size_t i = 0; i < nl_control_exits_count(branch->artifact->exits);
         ++i) {
        const NLControlExitView *edge =
            nl_control_exit_view(branch->artifact->exits, i);
        if (edge->kind != NL_EXIT_RETURN)
            continue;
        const NLSemanticContext *post =
            nl_control_state_context((NLControlState *)edge->state);
        const NLCheckedNodeView result = {.type = edge->values[0].type,
                                          .result_count = edge->count,
                                          .results = {edge->values[0]}};
        if (!branch->in_function_body || branch->in_source_loan ||
            !nl_control_target_same(edge->target, branch->function_target) ||
            edge->count != 1 || result.type != branch->function_result ||
            /* An owner that was already there may leave through this edge.
             * The checks below still end everything this function made. */
            !(normal_match_value(post, &result) ||
              ordinary_resource_owner(post, result.type)))
            return false;
        for (size_t j = branch->function_domain_floor; j < post->domain_count;
             ++j)
            if (post->domains[j].live)
                return false;
        for (size_t j = branch->function_region_floor; j < post->region_count;
             ++j)
            if (post->regions[j].view.live)
                return false;
        if (!host(branch, nl_raw_validate(post), span))
            return false;
    }
    return true;
}

static NLCheckedNodeId allocated_owner_choice(Check *branch,
                                              const NLSyntaxNode *syntax,
                                              NLValueId first, NLValueId second,
                                              const NLSemanticContext *closed)
{
    const NLSourceSpan span = nl_syntax_node_view(syntax)->span;
    NLSemanticContext *world = NULL;
    if (!host(branch, nl_sem_clone(branch->context, &world), span))
        return 0;
    NLCheckedFragment *alternate = malloc(sizeof(*alternate));
    if (!alternate) {
        nl_semantic_destroy(world);
        (void)host(branch, NL_CHECK_OUT_OF_MEMORY, span);
        return 0;
    }
    *alternate = (NLCheckedFragment){.source = branch->source,
                                     .context = world,
                                     .destroy_context = nl_semantic_destroy};
    if (!host(branch, nl_h_custody_attach(branch->artifact, alternate), span))
        goto failure;
    Check other = *branch;
    other.artifact = alternate;
    other.context = world;
    OwnerChoice choices[2] = {{.original = {first, second}, .arm = 0},
                              {.original = {first, second}, .arm = 1}};
    branch->owner_choice = &choices[0];
    NLCheckedNodeId body = expression(branch, syntax);
    branch->owner_choice = NULL;
    if (!body)
        goto failure;
    other.owner_choice = &choices[1];
    alternate->root = expression(&other, syntax);
    if (!alternate->root) {
        inherit_check_diagnostic(branch, &other);
        goto failure;
    }
    if (!choices[0].selected || !choices[1].selected || branch->terminated ||
        other.terminated ||
        !nl_allocated_post_matches(closed, branch->context,
                                   view(branch, body)) ||
        !nl_allocated_post_matches(closed, world,
                                   view(&other, alternate->root))) {
        fail(branch, NL_CHECK_ANALYSIS_PRECISION_LIMIT, span,
             "ALLOCATED-CHOICE-PRECISION",
             "both original-grant continuations must close their allocation "
             "world");
        goto failure;
    }
    if (!host(branch, nl_copy_body_seal_calls(alternate), span) ||
        !host(branch, nl_raw_validate(world), span) ||
        !host(branch,
              nl_h_custody_reserve(branch->artifact, alternate,
                                   NL_CUSTODY_OWNER_ALTERNATE, 0, 0),
              span))
        goto failure;
    nl_h_custody_commit(branch->artifact, alternate, NL_CUSTODY_OWNER_ALTERNATE,
                        0);
    if (branch->result_world)
        retain_entry_world(branch, branch->result_world);
    return body;
failure:
    nl_checked_destroy(alternate);
    return 0;
}

typedef struct {
    NLTypeId type; /* of every normal arm's result */
    size_t actual; /* arm of a known tag, or no arm index */
    NLValueId input;
    bool borrowed;
    const char *precision;
} NormalMatch;

/* Continue after several completing arms with the rule of an IF: the same
 * originals ended on each edge, and one joined value for each Copy place that
 * any of them changed. */
static bool join_normal_arms(Check *check, NLCheckedNodeId id,
                             const NormalMatch *match, NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLSemanticContext *post[NL_SEMANTIC_MAX_VARIANTS];
    NLCheckedResult result[NL_SEMANTIC_MAX_VARIANTS];
    size_t arm[NL_SEMANTIC_MAX_VARIANTS], edges = 0, actual = SIZE_MAX;
    for (size_t i = 0; i < view(check, id)->item_count; ++i) {
        const NLCheckedFragment *body =
            nl_checked_match_arm(check->artifact, id, i);
        const NLCheckedNodeView *root = nl_checked_node_view(body, body->root);
        if (root->terminates)
            continue;
        if (i == match->actual)
            actual = edges;
        arm[edges] = i;
        post[edges] = body->context;
        result[edges++] = root->results[0];
    }
    bool changed = false, updates[NL_SEMANTIC_MAX_ENTRIES] = {false};
    const size_t shared_values =
        nl_checked_match_arm(check->artifact, id, 0)->branch_value_prefix;
    if (!same_outer_availability(check, post, edges, span))
        return false;
    const size_t normal = edges;
    bool differ = false;
    for (size_t i = 1; open_paths(check) && i < edges && !differ; ++i)
        differ = different_objects(c, post[0], post[i], c->place_count) ||
                 different_links(c, (CopyIncoming){post[0], result[0].value},
                                 (CopyIncoming){post[i], result[i].value});
    if (differ) {
        if (actual == SIZE_MAX &&
            !choose_path(check, false, edges, &actual, span))
            return false;
        post[0] = post[actual];
        result[0] = result[actual];
        arm[0] = arm[actual];
        edges = 1;
        actual = SIZE_MAX;
    }
    if (!end_common_originals(check, post, edges, 0, &changed, span))
        return false;
    const NLValueId input = match->borrowed ? 0 : match->input;
    NLPlaceId target = 0;
    const size_t frames =
        normal_edge_frames(check, post, result, edges, input, updates, &target);
    if (frames != edges) {
        const NLCheckedFragment *body =
            nl_checked_match_arm(check->artifact, id, arm[frames]);
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT,
             nl_checked_node_view(body, body->root)->span, match->precision,
             "normal arm changes more than its outer Copy places");
        return false;
    }
    /* A known normal tag chooses one edge. The others were still checked. */
    if (actual != SIZE_MAX) {
        post[0] = post[actual];
        result[0] = result[actual];
        edges = 1;
    }
    changed |= target != 0;
    if (!join_copy_changes(check, post, edges, shared_values, NULL, updates,
                           span))
        return false;
    CopyIncoming incoming[COPY_JOIN_EDGES];
    NLValueId joined = 0;
    if (match->type != nl_semantic_unit_type(c)) {
        for (size_t i = 0; i < edges; ++i)
            incoming[i] = (CopyIncoming){post[i], result[i].value};
        const bool link =
            nl_root_pointer_type(c, match->type) ||
            (!check->loop && !match->borrowed && nl_link_type(c, match->type));
        const bool imported = changed || match->borrowed;
        if (link)
            joined = join_copy_packages(check, incoming, edges, span);
        else if (imported)
            joined = join_copy_packages(check, incoming, edges, span);
        else
            joined = unknown_product_member(check, match->type, span, 0);
        if (!joined || (!link && !imported &&
                        !join_bounds(check, joined, incoming, edges, span)))
            return false;
    }
    if (match->input)
        end_temporary(check, match->input);
    NLCheckedNodeView *node = view(check, id);
    node->normal_arms = normal;
    node->normal_frame_unchanged = !changed;
    node->type = match->type;
    node->result_count = joined != 0;
    node->results[0] = (NLCheckedResult){joined ? match->type : 0, joined};
    return !changed || match->borrowed ||
           host(check,
                nl_h_custody_record_copy_match_join(check->artifact, id, c,
                                                    target),
                span);
}

static bool join_arm_results(Check *, NLCheckedNodeId, NLValueId, NLSourceSpan);

/* A responsibility that an ordinary grant's arm hands to its continuation:
 * the arm's non-Copy result, a pointer to a live root, or a backing or Domain
 * that began inside the arm and is still live. */
static bool grant_arm_carries(const NLSemanticContext *before,
                              const NLSemanticContext *post, NLTypeId type)
{
    if (!post->types[type - 1].view.is_copy ||
        post->types[type - 1].view.kind == NL_TYPE_PTR)
        return true;
    for (size_t i = before->region_count; i < post->region_count; ++i)
        if (post->regions[i].view.live)
            return true;
    for (size_t i = before->domain_count; i < post->domain_count; ++i)
        if (post->domains[i].live)
            return true;
    return false;
}

/* The other outcome has left, so the sole normal edge is the continuation.
 * As for an IF, replay it in this world: the grant, its original identity and
 * every later effect stay together, and nothing is joined. */
static bool replay_grant_arm(Check *check, NLCheckedNodeId id,
                             const NLSyntaxView *arm, NLTypeId option,
                             NLTypeId target, bool success, size_t sites,
                             NLSourceSpan span)
{
    if (!check->branch_budget)
        check->branch_budget = &check->branch_steps;
    if (*check->branch_budget >= NL_SEMANTIC_MAX_ENTRIES) {
        fail(check, NL_CHECK_RESOURCE_LIMIT, span, "P13-BRANCH-WORK-LIMIT",
             "finite branch checking/replay work budget exceeded");
        return false;
    }
    ++*check->branch_budget;
    NLSemanticContext *c = check->context;
    NLCheckedNodeView grant = {.span = span};
    check->status = nl_allocated_grant(c, option, target, success, &grant,
                                       &check->diagnostic);
    if (check->status != NL_CHECK_OK)
        return false;
    Check chosen = *check;
    chosen.allocated_slice |= success;
    chosen.copy_grant = true;
    chosen.recursive_grant = false;
    chosen.in_match_arm = true;
    chosen.binding_floor = chosen.arm_floor = c->binding_count;
    chosen.has_arm_floor = true;
    NLCheckedNodeId body = 0;
    if (function_arm(&chosen, arm, grant.results[0].value, success ? 2 : 1,
                     false, NULL))
        body = replay_branch_state(&chosen, arm->data.arm.body, sites);
    if (!body) {
        inherit_check_diagnostic(check, &chosen);
        return false;
    }
    check->allocated_slice = chosen.allocated_slice;
    check->copy_grant = true;
    const NLCheckedNodeView result = *view(check, body);
    NLCheckedNodeView *match = view(check, id);
    match->normal_arms = 1;
    match->type = result.type;
    match->result_count =
        result.type == nl_semantic_unit_type(c) ? 0 : result.result_count;
    if (match->result_count)
        match->results[0] = result.results[0];
    return host(check,
                nl_h_custody_record_copy_match_join(check->artifact, id, c, 0),
                span);
}

static NLCheckedNodeId allocated_match(Check *check, const NLSyntaxView *syntax,
                                       NLCheckedNodeId bound)
{
    const NLSyntaxView *trial =
        bound ? NULL : nl_syntax_node_view(syntax->data.match.scrutinee);
    const NLCheckedNodeView *held = bound ? view(check, bound) : NULL;
    const NLSourceSpan trial_span = bound ? held->span : trial->span;
    const NLTypeId h = bound ? held->allocation_target
                             : check_type(check, trial->data.call.type);
    if (!h)
        return 0;
    if (check->allocation_budget == NULL)
        check->allocation_budget = &check->allocation_sites;
    const bool certified = check->closure_probe ||
                           (nl_recursive_local_type(check->context, h) &&
                            check->context->types[h - 1].view.field_count == 4);
    /* The arms of a Copy grant join by the rule of any other choice, so any
     * number of them can be live, in a row or in a loop. */
    const bool ordinary =
        !certified && !nl_recursive_local_type(check->context, h);
    const size_t limit = certified ? 5 : 2;
    if (!ordinary &&
        (check->loop != NULL || *check->allocation_budget >= limit ||
         (*check->allocation_budget != 0 &&
          ((!check->allocation_some_path) ||
           (certified ? check->allocation_depth == 0
                      : check->allocation_depth != 1) ||
           !check->allocated_slice)) ||
         check->allocation_depth >= limit ||
         (check->allocation_depth != 0 && !check->allocated_slice) ||
         check->artifact->captured_post != NULL ||
         check->artifact->captured_closure != NULL)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, trial_span,
             "ALLOCATED-CARDINALITY-PROFILE",
             "allocation of a self-referential target requires one outer trial "
             "and at most one nested Some-arm trial, outside loops");
        return 0;
    }
    if (!bound)
        ++*check->allocation_budget;
    const NLTypeId option =
        bound ? held->type : allocation_option(check, h, trial_span);
    if (!option)
        return 0;
    NLSemanticContext *c = check->context;
    const NLSyntaxView *arms[2] = {0};
    for (const NLSyntaxNode *n = syntax->data.match.arms; n != NULL;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *a = nl_syntax_node_view(n);
        size_t variant = sum_variant(check, option, a->data.arm.variant);
        if (variant == 0)
            return 0;
        if (arms[variant - 1] != NULL ||
            (variant == 2) != a->data.arm.payload ||
            (variant == 2 && a->data.arm.wildcard)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->span, "ALLOCATED-PATTERN",
                 "allocation outcome requires unique None and consuming Some "
                 "binding");
            return 0;
        }
        arms[variant - 1] = a;
    }
    if (arms[0] == NULL || arms[1] == NULL) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             "ALLOCATED-EXHAUSTIVENESS",
             "both allocation outcomes must be checked");
        return 0;
    }
    const NLCheckedNodeId init =
        bound ? bound : allocation_trial(check, trial_span, h, option, 0);
    if (init == 0)
        return 0;
    NLCheckedNodeId id = add(
        check, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH,
                                   .span = syntax->span,
                                   .initializer = init,
                                   .item_count = 2,
                                   .match_binding_prefix = c->binding_count});
    if (id == 0)
        return 0;
    if (!check->definition && !certified && check->origin_root &&
        check->origin_invocation &&
        !host(check,
              nl_h_origin_site(check->origin_root, check->origin_invocation,
                               check->origin_call, check->artifact, id, init,
                               c),
              syntax->span))
        return 0;
    NLSemanticContext *closed_prefix = NULL;
    NLCheckedNodeView certificate = {0};
    NLCapturedClosure *closure = NULL;
    bool raw_capture = false;
    if (certified) {
        if (!closure_status(check, nl_captured_closure_create(c, &closure),
                            trial_span))
            return 0;
        check->artifact->captured_closure = closure;
        check->artifact->destroy_captured_closure = nl_captured_closure_destroy;
        check->artifact->captured_match = id;
        closure->parent_world = check->artifact->context;
        if (closure->view.count != 0) {
            closed_prefix = (NLSemanticContext *)closure->view.closed_post;
            certificate.captured_frame_closed = true;
        }
    } else if (check->allocated_slice && !ordinary) {
        const NLCheckStatus s = allocated_closed_goal(
            check, h, trial_span, &closed_prefix, &certificate, &raw_capture);
        if (s != NL_CHECK_OK) {
            if (s == NL_CHECK_ANALYSIS_PRECISION_LIMIT)
                fail(check, s, trial_span, "ALLOCATED-CAPTURE-PRECISION",
                     "nested trial requires one dependency-free live captured "
                     "head with exact allocation/domain owners");
            else
                (void)host(check, s, trial_span);
            return 0;
        }
    }
    NLTypeId normal_type = 0;
    size_t normal = 0, sole = 0, sites[2] = {0};
    PathChoices choices[2] = {{0}};
    bool has_copy_return = false, carries = false;
    NLCheckedField current = {0};
    Paths *const paths = open_paths(check);
    const bool impossible = paths && paths->impossible;
    for (size_t i = 0; i < 2; ++i) {
        Check branch = *check;
        branch.context = NULL;
        branch.artifact = NULL;
        branch.allocated_slice = check->allocated_slice || i == 1;
        branch.copy_grant = nl_allocated_copy_type(c, h);
        branch.recursive_grant |= !branch.copy_grant;
        branch.allocation_depth = check->allocation_depth + 1;
        branch.allocation_some_path = i == 1;
        branch.in_match_arm = true;
        branch.binding_floor = branch.arm_floor = c->binding_count;
        branch.has_arm_floor = true;
        if (!host(&branch, nl_sem_clone(c, &branch.context), arms[i]->span))
            goto failure;
        branch.artifact = malloc(sizeof(*branch.artifact));
        if (branch.artifact == NULL) {
            (void)host(&branch, NL_CHECK_OUT_OF_MEMORY, arms[i]->span);
            goto failure;
        }
        *branch.artifact = (NLCheckedFragment){0};
        branch.artifact->source = check->source;
        branch.artifact->context = branch.context;
        branch.artifact->destroy_context = nl_semantic_destroy;
        branch.artifact->branch_value_prefix = c->value_count;
        branch.artifact->branch_fact_prefix = c->last_value_fact;
        if (ordinary)
            branch.artifact->grant_parent = check->artifact;
        if (!host(&branch,
                  nl_h_custody_attach(check->artifact, branch.artifact),
                  arms[i]->span))
            goto failure;
        nl_h_origin_fork(check->artifact, id, i, branch.artifact);
        if (closure != NULL &&
            !host(&branch,
                  nl_sem_clone(branch.context, &closure->branches[i].entry),
                  arms[i]->span))
            goto failure;
        if (closure != NULL)
            closure->branches[i].entry_origin = closure->branches[i].entry;
        NLCheckedNodeView grant = {.span = trial_span};
        branch.status = nl_allocated_grant(branch.context, option, h, i == 1,
                                           &grant, &branch.diagnostic);
        if (branch.status != NL_CHECK_OK)
            goto failure;
        NLCheckedNodeId event = add(&branch, grant);
        NLSymbolId binder = 0;
        if (event == 0 ||
            !function_arm(&branch, arms[i], grant.results[0].value, i + 1,
                          false, &binder))
            goto failure;
        branch.allocation_body = nl_syntax_node_view(arms[i]->data.arm.body);
        branch.allocation_bundle = binder;
        sites[i] = allocation_sites(check);
        choices[i].first = paths ? paths->used : 0;
        NLCheckedNodeId body =
            raw_capture && i == 1
                ? allocated_owner_choice(
                      &branch, arms[i]->data.arm.body,
                      c->bindings[check->allocation_bundle - 1].view.value,
                      branch.context->bindings[binder - 1].view.value,
                      closed_prefix)
                : expression(&branch, arms[i]->data.arm.body);
        if (body == 0)
            goto failure;
        choices[i].last = paths ? paths->used : 0;
        if (paths)
            paths->impossible = impossible;
        forget_assumed(branch.context, c->place_count);
        NLCheckedNodeView result = *view(&branch, body);
        const bool copy_return =
            ordinary && nl_control_exits_count(branch.artifact->exits) != 0;
        if (copy_return && !allocated_exits(&branch, arms[i]->span)) {
            if (branch.status == NL_CHECK_OK)
                fail(&branch, NL_CHECK_ANALYSIS_PRECISION_LIMIT, arms[i]->span,
                     "ALLOCATED-RETURN-PRECISION",
                     "Return requires its exact closed allocation frame and "
                     "an ordinary Copy or received owner result");
            goto failure;
        }
        has_copy_return |= copy_return;
        const bool copy_result =
            !certified && !branch.terminated && result.type != 1 &&
            (ordinary ? normal_match_value(branch.context, &result)
                      : normal_control_result(branch.context, &result));
        /* Verify the exact resource frame independently of the loose Copy
         * result. No arm-local value ID is installed in the parent world. */
        const NLCheckedNodeView unit = {.type = 1};
        const NLCheckedNodeView *frame_result = copy_result ? &unit : &result;
        if (ordinary && !branch.terminated &&
            !host(&branch, nl_raw_validate(branch.context), arms[i]->span))
            goto failure;
        const NLSemanticContext *expected = closed_prefix ? closed_prefix : c;
        const bool unit_frame =
            ordinary
                ? result.type == 1
                : nl_allocated_post_matches(expected, branch.context, &result);
        const bool value_arm =
            copy_result &&
            (ordinary || allocated_retained_post_matches(
                             expected, branch.context, frame_result));
        const bool terminal =
            branch.terminated &&
            (copy_return || (!ordinary && i == 0 && !certified &&
                             allocated_unit_return(&branch, expected, body)));
        if (branch.status != NL_CHECK_OK)
            goto failure;
        bool current_arm = false, caller_sealed = false;
        NLCheckedField delta = {0};
        if (!ordinary && !terminal && !branch.terminated && !certified &&
            i == 1 && normal == 1 && result.type == 1 &&
            result.result_count <= 1 && (!normal_type || normal_type == 1) &&
            !unit_frame &&
            allocated_current_candidate(expected, branch.context, &delta)) {
            branch.artifact->root =
                add(&branch, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH_ARM,
                                                 .span = arms[i]->span,
                                                 .variant = i + 1,
                                                 .symbol = binder,
                                                 .initializer = event,
                                                 .tail = body,
                                                 .type = 1,
                                                 .field = delta});
            if (!branch.artifact->root ||
                !host(&branch, nl_copy_body_seal_calls(branch.artifact),
                      arms[i]->span))
                goto failure;
            caller_sealed = true;
            NLCheckStatus joined =
                allocated_current_frame(expected, branch.artifact, &delta);
            if (joined != NL_CHECK_OK &&
                joined != NL_CHECK_ANALYSIS_PRECISION_LIMIT) {
                (void)host(&branch, joined, arms[i]->span);
                goto failure;
            }
            current_arm =
                joined == NL_CHECK_OK &&
                (!current.present || allocated_current_same(&current, &delta));
            if (current_arm)
                current = delta;
        }
        const bool carried = ordinary && !branch.terminated &&
                             grant_arm_carries(c, branch.context, result.type);
        carries |= carried;
        if ((branch.terminated && !terminal) ||
            (!terminal &&
             ((normal_type && normal_type != result.type) ||
              (!current_arm && !value_arm && !unit_frame && !carried)))) {
            fail(&branch, NL_CHECK_ANALYSIS_PRECISION_LIMIT, arms[i]->span,
                 closed_prefix != NULL || (ordinary && check->allocated_slice)
                     ? "ALLOCATED-CAPTURED-JOIN-PRECISION"
                     : "ALLOCATED-CLOSED-WORLD-PRECISION",
                 "each allocation world must close its own responsibilities "
                 "and prove the exact captured-prefix post-state");
            goto failure;
        }
        if (!terminal) {
            normal_type = result.type;
            ++normal;
            sole = i;
        }
        if (!branch.artifact->root)
            branch.artifact->root = add(
                &branch, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH_ARM,
                                             .span = arms[i]->span,
                                             .variant = i + 1,
                                             .symbol = binder,
                                             .initializer = event,
                                             .tail = body,
                                             .type = terminal ? 0 : 1,
                                             .terminates = terminal,
                                             .returned = branch.returned,
                                             .normal_frame_unchanged =
                                                 !terminal && !closed_prefix});
        if ((value_arm || (carried && result.type != 1)) &&
            branch.artifact->root) {
            NLCheckedNodeView *arm = view(&branch, branch.artifact->root);
            arm->type = result.type;
            arm->result_count = 1;
            arm->results[0] = result.results[0];
        }
        /* Seal this real completed allocation arm before any publication.
         * Only its direct source-owned callees can receive its immutable graph;
         * a failure leaves parent/closure ownership on the old cleanup path. */
        if (branch.artifact->root == 0 ||
            (!caller_sealed &&
             !host(&branch, nl_copy_body_seal_calls(branch.artifact),
                   arms[i]->span)) ||
            !host(&branch,
                  nl_control_exits_union(&check->artifact->exits,
                                         branch.artifact->exits),
                  arms[i]->span) ||
            !host(&branch,
                  nl_control_exits_union(&check->artifact->loop_returns,
                                         branch.artifact->loop_returns),
                  arms[i]->span))
            goto failure;
        if (closure != NULL) {
            closure->branches[i].arm = branch.artifact;
            closure->branches[i].world = branch.context;
        }
        nl_h_origin_arm(check->artifact, id, i, branch.artifact);
        const size_t ownership_slot = check->artifact->arm_count;
        if (!save_arm(check, id, branch.artifact, arms[i]->span))
            goto failure;
        nl_h_origin_take_arm(check->artifact, id, i, ownership_slot);
        continue;
    failure:
        if (branch.status == NL_CHECK_OUT_OF_MEMORY)
            (void)host(check, branch.status, arms[i]->span);
        else if (branch.status != NL_CHECK_OK) {
            inherit_check_diagnostic(check, &branch);
        }
        if (branch.artifact != NULL)
            nl_checked_destroy(branch.artifact);
        else
            nl_semantic_destroy(branch.context);
        if (closure == NULL)
            nl_semantic_destroy(closed_prefix);
        return 0;
    }
    if (!normal && has_copy_return) {
        check->terminated = true;
        check->returned = (NLCheckedResult){0};
        view(check, id)->terminates = true;
        nl_h_origin_finish_site(check->artifact, id);
        if (!check->definition && check->result_world)
            retain_entry_world(check, check->result_world);
        return id;
    }
    if (ordinary && normal == 1 && carries) {
        const size_t used = begin_path_replay(paths, choices[sole], false);
        if (!replay_grant_arm(check, id, arms[sole], option, h, sole == 1,
                              sites[sole], syntax->span))
            return 0;
        end_path_replay(paths, choices[sole], used);
        if (check->result_world)
            retain_entry_world(check, check->result_world);
        nl_h_origin_finish_site(check->artifact, id);
        return id;
    }
    if (ordinary && carries && normal_type != 1) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "ALLOCATED-ORIGIN-JOIN-PRECISION",
             "several normal allocation outcomes cannot select one carried "
             "owner");
        return 0;
    }
    if (ordinary) {
        const NormalMatch match = {
            .type = normal_type,
            .actual = SIZE_MAX,
            .precision = check->allocated_slice
                             ? "ALLOCATED-CAPTURED-JOIN-PRECISION"
                             : "ALLOCATED-CLOSED-WORLD-PRECISION"};
        if (!join_normal_arms(check, id, &match, syntax->span))
            return 0;
        if (check->result_world &&
            (!check->definition || !view(check, id)->normal_frame_unchanged))
            retain_entry_world(check, check->result_world);
        nl_h_origin_finish_site(check->artifact, id);
        return id;
    }
    if (current.present) {
        NLSemanticContext *joined = NULL;
        if (normal != 2 ||
            !host(check,
                  allocated_current_join(closed_prefix ? closed_prefix : c,
                                         &current, &joined),
                  syntax->span)) {
            /* Until captured_post takes it, the legacy closed prefix is
             * locally owned. The failed join destroys only its own clone. */
            if (closure == NULL)
                nl_semantic_destroy(closed_prefix);
            return 0;
        }
        if (closed_prefix) {
            nl_semantic_destroy(closed_prefix);
            closed_prefix = joined;
        } else {
            nl_sem_commit(c, joined);
        }
        view(check, id)->field = current;
        if (check->result_world)
            *check->result_world = true;
    }
    view(check, id)->type = 1;
    view(check, id)->normal_arms = normal;
    view(check, id)->normal_frame_unchanged =
        closed_prefix == NULL && !current.present;
    view(check, id)->captured_frame_closed = closed_prefix != NULL;
    if (closure != NULL &&
        !closure_status(check, nl_captured_closure_finish(check->artifact, id),
                        syntax->span))
        return 0;
    if (closed_prefix != NULL) {
        /* Both arms proved this ancestor-derived target. No arm is selected. */
        NLSemanticContext *continuation = NULL;
        if (!host(check, nl_sem_clone(closed_prefix, &continuation),
                  syntax->span)) {
            if (closure == NULL)
                nl_semantic_destroy(closed_prefix);
            return 0;
        }
        nl_sem_commit(c, continuation);
        check->artifact->captured_post = closed_prefix;
        check->artifact->captured_match = id;
        if (closure == NULL)
            check->artifact->destroy_captured_post = nl_semantic_destroy;
        NLCheckedNodeView *v = view(check, id);
        v->captured_frame_closed = certificate.captured_frame_closed;
        v->captured_backing = certificate.captured_backing;
        v->captured_root = certificate.captured_root;
        v->captured_incarnation = certificate.captured_incarnation;
        v->captured_domain = certificate.captured_domain;
        v->captured_allocation = certificate.captured_allocation;
        v->captured_domain_binding = certificate.captured_domain_binding;
    }
    view(check, id)->type = 1;
    view(check, id)->normal_arms = normal;
    view(check, id)->normal_frame_unchanged =
        !certificate.captured_frame_closed && !current.present;
    if (normal_type != 1) {
        const NLValueId value =
            unknown_product_member(check, normal_type, syntax->span, 0);
        if (!value || !join_arm_results(check, id, value, syntax->span))
            return 0;
        view(check, id)->type = normal_type;
        view(check, id)->result_count = 1;
        view(check, id)->results[0] =
            (NLCheckedResult){.type = normal_type, .value = value};
    }
    /* The invocation shares its caller's world. Seal the final world at
     * entry, after the caller has consumed the result and closed its locals. */
    nl_h_origin_finish_site(check->artifact, id);
    return id;
}

/* A guard only changes its owned arm world. A post-match widening uses the
 * same place and drops variant/value facts without exporting an arm's IDs. */
static bool join_arm_results(Check *check, NLCheckedNodeId match,
                             NLValueId joined, NLSourceSpan span)
{
    bool found = false;
    for (size_t i = 0; i < view(check, match)->item_count; ++i) {
        const NLCheckedFragment *arm =
            nl_checked_match_arm(check->artifact, match, i);
        const NLCheckedNodeView *root = nl_checked_node_view(arm, arm->root);
        if (!root->terminates &&
            !fold_bounds(check, joined, &found, arm->context,
                         root->results[0].value, span))
            return false;
    }
    return true;
}

static bool set_match_sum(Check *check, NLPlaceId place, NLValueId next,
                          NLSourceSpan span)
{
    NLSemanticContext *c = check->context;
    const NLValueId old = c->places[place - 1].current_value;
    NLValueFactId fact;
    if (!host(check, nl_sem_fresh_fact(c, &fact), span))
        return false;
    nl_sum_detach(c, place);
    nl_sem_end_value(c, old);
    c->places[place - 1].current_value = next;
    c->places[place - 1].current_fact = fact;
    c->values[next - 1].carrier = NL_CARRIER_PLACE;
    c->values[next - 1].owner_place = place;
    if (!host(check, nl_sum_attach(c, place), span) ||
        !host(check, nl_sum_payload_changed(c, place), span))
        return false;
    refresh_sum_bindings(check, place);
    return true;
}

static bool borrowed_function_arm(Check *check, const NLSyntaxView *arm,
                                  NLValueId input, size_t variant,
                                  NLSymbolId *binder, NLReferenceFacts *child)
{
    NLSemanticContext *c = check->context;
    const NLSemanticValueView ref = c->values[input - 1];
    const NLSemanticTypeView mode = c->types[ref.type - 1].view;
    const NLPlaceId place = ref.reference.place;
    const NLTypeId target =
        c->types[mode.target - 1].variant_types[variant - 1];
    /* An affine observation binds no payload. Even an alternate arm keeps
     * the original package and occurrence in its own isolated world. */
    if (!c->types[mode.target - 1].view.is_copy &&
        (!target || arm->data.arm.wildcard))
        return true;
    /* An alternate tag is only a hypothesis in the arm's cloned world.
     * Ref uses there still check currentness. The parent replay below uses
     * only the actual tag and retains its installed occurrence. */
    if (c->values[c->places[place - 1].current_value - 1].variant != variant) {
        const NLValueId payload =
            target
                ? alternative_payload(check, c->places[place - 1].current_value,
                                      variant, arm->span)
                : 0;
        if (target && !payload)
            return false;
        const NLValueId next =
            new_value(check,
                      (NLSemanticValueView){.type = mode.target,
                                            .variant = variant,
                                            .sum_payload = payload},
                      arm->span);
        if (!next)
            return false;
        if (payload) {
            c->values[payload - 1].carrier = NL_CARRIER_SUM;
            c->values[payload - 1].sum_owner = next;
        }
        if (!set_match_sum(check, place, next, arm->span))
            return false;
    }
    if (!target || arm->data.arm.wildcard)
        return true;
    const NLOccurrenceId occurrence = c->places[place - 1].payload_occurrence;
    if (!occurrence || occurrence > c->occurrence_count)
        return host(check, NL_CHECK_INTERNAL_ERROR, arm->span);
    const NLSemanticOccurrenceView current = c->occurrences[occurrence - 1];
    const NLTypeId type =
        compound(check, NL_TYPE_REF, target, mode.access, false, arm->span);
    NLScopeId scope;
    if (!type ||
        !host(check, nl_sem_new_scope(c, ref.reference.scope, true, &scope),
              arm->span))
        return false;
    *child = (NLReferenceFacts){
        .place = current.payload_place,
        .incarnation = c->places[current.payload_place - 1].incarnation,
        .scope = scope,
        .provenance = NL_PROVENANCE_VALID,
        .readable = true,
        .writable = mode.access == NL_ACCESS_WRITE,
        .occurrence_dependency = occurrence};
    const NLValueId value = new_value(
        check, (NLSemanticValueView){.type = type, .reference = *child},
        arm->span);
    if (!value)
        return false;
    char *name = source_name_copy(check, arm->data.arm.binding);
    if (!name)
        return false;
    const NLCheckStatus status =
        nl_sem_bind_in_scope(c, name, value, check->binding_floor, binder);
    free(name);
    return host(check, status, arm->span);
}

static bool close_borrowed_arm(Check *check, NLReferenceFacts child,
                               NLSourceSpan span)
{
    if (!child.scope)
        return true;
    NLSemanticContext *c = check->context;
    const NLCheckStatus status =
        nl_sem_function_exit(c, child.scope - 1, c->place_count);
    if (status != NL_CHECK_OK) {
        fail(check, status, span, "SUM-PAYLOAD-SCOPE",
             "arm result or surviving state depends on its payload loan");
        return false;
    }
    c->scopes[child.scope - 1].active = false;
    return true;
}

static BorrowedArm borrowed_arm_entry(const Check *arm,
                                      const NLSemanticContext *entry,
                                      NLPlaceId root, NLScopeId scope,
                                      NLValueId input)
{
    const NLSemanticContext *c = arm->context;
    return (BorrowedArm){
        .outer = arm->borrowed_arm,
        .entry = entry,
        .root = root,
        .fact = c->places[root - 1].current_fact,
        .variant = c->values[c->places[root - 1].current_value - 1].variant,
        .scope = scope,
        .input = input};
}

/* Recheck the deciding arm in the caller's ID space. Its exits stay owned by
 * the checked arm. */
static bool replay_borrowed_arm(Check *check, const NLSyntaxView *arm,
                                NLValueId input, size_t variant, NLPlaceId root,
                                size_t sites, NLValueId *result)
{
    NLSemanticContext *entry = NULL;
    if (!host(check, nl_sem_clone(check->context, &entry), arm->span))
        return false;
    Check chosen = *check;
    chosen.in_match_arm = true;
    chosen.has_arm_floor = true;
    chosen.binding_floor = chosen.arm_floor = check->context->binding_count;
    NLSymbolId binder = 0;
    NLReferenceFacts child = {0};
    NLCheckedNodeId body = 0;
    if (borrowed_function_arm(&chosen, arm, input, variant, &binder, &child)) {
        const BorrowedArm selected =
            borrowed_arm_entry(&chosen, entry, root, child.scope, input);
        chosen.borrowed_arm = &selected;
        body = replay_branch_state(&chosen, arm->data.arm.body, sites);
        if (body && close_borrowed_arm(&chosen, child, arm->span))
            (void)leave_borrowed_arm(&chosen, &selected);
        else
            body = 0;
    }
    nl_semantic_destroy(entry);
    if (!body) {
        inherit_check_diagnostic(check, &chosen);
        return false;
    }
    if (view(&chosen, body)->result_count)
        *result = view(&chosen, body)->results[0].value;
    return true;
}

static bool ordinary_loop_match_arm(const Check *arm)
{
    const NLControlExits *exits = arm->artifact->exits;
    const size_t count = nl_control_exits_count(exits);
    if (nl_control_exits_count(arm->artifact->loop_returns))
        return false;
    for (size_t i = 0; i < count; ++i) {
        const NLControlExitView *exit = nl_control_exit_view(exits, i);
        if (!nl_control_target_same(exit->target, exit->kind == NL_EXIT_RETURN
                                                      ? arm->function_target
                                                      : arm->loop->target))
            return false;
    }
    return !arm->terminated || count != 0;
}

/* A link with no known target gets one here: a root of its own, which is gone
 * when the unreached arm ends. */
static bool assume_link_target(Check *arm, NLSymbolId binder, NLPlaceId *target,
                               NLSourceSpan span)
{
    NLSemanticContext *c = arm->context;
    if (!binder || !nl_link_pointer_type(c, c->bindings[binder - 1].view.type))
        return true;
    const NLValueId link = c->bindings[binder - 1].view.value;
    if (c->values[link - 1].reference.provenance != NL_PROVENANCE_UNKNOWN)
        return true;
    const NLTypeId node = c->types[c->values[link - 1].type - 1].view.target;
    const NLValueId package = unknown_product_member(arm, node, span, 0);
    /* Any Domain will do, because the arm can use the link under each one. */
    NLDomainId domain = c->domain_count;
    while (domain && !c->domains[domain - 1].live)
        --domain;
    if (!package ||
        !host(arm, nl_raw_assume_root(c, package, domain, target), span))
        return false;
    c->values[link - 1].reference =
        (NLReferenceFacts){.place = *target,
                           .incarnation = c->places[*target - 1].incarnation,
                           .provenance = NL_PROVENANCE_VALID,
                           .readable = true,
                           .writable = true};
    return true;
}

static NLCheckedNodeId function_match(Check *check, const NLSyntaxView *syntax)
{
    if (check->bound_allocation && syntax == check->bound_allocation->match) {
        const NLCheckedNodeId trial = check->bound_allocation->trial;
        check->bound_allocation = NULL;
        return allocated_match(check, syntax, trial);
    }
    if (nl_syntax_node_view(syntax->data.match.scrutinee)->kind ==
        NL_SYNTAX_ALLOCATED_TRY)
        return allocated_match(check, syntax, 0);
    const bool capture_read_match = captured_nodes(check);
    if (capture_read_match &&
        !host(check,
              nl_captured_read_begin(check->artifact, NL_CHECKED_MATCH,
                                     check->context),
              syntax->span))
        return 0;
    check->span_option = true;
    NLCheckedNodeId init = expression(check, syntax->data.match.scrutinee);
    if (init == 0 || check->terminated)
        return init;
    NLValueId input = one_result(check, init);
    if (input == 0)
        return 0;
    NLSemanticContext *c = check->context;
    const NLSemanticValueView scrutinee = c->values[input - 1];
    const NLSemanticTypeView mode = c->types[scrutinee.type - 1].view;
    const bool borrowed =
        mode.kind == NL_TYPE_REF && nl_ordinary_sum_type(c, mode.target);
    const bool borrowed_affine =
        borrowed && !c->types[mode.target - 1].view.is_copy;
    NLPlaceId place = 0, borrowed_root = 0;
    if (borrowed) {
        if (mode.is_exclusive ||
            (borrowed_affine && mode.access != NL_ACCESS_READ)) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "SUM-BORROWED-MATCH-PROFILE",
                 "borrowed Copy sum match requires an ordinary lexical loan");
            return 0;
        }
        if (!concrete_ref(check, input, syntax->span) ||
            !reference_live(check, input, syntax->span))
            return 0;
        place = scrutinee.reference.place;
        borrowed_root =
            ordinary_sum_loan_root(check, scrutinee.reference, mode.access);
        if (!borrowed_root) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                 "SUM-BORROWED-MATCH-PROFILE",
                 "match needs the current lexical sum or its actual payload");
            return 0;
        }
        if (conflicts(check, place, PLACE_ACCESS, input, syntax->span))
            return 0;
        if (!check->branch_budget)
            check->branch_budget = &check->branch_steps;
        if (*check->branch_budget >= NL_SEMANTIC_MAX_ENTRIES) {
            (void)host(check, NL_CHECK_RESOURCE_LIMIT, syntax->span);
            return 0;
        }
        ++*check->branch_budget;
    }
    const NLSemanticValueView value =
        borrowed ? c->values[c->places[place - 1].current_value - 1]
                 : scrutinee;
    const NLTypeId type = value.type;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    const bool array_match =
        check->array4_read && check->in_source_loan &&
        nl_syntax_node_view(check->array4_read->syntax.match) == syntax &&
        init == check->artifact->array4_read &&
        c->types[type - 1].option_target == u8;
    const bool result_match =
        !array_match && (nl_ordinary_copy_sum_type(c, type) || borrowed_affine);
    const bool owned_match = !borrowed && nl_ordinary_sum_type(c, type) &&
                             !c->types[type - 1].view.is_copy;
    if (check->in_match_arm && !check->allocated_slice && !result_match) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "P6-NESTED-MATCH", "nested match needs an ordinary Copy sum");
        return 0;
    }
    /* A detached Copy sum is independent of any loan around the match. Its
     * arms can rejoin the current ordinary iteration. */
    const bool detached_match = result_match && !borrowed;
    const bool loop_match = result_match && check->loop != NULL;
    if (detached_match && (check->in_source_loan || loop_match) &&
        ((loop_match && !ordinary_loop_control(check->loop)) ||
         value.carrier != NL_CARRIER_LOOSE ||
         !nl_ordinary_sum_package(c, type, input))) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "RESULT-MATCH-PROFILE",
             "Copy sum match needs a detached ordinary sum package and an "
             "ordinary enclosing iteration");
        return 0;
    }
    if (nl_sum_unknown_node_option(c, value)) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "NODE-JOIN-POST-PRECISION",
             "joined Node link has unknown variant and pointer provenance");
        return 0;
    }
    if (c->types[type - 1].view.kind != NL_TYPE_SUM ||
        (!value.variant && !nl_ordinary_sum_unknown(c, value))) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "P9-MATCH-PRECISION",
             "function match requires a concrete registered sum value");
        return 0;
    }
    bool seen[NL_SEMANTIC_MAX_VARIANTS] = {false};
    size_t variants[NL_SEMANTIC_MAX_VARIANTS] = {0}, count = 0;
    const NLSyntaxNode *arms[NL_SEMANTIC_MAX_VARIANTS] = {0};
    for (const NLSyntaxNode *arm = syntax->data.match.arms; arm != NULL;
         arm = nl_syntax_next_argument(arm)) {
        const NLSyntaxView *a = nl_syntax_node_view(arm);
        if (a->data.arm.payload && !a->data.arm.wildcard &&
            !lexical_source_name(check, a->data.arm.binding))
            return 0;
        size_t variant = sum_variant(check, type, a->data.arm.variant);
        if (variant == 0)
            return 0;
        if (seen[variant - 1]) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->span, "P6-EXHAUSTIVENESS",
                 "duplicate variant arm");
            return 0;
        }
        seen[variant - 1] = true;
        NLTypeId payload = c->types[type - 1].variant_types[variant - 1];
        if ((payload != 0) != a->data.arm.payload) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->span, "P6-PATTERN-SHAPE",
                 "pattern payload shape does not match variant");
            return 0;
        }
        if (borrowed_affine && payload && !a->data.arm.wildcard) {
            const NLValueId member =
                variant == value.variant &&
                        payload == nl_semantic_domain_type(c)
                    ? value.sum_payload
                    : 0;
            const NLDomainId domain = member ? c->values[member - 1].domain : 0;
            if (!domain || domain > c->domain_count ||
                !c->domains[domain - 1].live) {
                fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, a->span,
                     "SUM-BORROWED-MATCH-PROFILE",
                     "named affine borrow needs the current live Domain "
                     "payload");
                return 0;
            }
        }
        if (!borrowed && payload != 0 && a->data.arm.wildcard &&
            !c->types[payload - 1].view.is_discardable) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->span, "P6-PAYLOAD-DISCARD",
                 "wildcard requires Discardable payload");
            return 0;
        }
        arms[count] = arm;
        variants[count++] = variant;
    }
    if (count != c->types[type - 1].view.variant_count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "P6-EXHAUSTIVENESS",
             "every variant requires exactly one arm");
        return 0;
    }
    const bool array_copy = array_match && count == 2;
    const bool array_update = array_copy && check->array4_read->destination;
    if (array_copy)
        for (size_t i = 0; i < count; ++i)
            if (!(array_update && arms[i] == check->array4_read->update.some) &&
                !nl_array4_match_tail(
                    check->source, nl_syntax_node_view(arms[i]), variants[i])) {
                fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
                     "ARRAY4-MATCH-PROFILE",
                     "Array4 match requires a u8 literal and a Some payload "
                     "use");
                return 0;
            }
    NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH,
                                       .span = syntax->span,
                                       .initializer = init,
                                       .borrowed_match = borrowed,
                                       .match_binding_prefix = c->binding_count,
                                       .item_count = count});
    if (id == 0)
        return 0;

    size_t normal = 0, normal_index = 0, actual_index = 0;
    const NLTypeId ptr = c->types[type - 1].option_target;
    bool node_unit_join =
        ptr != 0 && nl_recursive_local_type(c, c->types[ptr - 1].view.target);
    bool scalar_copy_join =
        (array_copy && !array_update) ||
        (node_unit_join && check->allocated_slice && !check->closure_probe &&
         c->types[c->types[ptr - 1].view.target - 1].view.field_count == 2);
    NLTypeId normal_type = 0;
    if (node_unit_join && count == 2 && !check->allocated_slice &&
        check->loop == NULL && !check->in_source_loan &&
        !host(check, nl_node_join_prepare(check->artifact, id, c, input),
              syntax->span))
        return 0;

    size_t sites[NL_SEMANTIC_MAX_VARIANTS] = {0};
    Paths *const paths = open_paths(check);
    const bool impossible = paths && paths->impossible;
    PathChoices choices[NL_SEMANTIC_MAX_VARIANTS] = {{0}};
    for (size_t i = 0; i < count; ++i) {
        if (variants[i] == value.variant)
            actual_index = i;
        const NLSyntaxView *a = nl_syntax_node_view(arms[i]);
        Check branch = *check;
        branch.context = NULL;
        branch.artifact = NULL;
        branch.in_match_arm = true;
        branch.binding_floor = branch.arm_floor = c->binding_count;
        branch.has_arm_floor = true;
        IntegerGuardPath entered = {.world = c,
                                    .outer = check->integer_guard_path};
        if ((result_match || owned_match) &&
            nl_integer_guard_at(check->artifact, c, id, variants[i],
                                &entered.guard))
            branch.integer_guard_path = &entered;
        if (!host(&branch, nl_sem_clone(c, &branch.context), a->span))
            goto failure;
        branch.artifact = malloc(sizeof(*branch.artifact));
        if (branch.artifact == NULL) {
            (void)host(&branch, NL_CHECK_OUT_OF_MEMORY, a->span);
            goto failure;
        }
        *branch.artifact = (NLCheckedFragment){
            .source = check->source,
            .context = branch.context,
            .destroy_context = nl_semantic_destroy,
            .result_match_parent =
                result_match || owned_match ? check->artifact : NULL,
            .result_match_node = result_match || owned_match ? id : 0,
            .result_match_arm_index = result_match || owned_match ? i : 0,
            .branch_value_prefix =
                result_match || owned_match ? c->value_count : 0,
            .branch_fact_prefix =
                result_match || owned_match ? c->last_value_fact : 0};
        if (!host(&branch,
                  nl_h_custody_attach(check->artifact, branch.artifact),
                  a->span))
            goto failure;
        if (!host(&branch,
                  nl_node_join_fork(check->artifact, id, i, branch.artifact),
                  a->span))
            goto failure;
        NLSymbolId binder = 0;
        NLReferenceFacts child = {0};
        if (!(borrowed ? borrowed_function_arm(&branch, a, input, variants[i],
                                               &binder, &child)
                       : function_arm(&branch, a, input, variants[i], true,
                                      &binder)))
            goto failure;
        if (branch.artifact->result_match_parent && !borrowed && binder) {
            branch.artifact->result_match_payload =
                branch.context->bindings[binder - 1].view.value;
            branch.artifact->result_match_variant = variants[i];
        }
        NLPlaceId assumed = 0;
        branch.unreached |= value.variant && variants[i] != value.variant;
        if (branch.unreached && !borrowed &&
            !assume_link_target(&branch, binder, &assumed, a->span))
            goto failure;
        BorrowedArm selected;
        if (borrowed) {
            selected = borrowed_arm_entry(&branch, c, borrowed_root,
                                          child.scope, input);
            branch.borrowed_arm = &selected;
        }
        sites[i] = allocation_sites(check);
        choices[i].first = paths ? paths->used : 0;
        if (paths)
            paths->impossible |= value.variant && variants[i] != value.variant;
        NLCheckedNodeId body = expression(&branch, a->data.arm.body);
        if (body == 0)
            goto failure;
        choices[i].last = paths ? paths->used : 0;
        if (paths)
            paths->impossible = impossible;
        const bool exits =
            nl_control_exits_count(branch.artifact->exits) ||
            nl_control_exits_count(branch.artifact->loop_returns);
        if (loop_match && (!borrowed || exits) &&
            (!ordinary_loop_control(check->loop) ||
             !ordinary_loop_match_arm(&branch))) {
            fail(&branch, NL_CHECK_SEMANTIC_UNSUPPORTED, a->span,
                 "RESULT-MATCH-PROFILE",
                 "Copy sum match in an ordinary loop requires normal arms "
                 "or unloaned break/continue to that loop");
            goto failure;
        }
        /* Each exit left this arm before its own state was captured. The
         * arm's world can still hold the payload scope of such a fork. */
        if (borrowed) {
            if (!branch.terminated &&
                !close_borrowed_arm(&branch, child, a->span))
                goto failure;
            (void)leave_borrowed_arm(&branch, &selected);
        }
        forget_assumed(branch.context, c->place_count);
        if (!branch.terminated) {
            ++normal;
            normal_index = i;
        }
        const NLCheckedNodeView result = *view(&branch, body);
        if ((result_match || (owned_match && count > 1)) &&
            !branch.terminated) {
            if ((normal_type && normal_type != result.type) ||
                !normal_match_value(branch.context, &result)) {
                fail(&branch, NL_CHECK_ANALYSIS_PRECISION_LIMIT, a->span,
                     "RESULT-MATCH-CONTINUATION",
                     "normal sum arms require the same Copy result type");
                goto failure;
            }
        }
        if (array_update) {
            const NLCheckedField *change =
                variants[i] == 2
                    ? nl_array4_update_change(branch.artifact, branch.context,
                                              body, binder,
                                              check->array4_read->destination,
                                              &check->array4_read->update)
                    : NULL;
            if ((variants[i] == 2 && !change) || result.type != u8 ||
                !scalar_copy_arm_frame(c, branch.context, input, &result,
                                       change)) {
                fail(
                    &branch, NL_CHECK_ANALYSIS_PRECISION_LIMIT, a->span,
                    "ARRAY4-UPDATE-FRAME",
                    "arm must close with only its selected destination change");
                goto failure;
            }
        }
        node_unit_join =
            node_unit_join && !branch.terminated &&
            nl_control_exits_count(branch.artifact->exits) == 0 &&
            nl_control_exits_count(branch.artifact->loop_returns) == 0 &&
            nl_node_unit_arm_frame(c, branch.context, input, &result);
        scalar_copy_join =
            scalar_copy_join && !branch.terminated &&
            (!array_copy || result.type == u8) &&
            (!normal_type || normal_type == result.type) &&
            nl_control_exits_count(branch.artifact->exits) == 0 &&
            nl_control_exits_count(branch.artifact->loop_returns) == 0 &&
            nl_scalar_copy_arm_frame(c, branch.context, input, &result);
        if (!branch.terminated)
            normal_type = result.type;
        branch.artifact->root = add(
            &branch, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH_ARM,
                                         .span = a->span,
                                         .variant = variants[i],
                                         .symbol = binder,
                                         .initializer = body,
                                         .terminates = branch.terminated,
                                         .type = result.type,
                                         .result_count = result.result_count,
                                         .results = {result.results[0]},
                                         .returned = branch.returned});
        const bool projects_exits = result_match || owned_match;
        if (!projects_exits &&
            !host(check,
                  nl_control_exits_union(&check->artifact->exits,
                                         branch.artifact->exits),
                  a->span))
            goto failure;
        if (!host(check,
                  nl_control_exits_union(&check->artifact->loop_returns,
                                         branch.artifact->loop_returns),
                  a->span))
            goto failure;
        if (branch.artifact->root == 0 ||
            /* Authenticate this completed arm's own direct call graph, as
             * for IF/allocation arms; never borrow a parent's caller seal. */
            !host(&branch, nl_copy_body_seal_calls(branch.artifact), a->span) ||
            !save_arm(check, id, branch.artifact, a->span))
            goto failure;
        /* After save_arm the enclosing artifact owns the arm on failure. */
        if (projects_exits &&
            !host(check, merge_arm_exits(check, id, branch.artifact), a->span))
            return 0;
        continue;
    failure:
        unreached_failure(paths, &branch);
        if (branch.status != NL_CHECK_OK) {
            inherit_check_diagnostic(check, &branch);
        }
        if (branch.artifact != NULL)
            nl_checked_destroy(branch.artifact);
        else
            nl_semantic_destroy(branch.context);
        return 0;
    }
    if (borrowed && normal == 0) {
        end_temporary(check, input);
        check->terminated = true;
        check->returned = (NLCheckedResult){0};
        view(check, id)->terminates = true;
        return id;
    }
    if (result_match && normal > 1) {
        const NormalMatch match = {.type = normal_type,
                                   .actual =
                                       value.variant ? actual_index : count,
                                   .input = input,
                                   .borrowed = borrowed,
                                   .precision = "RESULT-MATCH-CONTINUATION"};
        if (!join_normal_arms(check, id, &match, syntax->span) ||
            (capture_read_match && normal_type == 1 &&
             !host(check, nl_captured_read_end(check->artifact, id, c),
                   syntax->span)))
            return 0;
        if (check->result_world &&
            (!view(check, id)->normal_frame_unchanged ||
             normal_type == nl_semantic_core_type(c, NL_TYPE_BOOL)))
            retain_entry_world(check, check->result_world);
        return id;
    }
    /* The only arm that completes decides the continuation. Its replay
     * keeps that arm's exact state. */
    if (borrowed) {
        NLValueId result = 0;
        const size_t used = begin_path_replay(
            paths, choices[normal_index],
            value.variant && value.variant != variants[normal_index]);
        if (!replay_borrowed_arm(check, nl_syntax_node_view(arms[normal_index]),
                                 input, variants[normal_index], borrowed_root,
                                 sites[normal_index], &result))
            return 0;
        end_path_replay(paths, choices[normal_index], used);
        end_temporary(check, input);
        view(check, id)->normal_arms = normal;
        view(check, id)->type = normal_type;
        view(check, id)->result_count = result != 0;
        if (result)
            view(check, id)->results[0] =
                (NLCheckedResult){normal_type, result};
        view(check, id)->normal_frame_unchanged = false;
        if (check->result_world)
            retain_entry_world(check, check->result_world);
        return id;
    }
    if (check->loop != NULL && normal == 0) {
        check->terminated = true;
        check->returned = (NLCheckedResult){0};
        view(check, id)->terminates = true;
        return id;
    }
    const NLCheckedFragment *selected_owner =
        owned_match && value.variant && actual_index < count
            ? nl_checked_match_arm(check->artifact, id, actual_index)
            : NULL;
    const bool known_owner_arm =
        selected_owner &&
        !nl_checked_node_view(selected_owner, selected_owner->root)->terminates;
    if (known_owner_arm && normal > 1) {
        const NLSemanticContext *post[NL_SEMANTIC_MAX_VARIANTS];
        size_t edges = 0;
        for (size_t i = 0; i < count; ++i) {
            const NLCheckedFragment *arm =
                nl_checked_match_arm(check->artifact, id, i);
            if (!nl_checked_node_view(arm, arm->root)->terminates)
                post[edges++] = arm->context;
        }
        if (!same_outer_availability(check, post, edges, syntax->span))
            return 0;
    }
    if (normal > 1 && !array_update && !known_owner_arm) {
        if (node_unit_join) {
            end_temporary(check, input);
            view(check, id)->normal_arms = normal;
            view(check, id)->normal_frame_unchanged = true;
            view(check, id)->type = 1;
            if (capture_read_match &&
                !host(check, nl_captured_read_end(check->artifact, id, c),
                      syntax->span))
                return 0;
            return id;
        }
        if (scalar_copy_join) {
            const NLValueId value =
                unknown_product_member(check, normal_type, syntax->span, 0);
            if (!value || !join_arm_results(check, id, value, syntax->span))
                return 0;
            end_temporary(check, input);
            view(check, id)->normal_arms = normal;
            view(check, id)->normal_frame_unchanged = true;
            view(check, id)->type = normal_type;
            view(check, id)->result_count = 1;
            view(check, id)->results[0] =
                (NLCheckedResult){.type = normal_type, .value = value};
            if (normal_type == nl_semantic_core_type(c, NL_TYPE_BOOL) &&
                check->result_world)
                retain_entry_world(check, check->result_world);
            return id;
        }
        if (count == 2 && node_memory_join(check, id, input, syntax->span))
            return id;
        if (check->status != NL_CHECK_OK)
            return 0;
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "P9-CONTINUATION-PRECISION",
             "multiple normal function-match states require a richer join");
        return 0;
    }
    /* An ordinary scalar sum has a runtime tag. Only a normal arm feeds the
     * lexical continuation. The Return edge stays in the function exit set.
     * The older concrete match still replays its actual variant. */
    const bool normal_replay =
        result_match || (!array_update && (check->definition || check->loop));
    size_t chosen_index =
        known_owner_arm
            ? actual_index
            : (normal_replay ? (normal == 0 ? 0 : normal_index) : actual_index);
    const NLSyntaxView *chosen_arm = nl_syntax_node_view(arms[chosen_index]);
    Check chosen = *check;
    chosen.in_match_arm = true;
    chosen.binding_floor = chosen.arm_floor = c->binding_count;
    chosen.has_arm_floor = true;
    NLValueId replay_input = input;
    if (result_match && value.variant == variants[chosen_index]) {
        /* Replay consumes a package that takes over the known one. The ended
         * input keeps its original constructor/payload evidence in this
         * world. */
        if (!host(&chosen, nl_sem_transfer_value(c, input, &replay_input),
                  chosen_arm->span))
            goto chosen_failure;
    }
    NLSymbolId binder = 0;
    if (!function_arm(&chosen, chosen_arm, replay_input, variants[chosen_index],
                      normal_replay, &binder))
        goto chosen_failure;
    const bool unreached =
        value.variant && value.variant != variants[chosen_index];
    NLPlaceId assumed = 0;
    if (paths && unreached) {
        check->unreached = chosen.unreached = true;
        if (!assume_link_target(&chosen, binder, &assumed, chosen_arm->span))
            goto chosen_failure;
    }
    const size_t used =
        begin_path_replay(paths, choices[chosen_index], unreached);
    NLCheckedNodeId body =
        result_match ? replay_branch_state(&chosen, chosen_arm->data.arm.body,
                                           sites[chosen_index])
                     : replay_arm_body(&chosen, chosen_arm->data.arm.body,
                                       sites[chosen_index]);
    if (body == 0)
        goto chosen_failure;
    end_path_replay(paths, choices[chosen_index], used);
    check->terminated = chosen.terminated;
    check->returned = chosen.returned;
    view(check, id)->normal_arms = normal;
    view(check, id)->terminates = chosen.terminated;
    view(check, id)->returned = chosen.returned;
    view(check, id)->tail = body;
    if (result_match && !chosen.terminated) {
        view(check, id)->normal_frame_unchanged = false;
        if (check->result_world)
            retain_entry_world(check, check->result_world);
    }
    if (!chosen.terminated) {
        const NLCheckedNodeView result = *view(check, body);
        if (array_update) {
            const NLCheckedField *change =
                variants[chosen_index] == 2
                    ? nl_array4_update_change(check->artifact, c, body, binder,
                                              check->array4_read->destination,
                                              &check->array4_read->update)
                    : NULL;
            if (!check->artifact->array4_read_world ||
                (variants[chosen_index] == 2 && !change) ||
                !scalar_copy_arm_frame(check->artifact->array4_read_world, c,
                                       input, &result, change)) {
                fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
                     "ARRAY4-UPDATE-SELECTED",
                     "actual Copy arm must preserve its checked continuation");
                return 0;
            }
            view(check, id)->variant = variants[chosen_index];
            view(check, id)->symbol = binder;
            if (change)
                view(check, id)->field = *change;
        }
        view(check, id)->type = result.type;
        view(check, id)->result_count = result.result_count;
        memcpy(view(check, id)->results, result.results,
               sizeof(result.results));
    }
    if (owned_match && value.variant == variants[chosen_index]) {
        /* The ended input retains the original payload ID for owned
         * inspection. Only the receiving binding ever acquired the value. */
        c->values[input - 1].sum_payload = value.sum_payload;
        if (check->result_world)
            retain_entry_world(check, check->result_world);
    }
    return id;
chosen_failure:
    inherit_check_diagnostic(check, &chosen);
    return 0;
}

static NLCheckedNodeId sum_match(Check *check, const NLSyntaxView *s)
{
    if (check->in_function_body || check->loop != NULL)
        return function_match(check, s);
    if (check->in_match_arm) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span, "P6-NESTED-MATCH",
             "nested match joins are outside this bounded slice");
        return 0;
    }
    NLSemanticContext *c = check->context;
    NLCheckedNodeId scrutinee_node = expression(check, s->data.match.scrutinee);
    if (scrutinee_node == 0)
        return 0;
    NLValueId scrutinee = one_result(check, scrutinee_node);
    if (scrutinee == 0)
        return 0;
    const NLSemanticValueView input = c->values[scrutinee - 1];
    const NLSemanticTypeView input_type = c->types[input.type - 1].view;
    bool borrowed = input_type.kind == NL_TYPE_REF && !input_type.is_exclusive;
    NLTypeId type = borrowed ? input_type.target : input.type;
    if (c->types[type - 1].view.kind != NL_TYPE_SUM) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P6-MATCH-SUM",
             "match requires a sum value or ordinary sum ref; no implicit "
             "borrow/deref");
        return 0;
    }
    if (borrowed && nl_ordinary_copy_sum_type(c, type)) {
        const NLTypeEntry *entry = &c->types[type - 1];
        const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
        const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
        bool existing_borrowed_profile = !entry->name;
        for (size_t i = 0; i < entry->view.variant_count; ++i) {
            const NLTypeId payload = entry->variant_types[i];
            existing_borrowed_profile &=
                !payload || payload == u8 || payload == usize;
        }
        if (!existing_borrowed_profile) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
                 "SUM-BORROWED-MATCH-PROFILE",
                 "this standalone fragment does not support the borrowed "
                 "closed sum profile");
            return 0;
        }
    }
    if (borrowed && !reference_live(check, scrutinee, s->span))
        return 0;
    if (borrowed && !concrete_ref(check, scrutinee, s->span))
        return 0;
    const NLValueId matched_value =
        borrowed ? c->places[input.reference.place - 1].current_value
                 : scrutinee;
    if (nl_sum_unknown_node_option(c, c->values[matched_value - 1])) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, s->span,
             "NODE-JOIN-POST-PRECISION",
             "joined Node link has unknown variant and pointer provenance");
        return 0;
    }
    NLPlaceId root = borrowed ? input.reference.place : 0;
    if (borrowed && c->places[root - 1].parent_aggregate != 0) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, s->span,
             "NODE-LINK-MATCH-PRECISION",
             "borrowed fixed-link match needs aggregate-aware occurrence "
             "guards; "
             "match a copied Option value in this slice");
        return 0;
    }
    if (borrowed) {
        /* A live external occurrence ref implies a relational variant fact.
         * P6 cannot erase that fact while hypothesizing another arm. Reject
         * conservatively instead of checking an inconsistent guarded state. */
        for (size_t i = 0; i < c->value_count; ++i) {
            const NLSemanticValueView v = c->values[i];
            if (v.carrier == NL_CARRIER_ENDED ||
                c->types[v.type - 1].view.kind != NL_TYPE_REF)
                continue;
            for (size_t k = 0; k < nl_sem_ref_count(v); ++k) {
                const NLReferenceFacts f = nl_sem_ref_fact(v, k);
                if (f.occurrence_dependency != 0 && scope_active(c, f.scope) &&
                    c->occurrences[f.occurrence_dependency - 1].root == root) {
                    fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, s->span,
                         "P6-EXTERNAL-OCCURRENCE",
                         "pre-existing payload ref needs a relational "
                         "variant-aware branch guard");
                    return 0;
                }
            }
        }
    }
    const NLSemanticTypeView sum_type = c->types[type - 1].view;
    bool seen[NL_SEMANTIC_MAX_VARIANTS] = {false};
    size_t variants[NL_SEMANTIC_MAX_VARIANTS] = {0}, arm_count = 0;
    for (const NLSyntaxNode *arm = s->data.match.arms; arm != NULL;
         arm = nl_syntax_next_argument(arm)) {
        const NLSyntaxView *a = nl_syntax_node_view(arm);
        if (a->data.arm.payload && !a->data.arm.wildcard &&
            !lexical_source_name(check, a->data.arm.binding))
            return 0;
        size_t v = sum_variant(check, type, a->data.arm.variant);
        if (v == 0)
            return 0;
        if (seen[v - 1]) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->data.arm.variant,
                 "P6-EXHAUSTIVENESS", "duplicate variant arm");
            return 0;
        }
        seen[v - 1] = true;
        variants[arm_count++] = v;
        NLTypeId payload_type = c->types[type - 1].variant_types[v - 1];
        if ((payload_type != 0) != a->data.arm.payload) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->data.arm.variant,
                 "P6-PATTERN-SHAPE",
                 "pattern payload shape does not match variant");
            return 0;
        }
        if (!borrowed && a->data.arm.wildcard &&
            !c->types[payload_type - 1].view.is_discardable) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, a->data.arm.binding,
                 "P6-PAYLOAD-DISCARD",
                 "consuming wildcard requires Discardable(payload type)");
            return 0;
        }
    }
    if (arm_count != sum_type.variant_count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "P6-EXHAUSTIVENESS",
             "every variant needs exactly one arm even when current variant is "
             "known");
        return 0;
    }
    if (borrowed) {
        for (size_t i = 0; i < sum_type.variant_count; ++i) {
            const NLTypeId payload = c->types[type - 1].variant_types[i];
            if (payload != 0 &&
                compound(check, NL_TYPE_REF, payload, input_type.access, false,
                         s->span) == 0)
                return 0;
        }
    }
    NLSemanticValueView joined_ref = {0};
    NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH,
                                       .span = s->span,
                                       .initializer = scrutinee_node,
                                       .borrowed_match = borrowed,
                                       .item_count = arm_count});
    if (id == 0)
        return 0;
    bool changed[NL_SEMANTIC_MAX_ENTRIES] = {false};
    NLAvailability availability[NL_SEMANTIC_MAX_ENTRIES] = {0};
    NLTypeId result_type = 0;
    size_t result_count = 0, index = 0;
    bool identity_result = !borrowed;
    bool whole_write = false, payload_write = false;
    size_t incoming_variant = 0;
    for (const NLSyntaxNode *arm = s->data.match.arms; arm != NULL;
         arm = nl_syntax_next_argument(arm), ++index) {
        const NLSyntaxView *a = nl_syntax_node_view(arm);
        const size_t variant = variants[index];
        const NLTypeId payload_type =
            c->types[type - 1].variant_types[variant - 1];
        Check branch = {.source = check->source,
                        .scalar_h_read = check->scalar_h_read,
                        .result_world = check->result_world,
                        .origin_root = check->origin_root,
                        .origin_invocation = check->origin_invocation,
                        .origin_call = check->origin_call,
                        .depth = check->depth,
                        .binding_floor = c->binding_count,
                        .arm_floor = c->binding_count,
                        .has_arm_floor = true,
                        .in_match_arm = true};
        NLSemanticContext *guard = NULL;
        if (!host(&branch, nl_sem_clone(c, &branch.context), a->span))
            goto arm_failure;
        branch.artifact = malloc(sizeof(*branch.artifact));
        if (branch.artifact == NULL) {
            (void)host(&branch, NL_CHECK_OUT_OF_MEMORY, a->span);
            goto arm_failure;
        }
        *branch.artifact =
            (NLCheckedFragment){.source = check->source,
                                .context = branch.context,
                                .destroy_context = nl_semantic_destroy};
        if (!host(&branch,
                  nl_h_custody_attach(check->artifact, branch.artifact),
                  a->span))
            goto arm_failure;
        NLSemanticContext *b = branch.context;
        NLValueId current_sum =
            borrowed ? b->places[root - 1].current_value : scrutinee;
        NLValueId payload = b->values[current_sum - 1].sum_payload;
        /* A static arm guard refines only this owned hypothetical context.
         * Unknown authority packages cannot be used by source raw operations or
         * registered authority calls; no hypothetical claim is imported. */
        if (b->values[current_sum - 1].variant != variant) {
            if (borrowed)
                nl_sum_detach(b, root);
            nl_sem_end_value(b, current_sum);
            payload =
                payload_type == 0
                    ? 0
                    : new_value(&branch,
                                (NLSemanticValueView){.type = payload_type},
                                a->span);
            if (branch.status != NL_CHECK_OK)
                goto arm_failure;
            NLValueId hypothetical = new_value(
                &branch,
                (NLSemanticValueView){
                    .type = type, .variant = variant, .sum_payload = payload},
                a->span);
            if (hypothetical == 0)
                goto arm_failure;
            current_sum = hypothetical;
            if (payload != 0) {
                b->values[payload - 1].carrier = NL_CARRIER_SUM;
                b->values[payload - 1].sum_owner = current_sum;
            }
            if (borrowed) {
                b->places[root - 1].current_value = current_sum;
                b->values[current_sum - 1].carrier = NL_CARRIER_PLACE;
                b->values[current_sum - 1].owner_place = root;
                if (!host(&branch, nl_sum_attach(b, root), a->span))
                    goto arm_failure;
                refresh_bindings(&branch, root);
            }
        }
        NLSymbolId pattern_symbol = 0;
        NLScopeId payload_scope = 0;
        if (payload_type != 0 && !a->data.arm.wildcard) {
            NLValueId binding_value = payload;
            if (borrowed) {
                const NLOccurrenceId occurrence =
                    b->places[root - 1].payload_occurrence;
                const NLPlaceId child =
                    b->occurrences[occurrence - 1].payload_place;
                if (!host(&branch,
                          nl_sem_new_scope(b, input.reference.scope, true,
                                           &payload_scope),
                          a->span))
                    goto arm_failure;
                const NLTypeId ref_type =
                    compound(&branch, NL_TYPE_REF, payload_type,
                             input_type.access, false, a->span);
                if (ref_type == 0)
                    goto arm_failure;
                binding_value = new_value(
                    &branch,
                    (NLSemanticValueView){
                        .type = ref_type,
                        .reference = {.place = child,
                                      .incarnation =
                                          b->places[child - 1].incarnation,
                                      .scope = payload_scope,
                                      .provenance = NL_PROVENANCE_VALID,
                                      .readable = input.reference.readable,
                                      .writable = input.reference.writable,
                                      .occurrence_dependency = occurrence}},
                    a->span);
                if (binding_value == 0)
                    goto arm_failure;
            } else {
                b->values[payload - 1].carrier = NL_CARRIER_LOOSE;
                b->values[payload - 1].sum_owner = 0;
            }
            NLSourceView name;
            (void)nl_source_view(check->source, a->data.arm.binding, &name);
            char *copy = malloc(name.length + 1);
            if (copy == NULL) {
                (void)host(&branch, NL_CHECK_OUT_OF_MEMORY, a->span);
                goto arm_failure;
            }
            memcpy(copy, name.bytes, name.length);
            copy[name.length] = 0;
            NLCheckStatus status = nl_sem_bind_in_scope(
                b, copy, binding_value, branch.binding_floor, &pattern_symbol);
            free(copy);
            if (!host(&branch, status, a->span))
                goto arm_failure;
        } else if (!borrowed && payload != 0)
            nl_sem_end_value(b, payload);
        if (!borrowed) {
            b->values[current_sum - 1].carrier = NL_CARRIER_ENDED;
            b->values[current_sum - 1].sum_payload = 0;
        }
        if (!host(&branch, nl_sem_clone(b, &guard), a->span))
            goto arm_failure;
        NLCheckedNodeId body = expression(&branch, a->data.arm.body);
        if (body == 0)
            goto arm_failure;
        const NLCheckedNodeView body_view = *view(&branch, body);
        if (body_view.result_count > 1) {
            match_precision(&branch, a->span);
            goto arm_failure;
        }
        NLTypeId branch_type =
            body_view.result_count == 0 ? 1 : body_view.results[0].type;
        if (index == 0) {
            result_type = branch_type;
            result_count = body_view.result_count;
            for (size_t j = 0; j < c->binding_count; ++j)
                availability[j] = b->bindings[j].view.availability;
        } else {
            if (branch_type != result_type ||
                body_view.result_count != result_count) {
                fail(&branch, NL_CHECK_SEMANTIC_ERROR, a->span,
                     "P6-RESULT-JOIN",
                     "normal match arms need exactly matching result types");
                goto arm_failure;
            }
            for (size_t j = 0; j < c->binding_count; ++j)
                if (!c->types[c->bindings[j].view.type - 1].view.is_copy &&
                    availability[j] != b->bindings[j].view.availability) {
                    fail(&branch, NL_CHECK_SEMANTIC_ERROR, a->span,
                         "P6-AVAILABILITY-JOIN",
                         "outer non-Copy availability differs between normal "
                         "arms");
                    goto arm_failure;
                }
        }
        bool identity = false;
        if (!borrowed && result_count == 1 && branch_type == type) {
            const NLSemanticValueView output =
                b->values[body_view.results[0].value - 1];
            identity = output.variant == variant &&
                       (payload_type == 0 || output.sum_payload == payload);
            if (!identity && output.variant == variant && payload_type != 0 &&
                flat_copy(b, payload_type)) {
                const NLCheckedNodeView *tail =
                    nl_checked_node_view(branch.artifact, body_view.tail);
                if (tail != NULL && tail->kind == NL_CHECKED_SUM_CONSTRUCTOR) {
                    const NLCheckedNodeView *arg = nl_checked_node_view(
                        branch.artifact, tail->initializer);
                    identity = arg != NULL &&
                               arg->kind == NL_CHECKED_IDENTIFIER &&
                               arg->symbol == pattern_symbol;
                }
            }
        }
        identity_result = identity_result && identity;
        if (result_count != 0 &&
            b->types[branch_type - 1].view.kind == NL_TYPE_REF) {
            if (!rebase_ref_result(
                    check, &branch, guard, body_view.results[0].value, root,
                    payload_scope, input.reference, &joined_ref, a->span))
                goto arm_failure;
        }
        if (!arm_frame(&branch, guard, b, root, c->place_count, c->scope_count,
                       changed, a->span))
            goto arm_failure;
        if (borrowed) {
            const NLSemanticPlaceView g = guard->places[root - 1],
                                      post = b->places[root - 1];
            if (!same_place_frame(g, post)) {
                match_precision(&branch, a->span);
                goto arm_failure;
            }
            bool whole =
                post.payload_occurrence != g.payload_occurrence ||
                (payload_type == 0 && post.current_fact != g.current_fact);
            if (whole) {
                size_t next_variant = b->values[post.current_value - 1].variant;
                if (!sum_type.is_copy ||
                    (index != 0 &&
                     (!whole_write || incoming_variant != next_variant))) {
                    match_precision(&branch, a->span);
                    goto arm_failure;
                }
                if (index == 0)
                    incoming_variant = next_variant;
            } else if (whole_write) {
                match_precision(&branch, a->span);
                goto arm_failure;
            }
            if (index != 0 && whole != whole_write) {
                match_precision(&branch, a->span);
                goto arm_failure;
            }
            whole_write = whole;
            if (!whole && payload_type != 0) {
                NLPlaceId child =
                    guard->occurrences[g.payload_occurrence - 1].payload_place;
                if (!same_place_frame(guard->places[child - 1],
                                      b->places[child - 1])) {
                    match_precision(&branch, a->span);
                    goto arm_failure;
                }
                if (guard->places[child - 1].current_fact !=
                    b->places[child - 1].current_fact) {
                    if (!flat_copy(b, payload_type)) {
                        match_precision(&branch, a->span);
                        goto arm_failure;
                    }
                    payload_write = true;
                }
            }
        }
        if (payload_scope != 0)
            b->scopes[payload_scope - 1].active = false;
        branch.artifact->root = add(
            &branch, (NLCheckedNodeView){.kind = NL_CHECKED_MATCH_ARM,
                                         .span = a->span,
                                         .name = a->data.arm.variant,
                                         .variant = variant,
                                         .symbol = pattern_symbol,
                                         .initializer = body,
                                         .type = branch_type,
                                         .result_count = body_view.result_count,
                                         .results = {body_view.results[0]}});
        if (branch.artifact->root == 0 ||
            !save_arm(check, id, branch.artifact, a->span))
            goto arm_failure;
        nl_semantic_destroy(guard);
        continue;
    arm_failure:
        nl_semantic_destroy(guard);
        if (branch.status != NL_CHECK_OK) {
            inherit_check_diagnostic(check, &branch);
        }
        if (branch.artifact != NULL)
            nl_checked_destroy(branch.artifact);
        else
            nl_semantic_destroy(branch.context);
        return 0;
    }
    /* A compound type created only inside an arm is not a public identity,
     * even if a second clone happens to allocate the same numeric TypeId. */
    if (result_type > c->type_count) {
        match_precision(check, s->span);
        return 0;
    }
    const bool ref_result =
        result_count != 0 && c->types[result_type - 1].view.kind == NL_TYPE_REF;
    if (ref_result && joined_ref.reference_count == 0) {
        (void)ref_join_precision(check, s->span);
        return 0;
    }
    if (result_count != 0 && !flat_copy(c, result_type) && !identity_result &&
        !ref_result) {
        match_precision(check, s->span);
        return 0;
    }
    if (!borrowed && nl_sum_authority(c, type) && !identity_result) {
        match_precision(check, s->span);
        return 0;
    }
    /* Construct a common state from proven effects. No branch context commits.
     */
    for (size_t j = 0; j < c->binding_count; ++j) {
        const NLSemanticBindingView v = c->bindings[j].view;
        if (v.availability == NL_AVAILABLE && availability[j] == NL_CONSUMED) {
            if (nl_sum_authority(c, v.type)) {
                match_precision(check, s->span);
                return 0;
            }
            NLCheckedNodeId used = binding_use(check, j + 1, s->span, s->span);
            if (used == 0)
                return 0;
            nl_sem_end_value(c, view(check, used)->results[0].value);
        }
    }
    for (size_t j = 0; j < c->place_count; ++j) {
        if (!changed[j])
            continue;
        const NLSemanticPlaceView old = c->places[j];
        NLValueId value =
            new_value(check, (NLSemanticValueView){.type = old.type}, s->span);
        if (value == 0 ||
            !host(check, nl_sem_fresh_fact(c, &c->places[j].current_fact),
                  s->span))
            return 0;
        nl_sem_end_value(c, old.current_value);
        c->places[j].current_value = value;
        c->values[value - 1].carrier = NL_CARRIER_PLACE;
        c->values[value - 1].owner_place = j + 1;
        refresh_bindings(check, j + 1);
    }
    if (borrowed && whole_write) {
        NLTypeId ptype = c->types[type - 1].variant_types[incoming_variant - 1];
        if (ptype != 0 && !flat_copy(c, ptype)) {
            match_precision(check, s->span);
            return 0;
        }
        NLValueId p =
            ptype == 0 ? 0
                       : new_value(check, (NLSemanticValueView){.type = ptype},
                                   s->span);
        if (check->status != NL_CHECK_OK)
            return 0;
        NLValueId next = new_value(
            check,
            (NLSemanticValueView){
                .type = type, .variant = incoming_variant, .sum_payload = p},
            s->span);
        if (next == 0 ||
            conflicts(check, root, PLACE_CHANGE, scrutinee, s->span))
            return 0;
        NLValueId old = c->places[root - 1].current_value;
        nl_sum_detach(c, root);
        nl_sem_end_value(c, old);
        c->places[root - 1].current_value = next;
        c->values[next - 1].carrier = NL_CARRIER_PLACE;
        c->values[next - 1].owner_place = root;
        if (!host(check,
                  nl_sem_fresh_fact(c, &c->places[root - 1].current_fact),
                  s->span) ||
            !host(check, nl_sum_attach(c, root), s->span))
            return 0;
        refresh_bindings(check, root);
    } else if (borrowed && payload_write &&
               c->places[root - 1].payload_occurrence != 0) {
        NLPlaceId child =
            c->occurrences[c->places[root - 1].payload_occurrence - 1]
                .payload_place;
        NLValueId old = c->places[child - 1].current_value;
        NLValueId next = new_value(
            check, (NLSemanticValueView){.type = c->values[old - 1].type},
            s->span);
        if (next == 0)
            return 0;
        nl_sem_end_value(c, old);
        c->places[child - 1].current_value = next;
        c->values[next - 1].carrier = NL_CARRIER_PLACE;
        c->values[next - 1].owner_place = child;
        if (!host(check,
                  nl_sem_fresh_fact(c, &c->places[child - 1].current_fact),
                  s->span) ||
            !host(check, nl_sum_payload_changed(c, child), s->span))
            return 0;
        refresh_bindings(check, root);
    }
    NLValueId output = 0;
    if (identity_result) {
        output = new_value(check, input, s->span);
        if (output == 0)
            return 0;
        c->values[scrutinee - 1].carrier = NL_CARRIER_ENDED;
        if (input.sum_payload != 0) {
            c->values[input.sum_payload - 1].carrier = NL_CARRIER_SUM;
            c->values[input.sum_payload - 1].sum_owner = output;
        }
    } else {
        nl_sem_end_value(c, scrutinee);
        if (result_count != 0) {
            joined_ref.type = result_type;
            output = new_value(check,
                               ref_result
                                   ? joined_ref
                                   : (NLSemanticValueView){.type = result_type},
                               s->span);
        }
        if (check->status != NL_CHECK_OK)
            return 0;
    }
    view(check, id)->type = result_type;
    view(check, id)->result_count = result_count;
    if (result_count != 0)
        view(check, id)->results[0] = (NLCheckedResult){result_type, output};
    return id;
}

/* §13.8 / Draft 17.19 bounded local source gates. The implicit authority is
 * the source-local place/current incarnation, never a domain-zero fixture or
 * ptr existence. Write remains ordinary/non-exclusive mutation authority. */
static bool array4_loan_source(Check *check, const NLSyntaxView *loan,
                               NLSymbolId source, Array4ReadCheck *out)
{
    const NLFunctionEntry *fn = local_body_function(check);
    const NLCheckedFragment *f = check->artifact;
    if (!fn || !fn->body || (!check->definition && fn->body != f->body_owner) ||
        check->source != fn->body->source || fn->count || fn->result != 1)
        return false;
    const NLSyntaxView *root =
        nl_syntax_node_view(nl_syntax_tree_root(fn->body->syntax));
    const size_t count = nl_checked_array4_count(f);
    NLArray4UpdateSource update;
    if (count == 1 &&
        nl_array4_update_body(check->source, root,
                              NL_ARRAY4_UPDATE_DEFER_COVERAGE, &update) &&
        nl_syntax_node_view(update.loan) == loan) {
        NLArray4Construction original;
        if (!nl_checked_array4_view_at(f, 0, &original) ||
            original.symbol != source)
            return false;
        const NLSyntaxView *decl = nl_syntax_node_view(update.destination);
        const NLSymbolId destination =
            available(check, decl->data.binding.name);
        if (!destination || destination == source)
            return false;
        const NLSemanticBindingView b =
            check->context->bindings[destination - 1].view;
        const NLTypeEntry *type = &check->context->types[b.type - 1];
        const NLTypeId u8 = nl_semantic_core_type(check->context, NL_TYPE_U8);
        if (type->view.kind != NL_TYPE_NOMINAL || type->incomplete ||
            type->recursive_header || type->view.field_count != 2 ||
            type->field_types[0] != u8 || type->field_types[1] != u8 ||
            !type->view.is_copy || !type->view.is_discardable || !b.place ||
            b.place == original.root)
            return false;
        *out = (Array4ReadCheck){.syntax = update.read,
                                 .update = update,
                                 .destination = destination};
        return true;
    }
    if (!count || count > 2 || !root || root->kind != NL_SYNTAX_BLOCK ||
        root->data.block.item_count != count + 1 || strcmp(fn->name, "main"))
        return false;
    const NLSyntaxNode *item = root->data.block.items;
    bool selected = false;
    for (size_t i = 0; i < count; ++i) {
        NLArray4Construction original;
        if (!nl_checked_array4_view_at(f, i, &original))
            return false;
        selected |= original.symbol == source;
        item = nl_syntax_next_argument(item);
    }
    const NLSyntaxView *statement = nl_syntax_node_view(item);
    return selected && statement && statement->kind == NL_SYNTAX_STATEMENT &&
           nl_syntax_node_view(statement->data.statement.expression) == loan &&
           nl_array4_read_source(check->source, loan, &out->syntax);
}

static NLCheckedNodeId source_local_loan(Check *check, const NLSyntaxView *s)
{
    if (!lexical_source_name(check, s->data.loan.binding))
        return 0;
    NLSemanticContext *c = check->context;
    const NLSyntaxView *operand_node = nl_syntax_node_view(s->data.loan.source);
    const bool field = operand_node->kind == NL_SYNTAX_FIELD_DESIGNATOR;
    const bool write = s->data.loan.access == NL_ACCESS_WRITE;
    const NLSourceSpan operand =
        field ? operand_node->data.field_designator.base : operand_node->span;
    NLCheckedField field_evidence = {0};
    if (field && !fixed_selection(check, operand_node, s->data.loan.access,
                                  &field_evidence))
        return 0;
    if (field && !write &&
        (!nl_ordinary_copy_product_type(c, field_evidence.nominal) ||
         !nl_ordinary_copy_member_type(c, field_evidence.type))) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand,
             "LOCAL-LOAN-PROFILE",
             "a fixed-child read loan requires an ordinary Copy product");
        return 0;
    }
    const NLSymbolId source = available(check, operand);
    if (source == 0)
        return 0;
    if (c->bindings[source - 1].view.type == 2 || s->data.loan.is_exclusive)
        return allocated_domain_loan(check, s);
    const NLSemanticBindingView binding = c->bindings[source - 1].view;
    const NLSemanticTypeView type = c->types[binding.type - 1].view;
    NLPlaceId place = field ? field_evidence.child : binding.place;
    if (write && s->data.loan.from_ptr) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand,
             "LOCAL-LOAN-PROFILE",
             "bounded write loan requires a direct lexical local");
        return 0;
    }
    if (s->data.loan.from_ptr) {
        if (type.kind != NL_TYPE_PTR) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, operand, "P3-PTR-REQUIRED",
                 "loan_read_ptr requires a pointer local");
            return 0;
        }
        if (!concrete_ref(check, binding.value, operand) ||
            !reference_live(check, binding.value, operand))
            return 0;
        const NLSemanticValueView ptr = c->values[binding.value - 1];
        if (ptr.dependencies != NL_DEPENDENCY_FREE) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operand,
                 "P3-DEPENDENCIES-UNSUPPORTED", "ptr dependencies need proof");
            return 0;
        }
        if (!ptr.reference.readable) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, operand, "P3-ACCESS",
                 "ptr evidence does not permit ordinary read access");
            return 0;
        }
        place = ptr.reference.place;
    }
    const NLSemanticPlaceView root = c->places[place - 1];
    const NLSemanticPlaceView stability_root =
        field ? c->places[field_evidence.parent - 1] : root;
    bool visible = false;
    for (size_t i = check->namespace_floor; i < c->binding_count; ++i)
        if (!c->bindings[i].hidden &&
            c->bindings[i].view.availability == NL_AVAILABLE &&
            c->bindings[i].view.place ==
                (field ? field_evidence.parent : place))
            visible = true;
    Array4ReadCheck array_read = {0};
    const bool array_loan = nl_array4_type(c, root.type) &&
                            array4_loan_source(check, s, source, &array_read);
    const bool fixed_array =
        !s->data.loan.from_ptr && nl_fixed_array_type(c, root.type);
    /* Section 24. A formal has no backing whose bytes are known here. */
    const bool raw = !write && !field && !s->data.loan.from_ptr &&
                     type.kind == NL_TYPE_STORAGE && root.current_value &&
                     c->values[root.current_value - 1].occupancy.region;
    const bool supported_type =
        field || raw || nl_ordinary_integer_loan_type(c, root.type) ||
        fixed_array || nl_ordinary_copy_product_type(c, root.type) ||
        (!s->data.loan.from_ptr &&
         (nl_ordinary_copy_sum_type(c, root.type) ||
          (!write && nl_ordinary_sum_type(c, root.type)))) ||
        (!write && nl_recursive_local_type(c, root.type)) || array_loan;
    if (nl_span_option_type(c, root.type) ||
        !(raw || stability_root.implicit_local) || !visible || !root.live ||
        root.governing_domain != 0 || !stability_root.independent_root ||
        root.parent_sum != 0 || root.placement.region != 0 || !supported_type) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand,
             "LOCAL-LOAN-PROFILE",
             "requires a supported current lexical root or fixed field");
        return 0;
    }
    if (c->values[root.current_value - 1].dependencies != NL_DEPENDENCY_FREE) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operand,
             "P3-DEPENDENCIES-UNSUPPORTED", "local dependencies need proof");
        return 0;
    }
    if (conflicts(check, place, PLACE_ACCESS, 0, operand))
        return 0;
    char *name = source_name_copy(check, s->data.loan.binding);
    if (name == NULL)
        return 0;
    const size_t bindings = c->binding_count, scopes = c->scope_count;
    const size_t places = c->place_count, values = c->value_count;
    const NLTypeId ref_type = compound(check, NL_TYPE_REF, root.type,
                                       s->data.loan.access, false, s->span);
    NLScopeId scope = 0;
    NLSymbolId ref_symbol = 0;
    NLCheckedNodeId id = 0;
    if (ref_type == 0 ||
        !host(check, nl_sem_new_scope(c, 0, true, &scope), s->span))
        goto cleanup;
    const NLValueId ref = new_value(
        check,
        (NLSemanticValueView){.type = ref_type,
                              .reference = {.place = place,
                                            .incarnation = root.incarnation,
                                            .scope = scope,
                                            .provenance = NL_PROVENANCE_VALID,
                                            .readable = true,
                                            .writable = write}},
        s->span);
    if (ref == 0 ||
        !host(check, nl_sem_bind_in_scope(c, name, ref, bindings, &ref_symbol),
              s->data.loan.binding))
        goto cleanup;
    id = add(check,
             (NLCheckedNodeView){.kind = NL_CHECKED_LOAN_HEADER,
                                 .span = s->span,
                                 .field = field_evidence,
                                 .loan = {.source = source,
                                          .place = place,
                                          .incarnation = root.incarnation,
                                          .scope = scope,
                                          .access = s->data.loan.access,
                                          .prevent_lifetime_end = true,
                                          .implicit_local = true,
                                          .from_ptr = s->data.loan.from_ptr,
                                          .ref_symbol = ref_symbol}});
    if (id == 0)
        goto cleanup;
    /* Body locals (including the generated binder) end at the block boundary.
     * A copied tail package stays loose and is included in the exit check. */
    const bool saved_arm = check->has_arm_floor;
    const size_t saved_floor = check->arm_floor;
    const bool saved_loan = check->in_source_loan;
    const bool saved_loan_in_loop = check->loan_in_loop;
    const Array4ReadCheck *saved_array = check->array4_read;
    LoopControl *saved_loop = check->loop;
    check->has_arm_floor = true;
    check->arm_floor = bindings;
    check->in_source_loan = true;
    if (array_loan) {
        array_read.loan = id;
        check->array4_read = &array_read;
    }
    check->loan_in_loop |= saved_loop != NULL;
    check->loop = NULL;
    const NLCheckedNodeId body =
        source_block(check, nl_syntax_node_view(s->data.loan.body));
    check->has_arm_floor = saved_arm;
    check->arm_floor = saved_floor;
    check->in_source_loan = saved_loan;
    check->loan_in_loop = saved_loan_in_loop;
    check->array4_read = saved_array;
    check->loop = saved_loop;
    if (body == 0) {
        id = 0;
        goto cleanup;
    }
    if (array_loan && !check->artifact->array4_read) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "ARRAY4-READ-PROFILE",
             "this Array4 loan requires the selected contextual element read");
        id = 0;
        goto cleanup;
    }
    if (check->terminated) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "LOCAL-LOAN-PROFILE", "gate requires a normal exactly-once body");
        id = 0;
        goto cleanup;
    }
    const NLCheckStatus exit = nl_sem_function_exit(c, scopes, c->place_count);
    if (exit != NL_CHECK_OK) {
        fail(check, exit, s->span, "P8-EXIT-DEPENDENCY",
             "surviving state depends on the ending loan scope");
        id = 0;
        goto cleanup;
    }
    for (size_t i = scopes; i < c->scope_count; ++i)
        c->scopes[i].active = false;
    const NLCheckedNodeView result = *view(check, body);
    if (array_loan && (!check->definition || array_read.destination)) {
        const NLSemanticContext *read_world =
            check->artifact->array4_read_world;
        if (!read_world) {
            (void)host(check, NL_CHECK_INTERNAL_ERROR, s->span);
            id = 0;
            goto cleanup;
        }
        /* Compare the constructed originals and their occurrences after
         * closing the loan, before the enclosing block ends them. The view
         * excludes only the loan's new scope and temporaries. */
        NLSemanticContext original = *read_world;
        original.binding_count = bindings;
        original.scope_count = scopes;
        original.place_count = places;
        original.value_count = values;
        const NLCheckedField *change = NULL;
        if (array_read.destination) {
            const NLCheckedNodeView *item = view(check, result.first_item);
            const NLCheckedNodeView *match =
                item ? view(check, item->initializer) : NULL;
            if (!match || match->kind != NL_CHECKED_MATCH ||
                (match->variant != 1 && match->variant != 2)) {
                (void)host(check, NL_CHECK_INTERNAL_ERROR, s->span);
                id = 0;
                goto cleanup;
            }
            if (match->variant == 2)
                change = &match->field;
        }
        if (!unit_arm_frame(&original, c, 0, &result, change)) {
            fail(check, NL_CHECK_INTERNAL_ERROR, s->span, "ARRAY4-LOAN-FRAME",
                 "Array4 read must preserve the original and each current "
                 "child");
            id = 0;
            goto cleanup;
        }
    }
    view(check, id)->initializer = body;
    view(check, id)->type = result.type;
    view(check, id)->result_count = result.result_count;
    memcpy(view(check, id)->results, result.results, sizeof(result.results));
    view(check, id)->loan.body_nonescape_proved = true;
    view(check, id)->loan.normal_result_forwarded = true;
cleanup:
    free(name);
    return id;
}

static NLCheckedNodeId allocated_raw(Check *check, const NLSyntaxView *syntax,
                                     NLRawOperationKind kind)
{
    if (!check->allocated_slice) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "ALLOCATED-SOURCE-PROFILE",
             "raw lifecycle operands require a checked allocation Some world");
        return 0;
    }
    NLSemanticContext *c = check->context;
    NLRawOperation operation = {
        .kind = kind, .source = check->source, .span = syntax->span};
    NLTypeId target = 0;
    if (kind != NL_RAW_DEALLOCATE) {
        target = check_type(check, syntax->data.call.type);
        if (target == 0)
            return 0;
        NLCheckStatus layout = nl_allocated_prepare_layout(c, target);
        if (layout == NL_CHECK_SEMANTIC_UNSUPPORTED) {
            fail(check, layout, syntax->span, "ALLOCATED-TARGET-PROFILE",
                 "slot target requires a complete supported layout");
            return 0;
        }
        if (!host(check, layout, syntax->span))
            return 0;
        operation.data.slot_target = target;
    }
    size_t count = kind == NL_RAW_DEALLOCATE ? 2 : 1;
    if (syntax->data.call.argument_count != count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "ALLOCATED-ARITY",
             "incorrect lifecycle operand count");
        return 0;
    }
    NLCheckedNodeId id =
        add(check, (NLCheckedNodeView){.kind = kind == NL_RAW_DEALLOCATE
                                                   ? NL_CHECKED_DEALLOCATE
                                               : kind == NL_RAW_INTO_SLOT
                                                   ? NL_CHECKED_INTO_SLOT
                                                   : NL_CHECKED_ERASE_SLOT,
                                       .span = syntax->span});
    if (id == 0)
        return 0;
    NLValueId inputs[2] = {0};
    NLCheckedNodeId args[2] = {0};
    const NLSyntaxNode *operand = syntax->data.call.arguments;
    for (size_t i = 0; i < count; ++i) {
        NLTypeId expected =
            kind == NL_RAW_DEALLOCATE
                ? nl_semantic_core_type(c, i == 0 ? NL_TYPE_ALLOCATION
                                                  : NL_TYPE_STORAGE)
            : kind == NL_RAW_INTO_SLOT
                ? nl_semantic_core_type(c, NL_TYPE_STORAGE)
                : compound(check, NL_TYPE_SLOT, target, NL_ACCESS_READ, false,
                           syntax->span);
        args[i] = argument(check, operand, expected);
        if (args[i] == 0 || (inputs[i] = one_result(check, args[i])) == 0)
            return 0;
        operation.operands[i].span = view(check, args[i])->span;
        if (i == 0)
            view(check, id)->first_argument = args[i];
        else
            view(check, args[i - 1])->next_argument = args[i];
        operand = nl_syntax_next_argument(operand);
    }
    const NLValueId claim = inputs[kind == NL_RAW_DEALLOCATE ? 1 : 0];
    if (kind != NL_RAW_ERASE_SLOT && check->definition &&
        claim <= check->symbolic_owner_values &&
        !c->values[claim - 1].occupancy.region) {
        /* A formal Storage covers one whole backing of a size that only the
         * caller knows. The call checks the original range. */
        const NLSemanticTypeView layout =
            target ? c->types[target - 1].view
                   : (NLSemanticTypeView){.size = 1, .alignment = 1};
        if (!host(check,
                  nl_raw_model_definition_storage(c, claim, layout.size,
                                                  layout.alignment),
                  syntax->span))
            return 0;
    }
    if (kind == NL_RAW_DEALLOCATE && check->definition &&
        inputs[0] <= check->symbolic_owner_values &&
        !c->values[inputs[0] - 1].allocation_region) {
        const NLBackingRegionId region =
            c->values[inputs[1] - 1].occupancy.region;
        const NLValueId model =
            region && region <= c->region_count
                ? c->regions[region - 1].definition_allocation
                : 0;
        if (model && c->values[model - 1].carrier == NL_CARRIER_LOOSE) {
            /* Match the formal to the recovered range in this definition.
             * The real call compares its original Allocation and Storage. */
            c->values[inputs[0] - 1].allocation_region = region;
            end_temporary(check, model);
        }
    }
    check->status = nl_raw_apply(c, &operation, inputs, view(check, id),
                                 &check->diagnostic);
    if (check->status != NL_CHECK_OK)
        return 0;
    view(check, id)->argument_count = count;
    for (size_t i = 0; i < count; ++i)
        end_temporary(check, inputs[i]);
    return id;
}

/* An author who writes `unchecked` vouches that a joined pointer leads to a
 * live root of the Domain. The candidates that do not are then left out, and
 * `assumed` says so. */
static NLCheckedNodeId
checked_allocated_ref(Check *check, const NLSyntaxView *syntax, bool *assumed)
{
    NLSemanticContext *c = check->context;
    const bool ordinary =
        check->body_function &&
        has_domain_ref_parameter(c, &c->functions[check->body_function - 1]);
    if ((!check->allocated_slice && !ordinary) ||
        syntax->data.call.argument_count != 2) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, syntax->span,
             "ALLOCATED-REF-PROFILE",
             "explicit allocated ref requires pointer and domain stability");
        return 0;
    }
    const bool write = syntax->data.call.access == NL_ACCESS_WRITE;
    const NLSyntaxNode *pn = syntax->data.call.arguments,
                       *sn = nl_syntax_next_argument(pn);
    NLSymbolId p = available(check, nl_syntax_node_view(pn)->span),
               stable = available(check, nl_syntax_node_view(sn)->span);
    if (p == 0 || stable == 0)
        return 0;
    NLValueId pv = c->bindings[p - 1].view.value,
              sv = c->bindings[stable - 1].view.value;
    NLSemanticTypeView pt = c->types[c->values[pv - 1].type - 1].view,
                       st = c->types[c->values[sv - 1].type - 1].view;
    if (pt.kind != NL_TYPE_PTR || !nl_allocated_type(c, pt.target) ||
        st.kind != NL_TYPE_REF || st.is_exclusive) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "ALLOCATED-REF-TYPE",
             "requires H pointer and ordinary domain stability ref");
        return 0;
    }
    const NLSemanticValueView pointer = c->values[pv - 1];
    const bool owner = symbolic_owner_pointer(check, &pointer);
    const bool abstract =
        check->definition && check->symbolic_domains &&
        ordinary_root_pointer(c, pointer.type) &&
        pointer.reference.provenance == NL_PROVENANCE_UNKNOWN &&
        !pointer.reference.place && !pointer.reference_count;
    const bool joined_link = pointer.reference_count && !write &&
                             !check->loop &&
                             nl_root_pointer_type(c, pointer.type);
    if (!abstract &&
        ((!joined_link && !concrete_ref(check, pv, syntax->span)) ||
         (!(joined_link && assumed) &&
          !reference_live(check, pv, syntax->span))))
        return 0;
    if (c->values[pv - 1].dependencies != NL_DEPENDENCY_FREE ||
        c->values[sv - 1].dependencies != NL_DEPENDENCY_FREE) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "ALLOCATED-REF-DEPENDENCY-PRECISION",
             "unproved dependencies cannot be erased during ref acquisition");
        return 0;
    }
    NLDomainId domain =
        domain_reference(check, sv, false, !write, syntax->span);
    NLReferenceFacts facts = pointer.reference;
    if (domain == 0)
        return 0;
    const NLOccurrenceId occurrence =
        c->values[sv - 1].reference.occurrence_dependency;
    if (occurrence &&
        (pointer.reference_count || facts.occurrence_dependency || owner ||
         abstract || !nl_allocated_copy_type(c, pt.target))) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "ALLOCATED-REF-DEPENDENCY-PRECISION",
             "borrowed Domain payload needs one current ordinary backing");
        return 0;
    }
    if (owner) {
        const NLDomainId prior = c->places[facts.place - 1].governing_domain;
        if (domain > check->symbolic_domains || (prior && prior != domain)) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
                 "P8-RELATIVE-DOMAIN",
                 "access requires a corresponding Domain formal");
            return 0;
        }
        govern_symbolic_root(c, facts.place, domain);
    } else if (abstract) {
        if (domain > check->symbolic_domains) {
            (void)concrete_ref(check, pv, syntax->span);
            return 0;
        }
        /* A symbolic dereference needs a current readable (or writable)
         * root of this type under this formal Domain. The isolated body
         * can inspect and update that root's fields. Every real invocation
         * comes back through this operation with its actual pointer, loan,
         * allocation and current state. No backing is issued here. */
        const NLValueId package =
            unknown_product_member(check, pt.target, syntax->span, 0);
        NLPlaceId target;
        if (!package || !host(check,
                              nl_sem_new_place(c, pt.target, domain, true,
                                               package, &target),
                              syntax->span))
            return 0;
        facts =
            (NLReferenceFacts){.place = target,
                               .incarnation = c->places[target - 1].incarnation,
                               .provenance = NL_PROVENANCE_VALID,
                               .readable = true,
                               .writable = write};
    }
    if (!joined_link &&
        ((c->places[facts.place - 1].governing_domain != domain &&
          !c->places[facts.place - 1].unreached) ||
         !facts.readable)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             "ALLOCATED-DOMAIN-MISMATCH",
             "pointer requires matching readable live domain");
        return 0;
    }
    if (write && !abstract && !owner) {
        const NLCheckStatus access = nl_allocated_write_access(c, pv);
        if (access != NL_CHECK_OK) {
            fail(check, access, syntax->span, "HEAP-ROOT-WRITE-ACCESS",
                 "write reloan requires proven allocated-root and ptr write "
                 "access");
            return 0;
        }
    }
    NLTypeId type = compound(check, NL_TYPE_REF, pt.target,
                             syntax->data.call.access, false, syntax->span);
    if (type == 0)
        return 0;
    const NLScopeId scope = c->values[sv - 1].reference.scope;
    NLSemanticValueView result = {.type = type};
    if (joined_link) {
        NLReferenceFacts *const origins =
            nl_list_draft_references(c, pointer.reference_count);
        if (!origins) {
            (void)host(check, NL_CHECK_OUT_OF_MEMORY, syntax->span);
            return 0;
        }
        result.references = origins;
        for (size_t i = 0; i < pointer.reference_count; ++i) {
            NLReferenceFacts origin = pointer.references[i];
            NLBackingRange range;
            if (live_link_origin(c, pt.target, origin, &range) != domain) {
                if (assumed) {
                    *assumed = true;
                    continue;
                }
                fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                     "ALLOCATED-DOMAIN-MISMATCH",
                     "every link target requires the matching live domain");
                candidate_failure(check, pointer);
                return 0;
            }
            if (conflicts(check, origin.place, PLACE_ACCESS, 0, syntax->span))
                return 0;
            origin.scope = scope;
            origin.writable = false;
            origins[result.reference_count++] = origin;
        }
        if (!result.reference_count) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                 "ALLOCATED-DOMAIN-MISMATCH",
                 "no target of the pointer is live in this domain");
            return 0;
        }
        /* The promise permits the operation. It proves no value, so a read
         * through the ref yields one that nobody knows (spec 8.2). */
        for (size_t i = 0; i < result.reference_count; ++i)
            origins[i].assumed = assumed && *assumed;
        if (result.reference_count == 1) {
            facts = result.reference = origins[0];
            result.references = NULL;
            result.reference_count = 0;
        }
    } else {
        if (conflicts(check, facts.place, PLACE_ACCESS, 0, syntax->span))
            return 0;
        if (occurrence) {
            NLBackingRange range;
            if (live_link_origin(c, pt.target, facts, &range) != domain) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                     "ALLOCATED-DOMAIN-MISMATCH",
                     "borrowed Domain must govern the current read backing");
                return 0;
            }
            facts.occurrence_dependency = occurrence;
        }
        facts.scope = scope;
        facts.writable = write;
        result.reference = facts;
    }
    /* Preserve selected operands using the existing argument/Copy contract.
     * The ordinary domain ref is a scoped stability borrow, never its owner:
     * copying its capability package creates no new domain/lifetime authority.
     * These temporary packages end below; their immutable operand evidence
     * remains owned by this same arm artifact for native lowering. */
    NLTypeId stable_type =
        compound(check, NL_TYPE_REF, nl_semantic_domain_type(c), NL_ACCESS_READ,
                 false, syntax->span);
    if (stable_type == 0)
        return 0;
    NLCheckedNodeId pointer_arg = argument(check, pn, c->values[pv - 1].type);
    if (pointer_arg == 0)
        return 0;
    NLCheckedNodeId stability_arg = argument(check, sn, stable_type);
    if (stability_arg == 0)
        return 0;
    view(check, pointer_arg)->next_argument = stability_arg;
    NLValueId ref = new_value(check, result, syntax->span);
    if (ref == 0)
        return 0;
    end_temporary(check, one_result(check, pointer_arg));
    end_temporary(check, one_result(check, stability_arg));
    if (joined_link && check->result_world)
        retain_entry_world(check, check->result_world);
    return add(check,
               (NLCheckedNodeView){
                   .kind = NL_CHECKED_REF_FROM_PTR,
                   .first_argument = pointer_arg,
                   .argument_count = 2,
                   .span = syntax->span,
                   .type = type,
                   .result_count = 1,
                   .results = {{type, ref}},
                   .has_reference_result = true,
                   .reference_result = facts,
                   .lifetime_place = facts.place,
                   .lifetime_incarnation = facts.incarnation,
                   .lifetime_domain = domain,
                   .lifetime_range =
                       !facts.place ? (NLBackingRange){0}
                                    : c->places[facts.place - 1].placement});
}

static NLCheckedNodeId allocated_ref(Check *check, const NLSyntaxNode *node)
{
    const NLSyntaxView *syntax = nl_syntax_node_view(node);
    if (!node->unchecked_read)
        return checked_allocated_ref(check, syntax, NULL);
    NLSourceView spelling;
    if (!check->allocated_slice || !check->in_source_loan ||
        syntax->data.call.access != NL_ACCESS_READ ||
        syntax->data.call.argument_count != 2 ||
        !nl_source_view(check->source, syntax->span, &spelling) ||
        spelling.length < 9 || memcmp(spelling.bytes, "unchecked", 9)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
             "UNCHECKED-SOURCE-ORIGIN",
             "requires the exact source-issued local read operation");
        return 0;
    }
    const NLSyntaxNode *pn = syntax->data.call.arguments;
    const NLSyntaxNode *sn = nl_syntax_next_argument(pn);
    const NLSymbolId ps = available(check, nl_syntax_node_view(pn)->span);
    const NLSymbolId ss = available(check, nl_syntax_node_view(sn)->span);
    if (!ps || !ss)
        return 0;
    NLSemanticContext *c = check->context;
    const NLValueId pv = c->bindings[ps - 1].view.value,
                    sv = c->bindings[ss - 1].view.value;
    const NLSemanticValueView pointer = c->values[pv - 1],
                              stable = c->values[sv - 1];
    const NLSemanticTypeView pt = c->types[pointer.type - 1].view,
                             st = c->types[stable.type - 1].view;
    if (pt.kind != NL_TYPE_PTR ||
        (!nl_recursive_local_type(c, pt.target) &&
         !nl_root_pointer_type(c, pointer.type)) ||
        st.kind != NL_TYPE_REF || st.target != nl_semantic_domain_type(c) ||
        st.access != NL_ACCESS_READ || st.is_exclusive ||
        pointer.dependencies != NL_DEPENDENCY_FREE ||
        stable.dependencies != NL_DEPENDENCY_FREE ||
        pointer.value_dependency_count || stable.value_dependency_count) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span, "UNCHECKED-OPERANDS",
             "typed ptr and real ordinary stable required");
        return 0;
    }
    NLDomainId domain = domain_reference(check, sv, false, false, syntax->span);
    if (!domain)
        return 0;
    const NLScopeId scope = stable.reference.scope;
    unsigned assumed = 0;
    NLPlaceId target = 0;
    NLCheckedNodeId id = 0;
    if (pointer.reference.provenance != NL_PROVENANCE_UNKNOWN ||
        pointer.reference.place || pointer.reference_count) {
        /* Known-false is never converted to assumed. Ordinary checked
         * acquisition keeps all of its existing checks and diagnostics. */
        bool selected = false;
        id = checked_allocated_ref(check, syntax, &selected);
        if (!id) {
            /* The author vouches for the joined pointer. A path that names
             * another target contradicts that, so it proves no violation. */
            if (check->paths && check->paths->used &&
                check->status == NL_CHECK_SEMANTIC_ERROR)
                (void)imprecise(check);
            return 0;
        }
        target = view(check, id)->lifetime_place;
        assumed = selected ? NL_AUTHOR_PTR_TARGET_DOMAIN : 0;
    } else {
        const NLUncheckedProof *recipe = nl_h_unchecked_data(check->artifact);
        if (!opaque_value(recipe, pv) || recipe->pointer_type != pointer.type ||
            pointer.domain || pointer.allocation_region || pointer.slot_place ||
            pointer.occupancy.region || pointer.field_count ||
            pointer.sum_payload || pointer.reference.scope) {
            fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
                 "UNCHECKED-PTR-LINEAGE", "no actual value-only Copy lineage");
            return 0;
        }
        const NLCheckStatus event =
            nl_unchecked_domain_target(c, pt.target, domain, &target);
        if (event != NL_CHECK_OK) {
            fail(check, event, syntax->span,
                 event == NL_CHECK_ANALYSIS_PRECISION_LIMIT
                     ? "UNCHECKED-DOMAIN-ROOT-PRECISION"
                     : "UNCHECKED-LIVE-ORIGINAL",
                 "event needs one genuine live original with its real owner");
            return 0;
        }
        bool possible = false;
        for (size_t a = 0; a < 2; ++a) {
            const NLValueId v = recipe->prefix_values[a];
            if (v && v <= c->value_count) {
                const NLReferenceFacts f = c->values[v - 1].reference;
                possible |= f.provenance == NL_PROVENANCE_VALID && f.readable &&
                            f.place == target &&
                            f.incarnation == c->places[target - 1].incarnation;
            }
        }
        if (!possible) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, syntax->span,
                 "UNCHECKED-KNOWN-TARGET-MISMATCH",
                 "neither actual source operand can name this incarnation");
            return 0;
        }
        if (conflicts(check, target, PLACE_ACCESS, 0, syntax->span))
            return 0;
        const NLTypeId type = compound(check, NL_TYPE_REF, pt.target,
                                       NL_ACCESS_READ, false, syntax->span);
        if (!type)
            return 0;
        const NLCheckedNodeId pa = argument(check, pn, pointer.type);
        if (!pa)
            return 0;
        const NLCheckedNodeId sa = argument(check, sn, stable.type);
        if (!sa)
            return 0;
        view(check, pa)->next_argument = sa;
        const NLValueId reference = new_value(
            check,
            (NLSemanticValueView){.type = type, .reference = {.scope = scope}},
            syntax->span);
        if (!reference)
            return 0;
        end_temporary(check, one_result(check, pa));
        end_temporary(check, one_result(check, sa));
        id = add(check, (NLCheckedNodeView){.kind = NL_CHECKED_REF_FROM_PTR,
                                            .span = syntax->span,
                                            .type = type,
                                            .first_argument = pa,
                                            .argument_count = 2,
                                            .result_count = 1,
                                            .results = {{type, reference}}});
        if (!id)
            return 0;
        assumed = NL_AUTHOR_PTR_TARGET_DOMAIN;
    }
    if (!host(check, nl_h_unchecked_prepare(check->artifact), syntax->span))
        return 0;
    NLUncheckedProof *p = nl_h_unchecked_build(check->artifact);
    if (!p || p->has_read) {
        fail(check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, syntax->span,
             "UNCHECKED-READ-PRECISION", "one lexical operation per fragment");
        return 0;
    }
    const NLCheckedNodeView op = *view(check, id);
    const NLCheckedNodeView pa = *view(check, op.first_argument);
    const NLSemanticPlaceView anchor =
        target ? c->places[target - 1] : (NLSemanticPlaceView){0};
    p->has_read = true;
    p->read = (NLCheckedLocalAssumptionView){
        .source = check->source,
        .owner = check->artifact,
        .span = syntax->span,
        .operation = id,
        .pointer_argument = op.first_argument,
        .stability_argument = pa.next_argument,
        .pointer_if = assumed ? p->pointer_if : 0,
        .target_type = pt.target,
        .pointer_value = pa.results[0].value,
        .reference_value = op.results[0].value,
        .domain = domain,
        .scope = scope,
        .conditional_target = target,
        .conditional_incarnation = anchor.incarnation,
        .conditional_range = anchor.placement,
        .assumed_conditions = assumed,
        .stable_at_operation = true,
        .original_live_at_operation = true};
    if (check->result_world)
        retain_entry_world(check, check->result_world);
    return id;
}

static NLCheckedNodeId allocated_domain_loan(Check *check,
                                             const NLSyntaxView *s)
{
    if (!check->allocated_slice || s->data.loan.access != NL_ACCESS_READ) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
             "ALLOCATED-DOMAIN-LOAN",
             "bounded domain loan requires read authority in Some world");
        return 0;
    }
    NLSemanticContext *c = check->context;
    size_t bindings = c->binding_count, scopes = c->scope_count;
    NLCheckedNodeId id = loan(check, s);
    if (id == 0)
        return 0;
    NLCheckedNodeView header = *view(check, id);
    c->scopes[header.loan.scope - 1].active = true;
    if (header.loan.domain == 0 || c->types[header.type - 1].view.target != 2) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span,
             "ALLOCATED-DOMAIN-REQUIRED", "loan requires LifetimeDomain owner");
        return 0;
    }
    if (s->data.loan.is_exclusive) {
        for (size_t i = 0; i < c->value_count; ++i) {
            const NLSemanticValueView v = c->values[i];
            if (v.carrier == NL_CARRIER_ENDED ||
                c->types[v.type - 1].view.kind != NL_TYPE_REF)
                continue;
            for (size_t j = 0; j < nl_sem_ref_count(v); ++j) {
                const NLReferenceFacts ref = nl_sem_ref_fact(v, j);
                if (ref.scope != 0 && c->scopes[ref.scope - 1].active &&
                    ref.place != 0 &&
                    c->places[ref.place - 1].governing_domain ==
                        header.loan.domain) {
                    fail(check, NL_CHECK_SEMANTIC_ERROR, s->span,
                         "ALLOCATED-DOMAIN-CONFLICT",
                         "live governed ref blocks exclusive ending authority");
                    return 0;
                }
            }
        }
    }
    NLValueId ref =
        new_value(check,
                  (NLSemanticValueView){
                      .type = header.type,
                      .reference = {.place = header.loan.place,
                                    .incarnation = header.loan.incarnation,
                                    .scope = header.loan.scope,
                                    .provenance = NL_PROVENANCE_VALID,
                                    .readable = true}},
                  s->span);
    char *name = source_name_copy(check, s->data.loan.binding);
    NLSymbolId symbol = 0;
    if (ref == 0 || name == NULL) {
        free(name);
        return 0;
    }
    NLCheckStatus status =
        nl_sem_bind_in_scope(c, name, ref, bindings, &symbol);
    free(name);
    if (!host(check, status, s->span))
        return 0;
    view(check, id)->loan.ref_symbol = symbol;
    bool saved_arm = check->has_arm_floor, saved_loan = check->in_source_loan;
    size_t saved_floor = check->arm_floor;
    LoopControl *saved_loop = check->loop;
    check->has_arm_floor = true;
    check->arm_floor = bindings;
    check->in_source_loan = true;
    check->loop = NULL;
    NLCheckedNodeId body =
        source_block(check, nl_syntax_node_view(s->data.loan.body));
    check->has_arm_floor = saved_arm;
    check->arm_floor = saved_floor;
    check->in_source_loan = saved_loan;
    check->loop = saved_loop;
    if (body == 0)
        return 0;
    status = nl_sem_function_exit(c, scopes, c->place_count);
    if (status == NL_CHECK_SEMANTIC_ERROR) {
        fail(check, status, s->span, "P8-EXIT-DEPENDENCY",
             "surviving state depends on the ending loan scope");
        return 0;
    }
    if (!host(check, status, s->span))
        return 0;
    for (size_t i = scopes; i < c->scope_count; ++i)
        c->scopes[i].active = false;
    NLCheckedNodeView result = *view(check, body);
    view(check, id)->initializer = body;
    view(check, id)->type = result.type;
    view(check, id)->result_count = result.result_count;
    memcpy(view(check, id)->results, result.results, sizeof(result.results));
    view(check, id)->loan.body_nonescape_proved = true;
    view(check, id)->loan.normal_result_forwarded = true;
    NLUncheckedProof *p = nl_h_unchecked_build(check->artifact);
    if (p && p->has_read && p->read.scope == header.loan.scope)
        p->read.loan_closed = true;
    return id;
}

static NLCheckedNodeId loan(Check *check, const NLSyntaxView *syntax)
{
    if (!lexical_source_name(check, syntax->data.loan.binding))
        return 0;
    NLSemanticContext *const c = check->context;
    const NLSourceSpan source_span =
        nl_syntax_node_view(syntax->data.loan.source)->span;
    const NLSymbolId source = available(check, source_span);
    if (source == 0) {
        return 0;
    }
    const NLSemanticBindingView binding_view = c->bindings[source - 1].view;
    const NLSemanticValueView source_value = c->values[binding_view.value - 1];
    const NLSemanticTypeView source_type = c->types[source_value.type - 1].view;
    NLPlaceId place = binding_view.place;
    NLDomainId domain = 0;
    NLSymbolId stability = 0;
    NLScopeId parent = 0;
    NLTypeId target = binding_view.type;
    bool weakened = false;
    if (source_type.kind == NL_TYPE_PTR) {
        if (syntax->data.loan.is_exclusive &&
            syntax->data.loan.access == NL_ACCESS_WRITE) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, source_span,
                 "P3-PTR-EXCLUSIVE-WRITE-UNSUPPORTED",
                 "pointer exclusive-write acquisition needs additional "
                 "adjudicated evidence");
            return 0;
        }
        if (syntax->data.loan.stability == NULL) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, source_span,
                 "P3-STABILITY-REQUIRED",
                 "ptr loan requires stability evidence for governing domain");
            return 0;
        }
        if (!reference_live(check, binding_view.value, source_span) ||
            !concrete_ref(check, binding_view.value, source_span)) {
            return 0;
        }
        if (c->places[source_value.reference.place - 1].parent_sum != 0) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, source_span,
                 "P6-CONDITIONAL-LOAN-UNSUPPORTED",
                 "live payload ptr-to-ref acquisition needs an "
                 "occurrence-aware body plan");
            return 0;
        }
        const NLSourceSpan stable_span =
            nl_syntax_node_view(syntax->data.loan.stability)->span;
        stability = available(check, stable_span);
        if (stability == 0) {
            return 0;
        }
        const NLSemanticBindingView stable_binding =
            c->bindings[stability - 1].view;
        if (c->types[stable_binding.type - 1].view.is_exclusive) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, stable_span,
                 "P3-EXCLUSIVE-STABILITY-UNSUPPORTED",
                 "exclusive loan stability requires a body-extent reborrow "
                 "plan outside the P3 header subset");
            return 0;
        }
        domain = domain_reference(check, stable_binding.value, false, false,
                                  stable_span);
        if (domain == 0) {
            return 0;
        }
        place = source_value.reference.place;
        target = source_type.target;
        if (c->places[place - 1].governing_domain != domain) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, stable_span,
                 "P3-DOMAIN-MISMATCH",
                 "ptr loan stability refers to wrong governing domain");
            return 0;
        }
        if (!source_value.reference.readable ||
            (syntax->data.loan.access == NL_ACCESS_WRITE &&
             !source_value.reference.writable)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, source_span, "P3-ACCESS",
                 "ptr access evidence does not permit requested mode");
            return 0;
        }
        parent = c->values[stable_binding.value - 1].reference.scope;
        weakened =
            c->types[stable_binding.type - 1].view.access == NL_ACCESS_WRITE;
    } else {
        if (syntax->data.loan.stability != NULL) {
            fail(check, NL_CHECK_SEMANTIC_ERROR,
                 nl_syntax_node_view(syntax->data.loan.stability)->span,
                 "P3-LOCAL-USING-FORBIDDEN",
                 "local-source canonical loan does not accept using");
            return 0;
        }
        if (source_type.kind == NL_TYPE_REF ||
            source_type.kind == NL_TYPE_SLOT) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, source_span,
                 "P3-LOCAL-AUTHORITY-LOAN-UNSUPPORTED",
                 "nested capability/occupancy local loans are outside P3");
            return 0;
        }
        if (source_value.domain != 0) {
            domain = source_value.domain;
        }
    }
    const PlaceUse acquisition =
        syntax->data.loan.is_exclusive ? PLACE_EXCLUSIVE : PLACE_ACCESS;
    if (conflicts(check, place, acquisition, 0, source_span)) {
        return 0;
    }
    const NLTypeId ref_type =
        compound(check, NL_TYPE_REF, target, syntax->data.loan.access,
                 syntax->data.loan.is_exclusive, syntax->span);
    if (ref_type == 0) {
        return 0;
    }
    NLScopeId scope;
    if (!host(check, nl_sem_new_scope(c, parent, false, &scope),
              syntax->span)) {
        return 0;
    }
    return add(check,
               (NLCheckedNodeView){
                   .kind = NL_CHECKED_LOAN_HEADER,
                   .span = syntax->span,
                   .name = syntax->data.loan.binding,
                   .type = ref_type,
                   .loan = {.source = source,
                            .stability = stability,
                            .binding = syntax->data.loan.binding,
                            .body_open = syntax->data.loan.body_open,
                            .body_interior = syntax->data.loan.body_interior,
                            .body_close = syntax->data.loan.body_close,
                            .access = syntax->data.loan.access,
                            .is_exclusive = syntax->data.loan.is_exclusive,
                            .stability_weakened = weakened,
                            .place = place,
                            .incarnation = c->places[place - 1].incarnation,
                            .domain = domain,
                            .scope = scope,
                            .dependency_scope = parent,
                            .prevent_lifetime_end = true,
                            .prevent_conflicting_access =
                                syntax->data.loan.is_exclusive,
                            .body_nonescape_proved = false}});
}

typedef enum {
    CHECK_TYPE,
    CHECK_EXPRESSION,
    CHECK_BINDING,
    CHECK_LOAN,
    CHECK_SOURCE,
    CHECK_CLOSURE_EXPRESSION
} Entry;

static NLCheckStatus
check_fragment_by(LoopRoutes *routes, Paths *paths, NLSemanticContext *context,
                  const NLSyntaxTree *tree, NLCheckedFragment **out,
                  NLCheckDiagnostic *diagnostic, Entry entry)
{
    if (context == NULL || tree == NULL || out == NULL || *out != NULL) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(tree));
    if (root == NULL ||
        (entry == CHECK_TYPE && root->kind != NL_SYNTAX_TYPE_NAME &&
         root->kind != NL_SYNTAX_OPTION_PTR &&
         root->kind != NL_SYNTAX_OPTION_BACKING &&
         root->kind != NL_SYNTAX_TYPE_PTR &&
         root->kind != NL_SYNTAX_TYPE_REF) ||
        ((entry == CHECK_EXPRESSION || entry == CHECK_CLOSURE_EXPRESSION) &&
         root->kind != NL_SYNTAX_EXPR_NAME &&
         root->kind != NL_SYNTAX_EXPR_CALL) ||
        (entry == CHECK_BINDING && root->kind != NL_SYNTAX_BINDING) ||
        (entry == CHECK_SOURCE && root->kind != NL_SYNTAX_EXPR_NAME &&
         root->kind != NL_SYNTAX_EXPR_CALL && root->kind != NL_SYNTAX_BINDING &&
         root->kind != NL_SYNTAX_MULTI_BINDING &&
         root->kind != NL_SYNTAX_AGGREGATE_BINDING &&
         root->kind != NL_SYNTAX_AGGREGATE &&
         root->kind != NL_SYNTAX_SUM_CONSTRUCTOR &&
         root->kind != NL_SYNTAX_FIELD_DESIGNATOR &&
         root->kind != NL_SYNTAX_MATCH && root->kind != NL_SYNTAX_IF &&
         root->kind != NL_SYNTAX_LOGICAL_IF && root->kind != NL_SYNTAX_LOOP &&
         root->kind != NL_SYNTAX_BLOCK && root->kind != NL_SYNTAX_STATEMENT &&
         root->kind != NL_SYNTAX_BOOL_LITERAL &&
         root->kind != NL_SYNTAX_U8_LITERAL &&
         root->kind != NL_SYNTAX_USIZE_LITERAL &&
         root->kind != NL_SYNTAX_USIZE_EQUALITY &&
         root->kind != NL_SYNTAX_ADDR_INEQUALITY &&
         root->kind != NL_SYNTAX_USIZE_LESS_THAN &&
         root->kind != NL_SYNTAX_USIZE_ORDERING &&
         root->kind != NL_SYNTAX_USIZE_ADDITION &&
         root->kind != NL_SYNTAX_USIZE_SUBTRACTION &&
         root->kind != NL_SYNTAX_USIZE_MULTIPLICATION &&
         root->kind != NL_SYNTAX_USIZE_DIVISION &&
         root->kind != NL_SYNTAX_USIZE_REMAINDER &&
         root->kind != NL_SYNTAX_SHIFT && root->kind != NL_SYNTAX_NEGATION &&
         root->kind != NL_SYNTAX_LOCAL_READ_LOAN &&
         root->kind != NL_SYNTAX_LOCAL_WRITE_LOAN &&
         root->kind != NL_SYNTAX_ALLOCATED_TRY &&
         root->kind != NL_SYNTAX_ALLOCATED_INTO_SLOT &&
         root->kind != NL_SYNTAX_ALLOCATED_ERASE_SLOT &&
         root->kind != NL_SYNTAX_ALLOCATED_REF) ||
        (entry == CHECK_LOAN && root->kind != NL_SYNTAX_LOAN)) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    Check check = {.source = nl_syntax_tree_source(tree),
                   .loop_routes = routes,
                   .paths = paths,
                   .closure_probe = entry == CHECK_CLOSURE_EXPRESSION};
    if (!host(&check, nl_sem_clone(context, &check.context), root->span)) {
        goto failure;
    }
    check.artifact = malloc(sizeof(*check.artifact));
    if (check.artifact == NULL) {
        (void)host(&check, NL_CHECK_OUT_OF_MEMORY, root->span);
        goto failure;
    }
    *check.artifact =
        (NLCheckedFragment){.source = check.source, .context = context};
    check.origin_root = check.artifact;
    if (!host(&check, nl_h_custody_attach(NULL, check.artifact), root->span))
        goto failure;
    const NLCheckStatus dependency_status =
        nl_fixed_dependencies(check.context);
    if (dependency_status != NL_CHECK_OK) {
        fail(&check, dependency_status, root->span,
             "P3-DEPENDENCIES-UNSUPPORTED",
             "semantic dependency evidence is unknown, unsupported or stale");
        goto failure;
    }
    if (entry == CHECK_TYPE) {
        const NLTypeId type = check_type(&check, nl_syntax_tree_root(tree));
        if (type != 0) {
            check.artifact->root =
                add(&check, (NLCheckedNodeView){.kind = NL_CHECKED_TYPE,
                                                .span = root->span,
                                                .type = type});
        }
    } else if (entry == CHECK_EXPRESSION || entry == CHECK_CLOSURE_EXPRESSION) {
        check.artifact->root = expression(&check, nl_syntax_tree_root(tree));
    } else if (entry == CHECK_BINDING) {
        check.artifact->root = binding(&check, root);
    } else if (entry == CHECK_SOURCE) {
        if (root->kind == NL_SYNTAX_BINDING ||
            root->kind == NL_SYNTAX_MULTI_BINDING ||
            root->kind == NL_SYNTAX_AGGREGATE_BINDING)
            check.artifact->root = source_binding(&check, root);
        else if (root->kind == NL_SYNTAX_STATEMENT)
            check.artifact->root = source_statement(&check, root);
        else
            check.artifact->root =
                expression(&check, nl_syntax_tree_root(tree));
    } else {
        check.artifact->root = loan(&check, root);
    }
    if (check.status != NL_CHECK_OK) {
        goto failure;
    }
    if (check.artifact->root == 0) {
        fail(&check, NL_CHECK_INTERNAL_ERROR, root->span, "P3-INTERNAL",
             "semantic checker did not produce an artifact");
        goto failure;
    }
    if (!host(&check, nl_sem_validate(check.context), root->span) ||
        !host(&check, nl_raw_validate(check.context), root->span)) {
        goto failure;
    }
    if (!host(&check, seal_linear_breaks(check.artifact, check.context),
              root->span))
        goto failure;
    nl_sem_commit(context, check.context);
    nl_h_origin_close(check.artifact);
    *out = check.artifact;
    return NL_CHECK_OK;
failure:
    nl_semantic_destroy(check.context);
    nl_checked_destroy(check.artifact);
    /* A nested transactional failure can preserve the exact OOM status
     * without supplying a callee diagnostic. Keep that resource cause visible
     * to the ordinary CLI instead of falling back to a semantic rejection. */
    if (check.status == NL_CHECK_OUT_OF_MEMORY &&
        check.diagnostic.diagnostic.code == NULL)
        check.diagnostic = (NLCheckDiagnostic){
            {NL_DIAG_ERROR, "host", "P3-OUT-OF-MEMORY",
             "host allocation failed during semantic checking", NULL, NULL, 0},
            root->span};
    if (diagnostic != NULL) {
        *diagnostic = check.diagnostic;
    }
    return check.status;
}

/* A joined world forgets which links belong together. It can then miss a proof
 * or follow a link that no execution leaves behind. */
static bool paths_may_differ(NLCheckStatus status,
                             const NLCheckDiagnostic *diagnostic)
{
    if (status != NL_CHECK_SEMANTIC_ERROR)
        return status == NL_CHECK_ANALYSIS_PRECISION_LIMIT;
    const char *const code = diagnostic->diagnostic.code;
    return !strcmp(code, "P3-STALE-POINTER") ||
           !strcmp(code, "ALLOCATED-DOMAIN-MISMATCH");
}

/* Take the next path of a body, after one was checked. True while another is
 * left. Otherwise the check holds the answer for the whole body: `joined` was
 * its failure with joined worlds. */
static bool another_path(Check *check, const Check *joined, size_t *worlds)
{
    Paths *paths = check->paths;
    if (paths->sites->full) {
        check->status = NL_CHECK_OK;
        (void)host(check, NL_CHECK_OUT_OF_MEMORY, joined->diagnostic.span);
        return false;
    }
    paths->sites->trials = 0;
    paths->sites->call = NULL;
    if (paths->sites->changed && check->status != NL_CHECK_OUT_OF_MEMORY) {
        paths->sites->changed = false;
        ++paths->sites->rounds;
        *paths = (Paths){.sites = paths->sites};
        *worlds = 0;
        return true;
    }
    ++*worlds;
    if (check->status == NL_CHECK_OK) {
        paths->passed = true;
    } else if (check->status == NL_CHECK_OUT_OF_MEMORY ||
               check->status == NL_CHECK_RESOURCE_LIMIT ||
               check->status == NL_CHECK_INTERNAL_ERROR ||
               (check->status == NL_CHECK_SEMANTIC_ERROR && paths->used < 2 &&
                !paths->impossible)) {
        return false;
    } else if (!paths->limited && !paths->impossible &&
               !strcmp(check->diagnostic.diagnostic.category, "semantic")) {
        if (!paths->failed)
            paths->failure = check->diagnostic;
        paths->failed = true;
    } else if (!paths->limited) {
        inherit_check_diagnostic(check, joined);
        return joined->status == NL_CHECK_SEMANTIC_ERROR && imprecise(check);
    }
    const bool more = !paths->limited && next_path(paths);
    if (more && *worlds < PATH_WORLDS) {
        paths->used = 0;
        paths->impossible = false;
        return true;
    }
    if (paths->failed) {
        check->status = NL_CHECK_SEMANTIC_ERROR;
        check->diagnostic = paths->failure;
        return (more || paths->limited || paths->passed) && imprecise(check);
    }
    if ((more || paths->limited) && !paths->sites->closing) {
        paths->sites->closing = true;
        *paths = (Paths){.sites = paths->sites};
        *worlds = 0;
        return true;
    }
    if (more || paths->limited) {
        if (check->status == NL_CHECK_OK)
            inherit_check_diagnostic(check, joined);
        check->status = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        check->diagnostic.diagnostic = (NLDiagnostic){
            NL_DIAG_ERROR,
            "precision",
            "CONTROL-PATH-LIMIT",
            "links differ along more paths than are checked one by one",
            NULL,
            NULL,
            0};
    }
    return false;
}

static NLCheckStatus check_fragment_paths(LoopRoutes *routes,
                                          NLSemanticContext *context,
                                          const NLSyntaxTree *tree,
                                          NLCheckedFragment **out,
                                          NLCheckDiagnostic *diagnostic,
                                          Entry entry, NLCheckStatus status)
{
    Check walk = {.status = status, .diagnostic = *diagnostic};
    const Check joined = walk;
    PathSites sites = {0};
    Paths paths = {.sites = &sites};
    walk.paths = &paths;
    size_t worlds = 0;
    do {
        NLSemanticContext *world = NULL;
        NLCheckedFragment *artifact = NULL;
        walk.status = nl_sem_clone(context, &world);
        if (walk.status == NL_CHECK_OK)
            walk.status = check_fragment_by(routes, walk.paths, world, tree,
                                            &artifact, &walk.diagnostic, entry);
        nl_checked_destroy(artifact);
        nl_semantic_destroy(world);
    } while (another_path(&walk, &joined, &worlds));
    if (walk.status == NL_CHECK_OK) {
        paths = (Paths){.sites = &sites};
        walk.status = check_fragment_by(routes, walk.paths, context, tree, out,
                                        &walk.diagnostic, entry);
    }
    free(sites.sites);
    if (walk.status != NL_CHECK_OK)
        *diagnostic = walk.diagnostic;
    return walk.status;
}

static NLCheckStatus check_fragment(NLSemanticContext *context,
                                    const NLSyntaxTree *tree,
                                    NLCheckedFragment **out,
                                    NLCheckDiagnostic *diagnostic, Entry entry)
{
    LoopRoutes routes = {0};
    NLCheckDiagnostic unread = {0};
    if (!diagnostic)
        diagnostic = &unread;
    NLCheckStatus status =
        check_fragment_by(&routes, NULL, context, tree, out, diagnostic, entry);
    if (status == NL_CHECK_ANALYSIS_PRECISION_LIMIT && routes.shaped) {
        routes.ordinary_only = true;
        status = check_fragment_by(&routes, NULL, context, tree, out,
                                   diagnostic, entry);
    }
    return paths_may_differ(status, diagnostic) &&
                   (entry == CHECK_SOURCE || entry == CHECK_EXPRESSION)
               ? check_fragment_paths(&routes, context, tree, out, diagnostic,
                                      entry, status)
               : status;
}

NLCheckStatus nl_semantic_check_type(NLSemanticContext *c,
                                     const NLSyntaxTree *t,
                                     NLCheckedFragment **out,
                                     NLCheckDiagnostic *d)
{
    return check_fragment(c, t, out, d, CHECK_TYPE);
}
NLCheckStatus nl_semantic_check_expression(NLSemanticContext *c,
                                           const NLSyntaxTree *t,
                                           NLCheckedFragment **out,
                                           NLCheckDiagnostic *d)
{
    return check_fragment(c, t, out, d, CHECK_EXPRESSION);
}
NLCheckStatus nl_semantic_check_binding(NLSemanticContext *c,
                                        const NLSyntaxTree *t,
                                        NLCheckedFragment **out,
                                        NLCheckDiagnostic *d)
{
    return check_fragment(c, t, out, d, CHECK_BINDING);
}
NLCheckStatus nl_semantic_check_loan_header(NLSemanticContext *c,
                                            const NLSyntaxTree *t,
                                            NLCheckedFragment **out,
                                            NLCheckDiagnostic *d)
{
    return check_fragment(c, t, out, d, CHECK_LOAN);
}

NLCheckStatus nl_semantic_check_source_fragment(NLSemanticContext *c,
                                                const NLSyntaxTree *t,
                                                NLCheckedFragment **out,
                                                NLCheckDiagnostic *d)
{
    return check_fragment(c, t, out, d, CHECK_SOURCE);
}

static bool diagnostic_range(const NLSource *source, NLSourceSpan span,
                             NLSourceRange *range)
{
    NLSourceView bytes;
    if (!nl_source_span_valid(source, span) ||
        !nl_source_view(source, (NLSourceSpan){0, span.end_byte}, &bytes))
        return false;
    *range = (NLSourceRange){nl_source_name(source), 1, 1, 1, 1};
    size_t line = 1, column = 1;
    for (size_t i = 0; i <= bytes.length; ++i) {
        if (i == span.start_byte) {
            range->start_line = line;
            range->start_column = column;
        }
        if (i == span.end_byte) {
            range->end_line = line;
            range->end_column = column;
            break;
        }
        if (bytes.bytes[i] == '\n') {
            ++line;
            column = 1;
        } else {
            ++column;
        }
    }
    return true;
}

bool nl_check_diagnostic_render_with_path(FILE *stream, const NLSource *source,
                                          const NLCheckDiagnostic *diagnostic,
                                          const NLDiagnosticPath *path)
{
    NLSourceRange ranges[sizeof(path->spans) / sizeof(*path->spans)];
    NLDiagnosticNote calls[sizeof(ranges) / sizeof(*ranges)];
    if (diagnostic == NULL ||
        !diagnostic_range(source,
                          path->count ? path->spans[0] : diagnostic->span,
                          &ranges[0]))
        return false;
    NLDiagnostic rendered = diagnostic->diagnostic;
    rendered.range = &ranges[0];
    for (size_t i = 1; i < path->count; ++i) {
        if (!diagnostic_range(source, path->spans[i], &ranges[i]))
            return false;
        calls[i - 1] =
            (NLDiagnosticNote){"while checking this call", &ranges[i]};
        rendered.notes = calls;
        rendered.note_count = i;
    }
    return nl_diagnostic_render(stream, &rendered);
}

bool nl_check_diagnostic_render(FILE *stream, const NLSource *source,
                                const NLCheckDiagnostic *diagnostic)
{
    return nl_check_diagnostic_render_with_path(stream, source, diagnostic,
                                                &(NLDiagnosticPath){0});
}

static size_t raw_operand_count(NLRawOperationKind kind)
{
    if (kind == NL_RAW_ALLOCATE || kind == NL_RAW_BYTE_TO_U8 ||
        kind == NL_RAW_U8_TO_BYTE) {
        return 0;
    }
    return kind == NL_RAW_DEALLOCATE || kind == NL_RAW_MERGE ||
                   kind == NL_RAW_COPY_BYTES
               ? 2
               : 1;
}

static NLCheckedNodeId raw_argument(Check *check, NLRawOperand operand,
                                    NLTypeId expected, NLValueId prior)
{
    NLSemanticContext *const c = check->context;
    NLCheckedNodeId id;
    if (operand.binding != 0) {
        id = binding_argument(check, operand.binding, expected, operand.span,
                              operand.span);
    } else {
        const NLSemanticValueView original = c->values[operand.loose - 1];
        const NLSemanticTypeView type = c->types[original.type - 1].view;
        if (original.carrier != NL_CARRIER_LOOSE ||
            (!type.is_copy && operand.loose == prior)) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, operand.span,
                 "P4-LOOSE-RESPONSIBILITY",
                 "operand is not a unique loose value responsibility");
            return 0;
        }
        if (type.kind == NL_TYPE_REF &&
            !reference_live(check, operand.loose, operand.span)) {
            return 0;
        }
        if (type.kind == NL_TYPE_REF && type.is_exclusive &&
            expected != original.type) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, operand.span,
                 "P4-LOOSE-EXCLUSIVE-UNSUPPORTED",
                 "exclusive contextual reborrow requires a binding");
            return 0;
        }
        NLValueId value = operand.loose;
        if (type.is_copy &&
            !host(check, nl_sem_new_value(c, original, &value), operand.span)) {
            return 0;
        }
        id = add(check, (NLCheckedNodeView){
                            .kind = NL_CHECKED_IDENTIFIER,
                            .span = operand.span,
                            .type = original.type,
                            .value_use = type.is_copy ? NL_VALUE_COPIED
                                                      : NL_VALUE_CONSUMED,
                            .result_count = 1,
                            .results = {{original.type, value}}});
    }
    if (check->terminated)
        return id;
    return parameter_match(check, id, expected);
}

NLCheckStatus nl_semantic_check_raw_operation(NLSemanticContext *context,
                                              const NLRawOperation *operation,
                                              NLCheckedFragment **out,
                                              NLCheckDiagnostic *diagnostic)
{
    static const NLCheckedKind kinds[] = {NL_CHECKED_ALLOCATE,
                                          NL_CHECKED_DEALLOCATE,
                                          NL_CHECKED_SPLIT,
                                          NL_CHECKED_MERGE,
                                          NL_CHECKED_INTO_SLOT,
                                          NL_CHECKED_ERASE_SLOT,
                                          NL_CHECKED_STORAGE_LEN,
                                          NL_CHECKED_STORAGE_ADDR,
                                          NL_CHECKED_STORAGE_READ_BYTE,
                                          NL_CHECKED_STORAGE_WRITE_BYTE,
                                          NL_CHECKED_COPY_RAW_BYTES,
                                          NL_CHECKED_BYTE_TO_U8,
                                          NL_CHECKED_U8_TO_BYTE};
    if (context == NULL || operation == NULL || out == NULL || *out != NULL ||
        (unsigned)operation->kind >= sizeof(kinds) / sizeof(kinds[0]) ||
        (operation->source != NULL &&
         !nl_source_span_valid(operation->source, operation->span))) {
        return NL_CHECK_INTERNAL_ERROR;
    }
    const size_t count = raw_operand_count(operation->kind);
    for (size_t i = 0; i < count; ++i) {
        const NLRawOperand operand = operation->operands[i];
        if ((operand.binding == 0) == (operand.loose == 0) ||
            operand.binding > context->binding_count ||
            operand.loose > context->value_count ||
            (operation->source != NULL &&
             !nl_source_span_valid(operation->source, operand.span))) {
            return NL_CHECK_INTERNAL_ERROR;
        }
    }
    Check check = {.source = operation->source};
    if (!host(&check, nl_sem_clone(context, &check.context), operation->span)) {
        goto failure;
    }
    check.artifact = malloc(sizeof(*check.artifact));
    if (check.artifact == NULL) {
        (void)host(&check, NL_CHECK_OUT_OF_MEMORY, operation->span);
        goto failure;
    }
    *check.artifact =
        (NLCheckedFragment){.source = check.source, .context = context};
    check.origin_root = check.artifact;
    if (!host(&check, nl_h_custody_attach(NULL, check.artifact),
              operation->span))
        goto failure;
    NLSemanticContext *const c = check.context;
    for (size_t i = 0; i < c->value_count; ++i) {
        if (c->values[i].carrier != NL_CARRIER_ENDED &&
            c->values[i].dependencies != NL_DEPENDENCY_FREE) {
            fail(
                &check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, operation->span,
                "P3-DEPENDENCIES-UNSUPPORTED",
                "hidden semantic dependencies are outside the supported slice");
            goto failure;
        }
    }
    check.artifact->root =
        add(&check, (NLCheckedNodeView){.kind = kinds[operation->kind],
                                        .span = operation->span});
    if (check.artifact->root == 0) {
        goto failure;
    }
    NLCheckedNodeId args[2] = {0};
    NLValueId values[2] = {0};
    const NLTypeId storage = nl_semantic_core_type(c, NL_TYPE_STORAGE);
    for (size_t i = 0; i < count; ++i) {
        NLTypeId expected = storage;
        if (operation->kind == NL_RAW_DEALLOCATE && i == 0) {
            expected = nl_semantic_core_type(c, NL_TYPE_ALLOCATION);
        } else if (operation->kind == NL_RAW_ERASE_SLOT) {
            expected = 0;
        } else if (operation->kind >= NL_RAW_STORAGE_LEN &&
                   operation->kind <= NL_RAW_COPY_BYTES) {
            expected = compound(&check, NL_TYPE_REF, storage, NL_ACCESS_READ,
                                false, operation->operands[i].span);
        }
        if (check.status != NL_CHECK_OK) {
            goto failure;
        }
        args[i] =
            raw_argument(&check, operation->operands[i], expected, values[0]);
        if (args[i] == 0) {
            goto failure;
        }
        values[i] = one_result(&check, args[i]);
        if (values[i] == 0) {
            goto failure;
        }
        const NLSemanticTypeView actual =
            c->types[c->values[values[i] - 1].type - 1].view;
        if (actual.kind == NL_TYPE_REF &&
            (!reference_live(&check, values[i], operation->operands[i].span) ||
             !concrete_ref(&check, values[i], operation->operands[i].span) ||
             conflicts(&check, c->values[values[i] - 1].reference.place,
                       PLACE_ACCESS, values[i], operation->operands[i].span))) {
            goto failure;
        }
        if (i == 0) {
            view(&check, check.artifact->root)->first_argument = args[i];
        } else {
            view(&check, args[i - 1])->next_argument = args[i];
        }
        ++view(&check, check.artifact->root)->argument_count;
    }
    check.status =
        nl_raw_apply(c, operation, values, view(&check, check.artifact->root),
                     &check.diagnostic);
    if (check.status != NL_CHECK_OK) {
        goto failure;
    }
    for (size_t i = 0; i < count; ++i) {
        if (view(&check, args[i])->reborrow_scope != 0) {
            c->scopes[view(&check, args[i])->reborrow_scope - 1].active = false;
        }
        end_temporary(&check, values[i]);
    }
    if (!host(&check, nl_sem_validate(c), operation->span) ||
        !host(&check, nl_raw_validate(c), operation->span)) {
        goto failure;
    }
    nl_sem_commit(context, c);
    nl_h_origin_close(check.artifact);
    *out = check.artifact;
    return NL_CHECK_OK;
failure:
    nl_semantic_destroy(check.context);
    nl_checked_destroy(check.artifact);
    if (diagnostic != NULL) {
        *diagnostic = check.diagnostic;
    }
    return check.status;
}

NLCheckStatus nl_semantic_join_references(NLSemanticContext *context,
                                          const NLValueId *values, size_t count,
                                          NLValueId *out)
{
    if (context == NULL || values == NULL || count == 0 || out == NULL)
        return NL_CHECK_INTERNAL_ERROR;
    if (count > NL_SEMANTIC_MAX_ENTRIES)
        return NL_CHECK_RESOURCE_LIMIT;
    for (size_t i = 0; i < count; ++i)
        if (values[i] == 0 || values[i] > context->value_count)
            return NL_CHECK_INTERNAL_ERROR;
    Check check = {0};
    check.status = nl_sem_clone(context, &check.context);
    if (check.status != NL_CHECK_OK)
        return check.status;
    NLSemanticValueView join = {.type = context->values[values[0] - 1].type};
    if (!join_ref_type(context, join.type)) {
        check.status = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
        goto done;
    }
    for (size_t i = 0; i < count; ++i) {
        const NLSemanticValueView v = check.context->values[values[i] - 1];
        if (v.carrier == NL_CARRIER_ENDED || v.type != join.type) {
            check.status = NL_CHECK_SEMANTIC_ERROR;
            goto done;
        }
        if (v.dependencies != NL_DEPENDENCY_FREE) {
            check.status = NL_CHECK_ANALYSIS_PRECISION_LIMIT;
            goto done;
        }
        if (!reference_live(&check, values[i], (NLSourceSpan){0}))
            goto done;
        for (size_t j = 0; j < nl_sem_ref_count(v); ++j)
            if (!ref_alternative(&check, &join, nl_sem_ref_fact(v, j),
                                 (NLSourceSpan){0}))
                goto done;
    }
    NLValueId result;
    check.status = nl_sem_new_value(check.context, join, &result);
    if (check.status == NL_CHECK_OK)
        check.status = nl_sem_validate(check.context);
    if (check.status == NL_CHECK_OK)
        check.status = nl_raw_validate(check.context);
    if (check.status == NL_CHECK_OK) {
        nl_sem_commit(context, check.context);
        check.context = NULL;
        *out = result;
    }
done:
    nl_semantic_destroy(check.context);
    return check.status;
}

static bool body_plain_type(const NLSemanticContext *c, NLTypeId type)
{
    const NLSemanticTypeView t = c->types[type - 1].view;
    return t.field_count == 0 && type != 2 &&
           (t.kind == NL_TYPE_NOMINAL || t.kind == NL_TYPE_BOOL ||
            t.kind == NL_TYPE_UNIT || t.kind == NL_TYPE_BYTE ||
            nl_integer_kind(t.kind) || t.kind == NL_TYPE_ADDR);
}
static bool body_signature_type(const NLSemanticContext *c, NLTypeId type,
                                bool parameter)
{
    if (body_plain_type(c, type))
        return true;
    if (nl_fixed_array_type(c, type) ||
        nl_ordinary_copy_product_type(c, type) ||
        nl_ordinary_copy_sum_type(c, type) || ordinary_resource_owner(c, type))
        return true;
    if (ordinary_root_pointer(c, type) ||
        (parameter &&
         (ordinary_domain_read_ref(c, type) || span_type(c, type))))
        return true;
    const NLSemanticTypeView t = c->types[type - 1].view;
    if (t.kind == NL_TYPE_SUM) {
        for (size_t i = 0; i < t.variant_count; ++i) {
            NLTypeId payload = c->types[type - 1].variant_types[i];
            if (payload != 0 && !body_plain_type(c, payload))
                return false;
        }
        return true;
    }
    return ((t.kind == NL_TYPE_PTR) ||
            (parameter && t.kind == NL_TYPE_REF && !t.is_exclusive)) &&
           (body_plain_type(c, t.target) ||
            (parameter && ordinary_aggregate_ref(c, type)));
}

static bool body_signature(const NLSemanticContext *c,
                           const NLTypeId *parameters, size_t count,
                           NLTypeId result)
{
    if (!body_signature_type(c, result, false))
        return false;
    bool structured = copy_call_aggregate_type(c, result);
    bool by_value = structured || nl_ordinary_copy_member_type(c, result) ||
                    ordinary_root_pointer(c, result) ||
                    ordinary_resource_owner(c, result);
    for (size_t i = 0; i < count; ++i) {
        const NLTypeId type = parameters[i];
        if (!body_signature_type(c, type, true))
            return false;
        const bool aggregate = copy_call_aggregate_type(c, type);
        structured |= aggregate;
        by_value &=
            aggregate || nl_ordinary_copy_member_type(c, type) ||
            ordinary_aggregate_ref(c, type) || ordinary_scalar_ref(c, type) ||
            ordinary_domain_read_ref(c, type) || span_type(c, type) ||
            ordinary_resource_owner(c, type) || ordinary_root_pointer(c, type);
    }
    return !structured || by_value;
}

/* Definition checking must not depend on any caller's runtime/fixture state. */
static void clear_definition_state(NLSemanticContext *c)
{
    for (size_t i = 0; i < c->binding_count; ++i)
        free(c->bindings[i].name);
    free(c->bindings);
    free(c->values);
    free(c->places);
    free(c->domains);
    free(c->scopes);
    free(c->occurrences);
    nl_raw_dispose(c);
    NLTypeEntry *types = c->types;
    NLFunctionEntry *functions = c->functions;
    const size_t type_count = c->type_count, function_count = c->function_count;
    *c = (NLSemanticContext){.types = types,
                             .type_count = type_count,
                             .lists = c->lists,
                             .frozen = c->frozen,
                             .functions = functions,
                             .function_count = function_count,
                             .nominal_family = c->nominal_family,
                             .ordinary_only = c->ordinary_only,
                             .specialized = c->specialized};
}

/* Type-check the sole formal projection and replacement without inventing a
 * live allocation for an abstract reference. The existing actual-body walk
 * separately checks the instantiated ref, arguments, Change and exit. */
static bool five_tail_writer_definition(Check *check,
                                        const NLFunctionEntry *function)
{
    const NLFunctionBody *plan = function->body;
    const NLSyntaxView *block =
        nl_syntax_node_view(nl_syntax_tree_root(plan->syntax));
    const NLSyntaxView *tail =
        block->kind == NL_SYNTAX_BLOCK && block->data.block.item_count == 0
            ? nl_syntax_node_view(block->data.block.tail)
            : NULL;
    const NLTypeId ref = function->parameters[0];
    const NLTypeId h = check->context->types[ref - 1].view.target;
    const char *prev = check->context->types[h - 1].field_names[1];
    const NLSource *source = check->source;
    check->source = plan->source;
    if (tail && tail->kind == NL_SYNTAX_EXPR_CALL &&
        equal_name(check, tail->data.call.callee, "replace") &&
        tail->data.call.argument_count == 2) {
        const NLSyntaxNode *arg = tail->data.call.arguments;
        const NLSyntaxView *field = nl_syntax_node_view(arg);
        const NLSyntaxView *some =
            nl_syntax_node_view(nl_syntax_next_argument(arg));
        if (field->kind == NL_SYNTAX_FIELD_DESIGNATOR &&
            equal_name(check, field->data.field_designator.base,
                       plan->parameter_names[0]) &&
            equal_name(check, field->data.field_designator.field, prev) &&
            some->kind == NL_SYNTAX_SUM_CONSTRUCTOR &&
            some->data.constructor.type &&
            equal_name(check, some->data.constructor.variant, "Some") &&
            some->data.constructor.argument_count == 1) {
            const NLSyntaxView *payload =
                nl_syntax_node_view(some->data.constructor.arguments);
            if (payload->kind == NL_SYNTAX_EXPR_NAME &&
                equal_name(check, payload->data.name,
                           plan->parameter_names[1]) &&
                check_type(check, some->data.constructor.type) ==
                    function->result) {
                check->source = source;
                return true;
            }
        }
    }
    check->source = source;
    fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, block->span,
         "FIVE-ROOT-WRITER-DEFINITION",
         "shared writer must replace its formal prev with Some of its pointer");
    return false;
}

static bool transport_relay_source(const NLFunctionBody *body)
{
    const NLSyntaxView *block =
        nl_syntax_node_view(nl_syntax_tree_root(body->syntax));
    const NLSyntaxNode *item = block->data.block.items;
    const NLSyntaxNode *result = block->data.block.tail;
    const NLSyntaxView *v = nl_syntax_node_view(item);
    if (v && v->kind == NL_SYNTAX_BINDING) {
        const NLSyntaxView *init =
            nl_syntax_node_view(v->data.binding.initializer);
        if (!init || init->kind != NL_SYNTAX_EXPR_NAME)
            return false;
        item = nl_syntax_next_argument(item);
        v = nl_syntax_node_view(item);
    }
    if (v) {
        if (result || v->kind != NL_SYNTAX_RETURN ||
            nl_syntax_next_argument(item))
            return false;
        result = v->data.statement.expression;
    }
    const NLSyntaxView *operand = nl_syntax_node_view(result);
    return operand && operand->kind == NL_SYNTAX_EXPR_NAME;
}

static bool check_definition_path(Check *registration, size_t function_id,
                                  bool owner_selector, size_t arm)
{
    NLFunctionEntry *entry = &registration->context->functions[function_id - 1];
    if (nl_five_tail_writer_signature(registration->context, entry->parameters,
                                      entry->count, entry->result))
        return five_tail_writer_definition(registration, entry);
    if (entry->owner_receiver) {
        registration->status = nl_owner_definition(
            registration->context, entry->body,
            registration->context->types[entry->parameters[0] - 1].view.target,
            &entry->body->owner_definition, &registration->diagnostic);
        return registration->status == NL_CHECK_OK;
    }
    const bool relay = affine_sum_relay_signature(
        registration->context, entry->parameters, entry->count, entry->result);
    if (relay && !transport_relay_source(entry->body)) {
        fail(
            registration, NL_CHECK_SEMANTIC_UNSUPPORTED,
            nl_syntax_node_view(nl_syntax_tree_root(entry->body->syntax))->span,
            "TRANSPORT-DEFINITION-PROFILE",
            "relay body may only move the formal to a local and return it");
        return false;
    }
    NLSemanticContext *owner_before = NULL;
    Check definition = {
        .paths = registration->paths,
        .source =
            registration->context->functions[function_id - 1].body->source,
        .in_function_body = true,
        .definition = true,
        .closure_probe = registration->closure_probe,
        .body_function = function_id,
        .has_arm_floor = true};
    const NLSourceSpan span =
        nl_syntax_node_view(
            nl_syntax_tree_root(
                registration->context->functions[function_id - 1].body->syntax))
            ->span;
    if (!host(&definition,
              nl_sem_clone(registration->context, &definition.context), span))
        goto failure;
    NLSemanticContext *c = definition.context;
    clear_definition_state(c);
    const NLFunctionEntry function = c->functions[function_id - 1];
    const bool model_owners = ordinary_resource_body(c, &function);
    definition.allocated_slice = model_owners;
    definition.function_result = function.result;
    OwnerChoice choice = {.arm = arm};
    NLTypeId option = 0;
    if (owner_selector) {
        definition.allocated_slice = true;
        definition.recursive_grant = true;
        definition.owner_choice = &choice;
        if (!host(&definition,
                  nl_allocated_registry(
                      c, c->types[function.result - 1].one_backing_target,
                      &option),
                  span))
            goto failure;
    }
    size_t originals = 0;
    NLValueId values[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    /* These formal sites supply type/ownership checking only. No proof of
     * formal disjointness is retained; EVERY call rechecks actual relations. */
    for (size_t i = 0; i < function.count; ++i) {
        const NLTypeId type = function.parameters[i];
        const NLSemanticTypeView t = c->types[type - 1].view;
        NLSemanticValueView value = {.type = type};
        NLValueId domain = 0;
        if (ordinary_domain_read_ref(c, type) ||
            type == nl_semantic_domain_type(c)) {
            NLDomainId identity;
            if (!host(&definition, nl_sem_new_domain(c, &identity, &domain),
                      span))
                goto failure;
            definition.symbolic_domains = identity;
            if (type == nl_semantic_domain_type(c)) {
                values[i] = domain;
                continue;
            }
        }
        const bool symbolic_root =
            model_owners && ordinary_root_pointer(c, type);
        /* The caller's allocation has already settled this layout. */
        if (t.kind == NL_TYPE_PTR && !nl_recursive_local_type(c, t.target)) {
            const NLCheckStatus layout =
                nl_allocated_prepare_layout(c, t.target);
            if (layout != NL_CHECK_SEMANTIC_UNSUPPORTED &&
                !host(&definition, layout, span))
                goto failure;
        }
        if (t.kind == NL_TYPE_REF ||
            (t.kind == NL_TYPE_PTR &&
             !relative_root_pointer(c, &function, type)) ||
            symbolic_root) {
            NLValueId referent = domain;
            if (!referent)
                referent =
                    ordinary_aggregate_ref(c, type) || symbolic_root
                        ? unknown_product_member(&definition, t.target, span, 0)
                        : new_value(&definition,
                                    (NLSemanticValueView){.type = t.target},
                                    span);
            NLPlaceId place;
            if (referent == 0 ||
                !host(&definition,
                      nl_sem_new_place(c, t.target, 0, true, referent, &place),
                      span))
                goto failure;
            NLScopeId scope = 0;
            if (t.kind == NL_TYPE_REF &&
                !host(&definition, nl_sem_new_scope(c, 0, true, &scope), span))
                goto failure;
            /* Every actual Array ref comes from the loan of a local root. */
            c->places[place - 1].implicit_local =
                t.kind == NL_TYPE_REF && nl_fixed_array_type(c, t.target);
            value.reference = (NLReferenceFacts){
                place, c->places[place - 1].incarnation,
                scope, NL_PROVENANCE_VALID,
                true,  t.kind == NL_TYPE_PTR || t.access == NL_ACCESS_WRITE,
                0,     0};
        }
        if (t.kind == NL_TYPE_SPAN &&
            !unknown_span(&definition, 0, &value, span))
            goto failure;
        if (nl_span_option_type(c, type)) {
            const NLValueId unknown = new_value(&definition, value, span);
            bool fresh;
            values[i] = unknown ? formal_span_option(&definition, 0, unknown,
                                                     span, &fresh)
                                : 0;
            if (!values[i])
                goto failure;
            continue;
        }
        if (t.kind == NL_TYPE_SUM && !nl_ordinary_copy_sum_type(c, type)) {
            value.variant = 1;
            NLTypeId payload_type = c->types[type - 1].variant_types[0];
            if (payload_type != 0) {
                value.sum_payload = new_value(
                    &definition, (NLSemanticValueView){.type = payload_type},
                    span);
                if (value.sum_payload == 0)
                    goto failure;
            }
        }
        if (owner_selector && type == function.result) {
            /* Hypothetical formals belong only to this definition check.
             * Every invocation checks the actual source-issued grants. */
            NLCheckedNodeView grant = {.span = span};
            definition.status = nl_allocated_grant(
                c, option, c->types[option - 1].allocated_target, true, &grant,
                &definition.diagnostic);
            if (definition.status != NL_CHECK_OK)
                goto failure;
            const NLValueId sum = grant.results[0].value;
            const NLValueId package = c->values[sum - 1].sum_payload;
            c->values[sum - 1].sum_payload = 0;
            nl_sem_end_value(c, sum);
            c->values[package - 1].carrier = NL_CARRIER_LOOSE;
            c->values[package - 1].sum_owner = 0;
            values[i] = package;
            choice.original[originals++] = package;
            continue;
        }
        if (nl_owner_product_type(c, type)) {
            values[i] = unknown_owner_product(&definition, type, span);
            if (!values[i])
                goto failure;
            continue;
        }
        values[i] = (nl_ordinary_copy_product_type(c, type) ||
                     nl_fixed_array_type(c, type))
                        ? unknown_product_member(&definition, type, span, 0)
                        : new_value(&definition, value, span);
        if (values[i] != 0 && value.sum_payload != 0) {
            c->values[value.sum_payload - 1].carrier = NL_CARRIER_SUM;
            c->values[value.sum_payload - 1].sum_owner = values[i];
        }
        if (values[i] == 0)
            goto failure;
    }
    const size_t scope_floor = c->scope_count, place_floor = c->place_count;
    definition.function_scope_floor = scope_floor;
    definition.function_place_floor = place_floor;
    if (model_owners) {
        definition.symbolic_owner_values = c->value_count;
        c->definition_owner_values = c->value_count;
        definition.symbolic_owner_places = place_floor;
    }
    for (size_t i = 0; i < function.count; ++i) {
        NLSymbolId symbol;
        if (!host(&definition,
                  nl_sem_bind_in_scope(c, function.body->parameter_names[i],
                                       values[i], 0, &symbol),
                  span))
            goto failure;
        if (nl_ordinary_copy_product_type(c, function.parameters[i]) ||
            nl_fixed_array_type(c, function.parameters[i]) ||
            nl_ordinary_copy_sum_type(c, function.parameters[i]) ||
            nl_owner_product_type(c, function.parameters[i]))
            c->places[c->bindings[symbol - 1].view.place - 1].implicit_local =
                true;
        if (i == 0 && readonly_current_body(&function, c)) {
            definition.readonly_u8_parameter = symbol;
            definition.readonly_binding = c->bindings[symbol - 1].view;
            definition.readonly_place =
                c->places[definition.readonly_binding.place - 1];
        }
    }
    definition.artifact = malloc(sizeof(*definition.artifact));
    if (definition.artifact == NULL) {
        (void)host(&definition, NL_CHECK_OUT_OF_MEMORY, span);
        goto failure;
    }
    *definition.artifact =
        (NLCheckedFragment){.source = definition.source, .context = c};
    definition.origin_root = definition.artifact;
    if (!host(&definition, nl_h_custody_attach(NULL, definition.artifact),
              span))
        goto failure;
    if (owner_selector &&
        !host(&definition, nl_sem_clone(c, &owner_before), span))
        goto failure;
    if (!function_block(&definition, nl_syntax_node_view(nl_syntax_tree_root(
                                         function.body->syntax))) ||
        (owner_selector &&
         !owner_function_result(&definition, owner_before, span)))
        goto failure;
    nl_semantic_destroy(owner_before);
    owner_before = NULL;
    if (relay) {
        /* The formal is an opaque symbolic value. No symbolic constituent
         * confers an allocation, Storage, pointer or Domain authority. */
        const NLValueId result =
            definition.terminated ? definition.returned.value
                                  : view(&definition, definition.artifact->root)
                                        ->results[0]
                                        .value;
        if (result != values[0] ||
            c->values[result - 1].carrier != NL_CARRIER_LOOSE) {
            fail(&definition, NL_CHECK_SEMANTIC_ERROR, span,
                 "TRANSPORT-DEFINITION-RESULT",
                 "relay must consume and return its sole formal");
            goto failure;
        }
    }
    if (!host(&definition, nl_sem_validate(c), span) ||
        !host(&definition, nl_raw_validate(c), span))
        goto failure;
    nl_checked_destroy(definition.artifact);
    nl_semantic_destroy(c);
    return true;
failure:
    nl_semantic_destroy(owner_before);
    inherit_check_diagnostic(registration, &definition);
    nl_checked_destroy(definition.artifact);
    nl_semantic_destroy(definition.context);
    return false;
}

/* One argument that C passes (section 31.1). Nothing is known about it but its
 * type. The boundary refuses every overlap of a writable argument, except of
 * two spans of one element type, which `first` lets share one place. */
static NLValueId external_argument(Check *check, NLTypeId type, size_t first)
{
    NLSemanticContext *const c = check->context;
    const NLSemanticTypeView t = c->types[type - 1].view;
    NLSemanticValueView value = {.type = type};
    if (t.kind == NL_TYPE_REF) {
        const NLValueId referent =
            unknown_product_member(check, t.target, (NLSourceSpan){0}, 0);
        NLPlaceId place;
        NLScopeId scope;
        if (!referent ||
            !host(check,
                  nl_sem_new_place(c, t.target, 0, true, referent, &place),
                  (NLSourceSpan){0}) ||
            !host(check, nl_sem_new_scope(c, 0, true, &scope),
                  (NLSourceSpan){0}))
            return 0;
        c->places[place - 1].implicit_local = true;
        value.reference =
            (NLReferenceFacts){.place = place,
                               .incarnation = c->places[place - 1].incarnation,
                               .scope = scope,
                               .provenance = NL_PROVENANCE_VALID,
                               .readable = true,
                               .writable = t.access == NL_ACCESS_WRITE};
    }
    if (t.kind == NL_TYPE_SPAN &&
        !unknown_span(check, first, &value, (NLSourceSpan){0}))
        return 0;
    const NLValueId argument = new_value(check, value, (NLSourceSpan){0});
    bool fresh;
    return argument && nl_span_option_type(c, type)
               ? formal_span_option(check, first, argument, (NLSourceSpan){0},
                                    &fresh)
               : argument;
}

NLCheckStatus nl_semantic_bind_external_arguments(NLSemanticContext *context,
                                                  size_t function,
                                                  const char *const *names)
{
    Check check = {0};
    NLCheckStatus status = nl_sem_clone(context, &check.context);
    if (status != NL_CHECK_OK)
        return status;
    const size_t count = check.context->functions[function - 1].count;
    const size_t first = check.context->place_count;
    for (size_t i = 0; i < count; ++i) {
        const NLValueId value = external_argument(
            &check, check.context->functions[function - 1].parameters[i],
            first);
        NLSymbolId symbol;
        if (!value) {
            status = check.status;
            goto failure;
        }
        status =
            nl_sem_bind_in_scope(check.context, names[i], value, 0, &symbol);
        if (status != NL_CHECK_OK)
            goto failure;
    }
    check.context->external_arguments = true;
    nl_sem_commit(context, check.context);
    return NL_CHECK_OK;
failure:
    nl_semantic_destroy(check.context);
    return status;
}

static bool check_definition_paths(Check *registration, size_t function_id,
                                   bool owner_selector, size_t arm)
{
    if (check_definition_path(registration, function_id, owner_selector, arm))
        return true;
    if (!paths_may_differ(registration->status, &registration->diagnostic))
        return false;
    const Check joined = *registration;
    PathSites sites = {0};
    Paths paths = {.sites = &sites};
    registration->paths = &paths;
    size_t worlds = 0;
    do {
        registration->status = NL_CHECK_OK;
        (void)check_definition_path(registration, function_id, owner_selector,
                                    arm);
    } while (another_path(registration, &joined, &worlds));
    registration->paths = NULL;
    free(sites.sites);
    return registration->status == NL_CHECK_OK;
}

static bool check_definition(Check *registration, size_t function_id)
{
    const NLFunctionEntry *entry =
        &registration->context->functions[function_id - 1];
    const bool owner_selector = nl_owner_choice_signature(
        registration->context, entry->parameters, entry->count, entry->result);
    return check_definition_paths(registration, function_id, owner_selector,
                                  0) &&
           (!owner_selector ||
            check_definition_paths(registration, function_id, true, 1));
}

NLCheckStatus nl_semantic_register_function_body(
    NLSemanticContext *context, const char *name,
    const NLFunctionParameter *parameters, size_t count, NLTypeId result,
    const NLSyntaxTree *syntax, NLCheckDiagnostic *diagnostic)
{
    if (context == NULL || name == NULL || name[0] == 0 || syntax == NULL ||
        (count != 0 && parameters == NULL) || result == 0 ||
        result > context->type_count)
        return NL_CHECK_INTERNAL_ERROR;
    if (count > NL_SEMANTIC_MAX_PARAMETERS)
        return NL_CHECK_RESOURCE_LIMIT;
    const NLSyntaxView *root = nl_syntax_node_view(nl_syntax_tree_root(syntax));
    Check check = {.source = nl_syntax_tree_source(syntax)};
    NLTypeId types[NL_SEMANTIC_MAX_PARAMETERS] = {0};
    if (root->kind != NL_SYNTAX_BLOCK) {
        fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, root->span, "P8-BODY-BLOCK",
             "function body must be the existing exact lexical block");
        goto failure;
    }
    if (!lexical_name(&check, name, strlen(name), root->span))
        goto failure;
    for (size_t i = 0; i < count; ++i) {
        if (parameters[i].name == NULL || parameters[i].name[0] == 0 ||
            parameters[i].type == 0 || parameters[i].type > context->type_count)
            return NL_CHECK_INTERNAL_ERROR;
        if (!lexical_name(&check, parameters[i].name,
                          strlen(parameters[i].name), root->span))
            goto failure;
        for (size_t j = 0; j < i; ++j)
            if (strcmp(parameters[i].name, parameters[j].name) == 0) {
                fail(&check, NL_CHECK_SEMANTIC_ERROR, root->span,
                     "P8-DUPLICATE-PARAMETER",
                     "function parameter names must be unique");
                goto failure;
            }
        types[i] = parameters[i].type;
    }
    if (!body_signature(context, types, count, result))
        goto signature_limit;
    for (size_t i = 0; i < context->function_count; ++i)
        if (strcmp(name, context->functions[i].name) == 0) {
            fail(&check, NL_CHECK_SEMANTIC_ERROR, root->span,
                 "P8-DUPLICATE-FUNCTION",
                 "function name is already registered");
            goto failure;
        }
    if (!host(&check, nl_sem_clone(context, &check.context), root->span))
        goto failure;
    NLFunctionBody *body = NULL;
    if (!host(&check, nl_body_create(syntax, parameters, count, &body),
              root->span))
        goto failure;
    const NLCheckStatus registered = nl_sem_register_source_function(
        check.context, name, types, count, result, body);
    nl_body_release(body);
    if (!host(&check, registered, root->span))
        goto failure;
    const size_t function_id = check.context->function_count;
    if (!check_definition(&check, function_id))
        goto failure;
    if (!host(&check, nl_sem_validate(check.context), root->span) ||
        !host(&check, nl_raw_validate(check.context), root->span))
        goto failure;
    nl_sem_commit(context, check.context);
    return NL_CHECK_OK;
signature_limit:
    fail(&check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, root->span,
         "P8-SIGNATURE-PRECISION",
         "body signature needs unsupported authority/ref-result/structural "
         "analysis");
failure:
    nl_semantic_destroy(check.context);
    if (diagnostic != NULL)
        *diagnostic = check.diagnostic;
    return check.status;
}

/* Narrow declaration collection, not a general call graph or module system. */
typedef struct {
    const NLSyntaxTree *tree;
    const NLSyntaxView *syntax;
    size_t input, function;
    char *name;
    char *c_name; /* of a function that C defines */
    /* Names owned by this collection until copied into a durable body. */
    NLFunctionParameter parameters[NL_SEMANTIC_MAX_PARAMETERS];
} FunctionDeclaration;

static const FunctionDeclaration *
declaration_of(const Check *check, const FunctionDeclaration *declarations,
               size_t total, const NLFunctionBody *body)
{
    for (size_t i = 0; i < total; ++i)
        if (check->context->functions[declarations[i].function - 1].body ==
            body)
            return &declarations[i];
    return NULL;
}

/* A definition that calls a faulty one is refused as well. Name the faulty
 * one, so that the names do not decide which line is reported. */
static const FunctionDeclaration *
faulty_definition(Check *check, const FunctionDeclaration *declarations,
                  size_t total, const FunctionDeclaration *refused)
{
    for (size_t i = 0; i < total; ++i) {
        const Check failure = *check;
        const FunctionDeclaration *inner = NULL;
        for (size_t step = 0; step < failure.diagnostic_path.count && !inner;
             ++step) {
            const FunctionDeclaration *const d =
                declaration_of(check, declarations, total,
                               failure.diagnostic_path.steps[step].body);
            if (d && d != refused && d->input == refused->input &&
                !check_definition(check, d->function))
                inner = d;
        }
        if (!inner) {
            inherit_check_diagnostic(check, &failure);
            break;
        }
        refused = inner;
    }
    return refused;
}

/* The refused line in the input, and then each call that led there. */
static void unit_diagnostic_path(Check *check,
                                 const FunctionDeclaration *declarations,
                                 size_t total,
                                 const FunctionDeclaration *refused,
                                 NLDiagnosticPath *out)
{
    const BodyDiagnosticPath *const path = &check->diagnostic_path;
    const NLSyntaxNode *const refused_body =
        refused->syntax->data.function.body;
    if (!refused_body) {
        /* extern(c): no line of the input has the body. */
        check->diagnostic.span = refused->syntax->span;
    } else {
        const size_t start = nl_syntax_node_view(refused_body)->span.start_byte;
        check->diagnostic.span.start_byte += start;
        check->diagnostic.span.end_byte += start;
    }
    if (!out)
        return;
    *out = (NLDiagnosticPath){0};
    for (size_t i = 0; i < path->count; ++i) {
        const FunctionDeclaration *const d =
            declaration_of(check, declarations, total, path->steps[i].body);
        NLSourceSpan span = path->steps[i].span;
        if (!d || d->input != refused->input ||
            !d->syntax->data.function.body || span.start_byte == span.end_byte)
            continue;
        const size_t body =
            nl_syntax_node_view(d->syntax->data.function.body)->span.start_byte;
        span.start_byte += body;
        span.end_byte += body;
        out->spans[out->count++] = span;
    }
    if (out->count)
        out->spans[out->count++] = check->diagnostic.span;
}

static int declaration_order(const void *a, const void *b)
{
    const FunctionDeclaration *left = a, *right = b;
    return strcmp(left->name, right->name);
}

/* The family is assembled inside the same transaction as the ordinary
 * function unit. Until the formal is substituted, its field has no TypeId. */
static bool register_nominal_family(Check *check, const NLSyntaxView *decl)
{
    NLSemanticContext *c = check->context;
    const NLSyntaxNode *formals = decl->data.avs_struct.formals;
    const NLSyntaxView *formal = nl_syntax_node_view(formals);
    for (const NLSyntaxNode *n = formals; n; n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *name = nl_syntax_node_view(n);
        if (!lexical_source_name(check, name->span))
            return false;
        for (const NLSyntaxNode *other = formals; other != n;
             other = nl_syntax_next_argument(other))
            if (local_octet_same_name(check->source, name->span,
                                      nl_syntax_node_view(other)->span)) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, name->span,
                     "NOMINAL-DUPLICATE-FORMAL", "duplicate family formal");
                return false;
            }
    }
    if (c->nominal_family || nl_syntax_next_argument(formals) != NULL)
        goto profile;
    if (decl->data.avs_struct.count > NL_SEMANTIC_MAX_FIELDS) {
        too_many(check, decl->span, many_fields);
        return false;
    }
    const NLSourceSpan name = decl->data.avs_struct.name;
    if (!lexical_source_name(check, name))
        return false;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].name && equal_name(check, name, c->types[i].name))
            goto collision;
    for (size_t i = 0; i < c->function_count; ++i)
        if (equal_name(check, name, c->functions[i].name))
            goto collision;
    for (size_t i = 0; i < c->binding_count; ++i)
        if (!c->bindings[i].hidden &&
            equal_name(check, name, c->bindings[i].name))
            goto collision;
    NLNominalFamily *family = calloc(1, sizeof(*family));
    if (!family)
        return host(check, NL_CHECK_OUT_OF_MEMORY, decl->span);
    family->owners = 1;
    c->nominal_family = family;
    family->name = source_name_copy(check, name);
    family->formal = source_name_copy(check, formal->span);
    if (!family->name || !family->formal)
        return false;
    size_t dependent = 0, fixed_u8 = 0;
    const NLTypeId u8 = nl_semantic_core_type(c, NL_TYPE_U8);
    for (const NLSyntaxNode *n = decl->data.avs_struct.fields; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *field = nl_syntax_node_view(n);
        const NLSourceSpan label = field->data.parameter.name;
        for (size_t i = 0; i < family->field_count; ++i)
            if (equal_name(check, label, family->fields[i].name)) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, label,
                     "NOMINAL-DUPLICATE-FIELD", "duplicate family field");
                return false;
            }
        const NLSyntaxView *type =
            nl_syntax_node_view(field->data.parameter.type);
        const bool refers_to_formal =
            type->kind == NL_SYNTAX_TYPE_NAME &&
            equal_name(check, type->span, family->formal);
        const NLTypeId field_type =
            refers_to_formal ? 0
                             : check_type(check, field->data.parameter.type);
        if (!refers_to_formal && !field_type)
            return false;
        char *owned_label = source_name_copy(check, label);
        if (!owned_label)
            return false;
        family->fields[family->field_count++] =
            (NLAggregateField){owned_label, field_type};
        dependent += refers_to_formal;
        fixed_u8 += field_type == u8;
    }
    if (family->field_count == 2 && dependent == 1 && fixed_u8 == 1)
        return true;
profile:
    fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, decl->span,
         "NOMINAL-FAMILY-PROFILE",
         "one Sized formal and the ordinary u8 and formal fields are selected");
    return false;
collision:
    fail(check, NL_CHECK_SEMANTIC_ERROR, name, "NOMINAL-DECL-REGISTRATION",
         "family name conflicts with an established declaration");
    return false;
}

static bool nominal_field_initializers(const NLSyntaxView *aggregate)
{
    for (const NLSyntaxNode *n = aggregate->data.aggregate.fields; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *field = nl_syntax_node_view(n);
        const NLSyntaxView *init =
            nl_syntax_node_view(field->data.binding.initializer);
        /* Retain the ordinary type error for a mismatched typed literal. */
        if (!init || (init->kind != NL_SYNTAX_EXPR_NAME &&
                      init->kind != NL_SYNTAX_U8_LITERAL &&
                      init->kind != NL_SYNTAX_USIZE_LITERAL))
            return false;
    }
    return true;
}

/* Keep the selected §21.4a producer prefix in the real main body.
 * The original construction ties the producer to the named byte field.
 * Subsequent ordinary value operations have their own checking rules. */
static const NLSyntaxView *nominal_byte_prefix(const NLNominalFamily *family,
                                               const NLFunctionBody *body)
{
    const NLSource *source = body->source;
    const NLSyntaxView *block =
        nl_syntax_node_view(nl_syntax_tree_root(body->syntax));
    const NLSyntaxView *raw = NULL;
    for (const NLSyntaxNode *n = block->data.block.items; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *bind = nl_syntax_node_view(n);
        if (bind->kind != NL_SYNTAX_BINDING)
            return NULL;
        const NLSyntaxView *init =
            nl_syntax_node_view(bind->data.binding.initializer);
        if (init->kind == NL_SYNTAX_U8_LITERAL) {
            raw = bind;
            continue;
        }
        if (!raw || !local_octet_named_call(source, init, "byte") ||
            init->data.call.argument_count != 1)
            return NULL;
        const NLSyntaxView *arg =
            nl_syntax_node_view(init->data.call.arguments);
        if (!arg || arg->kind != NL_SYNTAX_EXPR_NAME ||
            !local_octet_same_name(source, raw->data.binding.name,
                                   arg->data.name))
            return NULL;
        const NLSyntaxView *original =
            nl_syntax_node_view(nl_syntax_next_argument(n));
        if (!original || original->kind != NL_SYNTAX_BINDING)
            return NULL;
        const NLSyntaxView *product =
            nl_syntax_node_view(original->data.binding.initializer);
        if (product->kind != NL_SYNTAX_AGGREGATE ||
            !local_octet_name(source, product->data.aggregate.type_name,
                              family->name) ||
            product->data.aggregate.count != family->field_count ||
            !nominal_field_initializers(product))
            return NULL;
        const NLSyntaxNode *args = product->data.aggregate.type_arguments;
        const NLSyntaxView *type = nl_syntax_node_view(args);
        if (!type || type->kind != NL_SYNTAX_TYPE_NAME ||
            !local_octet_name(source, type->data.name, "byte") ||
            nl_syntax_next_argument(args))
            return NULL;
        for (const NLSyntaxNode *f = product->data.aggregate.fields; f;
             f = nl_syntax_next_argument(f)) {
            const NLSyntaxView *field = nl_syntax_node_view(f);
            const NLSyntaxView *member =
                nl_syntax_node_view(field->data.binding.initializer);
            if (member->kind != NL_SYNTAX_EXPR_NAME ||
                !local_octet_same_name(source, bind->data.binding.name,
                                       member->data.name))
                continue;
            for (size_t i = 0; i < family->field_count; ++i)
                if (!family->fields[i].type &&
                    local_octet_name(source, field->data.binding.name,
                                     family->fields[i].name))
                    return init;
        }
        return NULL;
    }
    return NULL;
}

static bool nominal_pattern_name(const Check *check,
                                 const NLSyntaxView *pattern, NLSourceSpan name)
{
    for (const NLSyntaxNode *field = pattern->data.aggregate.fields; field;
         field = nl_syntax_next_argument(field))
        if (local_octet_same_name(
                check->source, name,
                nl_syntax_node_view(field)->data.receiver.name))
            return true;
    return false;
}

/* Keep admission in the registered source unit. Concrete identity is
 * established before definition/replay so each uses the same instance IDs. */
static bool nominal_main_profile(Check *check, const NLSyntaxView *root)
{
    NLNominalFamily *family = check->context->nominal_family;
    const NLTypeId byte = nl_semantic_core_type(check->context, NL_TYPE_BYTE);
    const NLSyntaxView *pattern = NULL;
    const NLSyntaxView *tail = nl_syntax_node_view(root->data.block.tail);
    size_t originals = 0, copies = 0;
    bool needs_byte = false;
    NLSourceSpan span = root->span;
    if (tail && (tail->kind != NL_SYNTAX_EXPR_NAME ||
                 !equal_name(check, tail->data.name, "unit")))
        goto profile;
    for (const NLSyntaxNode *n = root->data.block.items; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *item = nl_syntax_node_view(n);
        span = item->span;
        if (item->kind == NL_SYNTAX_AGGREGATE_BINDING && !pattern &&
            originals) {
            const NLSyntaxView *rhs =
                nl_syntax_node_view(item->data.aggregate.initializer);
            if (!rhs || rhs->kind != NL_SYNTAX_EXPR_NAME)
                goto profile;
            if (!nominal_application(check, item, true))
                return false;
            pattern = item;
            continue;
        }
        if (item->kind != NL_SYNTAX_BINDING)
            goto profile;
        const NLSyntaxView *init =
            nl_syntax_node_view(item->data.binding.initializer);
        if (pattern) {
            if (init->kind != NL_SYNTAX_EXPR_NAME ||
                !nominal_pattern_name(check, pattern, init->data.name))
                goto profile;
            ++copies;
        } else if (init->kind == NL_SYNTAX_AGGREGATE) {
            if (++originals > 2 || !nominal_field_initializers(init))
                goto profile;
            const NLTypeId instance = nominal_application(check, init, true);
            if (!instance)
                return false;
            needs_byte |=
                check->context->types[instance - 1].nominal_argument == byte;
        } else if (init->kind != NL_SYNTAX_U8_LITERAL) {
            if (originals || family->producer ||
                !local_octet_named_call(check->source, init, "byte") ||
                init->data.call.argument_count != 1)
                goto profile;
            const NLSyntaxView *operand =
                nl_syntax_node_view(init->data.call.arguments);
            /* The ordinary conversion check resolves the preceding named u8. */
            if (operand->kind != NL_SYNTAX_EXPR_NAME)
                goto profile;
            family->producer = init;
        }
    }
    if (!root->data.block.items ||
        (pattern && copies && (needs_byte == (family->producer != NULL))))
        return true;
profile:
    fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, span, "NOMINAL-BODY-PROFILE",
         "requires one whole pattern and typed local Copy in selected nominal "
         "main");
    return false;
}

/* Bounded source plumbing into the existing transactional registry. */
static bool register_avs(Check *check, const NLSyntaxView *s)
{
    if (!type_source_name(check, s->data.avs_struct.name))
        return false;
    char *name = source_name_copy(check, s->data.avs_struct.name);
    char *labels[2] = {NULL, NULL};
    NLAggregateField fields[2] = {{0}};
    bool ok = false;
    if (name == NULL)
        return false;
    if (s->data.avs_struct.count != 2)
        goto profile;
    const NLSyntaxNode *n = s->data.avs_struct.fields;
    for (size_t i = 0; i < 2; ++i) {
        if (n == NULL)
            goto profile;
        const NLSyntaxView *f = nl_syntax_node_view(n);
        const NLTypeId type = check_type(check, f->data.parameter.type);
        if (type == 0)
            goto cleanup;
        if (type != nl_semantic_core_type(check->context, NL_TYPE_U8))
            goto profile;
        labels[i] = source_name_copy(check, f->data.parameter.name);
        if (labels[i] == NULL)
            goto cleanup;
        fields[i] = (NLAggregateField){labels[i], type};
        n = nl_syntax_next_argument(n);
    }
    if (n != NULL)
        goto profile;
    /* Reuse the existing ordinary top-level namespace collision policy. */
    for (size_t i = 0; i < check->context->function_count; ++i)
        if (strcmp(name, check->context->functions[i].name) == 0)
            goto collision;
    for (size_t i = 0; i < check->context->binding_count; ++i)
        if (!check->context->bindings[i].hidden &&
            strcmp(name, check->context->bindings[i].name) == 0)
            goto collision;
    NLTypeId type = 0;
    const NLCheckStatus status =
        nl_semantic_register_aggregate(check->context, name, fields, 2, &type);
    if (status == NL_CHECK_SEMANTIC_ERROR)
        goto collision;
    ok = host(check, status, s->span);
    goto cleanup;
collision:
    fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "AVS-DECL-REGISTRATION",
         "aggregate name or fields conflict with established identities");
    goto cleanup;
profile:
    fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span, "AVS-DECL-PROFILE",
         "AVS declaration requires exactly two core u8 fields");
cleanup:
    free(name);
    free(labels[0]);
    free(labels[1]);
    return ok;
}

static bool type_declaration_name(Check *check, const char *name)
{
    const NLSemanticContext *c = check->context;
    if (c->nominal_family && strcmp(name, c->nominal_family->name) == 0)
        return false;
    for (size_t i = 0; i < c->type_count; ++i)
        if (c->types[i].name && strcmp(name, c->types[i].name) == 0)
            return false;
    for (size_t i = 0; i < c->function_count; ++i)
        if (strcmp(name, c->functions[i].name) == 0)
            return false;
    for (size_t i = 0; i < c->binding_count; ++i)
        if (!c->bindings[i].hidden && strcmp(name, c->bindings[i].name) == 0)
            return false;
    return true;
}

/* The name in C of a declaration, which is `name` without one of its own. */
static char *foreign_name(Check *check, NLSourceSpan name, NLSourceSpan c_name)
{
    const NLSourceSpan span = c_name.end_byte ? c_name : name;
    char *const text = source_name_copy(check, span);
    if (text && (NL_C_NAME_IN(nl_c_keywords, text) ||
                 !strncmp(text, "nl_", 3) || !strcmp(text, "main"))) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, span, "EXTERN-NAME",
             "Pank cannot use a declaration of C with this name");
        free(text);
        return NULL;
    }
    return text;
}

/* A type of C: refs to it have the form of refs to an ordinary product. */
static NLTypeId complete_foreign_type(Check *check, UnitTypeDeclaration *d)
{
    char *const c_name = foreign_name(check, d->syntax->data.avs_struct.name,
                                      d->syntax->data.avs_struct.c_name);
    if (!c_name)
        return 0;
    const char *const tag = d->syntax->data.avs_struct.c_tag;
    const size_t size =
        sizeof(NL_FOREIGN_MEMBER) + strlen(tag) + strlen(c_name);
    char *const member = malloc(size);
    if (member)
        (void)snprintf(member, size, NL_FOREIGN_MEMBER "%s%s", tag, c_name);
    free(c_name);
    const NLAggregateField hidden = {
        member, nl_semantic_core_type(check->context, NL_TYPE_U8)};
    const bool registered =
        host(check,
             member ? nl_sem_register_copy_product(check->context, d->name,
                                                   &hidden, 1, &d->type)
                    : NL_CHECK_OUT_OF_MEMORY,
             d->syntax->span);
    free(member);
    if (!registered)
        return 0;
    check->context->types[d->type - 1].foreign = true;
    return d->type;
}

static NLTypeId complete_copy_product(Check *check, UnitTypeDeclaration *d)
{
    const NLSyntaxView *s = d->syntax;
    if (s->data.avs_struct.foreign)
        return complete_foreign_type(check, d);
    const size_t members = s->data.avs_struct.count;
    NLAggregateField fields[NL_SEMANTIC_MAX_FIELDS] = {0};
    if (!members || members > NL_SEMANTIC_MAX_FIELDS) {
        too_many(check, s->span, many_fields);
        return 0;
    }
    bool owning = false;
    const NLSyntaxNode *n = s->data.avs_struct.fields;
    for (size_t i = 0; i < members; ++i, n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *member = nl_syntax_node_view(n);
        const NLSyntaxNode *syntax = member->data.parameter.type;
        const NLSourceSpan label = member->data.parameter.name;
        for (size_t j = 0; j < i; ++j)
            if (equal_name(check, label, fields[j].name)) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, label,
                     "PRODUCT-DUPLICATE-FIELD", "duplicate product field");
                goto done;
            }
        fields[i].name = source_name_copy(check, label);
        if (!fields[i].name)
            goto done;
        fields[i].type = check_type(check, syntax);
        if (!fields[i].type)
            goto done;
        owning |= nl_product_owner_member(check->context, fields[i].type);
    }
    n = s->data.avs_struct.fields;
    for (size_t i = 0; i < members; ++i, n = nl_syntax_next_argument(n)) {
        if (nl_product_member_type(check->context, fields[i].type, owning))
            continue;
        const NLSemanticTypeView type =
            check->context->types[fields[i].type - 1].view;
        const char *reason =
            "member needs a completed ordinary storable Copy type";
        if (type.kind == NL_TYPE_ARRAY)
            reason = "fixed Array as a struct field is Deferred under "
                     "section 25.2b";
        else if (type.kind == NL_TYPE_PTR)
            reason = "a ptr member needs an Allocation, Storage or "
                     "LifetimeDomain member beside it under section 16.4";
        else if (type.kind == NL_TYPE_SUM)
            reason = "sum members of ordinary Copy products are Deferred "
                     "under section 16.4";
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
             nl_syntax_node_view(nl_syntax_node_view(n)->data.parameter.type)
                 ->span,
             "PRODUCT-MEMBER-TYPE", reason);
        goto done;
    }
    const NLCheckStatus status = nl_sem_register_copy_product(
        check->context, d->name, fields, members, &d->type);
    if (status == NL_CHECK_SEMANTIC_ERROR)
        fail(check, status, s->span, "PRODUCT-TARGET-LAYOUT",
             "no coherent layout for the declared product on this target");
    else
        (void)host(check, status, s->span);
done:
    for (size_t i = 0; i < members; ++i)
        free((void *)fields[i].name);
    return d->type;
}

static NLTypeId complete_copy_sum(Check *check, const UnitTypeDeclaration *d)
{
    const NLSyntaxView *s = d->syntax;
    const char *const code = "SUM-PAYLOAD-PROFILE";
    const size_t count = s->data.sum_declaration.count;
    if (!count || count > NL_SEMANTIC_MAX_VARIANTS) {
        too_many(check, s->span,
                 "a sum has more than " LIMIT_TEXT(
                     NL_SEMANTIC_MAX_VARIANTS) " variants");
        return 0;
    }
    NLSumVariant variants[NL_SEMANTIC_MAX_VARIANTS] = {0};
    const NLSyntaxNode *n = s->data.sum_declaration.variants;
    NLTypeId result = 0;
    for (size_t i = 0; i < count; ++i, n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *variant = nl_syntax_node_view(n);
        const NLSourceSpan label = variant->data.parameter.name;
        for (size_t j = 0; j < i; ++j)
            if (equal_name(check, label, variants[j].name)) {
                fail(check, NL_CHECK_SEMANTIC_ERROR, label,
                     "SUM-DUPLICATE-VARIANT", "duplicate sum variant");
                goto done;
            }
        variants[i].name = source_name_copy(check, label);
        if (!variants[i].name)
            goto done;
        if (variant->data.parameter.type) {
            variants[i].payload = ordinary_sum_payload_type(
                check, variant->data.parameter.type, code);
            if (!variants[i].payload)
                goto done;
        }
    }
    const NLCheckStatus status =
        nl_complete_source_sum(check->context, d->type, variants, count);
    if (status == NL_CHECK_SEMANTIC_UNSUPPORTED)
        fail(check, status, s->span, code,
             "sum payload needs a completed ordinary Copy carrier or one "
             "owner of heap arrays, and coherent target layout");
    else if (host(check, status, s->span))
        result = d->type;
done:
    for (size_t i = 0; i < count; ++i)
        free((void *)variants[i].name);
    return result;
}

static NLTypeId complete_unit_type(Check *check, UnitTypeDeclaration *d)
{
    if (d->type && !check->context->types[d->type - 1].incomplete)
        return d->type;
    const NLSource *caller_source = check->source;
    check->source = d->source;
    const NLSyntaxView *s = d->syntax;
    const bool sum = s->kind == NL_SYNTAX_SUM_DECLARATION;
    NLTypeId result = 0;
    if (d->resolving)
        fail(check, NL_CHECK_SEMANTIC_ERROR, s->span,
             sum ? "SUM-CONTAINMENT-CYCLE" : "PRODUCT-CONTAINMENT-CYCLE",
             "cyclic by-value type containment");
    else if (enter(check, s->span)) {
        d->resolving = true;
        result =
            sum ? complete_copy_sum(check, d) : complete_copy_product(check, d);
        d->resolving = false;
        --check->depth;
    }
    if (!result && !check->type_failure_source)
        check->type_failure_source = d->source;
    check->source = caller_source;
    return result;
}

/* Only the unpublished source unit establishes instances. Both independent
 * definitions and invocation replay resolve the same completed IDs. */
static bool complete_nominal_applications(Check *check,
                                          const NLSyntaxTree *tree)
{
    for (const NLSyntaxNode *n = tree->nodes; n; n = n->owned_next) {
        const NLSyntaxView *v = nl_syntax_node_view(n);
        if (v->kind == NL_SYNTAX_FIXED_ARRAY_TYPE && !check_type(check, n))
            return false;
        if (v->kind == NL_SYNTAX_EXPR_CALL && v->data.call.type) {
            /* Two branches that make the same trial have to agree on it. */
            NLTypeId option;
            const NLTypeId type =
                heap_array_type(check, v->data.call.type, v->span);
            if (!type || !host(check,
                               nl_ordinary_option_registry(check->context, type,
                                                           &option),
                               v->span))
                return false;
        }
        if ((v->kind == NL_SYNTAX_TYPE_APPLICATION ||
             v->kind == NL_SYNTAX_AGGREGATE ||
             v->kind == NL_SYNTAX_AGGREGATE_BINDING) &&
            v->data.aggregate.type_arguments &&
            !(v->kind == NL_SYNTAX_TYPE_APPLICATION
                  ? check_type_application(check, v, true, true)
                  : nominal_application(check, v, true)))
            return false;
    }
    return true;
}

static bool register_recursive(Check *check, const NLSyntaxView *s,
                               NLTypeId *registered)
{
    if (!type_source_name(check, s->data.avs_struct.name))
        return false;
    char *name = source_name_copy(check, s->data.avs_struct.name);
    char *labels[4] = {0};
    const size_t count = s->data.avs_struct.count;
    bool ok = false;
    if (name == NULL)
        return false;
    for (size_t i = 0; i < check->context->function_count; ++i)
        if (strcmp(name, check->context->functions[i].name) == 0)
            goto collision;
    for (size_t i = 0; i < check->context->binding_count; ++i)
        if (!check->context->bindings[i].hidden &&
            strcmp(name, check->context->bindings[i].name) == 0)
            goto collision;
    if (count != 2 && count != 4) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span, "REC-DECL-PROFILE",
             "H requires one link or exact three links");
        goto cleanup;
    }
    NLTypeId header = 0;
    const NLCheckStatus created =
        nl_recursive_header(check->context, name, &header);
    if (created == NL_CHECK_SEMANTIC_ERROR)
        goto collision;
    if (!host(check, created, s->span))
        goto cleanup;
    NLAggregateField fields[4] = {{0}};
    const NLSyntaxNode *n = s->data.avs_struct.fields;
    for (size_t i = 0; i < count; ++i) {
        const NLSyntaxView *f = nl_syntax_node_view(n);
        fields[i].type = check_type(check, f->data.parameter.type);
        if (fields[i].type == 0)
            goto cleanup;
        labels[i] = source_name_copy(check, f->data.parameter.name);
        if (labels[i] == NULL)
            goto cleanup;
        fields[i].name = labels[i];
        n = nl_syntax_next_argument(n);
    }
    const NLTypeId ptr =
        check->context->types[fields[0].type - 1].option_target;
    if (ptr == 0 || check->context->types[ptr - 1].view.target != header) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span, "REC-SELF-TARGET",
             "link target must be the same nominal identity");
        goto cleanup;
    }
    ok = host(check,
              nl_recursive_complete(check->context, header, fields, count),
              s->span);
    if (ok && registered)
        *registered = header;
    goto cleanup;
collision:
    fail(check, NL_CHECK_SEMANTIC_ERROR, s->span, "REC-DECL-DUPLICATE",
         "recursive declaration conflicts with an established name");
cleanup:
    free(name);
    for (size_t i = 0; i < 4; ++i)
        free(labels[i]);
    return ok;
}

/* The C form of a function that C defines (section 31.2). */
static bool foreign_declaration(Check *check, const NLSyntaxView *function,
                                const NLFunctionParameter *parameters,
                                NLTypeId result)
{
    const NLSemanticContext *const c = check->context;
    if (!nl_export_result(c, result)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
             nl_syntax_node_view(function->data.function.result)->span,
             "EXTERN-RESULT", "C returns a number, bool, byte or unit");
        return false;
    }
    size_t i = 0;
    for (const NLSyntaxNode *n = function->data.function.parameters; n;
         n = nl_syntax_next_argument(n), ++i) {
        const bool option =
            c->types[parameters[i].type - 1].view.kind == NL_TYPE_SUM;
        const bool pointer = option || !nl_export_scalar(c, parameters[i].type);
        NLExportParameter form;
        const char *refusal = nl_export_parameter(
            c, parameters[i].type, pointer && !option, false, &form);
        if (!refusal && form.form == NL_EXPORT_OPTIONAL_VALUE)
            refusal = "an Option passes only a span to C";
        if (refusal) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
                 nl_syntax_node_view(n)->span, "EXTERN-PARAMETER", refusal);
            return false;
        }
    }
    return true;
}

/* The names and the C form of a function that C can call (section 31.1). */
static bool exported_declaration(Check *check, const NLSyntaxView *function,
                                 const char *name,
                                 const NLFunctionParameter *parameters,
                                 NLTypeId result)
{
    if (!nl_export_function_name(name)) {
        fail(check, NL_CHECK_SEMANTIC_ERROR, function->data.function.name,
             "EXPORT-NAME",
             "C or its library gives this name a meaning of its own");
        return false;
    }
    if (!nl_export_result(check->context, result)) {
        fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED,
             nl_syntax_node_view(function->data.function.result)->span,
             "EXPORT-RESULT", "C receives a number, bool, byte or unit");
        return false;
    }
    size_t i = 0;
    for (const NLSyntaxNode *n = function->data.function.parameters; n;
         n = nl_syntax_next_argument(n), ++i) {
        const NLSyntaxView *p = nl_syntax_node_view(n);
        NLExportParameter form;
        const char *const refusal = nl_export_parameter(
            check->context, parameters[i].type, p->data.parameter.nonnull,
            p->data.parameter.cstr, &form);
        if (refusal) {
            fail(check, NL_CHECK_SEMANTIC_UNSUPPORTED, p->span,
                 "EXPORT-PARAMETER", refusal);
            return false;
        }
        bool free = nl_export_parameter_name(parameters[i].name);
        for (size_t j = 0;
             nl_export_counted(&form) && j < function->data.function.count; ++j)
            free &=
                !nl_export_length_name(parameters[i].name, parameters[j].name);
        if (!free) {
            fail(check, NL_CHECK_SEMANTIC_ERROR, p->data.parameter.name,
                 "EXPORT-PARAMETER-NAME",
                 "the C declaration cannot use this name");
            return false;
        }
    }
    return true;
}

static NLCheckStatus
register_function_unit(NLSemanticContext *context,
                       const NLSyntaxTree *const *inputs, size_t count,
                       NLFunctionUnitDiagnostic *diagnostic, bool closure_probe,
                       NLDiagnosticPath *path)
{
    if (context == NULL || inputs == NULL || count == 0)
        return NL_CHECK_INTERNAL_ERROR;
    for (size_t i = 0; i < count; ++i) {
        if (inputs[i] == NULL ||
            nl_syntax_node_view(nl_syntax_tree_root(inputs[i]))->kind !=
                NL_SYNTAX_FUNCTION_UNIT)
            return NL_CHECK_INTERNAL_ERROR;
    }
    Check check = {.source = nl_syntax_tree_source(inputs[0]),
                   .closure_probe = closure_probe};
    FunctionDeclaration *declarations = NULL;
    UnitTypeDeclaration *types = NULL;
    const NLSyntaxView *recursive = NULL, *avs = NULL, *five_writer = NULL;
    const NLSyntaxView *family = NULL;
    size_t recursive_input = 0, avs_input = 0, family_input = 0;
    size_t total = 0, type_count = 0, product_count = 0, input = 0;
    bool has_sum = false;
    if (context->nominal_family) {
        fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, (NLSourceSpan){0},
             "NOMINAL-UNIT-PROFILE",
             "nominal family belongs to one source unit");
        goto failure;
    }
    if (!host(&check, nl_sem_clone(context, &check.context), (NLSourceSpan){0}))
        goto failure;
    for (input = 0; input < count; ++input) {
        check.source = nl_syntax_tree_source(inputs[input]);
        for (const NLSyntaxNode *n = inputs[input]->nodes; n;
             n = n->owned_next) {
            const NLSyntaxView *v = nl_syntax_node_view(n);
            const NLIntegerType *integer = NULL;
            switch (v->kind) {
            case NL_SYNTAX_U16_LITERAL:
                integer = nl_integer_kind(NL_TYPE_U16);
                break;
            case NL_SYNTAX_INTEGER_LITERAL:
                integer = nl_integer_type_name(check.source,
                                               v->data.integer_literal.type);
                break;
            case NL_SYNTAX_TYPE_NAME:
                integer = nl_integer_type_name(check.source, v->data.name);
                break;
            case NL_SYNTAX_SUM_DECLARATION:
                integer = nl_integer_type_name(check.source,
                                               v->data.sum_declaration.name);
                break;
            case NL_SYNTAX_AVS_STRUCT:
            case NL_SYNTAX_RECURSIVE_STRUCT:
            case NL_SYNTAX_NOMINAL_FAMILY:
                integer =
                    nl_integer_type_name(check.source, v->data.avs_struct.name);
                break;
            default:
                break;
            }
            if (integer && !integer_type(&check, integer, v->span))
                goto failure;
        }
        const NLSyntaxView *root =
            nl_syntax_node_view(nl_syntax_tree_root(inputs[input]));
        for (const NLSyntaxNode *n = root->data.function_unit.declarations;
             n != NULL; n = nl_syntax_next_argument(n)) {
            const NLSyntaxView *s = nl_syntax_node_view(n);
            if (s->kind == NL_SYNTAX_RECURSIVE_STRUCT) {
                if (recursive != NULL) {
                    fail(&check, NL_CHECK_SEMANTIC_ERROR, s->span,
                         "REC-DECL-DUPLICATE",
                         "at most one bounded recursive declaration per "
                         "semantic unit");
                    goto failure;
                }
                recursive = s;
                recursive_input = input;
                continue;
            }
            if (s->kind == NL_SYNTAX_NOMINAL_FAMILY) {
                if (family || count != 1) {
                    fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, s->span,
                         "NOMINAL-UNIT-PROFILE",
                         "one nominal family belongs to one physical input");
                    goto failure;
                }
                family = s;
                family_input = input;
                continue;
            }
            if (s->kind == NL_SYNTAX_AVS_STRUCT ||
                s->kind == NL_SYNTAX_SUM_DECLARATION) {
                UnitTypeDeclaration *storage =
                    realloc(types, (type_count + 1) * sizeof(*storage));
                if (!storage) {
                    (void)host(&check, NL_CHECK_OUT_OF_MEMORY, s->span);
                    goto failure;
                }
                types = storage;
                types[type_count++] =
                    (UnitTypeDeclaration){.syntax = s, .source = check.source};
                if (s->kind == NL_SYNTAX_AVS_STRUCT) {
                    ++product_count;
                    avs = s;
                    avs_input = input;
                } else {
                    has_sum = true;
                }
                continue;
            }
            if (total == NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS) {
                too_many(&check, s->span,
                         "a unit has more than " LIMIT_TEXT(
                             NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS) " functio"
                                                                    "ns");
                goto failure;
            }
            if (!lexical_source_name(&check, s->data.function.name))
                goto failure;
            FunctionDeclaration *storage =
                realloc(declarations, (total + 1) * sizeof(*storage));
            if (storage == NULL) {
                (void)host(&check, NL_CHECK_OUT_OF_MEMORY, s->span);
                goto failure;
            }
            declarations = storage;
            declarations[total] = (FunctionDeclaration){
                .tree = inputs[input], .syntax = s, .input = input};
            FunctionDeclaration *d = &declarations[total++];
            d->name = source_name_copy(&check, s->data.function.name);
            if (d->name == NULL)
                goto failure;
        }
    }
    /* Completion and all signatures/definitions share the unpublished clone. */
    const bool mixed = avs && recursive;
    if (family) {
        input = family_input;
        check.source = nl_syntax_tree_source(inputs[input]);
        if (recursive || closure_probe) {
            fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, family->span,
                 "NOMINAL-UNIT-PROFILE",
                 "ordinary families do not extend a separate source profile");
            goto failure;
        }
        for (size_t i = 0; i < total; ++i)
            if (strcmp(declarations[i].name, "main") == 0 &&
                family->span.end_byte >
                    declarations[i].syntax->span.start_byte) {
                fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, family->span,
                     "NOMINAL-UNIT-PROFILE",
                     "the family declaration precedes main in its input");
                goto failure;
            }
        if (!register_nominal_family(&check, family))
            goto failure;
    }
    if (avs) {
        input = avs_input;
        check.source = nl_syntax_tree_source(inputs[input]);
        if (count != 1 || (mixed && (product_count != 1 ||
                                     recursive->data.avs_struct.count != 2))) {
            fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, avs->span,
                 "AVS-UNIT-PROFILE",
                 "requires one input or the exact completed H plus T profile");
            goto failure;
        }
    }
    if (has_sum && (recursive || closure_probe)) {
        input = 0;
        fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, (NLSourceSpan){0},
             "SUM-UNIT-PROFILE",
             "ordinary sum declarations do not extend separate profiles");
        goto failure;
    }
    if (!mixed) {
        /* Fix the compilation unit's names before resolving any member.
         * Sums reserve stable IDs now. Products retain dependency-ordered
         * registration, including the existing C layout order. */
        for (size_t i = 0; i < type_count; ++i) {
            UnitTypeDeclaration *d = &types[i];
            check.source = d->source;
            const bool sum = d->syntax->kind == NL_SYNTAX_SUM_DECLARATION;
            const NLSourceSpan name = sum ? d->syntax->data.sum_declaration.name
                                          : d->syntax->data.avs_struct.name;
            check.type_failure_source = d->source;
            if (!type_source_name(&check, name))
                goto failure;
            d->name = source_name_copy(&check, name);
            if (!d->name)
                goto failure;
            bool fresh = type_declaration_name(&check, d->name);
            if (sum && (equal_name(&check, name, "Option") ||
                        equal_name(&check, name, "Result") ||
                        equal_name(&check, name, "Array") ||
                        equal_name(&check, name, "ref") ||
                        equal_name(&check, name, "ptr")))
                fresh = false;
            for (size_t j = 0; j < i; ++j)
                fresh &= strcmp(d->name, types[j].name) != 0;
            for (size_t j = 0; j < total; ++j)
                fresh &= strcmp(d->name, declarations[j].name) != 0;
            if (!fresh) {
                fail(&check, NL_CHECK_SEMANTIC_ERROR, name,
                     sum ? "SUM-DECL-REGISTRATION" : "AVS-DECL-REGISTRATION",
                     "type declaration conflicts with established name");
                goto failure;
            }
            if (sum) {
                if (!host(&check,
                          nl_sem_nominal(check.context, d->name, false, false,
                                         &d->type),
                          name))
                    goto failure;
                NLTypeEntry *entry = &check.context->types[d->type - 1];
                entry->incomplete = true;
                entry->view.kind = NL_TYPE_SUM;
            }
        }
        check.type_failure_source = NULL;
    }
    if (family)
        for (size_t i = 0; i < total; ++i)
            if (strcmp(declarations[i].name,
                       check.context->nominal_family->name) == 0) {
                fail(&check, NL_CHECK_SEMANTIC_ERROR,
                     declarations[i].syntax->data.function.name,
                     "P11-DUPLICATE-FUNCTION",
                     "ordinary declaration name already established");
                goto failure;
            }
    if (!recursive) {
        check.unit_types = types;
        check.unit_type_count = type_count;
        for (input = 0; input < count; ++input) {
            check.source = nl_syntax_tree_source(inputs[input]);
            if ((count == 1 || has_sum) &&
                !complete_nominal_applications(&check, inputs[input]))
                goto failure;
        }
        for (size_t i = 0; i < type_count; ++i)
            if (!complete_unit_type(&check, &types[i]))
                goto failure;
        check.unit_types = NULL;
        check.unit_type_count = 0;
        input = 0;
    }
    if (mixed && !register_avs(&check, avs))
        goto failure;
    if (recursive != NULL) {
        check.source = nl_syntax_tree_source(inputs[recursive_input]);
        input = recursive_input;
        NLTypeId registered_h = 0;
        if (!register_recursive(&check, recursive, &registered_h))
            goto failure;
        if (count == 1 && !avs && !closure_probe &&
            recursive->data.avs_struct.count == 2)
            check.relay_header = registered_h;
        /* Stabilize the existing target representation before any mixed
         * Copy body can snapshot the completed H. No values, backing or
         * domains are created, and the ordinary equality validator is kept. */
        if (mixed &&
            !host(&check,
                  nl_allocated_prepare_layout(check.context, registered_h),
                  recursive->span))
            goto failure;
        if (recursive->data.avs_struct.count == 4) {
            const NLSyntaxView *unit =
                nl_syntax_node_view(nl_syntax_tree_root(inputs[0]));
            if (count == 1 && total == 2 && avs == NULL &&
                nl_syntax_node_view(unit->data.function_unit.declarations) ==
                    recursive &&
                strcmp(declarations[0].name, "main") != 0)
                five_writer = declarations[0].syntax;
            if (count != 1 || (total != 1 && five_writer == NULL) ||
                strcmp(declarations[total - 1].name, "main") != 0 ||
                declarations[total - 1].syntax->data.function.count != 0 ||
                check_type(&check, declarations[total - 1]
                                       .syntax->data.function.result) != 1) {
                fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, recursive->span,
                     "FIVE-ROOT-SOURCE-PROFILE",
                     "three-link H selects parameterless main and at most "
                     "the shared tail writer");
                goto failure;
            }
        }
    }
    if (!host(&check, nl_recursive_validate(check.context), (NLSourceSpan){0}))
        goto failure;
    if (total != 0)
        qsort(declarations, total, sizeof(*declarations), declaration_order);
    /* Exact signature installation is private until ALL definitions succeed. */
    size_t owner_receivers = 0;
    size_t relays = 0;
    for (size_t i = 0; i < total; ++i) {
        FunctionDeclaration *d = &declarations[i];
        input = d->input;
        check.source = nl_syntax_tree_source(d->tree);
        const NLSyntaxView *s = d->syntax;
        if (i != 0 && strcmp(d->name, declarations[i - 1].name) == 0)
            goto duplicate;
        for (size_t j = 0; j < check.context->function_count; ++j)
            if (strcmp(d->name, check.context->functions[j].name) == 0)
                goto duplicate;
        for (size_t j = 0; j < check.context->binding_count; ++j)
            if (!check.context->bindings[j].hidden &&
                strcmp(d->name, check.context->bindings[j].name) == 0)
                goto duplicate;
        /* Source families and concrete nominal declarations share the
         * ordinary top-level namespace with registered functions. */
        if (check.context->nominal_family &&
            strcmp(d->name, check.context->nominal_family->name) == 0)
            goto duplicate;
        for (size_t j = 2; j < check.context->type_count; ++j) {
            const NLTypeEntry *t = &check.context->types[j];
            if ((t->view.kind == NL_TYPE_NOMINAL ||
                 t->view.kind == NL_TYPE_SUM) &&
                t->name != NULL && strcmp(d->name, t->name) == 0)
                goto duplicate;
        }
        if (s->data.function.count > NL_SEMANTIC_MAX_PARAMETERS) {
            too_many(&check, s->span,
                     "a function has more than " LIMIT_TEXT(
                         NL_SEMANTIC_MAX_PARAMETERS) " parameters; put some "
                                                     "of them into a struct");
            goto failure;
        }
        NLTypeId types[NL_SEMANTIC_MAX_PARAMETERS] = {0};
        size_t parameter = 0;
        for (const NLSyntaxNode *n = s->data.function.parameters; n != NULL;
             n = nl_syntax_next_argument(n), ++parameter) {
            const NLSyntaxView *p = nl_syntax_node_view(n);
            if (!lexical_source_name(&check, p->data.parameter.name))
                goto failure;
            char *name = source_name_copy(&check, p->data.parameter.name);
            if (name == NULL)
                goto failure;
            d->parameters[parameter].name = name;
            for (size_t j = 0; j < parameter; ++j) {
                if (strcmp(name, d->parameters[j].name) == 0) {
                    fail(&check, NL_CHECK_SEMANTIC_ERROR,
                         p->data.parameter.name, "P11-DUPLICATE-PARAMETER",
                         "duplicate fn parameter name");
                    goto failure;
                }
            }
            check.span_position = check.foreign_position = true;
            const NLTypeId type = check_type(&check, p->data.parameter.type);
            if (type == 0)
                goto failure;
            types[parameter] = type;
            d->parameters[parameter].type = type;
        }
        const NLTypeId result = check_type(&check, s->data.function.result);
        if (result == 0)
            goto failure;
        if (s->data.function.exported &&
            !exported_declaration(&check, s, d->name, d->parameters, result))
            goto failure;
        if (s->data.function.foreign) {
            if (!foreign_declaration(&check, s, d->parameters, result) ||
                !(d->c_name = foreign_name(&check, s->data.function.name,
                                           s->data.function.c_name)))
                goto failure;
            /* The library would define the function that it takes from C. */
            for (size_t j = 0; j < total; ++j)
                if (declarations[j].syntax->data.function.exported &&
                    strcmp(d->c_name, declarations[j].name) == 0) {
                    fail(&check, NL_CHECK_SEMANTIC_ERROR, s->span,
                         "EXTERN-NAME",
                         "an export(c) function of this unit has this name "
                         "in C");
                    goto failure;
                }
        }
        const bool owner =
            nl_owner_signature(check.context, types, parameter, result);
        const bool relay = nl_transport_relay_signature(check.context, types,
                                                        parameter, result);
        const bool affine_relay =
            affine_sum_relay_signature(check.context, types, parameter, result);
        const bool owner_selector =
            nl_owner_choice_signature(check.context, types, parameter, result);
        if (owner_selector) {
            if (!recursive || count != 1 || !strcmp(d->name, "main"))
                goto signature_limit;
        } else if (relay) {
            if (!check.relay_header || relays || !strcmp(d->name, "main"))
                goto signature_limit;
            ++relays;
        } else if (s == five_writer) {
            if (!nl_five_tail_writer_signature(check.context, types, parameter,
                                               result))
                goto signature_limit;
        } else if (owner) {
            if (recursive == NULL || count != 1 || owner_receivers != 0 ||
                strcmp(d->name, "main") == 0) {
                fail(&check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, s->span,
                     "P193-SIGNATURE-PROFILE",
                     "requires one same-unit H receiver");
                goto failure;
            }
            ++owner_receivers;
        } else if ((!affine_relay &&
                    !body_signature(check.context, types, parameter, result)) ||
                   (mixed &&
                    nl_ordinary_copy_product_type(check.context, result))) {
            goto signature_limit;
        }
        NLCheckStatus registered;
        if (relay || affine_relay || owner_selector ||
            nl_fixed_array_type(check.context, result) ||
            nl_ordinary_copy_product_type(check.context, result) ||
            nl_owner_product_type(check.context, result)) {
            NLFunctionBody *body = NULL;
            const NLSourceSpan span =
                nl_syntax_node_view(s->data.function.body)->span;
            if (!host(&check,
                      nl_body_create_span(check.source, span, d->parameters,
                                          parameter, &body),
                      span))
                goto failure;
            if (count != 1 || total != 1 || !d->tree->array4_promoted)
                nl_syntax_use_fixed_arrays(body->syntax);
            registered = nl_sem_register_source_function(
                check.context, d->name, types, parameter, result, body);
            nl_body_release(body);
        } else {
            registered = nl_semantic_register_function(
                check.context, d->name, types, parameter, result, false, false);
        }
        if (!host(&check, registered, s->span))
            goto failure;
        d->function = check.context->function_count;
        /* The object layout does not depend on where the first grant is. */
        for (size_t p = 0; p < parameter; ++p)
            if (ordinary_root_pointer(check.context, types[p]) &&
                !nl_link_pointer_type(check.context, types[p])) {
                const NLCheckStatus layout = nl_allocated_prepare_layout(
                    check.context,
                    check.context->types[types[p] - 1].view.target);
                if (layout != NL_CHECK_SEMANTIC_UNSUPPORTED &&
                    !host(&check, layout, s->span))
                    goto failure;
            }
        check.context->functions[d->function - 1].owner_receiver = owner;
        continue;
    duplicate:
        fail(&check, NL_CHECK_SEMANTIC_ERROR, s->data.function.name,
             "P11-DUPLICATE-FUNCTION",
             "ordinary declaration name already established");
        goto failure;
    signature_limit:
        fail(&check, NL_CHECK_ANALYSIS_PRECISION_LIMIT, s->span,
             "P8-SIGNATURE-PRECISION",
             "signature needs unsupported body analysis");
        goto failure;
    }
    if (mixed) {
        bool main_found = false;
        for (size_t i = 0; i < total; ++i) {
            const FunctionDeclaration *d = &declarations[i];
            if (strcmp(d->name, "main") == 0 &&
                d->syntax->data.function.count == 0 &&
                check.context->functions[d->function - 1].result ==
                    nl_semantic_unit_type(check.context))
                main_found = true;
        }
        if (!main_found) {
            fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, avs->span,
                 "MIXED-UNIT-MAIN-PROFILE",
                 "mixed H plus T requires an ordinary main()->unit");
            goto failure;
        }
    }
    if (relays) {
        fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, (NLSourceSpan){0},
             "TRANSPORT-UNIT-PROFILE",
             "a function cannot pass on the OneBacking of a recursive struct");
        goto failure;
    }
    /* Never interpret a source definition as a coarse signature-only call. */
    for (size_t i = 0; i < total; ++i) {
        const FunctionDeclaration *d = &declarations[i];
        input = d->input;
        check.source = nl_syntax_tree_source(d->tree);
        const NLSourceSpan span =
            nl_syntax_node_view(d->syntax->data.function.foreign
                                    ? d->syntax->data.function.result
                                    : d->syntax->data.function.body)
                ->span;
        NLFunctionEntry *f = &check.context->functions[d->function - 1];
        const bool legacy_unit =
            count == 1 && total == 1 && d->tree->array4_promoted;
        const bool foreign = d->syntax->data.function.foreign;
        if (!foreign && (!d->tree->array4_promoted || legacy_unit) &&
            nl_array4_update_body(
                check.source,
                nl_syntax_node_view(d->syntax->data.function.body),
                NL_ARRAY4_UPDATE_DEFER_COVERAGE, NULL) &&
            (count != 1 || total != 1 ||
             !nl_array4_update_unit(
                 check.source,
                 nl_syntax_node_view(nl_syntax_tree_root(d->tree))))) {
            fail(&check, NL_CHECK_SEMANTIC_UNSUPPORTED, span,
                 "ARRAY4-UPDATE-UNIT",
                 "Array4 destination update requires one nominal and one unit "
                 "definition");
            goto failure;
        }
        const NLCheckStatus created =
            f->body   ? NL_CHECK_OK
            : foreign ? nl_body_create_foreign(d->c_name, d->parameters,
                                               f->count, &f->body)
                      : nl_body_create_span(check.source, span, d->parameters,
                                            f->count, &f->body);
        if (!host(&check, created, span))
            goto failure;
        /* The retained fragment does not see the unit's other declarations.
         * Keep the unit's choice even if the fragment fits a legacy shape. */
        if (!legacy_unit)
            nl_syntax_use_fixed_arrays(f->body->syntax);
        if (family && !avs && total == 1 && !f->count &&
            f->result == nl_semantic_unit_type(check.context) &&
            strcmp(d->name, "main") == 0) {
            /* Preserve previously admitted closed units and their output.
             * A different ordinary shape is checked by the common rule. */
            Check closed = check;
            closed.source = f->body->source;
            if (nominal_main_profile(
                    &closed,
                    nl_syntax_node_view(nl_syntax_tree_root(f->body->syntax))))
                check.context->nominal_family->function = d->function;
            else {
                check.context->nominal_family->producer = NULL;
                if (closed.status != NL_CHECK_SEMANTIC_UNSUPPORTED) {
                    check.status = closed.status;
                    check.diagnostic = closed.diagnostic;
                    check.diagnostic.span.start_byte += span.start_byte;
                    check.diagnostic.span.end_byte += span.start_byte;
                    goto failure;
                }
            }
        }
        if (family && !check.context->nominal_family->function && !f->count &&
            f->result == nl_semantic_unit_type(check.context) &&
            strcmp(d->name, "main") == 0)
            check.context->nominal_family->producer =
                nominal_byte_prefix(check.context->nominal_family, f->body);
    }
    /* Symbolic obligations are checked before any ordinary definition walks a
     * known call, independent of declaration/name order or favorable callers.
     */
    for (size_t pass = 0; pass < 2; ++pass)
        for (size_t i = 0; i < total; ++i) {
            const FunctionDeclaration *d = &declarations[i];
            if ((d->syntax == five_writer ||
                 check.context->functions[d->function - 1].owner_receiver ||
                 nl_owner_choice_signature(
                     check.context,
                     check.context->functions[d->function - 1].parameters,
                     check.context->functions[d->function - 1].count,
                     check.context->functions[d->function - 1].result)) !=
                (pass == 0))
                continue;
            input = d->input;
            if (!check_definition(&check, d->function)) {
                d = faulty_definition(&check, declarations, total, d);
                unit_diagnostic_path(&check, declarations, total, d, path);
                goto failure;
            }
        }
    check.source = nl_syntax_tree_source(inputs[0]);
    input = 0;
    if (!host(&check, nl_sem_validate(check.context), (NLSourceSpan){0}) ||
        !host(&check, nl_raw_validate(check.context), (NLSourceSpan){0}))
        goto failure;
    nl_sem_commit(context, check.context);
    check.context = NULL;
failure:
    for (size_t i = 0; i < total; ++i) {
        free(declarations[i].name);
        free(declarations[i].c_name);
        for (size_t j = 0; j < NL_SEMANTIC_MAX_PARAMETERS; ++j)
            free((void *)declarations[i].parameters[j].name);
    }
    free(declarations);
    for (size_t i = 0; i < type_count; ++i)
        free(types[i].name);
    free(types);
    if (check.type_failure_source)
        for (input = 0; input < count; ++input)
            if (nl_syntax_tree_source(inputs[input]) ==
                check.type_failure_source)
                break;
    nl_semantic_destroy(check.context);
    if (check.status != NL_CHECK_OK && diagnostic != NULL)
        *diagnostic = (NLFunctionUnitDiagnostic){input, check.diagnostic};
    return check.status;
}

NLCheckStatus nl_semantic_register_function_unit(
    NLSemanticContext *context, const NLSyntaxTree *const *inputs, size_t count,
    NLFunctionUnitDiagnostic *diagnostic)
{
    return register_function_unit(context, inputs, count, diagnostic, false,
                                  NULL);
}

NLCheckStatus nl_semantic_register_function_unit_with_path(
    NLSemanticContext *context, const NLSyntaxTree *const *inputs, size_t count,
    NLFunctionUnitDiagnostic *diagnostic, NLDiagnosticPath *path)
{
    if (path)
        *path = (NLDiagnosticPath){0};
    return register_function_unit(context, inputs, count, diagnostic, false,
                                  path);
}

NLCheckStatus nl_captured_closure_probe(const NLSyntaxTree *unit,
                                        NLCheckedFragment **out,
                                        NLCheckDiagnostic *diagnostic)
{
    if (unit == NULL || out == NULL || *out != NULL)
        return NL_CHECK_INTERNAL_ERROR;
    NLSemanticContext *context = NULL;
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *entry = NULL;
    NLCheckedFragment *artifact = NULL;
    NLCheckStatus s = nl_semantic_create(&context);
    const NLSyntaxTree *units[] = {unit};
    NLFunctionUnitDiagnostic d = {0};
    if (s != NL_CHECK_OK)
        goto done;
    s = register_function_unit(context, units, 1, &d, true, NULL);
    if (s != NL_CHECK_OK) {
        if (diagnostic != NULL)
            *diagnostic = d.diagnostic;
        goto done;
    }
    size_t bodies = 0;
    for (size_t i = 0; i < context->function_count; ++i) {
        const NLFunctionEntry f = context->functions[i];
        if (f.body == NULL)
            continue;
        ++bodies;
        if (strcmp(f.name, "main") != 0 || f.count != 0 || f.result != 1) {
            s = NL_CHECK_SEMANTIC_UNSUPPORTED;
            goto done;
        }
    }
    if (bodies != 1) {
        s = NL_CHECK_SEMANTIC_UNSUPPORTED;
        goto done;
    }
    if (nl_source_create("main()", 6, "captured-closure-probe", &source) !=
            NL_SOURCE_OK ||
        nl_parser_create(source, &parser) != NL_PARSE_OK ||
        nl_parser_parse_expression_fragment(parser, &entry, NULL) !=
            NL_PARSE_OK) {
        s = NL_CHECK_OUT_OF_MEMORY;
        goto done;
    }
    s = check_fragment(context, entry, &artifact, diagnostic,
                       CHECK_CLOSURE_EXPRESSION);
    if (s == NL_CHECK_OK) {
        const NLCheckedFragment *body =
            nl_checked_call_body(artifact, nl_checked_root(artifact));
        if (body == NULL || body->captured_closure == NULL ||
            body->captured_closure->view.count != 0)
            s = NL_CHECK_SEMANTIC_UNSUPPORTED;
        else
            s = nl_checked_captured_closure_validate(body,
                                                     body->captured_match);
        if (s == NL_CHECK_OK) {
            artifact->destroy_context = nl_semantic_destroy;
            artifact->source = NULL; /* proof never interprets entry spelling */
            context = NULL;
            *out = artifact;
        } else
            nl_checked_destroy(artifact);
    }
done:
    nl_syntax_tree_destroy(entry);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    nl_semantic_destroy(context);
    return s;
}
