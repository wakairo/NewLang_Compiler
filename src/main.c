#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include "address_data_internal.h"
#include "array4_source_internal.h"
#include "c17_local_field_internal.h"
#include "checked_c_target.h"
#include "copy_body_internal.h"
#include "diagnose.h"
#include "division_usize_internal.h"
#include "function_body_internal.h"
#include "h_origin_internal.h"
#include "if_field_internal.h"
#include "linear_break_internal.h"
#include "newlang/array4.h"
#include "newlang/checked.h"
#include "newlang/copy_body.h"
#include "newlang/diagnostic.h"
#include "newlang/if_field.h"
#include "newlang/lexer.h"
#include "newlang/parser.h"
#include "newlang/semantic.h"
#include "newlang/source.h"
#include "newlang/usize_addition.h"
#include "newlang/usize_subtraction.h"
#include "numeric_conversion_internal.h"
#include "ordinary_control_internal.h"
#include "ordinary_integer_internal.h"
#include "pure_u8_internal.h"
#include "scalar_comparison_internal.h"
#include "semantic_internal.h"
#include "syntax_internal.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define NEWLANG_VERSION "0.1.0 (P0 bootstrap)"

static const char help[] =
    "Usage: newlangc [--version | --help | SOURCE]\n"
    "       newlangc --check SOURCE\n"
    "       newlangc --fix SOURCE\n"
    "       newlangc --trace-definition-proofs SOURCE\n"
    "       newlangc --audit-summaries SOURCE\n"
    "       newlangc --emit-c17-to OUTPUT SOURCE\n"
    "       newlangc --emit-c-library OUTPUT SOURCE [--c-header HEADER]...\n"
    "       newlangc --experimental-c17-u8-export FUNCTION SOURCE\n"
    "NewLang production compiler P0 bootstrap.\n"
    "  --version  Print the deterministic compiler version.\n"
    "  --help     Print this help.\n"
    "  --check SOURCE  Validate source without backend emission.\n"
    "  --fix SOURCE    Check spelling edits in a copy, write the verified\n"
    "                 source to stdout and list the edits on stderr.\n"
    "  --trace-definition-proofs SOURCE\n"
    "             Run --check and write tab-separated definition attempts:\n"
    "             name, call route, search, result, and proof work units.\n"
    "  --audit-summaries SOURCE\n"
    "             Compare what each definition tells of its calls with the\n"
    "             check of each call, and tell why --check opens a body for\n"
    "             it. Write one JSON object in each line. The result is that\n"
    "             of --check, or 5 if a summary is wrong.\n"
    "  SOURCE          Emit supported checked-profile C17 to stdout.\n"
    "  --contracts=check|assume\n"
    "             Check assertions at runtime by default. Assume mode can\n"
    "             omit them and requires the source assertions to be true.\n"
    "  --emit-c17-to OUTPUT SOURCE\n"
    "             Stage and replace a named C17 file (POSIX local host).\n"
    "  --emit-c-library OUTPUT SOURCE\n"
    "             Write OUTPUT.c and OUTPUT.h, with which C calls the\n"
    "             export(c) functions. main is not needed.\n"
    "  --c-header HEADER\n"
    "             Include HEADER, which declares the extern(c) functions and\n"
    "             types, in OUTPUT_extern.c. Repeat it for more, in order.\n"
    "  --errors=one|some\n"
    "             After a refusal, report only that one (the default), or\n"
    "             look for some more. The result stays the same.\n"
    "  --experimental-c17-u8-export FUNCTION SOURCE\n"
    "             Experimental Copy-only u8 export with a fixed C17 header;\n"
    "             not general FFI.\n"
    "Only supported checked profiles emit C17; --check success does not "
    "guarantee\n"
    "backend emission. LLVM remains the planned primary backend.\n";

/* A retained attempt holds its diagnostics back until it is selected. */
static FILE *diagnostics;

/* Where a refusal with a place is kept for the search for more of them. */
static NLRefusal *kept_refusal;
static const NLSource *kept_source;
static size_t findings = 1; /* that one function shows */

static int report_error(const char *code, const char *message,
                        const char *argument, int status)
{
    const NLDiagnosticNote note = {argument, NULL};
    const NLDiagnostic diagnostic = {NL_DIAG_ERROR, "cli", code, message,
                                     NULL,          &note, 1};
    return nl_diagnostic_render(diagnostics ? diagnostics : stderr, &diagnostic)
               ? status
               : 1;
}

typedef struct {
    size_t function;
    const NLCheckedFragment *body;
    NLTypeId result;
    NLSymbolId
        parameter; /* representative body-local C formal, not caller ID */
    NLSymbolId ref_parameter; /* authenticated explicit scoped write formal */
    bool quantity_parameter;  /* checked ordinary scalar size_t carrier */
    /* Set only after this exact helper's current-local replay is consumed;
     * a provisional readonly-local body classification is insufficient. */
    bool current_local_copy;
    NLSymbolId second_quantity_parameter;
} V0Function;

typedef struct {
    V0Function functions[NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS];
    size_t count;
    size_t entry_function;
    NLTypeId unit, u8, aggregate;
    const NLCheckedFragment *nominal_body;
    bool uses_usize;
    bool uses_uintptr;
    bool u8_export;    /* opt-in target wrapper, never source authority */
    bool linear_break; /* independently validated private CHECK consumer */
    bool stuttering_loop;
    bool scalar_loop;
    bool current_loop;
    bool current_callee; /* authenticated normal-tail Copy/current consumer */
    bool current_readonly_call; /* current-u8 operand, passive result hook */
    bool current_local_copy; /* the same authenticated straight-line replay */
    bool two_normal_unit;    /* validated new profile; passive C hooks only */
    const NLCopyBodyParameters *unit_parameters;
    const NLCheckedFragment *formal_body; /* current validation only */
    NLSymbolId formal;
    size_t scalar_depth; /* at most relay + leaf; not a general call graph */
    NLCheckStatus copy_body_status; /* explicit validator OOM/resource */
} V0Program;

static V0Function *v0_find_function(V0Program *program, size_t function)
{
    for (size_t i = 0; i < program->count; ++i)
        if (program->functions[i].function == function)
            return &program->functions[i];
    return NULL;
}

static bool current_helper_selection(const NLLinearBreakView *, V0Program *);
static bool current_copy_selection(const NLCheckedFragment *, NLCheckedNodeId,
                                   V0Program *);
static bool v0_validate_call(const NLCheckedFragment *, NLCheckedNodeId,
                             V0Program *);
static bool v1_bool_call(const NLCheckedFragment *, NLCheckedNodeId,
                         NLCheckedNodeId, V0Program *);

/* Follow actual source Copy bindings in one owner. No value bits or spelling
 * identify an origin, and no caller/callee node-ID namespaces are merged. */
static NLCheckedNodeId copy_origin(const NLCheckedFragment *f,
                                   NLCheckedNodeId id)
{
    for (size_t step = 0; step < nl_checked_node_count(f); ++step) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        if (!n ||
            n->type != nl_semantic_core_type(nl_checked_context(f), NL_TYPE_U8))
            return 0;
        if (n->kind != NL_CHECKED_IDENTIFIER)
            return id;
        if (n->value_use != NL_VALUE_COPIED || !n->symbol)
            return 0;
        NLCheckedNodeId binding = 0;
        for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i) {
            const NLCheckedNodeView *b = nl_checked_node_view(f, i);
            if (b->kind == NL_CHECKED_BINDING && b->symbol == n->symbol) {
                if (binding)
                    return 0;
                binding = i;
            }
        }
        const NLCheckedNodeView *b = nl_checked_node_view(f, binding);
        if (!b)
            return 0;
        id = b->initializer;
    }
    return 0;
}

static bool current_caller_value(const NLCheckedFragment *f, NLCheckedNodeId id)
{
    const NLCheckedNodeId call = copy_origin(f, id);
    const NLCheckedNodeView *n = nl_checked_node_view(f, call);
    if (!n || n->kind != NL_CHECKED_REGISTERED_CALL)
        return false;
    const NLCheckedFragment *body = nl_checked_call_body(f, call);
    return body && body->copy_body &&
           (body->copy_body->current_loop ||
            (body->copy_body->current_call &&
             nl_copy_body_forward_origin(body)));
}

/* Shared resolved projection predicate. Point-in-time proof is supplied by
 * the checker; final local liveness is not a replay of that proof. */
static bool bounded_field(const NLCheckedFragment *f, const NLCheckedField *e,
                          const V0Program *p)
{
    return nl_c17_resolved_field(f, nl_checked_context(f), e, p->aggregate,
                                 p->u8);
}

/* V1 consumes only immutable checked evidence. Neither syntax trees nor
 * source bytes enter scalar lowering. Symbol IDs produce safe C local names. */
static bool v1_scalar(const NLCheckedFragment *fragment, NLCheckedNodeId id,
                      const V0Program *program)
{
    const NLCheckedNodeView *v = nl_checked_node_view(fragment, id);
    if (v == NULL || v->type != program->u8 || v->result_count != 1 ||
        v->results[0].type != program->u8 || v->terminates)
        return false;
    if (v->kind == NL_CHECKED_U8_LITERAL)
        return v->has_scalar_result && v->scalar_result.known &&
               v->scalar_result.type == program->u8 &&
               v->scalar_result.value <= 255;
    if (v->kind == NL_CHECKED_FIELD_READ)
        return v->value_use == NL_VALUE_COPIED &&
               v->field.access == NL_ACCESS_READ &&
               bounded_field(fragment, &v->field, program);
    if (v->kind != NL_CHECKED_IDENTIFIER || v->symbol == 0 ||
        v->value_use != NL_VALUE_COPIED)
        return false;
    if (fragment == program->formal_body && v->symbol == program->formal) {
        NLSemanticValueView value;
        return nl_semantic_value_view(nl_checked_context(fragment),
                                      v->results[0].value, &value) &&
               value.type == program->u8 &&
               value.dependencies == NL_DEPENDENCY_FREE &&
               value.value_dependency_count == 0;
    }
    /* Exclude host-known parameters/seeds: the C local must have a source
     * binding in this owned body. Lexical visibility is checker-established. */
    for (size_t i = 1; i <= nl_checked_node_count(fragment); ++i) {
        const NLCheckedNodeView *binding = nl_checked_node_view(fragment, i);
        if (binding != NULL && binding->kind == NL_CHECKED_RECEIVER &&
            binding->type == program->u8 && binding->symbol == v->symbol)
            return true;
    }
    return false;
}

/* Native target §6 quantity staging only. A source-connected Copy binding is
 * required; no usize call ABI, ref, arithmetic or inferred owner authority. */
static bool gate_address_data(const NLCheckedFragment *,
                              const NLCheckedNodeView *, V0Program *);
static bool gate_numeric_conversion(const NLCheckedFragment *, NLCheckedNodeId,
                                    V0Program *);
static bool widening_call(const NLCheckedFragment *, NLCheckedNodeId,
                          V0Program *);

typedef struct {
    NLCheckedNodeId node;
    bool nonchanging;
} V0LoopOrigin;

static bool quantity_scalar_impl(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 V0Program *p, bool allow_loop,
                                 V0LoopOrigin *loop_origin)
{
    const NLTypeId type =
        nl_semantic_core_type(nl_checked_context(f), NL_TYPE_USIZE);
    bool first = true;
    bool known = true;
    size_t expected = 0;
    /* Follow decreasing source IDs iteratively: long Copy chains cannot
     * consume the C stack or introduce a source-less scalar seed. */
    while (id != 0) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        NLSemanticValueView value;
        if (v == NULL || v->type != type || v->terminates ||
            v->result_count != 1 || v->results[0].type != type ||
            !nl_semantic_value_view(nl_checked_context(f), v->results[0].value,
                                    &value) ||
            value.type != type || (!allow_loop && !value.scalar_known) ||
            value.dependencies != NL_DEPENDENCY_FREE ||
            value.value_dependency_count != 0 ||
            (!first &&
             (value.scalar_known != known || value.scalar_value != expected)))
            return false;
        known = value.scalar_known;
        expected = value.scalar_value;
        first = false;
        if (v->kind == NL_CHECKED_LOOP && !known) {
            NLLinearBreakView loop;
            if (nl_linear_break_validate(f, id, &loop) != NL_CHECK_OK ||
                !loop.scalar_loop || loop.result.value != v->results[0].value)
                return false;
            if (loop_origin)
                *loop_origin = (V0LoopOrigin){id, loop.stuttering &&
                                                      !loop.changing_current};
            if (loop.changing_current) {
                if (loop.paired_current || p->aggregate != loop.nominal ||
                    p->u8_export || p->scalar_depth || p->formal_body)
                    return false;
                if (!current_helper_selection(&loop, p))
                    return false;
                p->current_loop = true;
            }
            p->uses_usize = p->scalar_loop = true;
            return true;
        }
        if (v->kind == NL_CHECKED_USIZE_ADDITION ||
            v->kind == NL_CHECKED_USIZE_SUBTRACTION ||
            v->kind == NL_CHECKED_USIZE_MULTIPLICATION) {
            if (!known)
                return false;
            if (!(v->kind == NL_CHECKED_USIZE_ADDITION
                      ? nl_checked_usize_addition_valid(f, id, NULL)
                  : v->kind == NL_CHECKED_USIZE_SUBTRACTION
                      ? nl_checked_usize_subtraction_valid(f, id, NULL)
                      : nl_usize_multiplication_valid(f, id)))
                return false;
            p->uses_usize = true;
            return true;
        }
        if (v->kind == NL_CHECKED_USIZE_LITERAL) {
            p->uses_usize = true;
            return known && v->has_scalar_result && v->scalar_result.known &&
                   v->scalar_result.type == type &&
                   v->scalar_result.value == expected;
        }
        if (v->kind == NL_CHECKED_UINTPTR_REMAINDER)
            return gate_address_data(f, v, p);
        if (v->kind == NL_CHECKED_NUMERIC_CONVERSION)
            return gate_numeric_conversion(f, id, p);
        if (v->kind == NL_CHECKED_REGISTERED_CALL)
            return allow_loop && widening_call(f, id, p);
        if (v->kind != NL_CHECKED_IDENTIFIER || v->symbol == 0 ||
            v->value_use != NL_VALUE_COPIED)
            return false;
        NLCheckedNodeId origin = 0;
        for (size_t i = 1; i < id; ++i) {
            const NLCheckedNodeView *b = nl_checked_node_view(f, i);
            if (b->kind == NL_CHECKED_BINDING && b->symbol == v->symbol &&
                b->initializer < i && b->initializer != 0) {
                origin = b->initializer;
                break;
            }
        }
        id = origin;
    }
    return false;
}

/* Existing size/offset consumers keep their known-number contract. The
 * unknown route is explicit and used only by ordinary Copy bindings and
 * the existing pure numeric predicate actual. */
static bool quantity_scalar(const NLCheckedFragment *f, NLCheckedNodeId id,
                            V0Program *p)
{
    return quantity_scalar_impl(f, id, p, false, NULL);
}
static bool loop_quantity_scalar(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 V0Program *p)
{
    return quantity_scalar_impl(f, id, p, true, NULL);
}

/* New bool lowering is restricted to the function's straight-line root block.
 * Match checked identifiers to root declarations, including retained source
 * spelling. Source bytes validate resolution only; emitted names use IDs. */
static NLCheckedNodeId bool_source_origin(const NLCheckedFragment *f,
                                          NLCheckedNodeId id)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    if (v == NULL || root == NULL || root->kind != NL_CHECKED_BLOCK ||
        v->kind != NL_CHECKED_IDENTIFIER || v->symbol == 0 ||
        v->value_use != NL_VALUE_COPIED)
        return 0;
    NLSourceView use;
    if (!nl_source_view(nl_checked_source(f), v->name, &use) || use.length == 0)
        return 0;
    for (NLCheckedNodeId i = root->first_item; i != 0;) {
        const NLCheckedNodeView *binding = nl_checked_node_view(f, i);
        if (binding == NULL)
            return 0;
        if (i < id && binding->kind == NL_CHECKED_BINDING &&
            binding->symbol == v->symbol && binding->initializer != 0 &&
            binding->initializer < i) {
            const NLCheckedNodeView *receiver =
                nl_checked_node_view(f, binding->first_argument);
            NLSourceView declaration;
            if (receiver != NULL && receiver->kind == NL_CHECKED_RECEIVER &&
                receiver->symbol == v->symbol && receiver->type == v->type &&
                nl_source_view(nl_checked_source(f), receiver->name,
                               &declaration) &&
                declaration.length == use.length &&
                memcmp(declaration.bytes, use.bytes, use.length) == 0)
                return binding->initializer;
            return 0;
        }
        if (binding->next_item != 0 && binding->next_item <= i)
            return 0;
        i = binding->next_item;
    }
    return 0;
}

static bool bool_root_value(const NLCheckedFragment *f, NLCheckedNodeId id)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    if (root == NULL || root->kind != NL_CHECKED_BLOCK)
        return false;
    if (root->tail == id)
        return true;
    for (NLCheckedNodeId i = root->first_item; i != 0;) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, i);
        if (v == NULL)
            return false;
        if ((v->kind == NL_CHECKED_BINDING ||
             v->kind == NL_CHECKED_STATEMENT) &&
            v->initializer == id)
            return true;
        if (v->next_item != 0 && v->next_item <= i)
            return false;
        i = v->next_item;
    }
    return false;
}

static bool bool_quantity_origin(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 V0Program *p)
{
    if (!quantity_scalar(f, id, p))
        return false;
    while (id != 0) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        if (v->kind == NL_CHECKED_USIZE_LITERAL ||
            v->kind == NL_CHECKED_USIZE_ADDITION ||
            v->kind == NL_CHECKED_USIZE_SUBTRACTION ||
            v->kind == NL_CHECKED_USIZE_MULTIPLICATION)
            return true;
        if (v->kind == NL_CHECKED_UINTPTR_REMAINDER ||
            v->kind == NL_CHECKED_NUMERIC_CONVERSION)
            return bool_root_value(f, id);
        id = bool_source_origin(f, id);
    }
    return false;
}

/* Boolean scalar staging: authenticate the real quantity children, not merely
 * the cached static truth. Copy locals must lead back to that same operation.
 * An optional checked IF initializer admits only that scalar expression
 * position; it supplies no effect/ABI or root-identity evidence. */
static bool bool_loop_quantity_origin(const NLCheckedFragment *f,
                                      NLCheckedNodeId id, V0Program *p,
                                      bool require_nonchanging)
{
    V0Program operands = *p;
    V0LoopOrigin loop = {0};
    if (!quantity_scalar_impl(f, id, &operands, true, &loop) || !loop.node ||
        (require_nonchanging && !loop.nonchanging))
        return false;
    while (id && id != loop.node)
        id = bool_source_origin(f, id);
    return id == loop.node && bool_root_value(f, loop.node);
}

static bool bool_layout_bound(const NLCheckedFragment *f, NLCheckedNodeId id,
                              V0Program *p)
{
    for (NLCheckedNodeId origin = bool_source_origin(f, id); origin;
         origin = bool_source_origin(f, origin)) {
        const NLCheckedNodeView *bound = nl_checked_node_view(f, origin);
        if (bound && bound->kind == NL_CHECKED_USIZE_SUBTRACTION)
            return bool_root_value(f, origin) && quantity_scalar(f, id, p);
    }
    return false;
}

static bool scoped_return_staged_input(const NLCheckedFragment *,
                                       const NLIfReturnView *);

/* Allow a checked last-start bound to compare with the real normal exit
 * Copy. Field selection still uses the actual Return and replay validators. */
static bool bool_loop_layout_condition(const NLCheckedFragment *f,
                                       NLCheckedNodeId condition_of,
                                       NLCheckedNodeId bound,
                                       NLCheckedNodeId cursor, V0Program *p)
{
    if (!bool_layout_bound(f, bound, p) ||
        !bool_loop_quantity_origin(f, cursor, p, true))
        return false;
    if (!condition_of)
        return true;
    NLIfReturnView view;
    if (!nl_checked_if_return_view(f, condition_of, &view) ||
        view.normal_arm >= 2 || view.field.result.type != p->u8 ||
        !view.field.result.value || view.replay_changes != 1 ||
        view.field.arms[view.normal_arm].change_count != 1 ||
        view.field.arms[1 - view.normal_arm].change_count)
        return false;
    const size_t events = view.field.arms[view.normal_arm].event_count;
    return view.replay_events == events &&
           (events == 1 ||
            (events == 2 && scoped_return_staged_input(f, &view)));
}

static NLCheckedNodeId widening_comparison_origin(const NLCheckedFragment *,
                                                  NLCheckedNodeId, bool,
                                                  V0Program *);

static bool boolean_scalar_impl(const NLCheckedFragment *f, NLCheckedNodeId id,
                                V0Program *p, NLCheckedNodeId condition_of,
                                bool allow_runtime, bool allow_local_widening)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    bool first = true;
    bool known = true;
    size_t expected = 0;
    while (id != 0) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        NLSemanticValueView value;
        const NLCheckedNodeView *conditional =
            nl_checked_node_view(f, condition_of);
        const bool direct_condition =
            conditional != NULL && conditional->kind == NL_CHECKED_IF &&
            bool_root_value(f, condition_of) &&
            conditional->initializer == id && v != NULL &&
            (nl_checked_usize_comparison_kind(v->kind) ||
             v->kind == NL_CHECKED_IDENTIFIER ||
             v->kind == NL_CHECKED_REGISTERED_CALL);
        if (v == NULL || (!bool_root_value(f, id) && !direct_condition) ||
            v->type != boolean || v->terminates || v->result_count != 1 ||
            v->results[0].type != boolean ||
            !nl_semantic_value_view(c, v->results[0].value, &value) ||
            value.type != boolean || (!value.scalar_known && !allow_runtime) ||
            (value.scalar_known && value.scalar_value > 1) ||
            value.dependencies != NL_DEPENDENCY_FREE ||
            value.value_dependency_count != 0 || value.domain != 0 ||
            value.allocation_region != 0 || value.reference.place != 0 ||
            value.reference_count != 0 || value.slot_place != 0 ||
            value.field_count != 0 || value.sum_owner != 0 ||
            (!first && (value.scalar_known != known ||
                        (known && value.scalar_value != expected))))
            return false;
        known = value.scalar_known;
        expected = known ? value.scalar_value : 0;
        first = false;
        if (nl_checked_usize_comparison_kind(v->kind)) {
            const NLScalarComparison op =
                nl_checked_usize_comparison(nl_checked_source(f), v);
            const bool extended = v->kind == NL_CHECKED_USIZE_COMPARISON;
            const NLCheckedNodeView *left =
                nl_checked_node_view(f, v->first_argument);
            const NLCheckedNodeView *right =
                left == NULL ? NULL
                             : nl_checked_node_view(f, left->next_argument);
            NLSemanticValueView a, b;
            if (op == NL_COMPARE_INVALID || (extended && !known) ||
                v->argument_count != 2 || left == NULL || right == NULL ||
                v->first_argument >= left->next_argument ||
                left->next_argument >= id || right->next_argument != 0 ||
                v->span.start_byte != left->span.start_byte ||
                v->span.end_byte != right->span.end_byte ||
                left->span.end_byte > v->name.start_byte ||
                v->name.end_byte > right->span.start_byte ||
                !nl_semantic_value_view(c, left->results[0].value, &a) ||
                !nl_semantic_value_view(c, right->results[0].value, &b) ||
                v->results[0].value <= left->results[0].value ||
                v->results[0].value <= right->results[0].value ||
                !v->has_scalar_result || v->scalar_result.known != known ||
                v->scalar_result.type != boolean ||
                (known && v->scalar_result.value != expected))
                return false;
            if (!known &&
                ((left->kind == NL_CHECKED_USIZE_LITERAL &&
                  bool_quantity_origin(f, v->first_argument, p) &&
                  bool_loop_quantity_origin(f, left->next_argument, p,
                                            false)) ||
                 (right->kind == NL_CHECKED_USIZE_LITERAL &&
                  bool_quantity_origin(f, left->next_argument, p) &&
                  bool_loop_quantity_origin(f, v->first_argument, p, false))))
                return true;
            if (!known && op == NL_COMPARE_LESS &&
                bool_loop_layout_condition(f, condition_of, v->first_argument,
                                           left->next_argument, p))
                return true;
            const bool left_widened =
                !extended && allow_runtime &&
                widening_comparison_origin(f, v->first_argument,
                                           allow_local_widening, p);
            const bool right_widened =
                !extended && allow_runtime &&
                widening_comparison_origin(f, left->next_argument,
                                           allow_local_widening, p);
            if ((!known && !left_widened && !right_widened) ||
                (!left_widened &&
                 !bool_quantity_origin(f, v->first_argument, p)) ||
                (!right_widened &&
                 !bool_quantity_origin(f, left->next_argument, p)) ||
                known != (a.scalar_known && b.scalar_known))
                return false;
            if (!known)
                return true;
            /* Consistency only; emit the original guest operands below. */
            const bool truth =
                nl_comparison_truth(op, a.scalar_value, b.scalar_value);
            return expected == (size_t)truth;
        }
        if (v->kind == NL_CHECKED_REGISTERED_CALL)
            return v1_bool_call(f, id, direct_condition ? condition_of : 0, p);
        if (v->kind != NL_CHECKED_IDENTIFIER || v->symbol == 0 ||
            v->value_use != NL_VALUE_COPIED)
            return false;
        id = bool_source_origin(f, id);
    }
    return false;
}

static bool boolean_scalar_at(const NLCheckedFragment *f, NLCheckedNodeId id,
                              V0Program *p, NLCheckedNodeId condition_of)
{
    return boolean_scalar_impl(f, id, p, condition_of, false, false);
}

/* Explicit ordinary root consumer; the known-only entry above remains used
 * by the other profiles. Both-normal field IFs additionally require their
 * existing public current/join validator before this condition is consumed. */
static bool runtime_boolean_scalar_impl(const NLCheckedFragment *f,
                                        NLCheckedNodeId id, V0Program *p,
                                        NLCheckedNodeId condition_of,
                                        bool allow_local_widening)
{
    if (boolean_scalar_at(f, id, p, condition_of))
        return true;
    return !p->u8_export && !p->scalar_depth && !p->formal_body &&
           !p->unit_parameters &&
           boolean_scalar_impl(f, id, p, condition_of, true,
                               allow_local_widening);
}

static bool runtime_boolean_scalar_at(const NLCheckedFragment *f,
                                      NLCheckedNodeId id, V0Program *p,
                                      NLCheckedNodeId condition_of)
{
    return runtime_boolean_scalar_impl(f, id, p, condition_of,
                                       condition_of == 0);
}

static bool boolean_scalar(const NLCheckedFragment *f, NLCheckedNodeId id,
                           V0Program *p)
{
    return boolean_scalar_at(f, id, p, 0);
}

/* One pure, two-normal scalar IF expression. This is a driver proof consumer,
 * not an effect/CFG join or permission to lower original-object mutation. */
#include "scalar_view_internal.h"

/* Root-local u8 Copy origins, optionally through an authenticated Copy call.
 * Unknown results must lead back to THIS source IF, not a cached constant. */
static bool copy_if_u8(const NLCheckedFragment *f, NLCheckedNodeId id,
                       NLCheckedNodeId selection, const V0Program *program)
{
    const NLTypeId u8 = program->u8;
    size_t remaining = nl_checked_node_count(f);
    NLSemanticValueView first = {0};
    bool initial = true;
    while (id != 0 && remaining-- != 0) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        NLSemanticValueView value;
        if (v == NULL || v->type != u8 || v->terminates ||
            v->result_count != 1 || v->results[0].type != u8 ||
            !nl_semantic_value_view(nl_checked_context(f), v->results[0].value,
                                    &value) ||
            !copy_if_plain(value, u8) || value.carrier != NL_CARRIER_ENDED ||
            value.owner_place != 0)
            return false;
        if (initial) {
            first = value;
            initial = false;
        }
        if (first.scalar_known != value.scalar_known ||
            first.scalar_value != value.scalar_value)
            return false;
        if (id == selection)
            return v->kind == NL_CHECKED_IF && !value.scalar_known &&
                   value.scalar_value == 0;
        if (v->kind == NL_CHECKED_U8_LITERAL)
            return copy_if_literal(f, v);
        if (v->kind == NL_CHECKED_REGISTERED_CALL) {
            V0Program call = *program;
            if (!bool_root_value(f, id) || !v0_validate_call(f, id, &call))
                return false;
            id = v->first_argument;
        } else {
            id = bool_source_origin(f, id);
        }
    }
    return false;
}
/* The CLI consumes its own live checker-owned parent, never an externally
 * supplied/deserialized parent proof. Its issuance record is independent of
 * the child view under inspection; matching mutable child metadata alone is
 * insufficient. This private check grants no source/memory authority and is
 * not protection against writes to that trusted parent record itself. */
/* Consume one already-issued, ended arm-local Copy binding. No arm ID or
 * fresh fact is imported into the caller and no semantic state is built. */
static bool copy_if_arm_local_places(const NLCheckedFragment *f,
                                     NLCheckedNodeId id,
                                     const NLCheckedFragment *arm,
                                     size_t bindings, size_t places,
                                     const V0Program *p, size_t *locals)
{
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    const NLCheckedNodeView *block =
        root == NULL ? NULL : nl_checked_node_view(arm, root->initializer);
    if (block == NULL || block->kind != NL_CHECKED_BLOCK ||
        block->item_count > 1)
        return false;
    *locals = block->item_count;
    if (*locals == 0)
        return true; /* Existing three-node arm checks still apply. */
    const NLSemanticContext *w = nl_checked_context(arm);
    const NLCheckedNodeView *decl =
        nl_checked_node_view(arm, block->first_item);
    const NLCheckedNodeView *init =
        decl == NULL ? NULL : nl_checked_node_view(arm, decl->initializer);
    const NLCheckedNodeView *receiver =
        decl == NULL ? NULL : nl_checked_node_view(arm, decl->first_argument);
    const NLCheckedNodeView *tail = nl_checked_node_view(arm, block->tail);
    NLSemanticValueView input, result;
    if (!copy_if_arm_origin(f, id, arm->if_arm_index, arm) ||
        arm->if_parent != f || arm->if_parent_node != id ||
        arm->if_arm_index > 1 ||
        nl_checked_if_arm(f, id, arm->if_arm_index) != arm ||
        nl_checked_source(arm) != nl_checked_source(f) || arm->count != 6 ||
        decl == NULL || init == NULL || receiver == NULL || tail == NULL ||
        decl->kind != NL_CHECKED_BINDING || decl->type != p->unit ||
        decl->result_count != 0 || decl->terminates ||
        decl->has_scalar_result || decl->next_item != 0 ||
        decl->symbol != bindings + 1 || receiver->kind != NL_CHECKED_RECEIVER ||
        receiver->symbol != decl->symbol || receiver->type != p->u8 ||
        receiver->next_argument != 0 || tail->kind != NL_CHECKED_IDENTIFIER ||
        tail->symbol != decl->symbol || tail->value_use != NL_VALUE_COPIED ||
        init->type != p->u8 || init->result_count != 1 ||
        init->results[0].value != arm->branch_value_prefix + 1 ||
        tail->results[0].value != arm->branch_value_prefix + 2 ||
        w->binding_count != bindings + 1 || w->place_count != places + 1 ||
        w->last_incarnation != places + 1 ||
        !nl_semantic_value_view(w, init->results[0].value, &input) ||
        !nl_semantic_value_view(w, tail->results[0].value, &result) ||
        !copy_if_plain(input, p->u8) || !copy_if_plain(result, p->u8) ||
        !input.scalar_known || input.scalar_value > 255 ||
        !result.scalar_known || result.scalar_value != input.scalar_value ||
        input.carrier != NL_CARRIER_ENDED || input.owner_place != 0 ||
        result.carrier != NL_CARRIER_LOOSE || result.owner_place != 0)
        return false;
    const NLBindingEntry binding = w->bindings[bindings];
    const NLSemanticPlaceView local = w->places[places];
    if (!binding.hidden || binding.view.availability != NL_CONSUMED ||
        binding.view.type != p->u8 ||
        binding.view.value != init->results[0].value ||
        binding.view.place != places + 1 || local.type != p->u8 || local.live ||
        !local.independent_root || !local.implicit_local ||
        local.incarnation != places + 1 || local.current_fact != 0 ||
        local.current_value != 0 || local.governing_domain != 0 ||
        local.placement.region != 0 || local.parent_aggregate != 0 ||
        local.parent_sum != 0 || local.fixed_field_count != 0 ||
        local.payload_occurrence != 0)
        return false;
    NLSourceView name, use;
    const NLSource *source = nl_checked_source(arm);
    if (!nl_source_view(source, receiver->name, &name) || name.length == 0 ||
        !nl_source_view(source, tail->name, &use) ||
        name.length != use.length ||
        memcmp(name.bytes, use.bytes, name.length) != 0 ||
        strlen(binding.name) != name.length ||
        memcmp(name.bytes, binding.name, name.length) != 0 ||
        decl->name.start_byte != receiver->name.start_byte ||
        decl->name.end_byte != receiver->name.end_byte ||
        receiver->span.start_byte != receiver->name.start_byte ||
        receiver->span.end_byte != receiver->name.end_byte ||
        tail->span.start_byte != tail->name.start_byte ||
        tail->span.end_byte != tail->name.end_byte ||
        decl->span.end_byte != init->span.end_byte ||
        !copy_if_gap(source, block->span.start_byte, decl->span.start_byte,
                     "{") ||
        !copy_if_gap(source, decl->span.start_byte, receiver->name.start_byte,
                     "let") ||
        !copy_if_gap(source, receiver->name.end_byte, init->span.start_byte,
                     "=") ||
        !copy_if_gap(source, init->span.end_byte, tail->span.start_byte, ";") ||
        !copy_if_gap(source, tail->span.end_byte, block->span.end_byte, "}"))
        return false;
    if (init->kind == NL_CHECKED_U8_LITERAL)
        return copy_if_literal(arm, init) && nl_sem_validate(w) == NL_CHECK_OK;
    /* A Copy from an earlier caller binding must authenticate that source,
     * not an equal constant or a same-numbered local in the other world. */
    if (init->kind != NL_CHECKED_IDENTIFIER ||
        init->value_use != NL_VALUE_COPIED || init->symbol == 0 ||
        init->symbol > bindings ||
        init->span.start_byte != init->name.start_byte ||
        init->span.end_byte != init->name.end_byte ||
        !nl_source_view(source, init->name, &use))
        return false;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *d = &f->nodes[i];
        if (d->kind != NL_CHECKED_BINDING || d->symbol != init->symbol ||
            d->span.end_byte >= block->span.start_byte)
            continue;
        const NLCheckedNodeView *value =
            nl_checked_node_view(f, d->initializer);
        const NLCheckedNodeView *r = nl_checked_node_view(f, d->first_argument);
        NLSemanticValueView original;
        NLSourceView original_name;
        return value != NULL && r != NULL &&
               nl_source_view(source, r->name, &original_name) &&
               original_name.length == use.length &&
               memcmp(original_name.bytes, use.bytes, use.length) == 0 &&
               copy_if_u8(f, d->initializer, id, p) &&
               nl_semantic_value_view(nl_checked_context(f),
                                      value->results[0].value, &original) &&
               original.scalar_known &&
               original.scalar_value == input.scalar_value &&
               nl_sem_validate(w) == NL_CHECK_OK;
    }
    return false;
}

static bool copy_if_arm_local(const NLCheckedFragment *f, NLCheckedNodeId id,
                              const NLCheckedFragment *arm, size_t bindings,
                              const V0Program *p, size_t *locals)
{
    return copy_if_arm_local_places(f, id, arm, bindings,
                                    bindings + (p->aggregate != 0 ? 2 : 0), p,
                                    locals);
}
static bool copy_if_prefix(const NLCheckedFragment *f,
                           const NLCheckedFragment *arms[2],
                           const NLCheckedNodeView *conditional,
                           NLValueId prefix, size_t bindings,
                           const V0Program *p, const bool *ended)
{
    const NLSemanticContext *parent = nl_checked_context(f);
    const NLSemanticContext *world[2] = {nl_checked_context(arms[0]),
                                         nl_checked_context(arms[1])};
    if (world[0] == parent || world[1] == parent || world[0] == world[1] ||
        bindings > parent->binding_count || bindings > parent->place_count ||
        prefix > parent->value_count)
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLSemanticContext *c = world[a];
        size_t locals = 0;
        if (!copy_if_arm_local(f, arms[a]->if_parent_node, arms[a], bindings, p,
                               &locals))
            return false;
        if (arms[a]->branch_value_prefix != prefix ||
            c->value_count != prefix + 1 + locals ||
            c->binding_count != bindings + locals ||
            c->place_count != bindings + locals || c->scope_count != 0 ||
            c->domain_count != 0 || c->region_count != 0 ||
            c->occurrence_count != 0 ||
            c->last_value_fact != arms[a]->branch_fact_prefix + locals ||
            arms[a]->branch_fact_prefix != bindings)
            return false;
        for (size_t j = 0; j < bindings; ++j) {
            const bool closed = ended && ended[j];
            const NLSemanticBindingView b = c->bindings[j].view,
                                        p = parent->bindings[j].view;
            const NLSemanticPlaceView place = c->places[j],
                                      original = parent->places[j];
            if (c->bindings[j].hidden != closed ||
                b.availability != (closed ? NL_CONSUMED : NL_AVAILABLE) ||
                b.type != p.type || b.value != p.value || b.place != p.place ||
                b.place != j + 1 || place.live == closed ||
                !place.independent_root ||
                place.implicit_local != original.implicit_local ||
                place.incarnation != original.incarnation ||
                place.current_fact != (closed ? 0 : j + 1) ||
                place.current_value != (closed ? 0 : b.value) ||
                place.type != original.type || place.governing_domain != 0 ||
                place.placement.region != 0 || place.parent_aggregate != 0 ||
                place.parent_sum != 0 || place.fixed_field_count != 0 ||
                place.payload_occurrence != 0)
                return false;
            if (ended &&
                (!c->bindings[j].name || !parent->bindings[j].name ||
                 strcmp(c->bindings[j].name, parent->bindings[j].name) != 0 ||
                 b.value == 0 || b.value > prefix || place.type != b.type ||
                 place.incarnation != j + 1 || original.live ||
                 original.current_fact || original.current_value))
                return false;
        }
        for (size_t j = 0; j < prefix; ++j) {
            const NLSemanticValueView v = c->values[j], p = parent->values[j];
            if (!copy_if_plain(v, p.type) || v.scalar_known != p.scalar_known ||
                v.scalar_value != p.scalar_value)
                return false;
            NLPlaceId owner = 0;
            for (size_t b = 0; b < bindings; ++b)
                if ((!ended || !ended[b]) && c->bindings[b].view.value == j + 1)
                    owner = c->bindings[b].view.place;
            if (v.owner_place != owner ||
                v.carrier != (owner == 0 ? NL_CARRIER_ENDED : NL_CARRIER_PLACE))
                return false;
        }
        const NLCheckedNodeView *ar =
            nl_checked_node_view(arms[a], nl_checked_root(arms[a]));
        if (ar == NULL || ar->span.start_byte <= conditional->span.start_byte ||
            ar->span.end_byte > conditional->span.end_byte)
            return false;
    }
    return true;
}
static bool copy_if_pair_frame(const NLCheckedFragment *, NLCheckedNodeId,
                               V0Program *, size_t);
static bool copy_if_two_pair_frame(const NLCheckedFragment *, NLCheckedNodeId,
                                   V0Program *, size_t);

typedef struct {
    size_t bindings;
    NLCheckedNodeId seed;
    bool ended[NL_SEMANTIC_MAX_ENTRIES];
} ScalarIfPrefix;

static NLCheckedNodeId widening_copy_initializer(const NLCheckedFragment *,
                                                 NLCheckedNodeId, NLTypeId);
static NLCheckedNodeId v1_named_copy_source(const NLCheckedFragment *,
                                            NLCheckedNodeId, NLTypeId);
static NLCheckedNodeId widening_if_condition(const NLCheckedFragment *,
                                             NLCheckedNodeId, NLCheckedNodeId,
                                             V0Program *, NLCheckedNodeId[2]);
static bool scalar_if_prefix(const NLCheckedFragment *, NLCheckedNodeId,
                             const NLCheckedNodeId[2], NLCheckedNodeId,
                             const V0Program *, ScalarIfPrefix *, bool *);
static bool widening_if_unit_use(const NLCheckedFragment *, NLCheckedNodeId,
                                 NLCheckedNodeId, const V0Program *, bool *);
static bool widening_if_copy_of(const NLCheckedFragment *, NLCheckedNodeId,
                                NLCheckedNodeId, NLTypeId);
static bool widening_if_scalar_use(const NLCheckedFragment *, NLCheckedNodeId,
                                   NLCheckedNodeId, const V0Program *,
                                   ScalarIfPrefix *, bool *);

static bool ordinary_entry_body(const NLCheckedFragment *f, const V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    return !p->u8_export && c && c->functions && p->entry_function &&
           p->entry_function <= c->function_count &&
           f->body_owner == c->functions[p->entry_function - 1].body;
}

static bool ordinary_scalar_entry(const NLCheckedFragment *f,
                                  const V0Program *p)
{
    return !p->aggregate && ordinary_entry_body(f, p);
}

static bool copy_if_unit_return(const NLCheckedFragment *f,
                                const NLCheckedNodeView *v, const V0Program *p)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    const NLCheckedNodeView *unit = nl_checked_node_view(f, v->initializer);
    const NLControlExitView *exit = nl_control_exit_view(f->exits, 0);
    return root && root->kind == NL_CHECKED_BLOCK && root->terminates &&
           !root->tail && !root->result_count &&
           root->returned.type == p->unit && !root->returned.value &&
           !v->next_item && v->terminates && !v->result_count &&
           v->returned.type == p->unit && !v->returned.value && unit &&
           unit->kind == NL_CHECKED_UNIT && unit->type == p->unit &&
           !unit->result_count && nl_control_exits_count(f->exits) == 1 &&
           exit && exit->state &&
           nl_control_exits_only_return(f->exits, f->function_target) &&
           exit->count == 1 && exit->values[0].type == p->unit &&
           !exit->values[0].value;
}

/* CHECK omits unreachable suffixes. Keep the residual profile limited to a
 * Return that also ends the registered source body. */
static bool copy_if_source_ends_at_return(const NLCheckedFragment *f,
                                          const NLCheckedNodeView *ret)
{
    const NLSyntaxView *block =
        f->body_owner
            ? nl_syntax_node_view(nl_syntax_tree_root(f->body_owner->syntax))
            : NULL;
    if (!block || block->kind != NL_SYNTAX_BLOCK || block->data.block.tail)
        return false;
    const NLSyntaxNode *item = block->data.block.items;
    while (nl_syntax_next_argument(item))
        item = nl_syntax_next_argument(item);
    const NLSyntaxView *last = nl_syntax_node_view(item);
    return last && last->kind == NL_SYNTAX_RETURN &&
           last->span.start_byte == ret->span.start_byte &&
           last->span.end_byte == ret->span.end_byte;
}

static bool copy_if_source_is(const NLSource *source, NLToken token,
                              const char *expected)
{
    NLSourceView text;
    return nl_source_view(source, token.span, &text) &&
           text.length == strlen(expected) &&
           memcmp(text.bytes, expected, text.length) == 0;
}

static bool copy_if_source_take(const NLSource *source, NLLexer *lexer,
                                NLToken *token, const char *expected)
{
    return copy_if_source_is(source, *token, expected) &&
           nl_lexer_next(lexer, token) == NL_LEX_TOKEN;
}

/* Read the source-mode tokens at the checked IF, condition and arm spans.
 * The checked graph supplies all values and origin evidence. */
static bool copy_if_literal_source(const NLSource *source,
                                   NLSourceSpan selection,
                                   NLSourceSpan condition,
                                   const NLSourceSpan arms[2],
                                   const NLCheckedNodeView *const literals[2])
{
    NLLexer lexer;
    NLToken token;
    NLLexResult status;
    if (!nl_lexer_init_source(&lexer, source))
        return false;
    do {
        status = nl_lexer_next(&lexer, &token);
    } while (status == NL_LEX_TOKEN &&
             token.span.start_byte < selection.start_byte);
    if (status != NL_LEX_TOKEN ||
        token.span.start_byte != selection.start_byte ||
        !copy_if_source_take(source, &lexer, &token, "if") ||
        !copy_if_source_take(source, &lexer, &token, "(") ||
        token.span.start_byte != condition.start_byte)
        return false;
    while (token.span.end_byte < condition.end_byte)
        if (nl_lexer_next(&lexer, &token) != NL_LEX_TOKEN)
            return false;
    if (token.span.end_byte != condition.end_byte ||
        nl_lexer_next(&lexer, &token) != NL_LEX_TOKEN ||
        !copy_if_source_take(source, &lexer, &token, ")"))
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedNodeView *literal = literals[a];
        NLSourceView digits;
        if (token.span.start_byte != arms[a].start_byte ||
            !copy_if_source_take(source, &lexer, &token, "{") ||
            token.span.start_byte != literal->span.start_byte ||
            !copy_if_source_take(source, &lexer, &token, "u8") ||
            !copy_if_source_take(source, &lexer, &token, "(") ||
            token.kind != NL_TOKEN_DIGITS ||
            !nl_source_view(source, token.span, &digits) ||
            !copy_if_decimal_matches(digits, UINT8_MAX,
                                     literal->scalar_result.value) ||
            nl_lexer_next(&lexer, &token) != NL_LEX_TOKEN ||
            token.span.end_byte != literal->span.end_byte ||
            !copy_if_source_take(source, &lexer, &token, ")") ||
            token.span.end_byte != arms[a].end_byte ||
            !copy_if_source_is(source, token, "}"))
            return false;
        if (a == 0 && (nl_lexer_next(&lexer, &token) != NL_LEX_TOKEN ||
                       !copy_if_source_take(source, &lexer, &token, "else")))
            return false;
    }
    return token.span.end_byte == selection.end_byte;
}

/* The condition and its call frame are already authenticated. An ordered
 * two-quantity predicate compares its actuals through the two formals. A
 * unary Bool relay instead receives the caller's named comparison result. */
static bool copy_if_residual_operand(const NLCheckedFragment *f,
                                     const NLCheckedNodeView *comparison,
                                     NLCheckedNodeId subtraction,
                                     NLTypeId boolean, NLTypeId usize)
{
    const bool call = comparison->kind == NL_CHECKED_REGISTERED_CALL;
    const bool two_quantities = call && comparison->argument_count == 2;
    if (call && !two_quantities)
        comparison = nl_checked_node_view(
            f, v1_named_copy_source(f, comparison->first_argument, boolean));
    if (comparison == NULL ||
        (!two_quantities &&
         !nl_checked_usize_comparison_kind(comparison->kind)))
        return false;
    const NLCheckedNodeId left = comparison->first_argument;
    const NLCheckedNodeView *operand = nl_checked_node_view(f, left);
    if (operand == NULL)
        return false;
    const NLCheckedNodeId right = operand->next_argument;
    return (left != subtraction &&
            v1_named_copy_source(f, left, usize) == subtraction) ||
           (right != subtraction &&
            v1_named_copy_source(f, right, usize) == subtraction);
}

static bool copy_if_selection(const NLCheckedFragment *f, NLCheckedNodeId id,
                              const NLCheckedIfParts *control, V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *v = control->choice;
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (v->normal_arms != 2 || v->has_scalar_result || v->type != p->u8 ||
        v->result_count != 1 || v->results[0].type != v->type ||
        !bool_root_value(f, id) || c->domain_count != 0 ||
        c->region_count != 0 || c->occurrence_count != 0 ||
        p->scalar_depth != 0)
        return false;
    const NLTypeId type = v->type;
    const bool paired = p->aggregate != 0;
    const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    const NLCheckedNodeView *cond = control->condition;
    NLCheckedNodeId producers[2] = {0};
    const NLCheckedNodeId widened =
        paired ? 0 : widening_if_condition(f, v->initializer, id, p, producers);
    const NLCheckedNodeId source =
        paired || widened ? 0
                          : v1_named_copy_source(f, v->initializer, boolean);
    const NLCheckedNodeView *candidate = nl_checked_node_view(f, source);
    const NLCheckedNodeId bool_call =
        candidate && candidate->kind == NL_CHECKED_REGISTERED_CALL &&
                candidate->type == boolean
            ? source
            : 0;
    if (bool_call)
        producers[0] = bool_call;
    NLSemanticValueView cv, origin_value, result;
    const bool direct_comparison =
        cond && nl_checked_usize_comparison_kind(cond->kind) &&
        (cond->kind != NL_CHECKED_USIZE_LESS_THAN ||
         ordinary_scalar_entry(f, p));
    const bool direct =
        direct_comparison || (cond && bool_call == v->initializer);
    const NLCheckedNodeId origin = widened     ? widened
                                   : bool_call ? bool_call
                                   : direct
                                       ? v->initializer
                                       : bool_source_origin(f, v->initializer);
    const NLCheckedNodeView *from = nl_checked_node_view(f, origin);
    if (cond == NULL || from == NULL || v->initializer >= id ||
        cond->result_count != 1 || cond->type != boolean ||
        (!widened && !boolean_scalar_at(f, origin, p, direct ? id : 0)) ||
        !nl_semantic_value_view(c, cond->results[0].value, &cv) ||
        !nl_semantic_value_view(c, from->results[0].value, &origin_value) ||
        !copy_if_plain(cv, from->type) || (!widened && !cv.scalar_known) ||
        cv.scalar_known != origin_value.scalar_known ||
        cv.scalar_value != origin_value.scalar_value ||
        (origin != v->initializer &&
         cond->results[0].value <= from->results[0].value) ||
        v->results[0].value != cond->results[0].value + 1 ||
        !nl_semantic_value_view(c, v->results[0].value, &result) ||
        !copy_if_plain(result, type) || result.scalar_known ||
        result.carrier != NL_CARRIER_ENDED || result.owner_place != 0 ||
        result.scalar_value != 0)
        return false;
    size_t scalars = 0, bindings = 0;
    bool body_values[NL_SEMANTIC_MAX_ENTRIES] = {false};
    ScalarIfPrefix prefix = {0};
    NLCheckedNodeId scalar_call = 0;
    bool residual = false;
    size_t calls = 0;
    if (c->value_count >= NL_SEMANTIC_MAX_ENTRIES)
        return false;
    if (widened || bool_call) {
        if (!scalar_if_prefix(f, id, producers, bool_call, p, &prefix,
                              body_values))
            return false;
        bindings = prefix.bindings;
    } else {
        for (size_t i = 0; i < f->count; ++i)
            if (f->nodes[i].kind == NL_CHECKED_BINDING &&
                f->nodes[i].span.end_byte <= v->span.start_byte)
                ++bindings;
    }
    size_t pair_fields = 2;
    if (paired && !copy_if_pair_frame(f, id, p, bindings)) {
        if (!copy_if_two_pair_frame(f, id, p, bindings))
            return false;
        pair_fields = 4;
    }
    if (!paired && c->scope_count != 0)
        return false;
    for (size_t i = 0; !paired && i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        switch (n->kind) {
        case NL_CHECKED_BINDING:
            break;
        case NL_CHECKED_BLOCK:
        case NL_CHECKED_STATEMENT:
        case NL_CHECKED_RECEIVER:
        case NL_CHECKED_UNIT:
            break;
        case NL_CHECKED_RETURN:
            if ((!widened &&
                 !(residual && copy_if_source_ends_at_return(f, n))) ||
                !copy_if_unit_return(f, n, p))
                return false;
            break;
        case NL_CHECKED_REGISTERED_CALL: {
            if (bool_call) {
                if (i + 1 != bool_call)
                    return false;
                break;
            }
            if (widened) {
                if (i + 1 == prefix.seed || i + 1 == producers[0] ||
                    i + 1 == producers[1])
                    break;
                if (++calls > 1)
                    return false;
                if (n->type == p->unit) {
                    if (!widening_if_unit_use(f, id, i + 1, p, body_values))
                        return false;
                } else {
                    if (!widening_if_scalar_use(f, id, i + 1, p, &prefix,
                                                body_values))
                        return false;
                    scalar_call = i + 1;
                }
                break;
            }
            if (++calls > 1 || !copy_if_u8(f, i + 1, id, p))
                return false;
            const NLCheckedFragment *body = nl_checked_call_body(f, i + 1);
            /* Existing call validation authenticates this retained body.
             * Account its fresh Copy results, not the caller actual twice. */
            for (size_t j = 1; j <= nl_checked_node_count(body); ++j) {
                const NLCheckedNodeView *b = nl_checked_node_view(body, j);
                NLSemanticValueView value;
                if (b->kind == NL_CHECKED_REGISTERED_CALL)
                    return false;
                if (b->result_count == 0)
                    continue;
                const NLValueId v = b->results[0].value;
                if (b->result_count != 1 || v == 0 || v > c->value_count ||
                    !nl_semantic_value_view(c, v, &value) ||
                    !copy_if_plain(value, p->u8) ||
                    value.carrier != NL_CARRIER_ENDED || value.owner_place)
                    return false;
                body_values[v] = true;
            }
            break;
        }
        case NL_CHECKED_IF:
            if (i + 1 != id)
                return false;
            /* fall through */
        case NL_CHECKED_U8_LITERAL:
        case NL_CHECKED_USIZE_LITERAL:
        case NL_CHECKED_USIZE_EQUALITY:
        case NL_CHECKED_USIZE_COMPARISON:
        /* The existing bool-origin and operand checks also authenticate <. */
        case NL_CHECKED_USIZE_LESS_THAN:
        case NL_CHECKED_IDENTIFIER:
        case NL_CHECKED_USIZE_SUBTRACTION:
        case NL_CHECKED_NUMERIC_CONVERSION: {
            if (n->kind == NL_CHECKED_NUMERIC_CONVERSION &&
                i + 1 != producers[0] && i + 1 != producers[1])
                return false;
            if (n->kind == NL_CHECKED_USIZE_SUBTRACTION) {
                if (residual || widened || !ordinary_scalar_entry(f, p) ||
                    !copy_if_residual_operand(f, from, i + 1, boolean, usize) ||
                    !nl_checked_usize_subtraction_valid(f, i + 1, NULL))
                    return false;
                residual = true;
            }
            NLSemanticValueView value;
            ++scalars;
            while (scalars <= c->value_count && body_values[scalars])
                ++scalars;
            if (n->result_count != 1 || n->results[0].value != scalars ||
                !nl_semantic_value_view(c, scalars, &value) ||
                !copy_if_plain(value, n->type) ||
                value.carrier != NL_CARRIER_ENDED || value.owner_place != 0 ||
                n->results[0].type != n->type ||
                (n->type != p->u8 && n->type != boolean && n->type != usize) ||
                (widened && n->kind == NL_CHECKED_IDENTIFIER &&
                 !widening_copy_initializer(f, i + 1, n->type)))
                return false;
            if (n->type == p->u8 &&
                !(scalar_call &&
                  widening_if_copy_of(f, i + 1, scalar_call, p->u8)) &&
                !copy_if_u8(f, i + 1, id, p)) {
                NLCheckedNodeId source = widened ? i + 1 : 0;
                while (source && source != prefix.seed)
                    source = widening_copy_initializer(f, source, p->u8);
                if (!source || source != prefix.seed)
                    return false;
            }
            break;
        }
        default:
            return false;
        }
    }
    while (!paired && scalars < c->value_count && body_values[scalars + 1])
        ++scalars;
    if (!paired && scalars != c->value_count)
        return false;
    const NLCheckedFragment *arms[2] = {control->arms[0].fragment,
                                        control->arms[1].fragment};
    if (!paired &&
        !copy_if_prefix(f, arms, v, cond->results[0].value, bindings, p,
                        widened || bool_call ? prefix.ended : NULL))
        return false;
    /* Select the token route for the pair. An arm-local or named value in
     * either u8 arm keeps both arms on the existing source checks. */
    bool direct_u8 = !widened && ordinary_scalar_entry(f, p);
    const NLCheckedNodeView *tails[2];
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedNodeView *block = control->arms[a].block;
        tails[a] = nl_checked_node_view(arms[a], block->tail);
        if (direct_u8)
            direct_u8 = block->item_count == 0 && tails[a] &&
                        tails[a]->kind == NL_CHECKED_U8_LITERAL;
    }
    NLSourceSpan spans[2];
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = arms[a];
        const NLCheckedNodeView *ar = control->arms[a].root;
        const NLCheckedNodeView *block = control->arms[a].block;
        const NLCheckedNodeView *tail = tails[a];
        NLSemanticValueView value;
        size_t locals = 0;
        if (!copy_if_arm_local_places(f, id, arm, bindings,
                                      bindings + (paired ? pair_fields : 0), p,
                                      &locals))
            return false;
        if (arm->count != 3 + 3 * locals || tail == NULL ||
            (widened && tail->kind != NL_CHECKED_U8_LITERAL) ||
            ar->terminates || ar->type != type || ar->result_count != 1 ||
            ar->results[0].type != type || ar->has_scalar_result ||
            (locals == 0 && block->first_item != 0) ||
            block->item_count != locals || block->terminates ||
            block->type != type || block->result_count != 1 ||
            block->results[0].type != type || block->has_scalar_result ||
            block == tail || ar == block || ar == tail ||
            ar->results[0].value != tail->results[0].value ||
            block->results[0].value != tail->results[0].value ||
            tail->result_count != 1 || tail->type != type || tail->terminates ||
            tail->results[0].type != type || tail->initializer != 0 ||
            tail->argument_count != 0 || tail->first_argument != 0 ||
            tail->next_argument != 0 ||
            tail->results[0].value != cond->results[0].value + 1 + locals ||
            ar->span.start_byte != block->span.start_byte ||
            ar->span.end_byte != block->span.end_byte ||
            !nl_semantic_value_view(nl_checked_context(arm),
                                    tail->results[0].value, &value) ||
            !copy_if_plain(value, type) || !value.scalar_known ||
            value.scalar_value > UINT8_MAX ||
            value.carrier != NL_CARRIER_LOOSE || value.owner_place != 0 ||
            (!direct_u8 &&
             ((locals == 0 &&
               !copy_if_gap(nl_checked_source(f), block->span.start_byte,
                            tail->span.start_byte, "{")) ||
              !copy_if_gap(nl_checked_source(f), tail->span.end_byte,
                           block->span.end_byte, "}"))))
            return false;
        spans[a] = ar->span;
        if (locals != 0)
            continue; /* Complete local graph/value/scope was checked above. */
        if (direct_u8) {
            if (!copy_if_literal_value_at(nl_checked_context(arm), tail,
                                          NL_CHECKED_U8_LITERAL, UINT8_MAX))
                return false;
        } else if (tail->kind == NL_CHECKED_U8_LITERAL) {
            if (!copy_if_literal(arm, tail))
                return false;
        } else {
            if (tail->kind != NL_CHECKED_IDENTIFIER ||
                tail->value_use != NL_VALUE_COPIED ||
                tail->span.start_byte != tail->name.start_byte ||
                tail->span.end_byte != tail->name.end_byte ||
                tail->symbol == 0 || tail->symbol > bindings)
                return false;
            const NLCheckedNodeView *declaration = NULL;
            for (size_t j = 0; j < f->count; ++j)
                if (f->nodes[j].kind == NL_CHECKED_BINDING &&
                    f->nodes[j].symbol == tail->symbol &&
                    f->nodes[j].span.end_byte <= v->span.start_byte)
                    declaration = &f->nodes[j];
            const NLCheckedNodeView *receiver =
                declaration == NULL
                    ? NULL
                    : nl_checked_node_view(f, declaration->first_argument);
            const NLCheckedNodeView *init =
                declaration == NULL
                    ? NULL
                    : nl_checked_node_view(f, declaration->initializer);
            NLSourceView use, name;
            NLSemanticValueView original;
            if (receiver == NULL || init == NULL ||
                receiver->kind != NL_CHECKED_RECEIVER ||
                receiver->symbol != tail->symbol || receiver->type != p->u8 ||
                !copy_if_u8(f, declaration->initializer, id, p) ||
                !nl_semantic_value_view(c, init->results[0].value, &original) ||
                !original.scalar_known ||
                original.scalar_value != value.scalar_value ||
                !nl_source_view(nl_checked_source(f), tail->name, &use) ||
                !nl_source_view(nl_checked_source(f), receiver->name, &name) ||
                use.length == 0 || use.length != name.length ||
                memcmp(use.bytes, name.bytes, use.length) != 0)
                return false;
        }
    }
    if (direct_u8)
        return copy_if_literal_source(nl_checked_source(f), v->span, cond->span,
                                      spans, tails);
    return copy_if_gap(nl_checked_source(f), v->span.start_byte,
                       cond->span.start_byte, "if(") &&
           copy_if_gap(nl_checked_source(f), cond->span.end_byte,
                       spans[0].start_byte, ")") &&
           copy_if_gap(nl_checked_source(f), spans[0].end_byte,
                       spans[1].start_byte, "else") &&
           spans[1].end_byte == v->span.end_byte;
}

/* Only one flat two-u8 nominal representation. The associated checked
 * context supplies semantic shape facts; no names or layout are consulted. */
static bool avs_shape(const NLCheckedFragment *fragment, NLTypeId type,
                      V0Program *program)
{
    if ((program->aggregate != 0 && program->aggregate != type) ||
        !nl_c17_pair_type(nl_checked_context(fragment), type, program->u8))
        return false;
    program->aggregate = type;
    return true;
}

static bool avs_construction(const NLCheckedFragment *fragment,
                             NLCheckedNodeId id, V0Program *program)
{
    const NLCheckedNodeView *aggregate = nl_checked_node_view(fragment, id);
    if (aggregate == NULL || aggregate->kind != NL_CHECKED_AGGREGATE ||
        aggregate->result_count != 1 || aggregate->argument_count != 2 ||
        !avs_shape(fragment, aggregate->type, program))
        return false;
    bool seen[2] = {false, false};
    NLCheckedNodeId field = aggregate->first_argument;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(fragment, field);
        if (v == NULL || v->kind != NL_CHECKED_AGGREGATE_FIELD ||
            v->field_index >= 2 || seen[v->field_index] ||
            v->type != program->u8 ||
            !v1_scalar(fragment, v->initializer, program))
            return false;
        seen[v->field_index] = true;
        field = v->next_argument;
    }
    return field == 0;
}

static bool avs_destructuring(const NLCheckedFragment *fragment,
                              const NLCheckedNodeView *binding,
                              V0Program *program)
{
    const NLCheckedNodeView *rhs =
        nl_checked_node_view(fragment, binding->initializer);
    if (binding->argument_count != 2 || rhs == NULL ||
        rhs->kind != NL_CHECKED_IDENTIFIER ||
        rhs->value_use != NL_VALUE_COPIED || rhs->result_count != 1 ||
        rhs->symbol == 0 || !avs_shape(fragment, rhs->type, program))
        return false;
    bool local = false;
    for (size_t i = 1; i <= nl_checked_node_count(fragment); ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(fragment, i);
        const NLCheckedNodeView *r =
            v == NULL ? NULL
                      : nl_checked_node_view(fragment, v->first_argument);
        if (v != NULL && v->kind == NL_CHECKED_BINDING &&
            v->symbol == rhs->symbol && r != NULL && r->type == rhs->type)
            local = true;
    }
    if (!local)
        return false;
    bool seen[2] = {false, false};
    NLCheckedNodeId receiver = binding->first_argument;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *v = nl_checked_node_view(fragment, receiver);
        if (v == NULL || v->kind != NL_CHECKED_RECEIVER || v->symbol == 0 ||
            v->type != program->u8 || v->field_index >= 2 ||
            seen[v->field_index])
            return false;
        seen[v->field_index] = true;
        receiver = v->next_argument;
    }
    return receiver == 0;
}

static bool v1_emit_scalar(FILE *stream, const NLCheckedNodeView *value)
{
    if (value->kind == NL_CHECKED_U8_LITERAL)
        return fprintf(stream, "%zu", value->scalar_result.value) >= 0;
    if (value->kind == NL_CHECKED_USIZE_LITERAL)
        return fprintf(stream, "((size_t)UINTMAX_C(%zu))",
                       value->scalar_result.value) >= 0;
    if (value->kind == NL_CHECKED_IDENTIFIER)
        return fprintf(stream, "nl_local_%zu", value->symbol) >= 0;
    if (value->kind == NL_CHECKED_FIELD_READ)
        return fprintf(stream, "nl_local_%zu.f%zu", value->field.base,
                       value->field.index) >= 0;
    return false;
}

static bool emit_quantity_bool(FILE *stream, const NLCheckedFragment *f,
                               const NLCheckedNodeView *value)
{
    if (value->kind == NL_CHECKED_USIZE_COMPARISON) {
        const char *op = nl_comparison_spelling(
            nl_checked_usize_comparison(nl_checked_source(f), value));
        return op &&
               fprintf(stream, "(nl_cmp_left_%zu %s nl_cmp_right_%zu)",
                       value->first_argument, op, value->first_argument) >= 0;
    }
    if (value->kind != NL_CHECKED_USIZE_EQUALITY &&
        value->kind != NL_CHECKED_USIZE_LESS_THAN &&
        value->kind != NL_CHECKED_USIZE_ADDITION &&
        value->kind != NL_CHECKED_USIZE_SUBTRACTION &&
        value->kind != NL_CHECKED_USIZE_MULTIPLICATION)
        return v1_emit_scalar(stream, value);
    if (value->kind == NL_CHECKED_USIZE_LESS_THAN)
        return fprintf(stream, "(nl_less_left_%zu < nl_less_right_%zu)",
                       value->first_argument, value->first_argument) >= 0;
    if (value->kind == NL_CHECKED_USIZE_MULTIPLICATION)
        return fprintf(stream, "(nl_mul_left_%zu * nl_mul_right_%zu)",
                       value->first_argument, value->first_argument) >= 0;
    const NLCheckedNodeView *left =
        nl_checked_node_view(f, value->first_argument);
    const NLCheckedNodeView *right =
        nl_checked_node_view(f, left->next_argument);
    return fputc('(', stream) != EOF && v1_emit_scalar(stream, left) &&
           fputs(value->kind == NL_CHECKED_USIZE_ADDITION      ? " + "
                 : value->kind == NL_CHECKED_USIZE_SUBTRACTION ? " - "
                                                               : " == ",
                 stream) >= 0 &&
           v1_emit_scalar(stream, right) && fputc(')', stream) != EOF;
}

static bool v0_validate_node(const NLCheckedFragment *, NLCheckedNodeId,
                             V0Program *);

/* Bounded capability lowering is authorized by completed checked loans.
 * This lookup finds C carrier names only, never proves pointer safety. */
static bool gate_ref_type(const NLCheckedFragment *f, NLTypeId id,
                          NLAccessSyntax access, const V0Program *p)
{
    return nl_c17_scalar_ref(nl_checked_context(f), id, p->u8, access);
}
static bool gate_type(const NLCheckedFragment *f, NLTypeId id,
                      NLSemanticTypeKind kind, const V0Program *p)
{
    NLSemanticTypeView t;
    if (kind == NL_TYPE_REF)
        return gate_ref_type(f, id, NL_ACCESS_READ, p);
    return nl_semantic_type_view(nl_checked_context(f), id, &t) &&
           t.kind == kind && t.target == p->u8;
}
static bool gate_identifier(const NLCheckedFragment *f,
                            const NLCheckedNodeView *v, const V0Program *p)
{
    if (v == NULL || v->kind != NL_CHECKED_IDENTIFIER || v->symbol == 0 ||
        v->value_use != NL_VALUE_COPIED || v->result_count != 1)
        return false;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, i);
        if (n->kind == NL_CHECKED_LOAN_HEADER && n->loan.implicit_local &&
            n->loan.body_nonescape_proved && n->loan.ref_symbol == v->symbol &&
            gate_ref_type(f, v->type, n->loan.access, p))
            return true;
        if (gate_type(f, v->type, NL_TYPE_PTR, p) &&
            n->kind == NL_CHECKED_RECEIVER && n->symbol == v->symbol &&
            n->type == v->type)
            return true;
    }
    return false;
}
static bool gate_ptr(const NLCheckedFragment *f, NLCheckedNodeId id,
                     const V0Program *p)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    if (v == NULL || !gate_type(f, v->type, NL_TYPE_PTR, p) ||
        v->result_count != 1)
        return false;
    if (v->kind == NL_CHECKED_IDENTIFIER)
        return gate_identifier(f, v, p);
    const NLCheckedNodeView *arg = nl_checked_node_view(f, v->first_argument);
    return v->kind == NL_CHECKED_PTR_FROM_REF && v->argument_count == 1 &&
           v->has_reference_result && v->reference_result.scope == 0 &&
           v->reference_result.provenance == NL_PROVENANCE_VALID &&
           gate_identifier(f, arg, p) &&
           gate_ref_type(f, arg->type, NL_ACCESS_READ, p);
}

static bool address_name(const NLCheckedNodeView *v, NLTypeId addr)
{
    return v != NULL && v->kind == NL_CHECKED_IDENTIFIER && v->symbol != 0 &&
           v->type == addr && v->result_count == 1 &&
           v->results[0].type == addr && v->value_use == NL_VALUE_COPIED &&
           !v->has_reference_result;
}

static bool address_scalar_view(const NLSemanticContext *c,
                                const NLCheckedNodeView *node,
                                NLSemanticValueView *value)
{
    return node != NULL && node->result_count == 1 &&
           node->results[0].type == node->type && !node->has_reference_result &&
           nl_semantic_value_view(c, node->results[0].value, value) &&
           value->type == node->type &&
           value->dependencies == NL_DEPENDENCY_FREE &&
           !value->value_dependency_count && !value->reference.place &&
           !value->reference_count;
}

static bool octet_owned_entry(const NLCheckedFragment *f, const V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    return c && c->functions && !p->u8_export && p->entry_function &&
           p->entry_function <= c->function_count && f->body_owner &&
           f->body_owner == c->functions[p->entry_function - 1].body &&
           f->h_origin && nl_h_custody_borrow_valid(f);
}

static bool octet_record_entry(const NLCheckedFragment *f, const V0Program *p)
{
    return p->aggregate && octet_owned_entry(f, p);
}

/* The root binding walk has already admitted the earlier declaration. In a
 * decoder, the only other source of a byte is the exact invocation formal. */
static bool octet_byte_copy(const NLCheckedFragment *f, NLCheckedNodeId id,
                            NLSymbolId formal)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    if (widening_copy_initializer(f, id, byte))
        return true;
    const NLCheckedNodeView *use = nl_checked_node_view(f, id);
    if (!formal || formal > c->binding_count || !address_name(use, byte) ||
        use->symbol != formal)
        return false;
    const NLBindingEntry *binding = &c->bindings[formal - 1];
    NLSemanticValueView copied, original;
    return binding->hidden && binding->view.type == byte &&
           predicate_name(f, use->name, binding->name) &&
           address_scalar_view(c, use, &copied) &&
           nl_semantic_value_view(c, binding->view.value, &original) &&
           original.type == byte &&
           copied.scalar_known == original.scalar_known &&
           copied.scalar_value == original.scalar_value;
}

static bool gate_numeric_conversion_in(const NLCheckedFragment *f,
                                       NLCheckedNodeId id, V0Program *p,
                                       NLSymbolId byte_formal)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    if (!v || v->kind != NL_CHECKED_NUMERIC_CONVERSION ||
        v->argument_count != 1 || v->first_argument >= id ||
        !bool_root_value(f, id))
        return false;
    const NLCheckedNodeView *operand =
        nl_checked_node_view(f, v->first_argument);
    const NLSemanticContext *c = nl_checked_context(f);
    NLSemanticValueView input, result;
    NLSemanticTypeView source, target;
    if (!operand || operand->next_argument ||
        !address_scalar_view(c, operand, &input) ||
        !address_scalar_view(c, v, &result) ||
        input.scalar_known != result.scalar_known ||
        input.scalar_value != result.scalar_value || !v->has_scalar_result ||
        v->scalar_result.known != result.scalar_known ||
        v->scalar_result.type != v->type ||
        v->scalar_result.value != result.scalar_value ||
        !nl_semantic_type_view(c, operand->type, &source) ||
        !nl_semantic_type_view(c, v->type, &target))
        return false;
    const bool octet = nl_byte_u8_conversion_pair(source.kind, target.kind);
    bool record = octet && octet_record_entry(f, p);
    if (byte_formal) {
        if (!octet || source.kind != NL_TYPE_BYTE ||
            !octet_byte_copy(f, v->first_argument, byte_formal))
            return false;
    } else if (record && source.kind == NL_TYPE_U8 &&
               operand->kind == NL_CHECKED_FIELD_READ) {
        if (!v1_scalar(f, v->first_argument, p))
            return false;
    } else if (octet && source.kind == NL_TYPE_U8 &&
               operand->kind == NL_CHECKED_REGISTERED_CALL &&
               !operand->argument_count) {
        /* The retained leaf uses the same Copy-body replay as a named
         * reader call, with the actual result delivered to this operand. */
        NLCopyBodyView proof;
        if (!octet_owned_entry(f, p) ||
            !nl_checked_copy_body_view(f, v->first_argument, &proof) ||
            !proof.body || proof.body->body_count || proof.body->arm_count ||
            proof.result.type != p->u8 ||
            proof.result.value != operand->results[0].value ||
            !v0_validate_call(f, v->first_argument, p) || !p->aggregate)
            return false;
        record = true;
    } else if (!address_name(operand, operand->type) ||
               !(record ? widening_copy_initializer(f, v->first_argument,
                                                    operand->type)
                        : bool_source_origin(f, v->first_argument))) {
        return false;
    }
    if (input.scalar_known
            ? !nl_scalar_conversion_fits(source.kind, target.kind,
                                         input.scalar_value)
            : (input.scalar_value ||
               (!byte_formal && !record &&
                !nl_numeric_runtime_widening(source.kind, target.kind))))
        return false;
    if (nl_ordinary_integer_conversion(f, c, v)) {
        /* The selected consumer admits a materialized input. The cast
         * itself must also satisfy the common conversion verifier. */
        const NLCheckStatus status = nl_integer_conversion_validate(f, id, f);
        if (status != NL_CHECK_OK) {
            if (status == NL_CHECK_OUT_OF_MEMORY ||
                status == NL_CHECK_RESOURCE_LIMIT)
                p->copy_body_status = status;
            return false;
        }
    }
    p->uses_usize |=
        source.kind == NL_TYPE_USIZE || target.kind == NL_TYPE_USIZE;
    p->uses_uintptr |=
        source.kind == NL_TYPE_UINTPTR || target.kind == NL_TYPE_UINTPTR;
    return true;
}

static bool gate_numeric_conversion(const NLCheckedFragment *f,
                                    NLCheckedNodeId id, V0Program *p)
{
    return gate_numeric_conversion_in(f, id, p, 0);
}

static bool gate_address_data(const NLCheckedFragment *f,
                              const NLCheckedNodeView *v, V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId addr = nl_semantic_core_type(c, NL_TYPE_ADDR);
    const NLTypeId point = nl_semantic_core_type(c, NL_TYPE_UINTPTR);
    if (v->result_count != 1 || v->results[0].type != v->type ||
        v->has_reference_result)
        return false;
    if (address_name(v, addr))
        return true;
    if (point != 0 && address_name(v, point)) {
        p->uses_uintptr = true;
        return true;
    }
    const NLCheckedNodeView *first = nl_checked_node_view(f, v->first_argument);
    if (v->kind == NL_CHECKED_ADDR_FROM_PTR)
        return v->type == addr && v->argument_count == 1 && first != NULL &&
               first->kind == NL_CHECKED_IDENTIFIER && !first->next_argument &&
               gate_ptr(f, v->first_argument, p);
    if (point != 0 && v->kind == NL_CHECKED_ADDRESS_DATA_CONVERSION) {
        if (v->argument_count != 1 || first == NULL || first->next_argument)
            return false;
        const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
        NLSemanticValueView input, result;
        if (!address_name(first, first->type) ||
            !address_scalar_view(c, first, &input) ||
            !address_scalar_view(c, v, &result) ||
            input.scalar_known != result.scalar_known ||
            input.scalar_value != result.scalar_value)
            return false;
        if (!((v->type == addr && first->type == point) ||
              (v->type == point && first->type == addr) ||
              (v->type == point && first->type == usize && input.scalar_known &&
               nl_scalar_conversion_fits(NL_TYPE_USIZE, NL_TYPE_UINTPTR,
                                         input.scalar_value) &&
               quantity_scalar_impl(f, v->first_argument, p, false, NULL))))
            return false;
        p->uses_uintptr = true;
        return true;
    }
    const NLCheckedNodeView *second =
        first == NULL ? NULL : nl_checked_node_view(f, first->next_argument);
    if (point != 0 && nl_coordinate_operation(v->kind)) {
        const bool remainder = v->kind == NL_CHECKED_UINTPTR_REMAINDER;
        const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
        NLSemanticValueView a, b, output;
        if (v->type != (remainder ? usize : point) || v->argument_count != 2 ||
            !address_name(first, point) || !address_scalar_view(c, first, &a) ||
            !address_scalar_view(c, second, &b) || second->next_argument ||
            second->type != usize ||
            (remainder && second->kind != NL_CHECKED_USIZE_LITERAL) ||
            !quantity_scalar_impl(f, first->next_argument, p, false, NULL) ||
            !address_scalar_view(c, v, &output))
            return false;
        NLScalarValue expected = {.type = v->type};
        if (nl_coordinate_arithmetic(
                v->kind, (NLScalarValue){point, a.scalar_known, a.scalar_value},
                (NLScalarValue){usize, b.scalar_known, b.scalar_value},
                &expected) != NL_CHECK_OK ||
            output.scalar_known != expected.known ||
            output.scalar_value != expected.value)
            return false;
        p->uses_uintptr = true;
        return true;
    }
    const bool coordinate = v->kind == NL_CHECKED_UINTPTR_EQUALITY ||
                            v->kind == NL_CHECKED_UINTPTR_INEQUALITY;
    if ((!coordinate && v->kind != NL_CHECKED_ADDR_EQUALITY &&
         v->kind != NL_CHECKED_ADDR_INEQUALITY) ||
        (coordinate && point == 0))
        return false;
    const NLTypeId operand = coordinate ? point : addr;
    if (v->type != nl_semantic_core_type(c, NL_TYPE_BOOL) ||
        v->argument_count != 2 || !address_name(first, operand) ||
        !address_name(second, operand) || second->next_argument)
        return false;
    p->uses_uintptr |= coordinate;
    return true;
}
static bool gate_replace(const NLCheckedFragment *f, NLCheckedNodeId id,
                         const V0Program *p, NLSymbolId required_ref)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    if (v == NULL || v->kind != NL_CHECKED_REPLACE)
        return false;
    if (v->argument_count != 2 || v->result_count != 1)
        return false;
    if (v->type != p->u8 || v->results[0].type != p->u8)
        return false;
    if (v->field.present &&
        !nl_c17_field_change(f, nl_checked_context(f), v, p->aggregate, p->u8))
        return false;
    const NLCheckedNodeView *ref = nl_checked_node_view(f, v->first_argument);
    const NLCheckedNodeView *value =
        ref == NULL ? NULL : nl_checked_node_view(f, ref->next_argument);
    if (ref == NULL || value == NULL || ref->kind != NL_CHECKED_IDENTIFIER)
        return false;
    return (required_ref == 0 || ref->symbol == required_ref) &&
           gate_ref_type(f, ref->type, NL_ACCESS_WRITE, p) &&
           gate_identifier(f, ref, p) && v1_scalar(f, ref->next_argument, p);
}
static bool gate_loan(const NLCheckedFragment *f, const NLCheckedNodeView *v,
                      V0Program *p)
{
    const NLCheckedNodeView *body = nl_checked_node_view(f, v->initializer);
    const bool write = v->loan.access == NL_ACCESS_WRITE;
    if (!nl_c17_completed_loan(v, body))
        return false;
    if (v->field.present &&
        (!write || !bounded_field(f, &v->field, p) ||
         v->field.access != NL_ACCESS_WRITE ||
         v->loan.source != v->field.base || v->loan.place != v->field.child ||
         v->loan.incarnation != v->field.child_incarnation))
        return false;
    bool source_local = false;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *r = nl_checked_node_view(f, i);
        if (r->kind == NL_CHECKED_RECEIVER && r->symbol == v->loan.source &&
            (v->loan.from_ptr
                 ? gate_type(f, r->type, NL_TYPE_PTR, p)
                 : r->type == (v->field.present ? v->field.nominal : p->u8)))
            source_local = true;
    }
    if (!source_local)
        return false;
    if (v->result_count == 1) {
        const NLCheckedNodeView *tail = nl_checked_node_view(f, body->tail);
        if (v->results[0].value != body->results[0].value)
            return false;
        if (write) {
            if (!tail)
                return false;
            const bool forwarded = tail->kind == NL_CHECKED_IDENTIFIER;
            if (forwarded &&
                (!v->field.present || !v1_scalar(f, body->tail, p)))
                return false;
            const NLCheckedNodeId producer =
                forwarded ? copy_origin(f, body->tail) : body->tail;
            const NLCheckedNodeView *value = nl_checked_node_view(f, producer);
            if (!value)
                return false;
            if (value->kind == NL_CHECKED_REGISTERED_CALL) {
                NLCopyBodyParameters parameters;
                if (!nl_checked_copy_body_parameters(f, producer,
                                                     &parameters) ||
                    nl_checked_node_view(f, parameters.loan) != v ||
                    parameters.field.child != v->loan.place)
                    return false;
                const NLCheckedNodeView *actual =
                    nl_checked_node_view(f, parameters.arguments[0]);
                if (!actual)
                    return false;
                /* Only the legacy direct-tail path admits a Copy of the
                 * ref binder. Its replay checks that entire prefix. */
                if (actual->symbol != v->loan.ref_symbol)
                    return !forwarded && v0_validate_call(f, producer, p);
                /* The block validates the call where it executes, as a
                 * binding initializer or an immediate tail. */
            } else if (forwarded ||
                       !gate_replace(f, body->tail, p, v->loan.ref_symbol))
                return false;
        } else if (!gate_ptr(f, body->tail, p) || tail == NULL ||
                   !tail->has_reference_result ||
                   tail->reference_result.place != v->loan.place ||
                   tail->reference_result.incarnation != v->loan.incarnation) {
            return false;
        }
        /* Keep the read C profile to the loan's outer root. A valid persistent
         * token for a body-local ended root must not become an indeterminate
         * C pointer read; richer token representation is a later slice. */
    }
    if (v->result_count == 0 && v->type != p->unit)
        return false;
    return v0_validate_node(f, v->initializer, p);
}

/* No Pair memory phi: both pure arms retain the identical source-issued
 * entry frame. The only Change is a later scoped write. This read-only
 * consumer couples existing IF lineage to existing fixed-field evidence;
 * it neither replays source nor creates facts/permissions. */
static bool copy_if_pair_frame(const NLCheckedFragment *f, NLCheckedNodeId id,
                               V0Program *p, size_t bindings)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    const NLCheckedNodeView *cond =
        nl_checked_node_view(f, choice->initializer);
    const NLCheckedNodeView *aggregate = NULL, *declaration = NULL;
    const NLCheckedNodeView *loan = NULL, *write = NULL, *reads[2] = {0};
    size_t call_bindings = 0;
    const NLCheckedFragment *arms[2] = {nl_checked_if_arm(f, id, 0),
                                        nl_checked_if_arm(f, id, 1)};
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    if (arms[0] == NULL || arms[1] == NULL || arms[0] == arms[1] ||
        root == NULL || root->kind != NL_CHECKED_BLOCK || c->scope_count != 1 ||
        c->scopes[0].active || c->scopes[0].parent != 0 ||
        nl_sem_validate(c) != NL_CHECK_OK)
        return false;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        switch (n->kind) {
        case NL_CHECKED_REGISTERED_CALL: {
            if (call_bindings != 0 ||
                n->span.start_byte <= choice->span.end_byte ||
                !copy_if_u8(f, i + 1, id, p))
                return false;
            const NLCheckedFragment *body = nl_checked_call_body(f, i + 1);
            call_bindings = 1; /* authenticated fresh formal */
            for (size_t j = 1; j <= nl_checked_node_count(body); ++j) {
                const NLCheckedNodeView *b = nl_checked_node_view(body, j);
                if (b->kind == NL_CHECKED_REGISTERED_CALL)
                    return false;
                if (b->kind == NL_CHECKED_BINDING)
                    ++call_bindings;
            }
            break;
        }
        case NL_CHECKED_AGGREGATE:
            if (aggregate != NULL ||
                n->span.end_byte >= choice->span.start_byte ||
                !avs_construction(f, i + 1, p))
                return false;
            aggregate = n;
            break;
        case NL_CHECKED_AGGREGATE_FIELD:
        case NL_CHECKED_U8_LITERAL:
        case NL_CHECKED_USIZE_LITERAL:
        case NL_CHECKED_USIZE_EQUALITY:
        case NL_CHECKED_USIZE_LESS_THAN: /* authenticated by boolean_scalar */
        case NL_CHECKED_IDENTIFIER:
        case NL_CHECKED_BINDING:
        case NL_CHECKED_RECEIVER:
        case NL_CHECKED_STATEMENT:
        case NL_CHECKED_UNIT:
            break;
        case NL_CHECKED_BLOCK:
            if (n != root && (loan == NULL || loan->initializer != i + 1 ||
                              n->first_item != 0 || n->item_count != 0))
                return false;
            break;
        case NL_CHECKED_IF:
            if (i + 1 != id)
                return false;
            break;
        case NL_CHECKED_LOAN_HEADER:
            if (loan != NULL || !n->field.present ||
                n->span.start_byte <= choice->span.end_byte ||
                n->loan.scope != 1 || n->loan.domain != 0 ||
                !gate_loan(f, n, p))
                return false;
            loan = n;
            break;
        case NL_CHECKED_REPLACE:
            if (write != NULL || loan == NULL ||
                !gate_replace(f, i + 1, p, loan->loan.ref_symbol))
                return false;
            write = n;
            break;
        case NL_CHECKED_FIELD_READ:
            if (write == NULL || !bounded_field(f, &n->field, p) ||
                n->field.access != NL_ACCESS_READ || n->field.index >= 2 ||
                reads[n->field.index] != NULL ||
                n->span.start_byte <= loan->span.end_byte)
                return false;
            reads[n->field.index] = n;
            break;
        case NL_CHECKED_RETURN:
            if (!reads[0] || !reads[1] || !copy_if_unit_return(f, n, p))
                return false;
            break;
        default:
            return false;
        }
    }
    if (aggregate == NULL || loan == NULL || write == NULL ||
        reads[0] == NULL || reads[1] == NULL || !write->field.present ||
        write->field.index >= 2 || loan->field.index != write->field.index)
        return false;
    for (size_t i = 0; i < f->count; ++i)
        if (f->nodes[i].kind == NL_CHECKED_BINDING &&
            nl_checked_node_view(f, f->nodes[i].initializer) == aggregate) {
            if (declaration != NULL)
                return false;
            declaration = &f->nodes[i];
        }
    if (declaration == NULL || declaration->symbol == 0 ||
        declaration->symbol > c->binding_count ||
        !bool_root_value(f, declaration->initializer))
        return false;
    const NLCheckedField *e = &write->field;
    const size_t target = e->index;
    const size_t sibling = 1 - target;
    const NLCheckedNodeView *body = nl_checked_node_view(f, loan->initializer);
    const NLCheckedNodeView *ref =
        nl_checked_node_view(f, write->first_argument);
    const NLCheckedNodeView *input =
        ref == NULL ? NULL : nl_checked_node_view(f, ref->next_argument);
    if (body == NULL || nl_checked_node_view(f, body->tail) != write ||
        input == NULL || !copy_if_u8(f, ref->next_argument, id, p) ||
        e->base != declaration->symbol || loan->loan.source != e->base ||
        loan->loan.place != e->child ||
        e->new_value != input->results[0].value ||
        e->old_value != loan->results[0].value ||
        e->parent_post_fact <= e->parent_fact ||
        e->child_post_fact <= e->child_fact)
        return false;
    if (target != 0 || root->terminates) {
        /* The second field and explicit return extend the named usize
         * threshold profile. The write must consume that same IF result. */
        const NLCheckedNodeView *predicate =
            nl_checked_node_view(f, bool_source_origin(f, choice->initializer));
        if (predicate == NULL ||
            predicate->kind != NL_CHECKED_USIZE_LESS_THAN || call_bindings != 0)
            return false;
        NLCheckedNodeId source = ref->next_argument;
        while (source != 0 && source != id)
            source = bool_source_origin(f, source);
        if (source != id)
            return false;
    }
    NLSemanticValueView reference;
    if (!nl_semantic_value_view(c, ref->results[0].value, &reference) ||
        reference.dependencies != NL_DEPENDENCY_FREE ||
        reference.value_dependency_count != 0 || reference.domain != 0 ||
        reference.allocation_region != 0 || reference.slot_place != 0 ||
        reference.occupancy.region != 0 || reference.field_count != 0 ||
        reference.aggregate_owner != 0 || reference.sum_owner != 0 ||
        reference.sum_payload != 0 || reference.reference_count != 0 ||
        reference.reference.place != e->child ||
        reference.reference.incarnation != e->child_incarnation ||
        reference.reference.scope != loan->loan.scope ||
        reference.reference.provenance != NL_PROVENANCE_VALID ||
        !reference.reference.readable || !reference.reference.writable ||
        reference.reference.occurrence_dependency != 0 ||
        reference.carrier != NL_CARRIER_ENDED || reference.owner_place != 0)
        return false;
    size_t locals[2] = {0};
    for (size_t a = 0; a < 2; ++a)
        if (!copy_if_arm_local(f, id, arms[a], bindings, p, &locals[a]))
            return false;
    const size_t places = bindings + 2;
    const NLSemanticContext *entry = nl_checked_context(arms[0]);
    if (entry == c || entry == nl_checked_context(arms[1]) || bindings == 0 ||
        entry->binding_count != bindings + locals[0] ||
        entry->place_count != places + locals[0] || places > c->place_count)
        return false;
    if (declaration->symbol > bindings)
        return false;
    const NLSemanticBindingView binding =
        entry->bindings[declaration->symbol - 1].view;
    const NLPlaceId original_place = binding.place;
    if (original_place == 0 || original_place > entry->place_count ||
        binding.type != aggregate->type ||
        binding.value != aggregate->results[0].value ||
        e->parent != original_place)
        return false;
    const NLSemanticPlaceView original = entry->places[original_place - 1];
    if (!original.live || !original.independent_root ||
        !original.implicit_local || original.type != aggregate->type ||
        original.fixed_field_count != 2 ||
        original.current_value != binding.value ||
        original.parent_aggregate != 0)
        return false;
    /* This finite whole-function profile has ended the original lexical
     * Pair. Authenticate that issued poststate, not just the live arm entry
     * and Change trace. No general rule about all ended places is imposed. */
    const NLSemanticPlaceView closed = c->places[original_place - 1];
    if (closed.live || closed.current_fact != 0 || closed.current_value != 0)
        return false;
    for (size_t i = 0; i < 2; ++i) {
        NLPlaceId child = original.fixed_fields[i];
        if (child == 0 || child > entry->place_count ||
            child == original_place ||
            (i != 0 && child == original.fixed_fields[0]))
            return false;
        const NLSemanticPlaceView field = entry->places[child - 1];
        if (!field.live || field.independent_root ||
            field.parent_aggregate != original_place ||
            field.parent_incarnation != original.incarnation ||
            field.parent_field_index != i)
            return false;
    }
    if (e->child != original.fixed_fields[target])
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLSemanticContext *w = nl_checked_context(arms[a]);
        if (arms[a]->branch_value_prefix != cond->results[0].value ||
            w->value_count != cond->results[0].value + 1 + locals[a] ||
            w->binding_count != bindings + locals[a] ||
            w->place_count != places + locals[a] || w->scope_count != 0 ||
            w->domain_count != 0 || w->region_count != 0 ||
            w->occurrence_count != 0 ||
            w->last_value_fact != arms[a]->branch_fact_prefix + locals[a] ||
            w->last_value_fact != w->place_count)
            return false;
        /* Bit equality is intentionally conservative: these are unmodified
         * copies of the same entry, not semantic equality of distinct IDs. */
        if (memcmp(w->places, entry->places, places * sizeof(*entry->places)) !=
                0 ||
            memcmp(w->values, entry->values,
                   arms[a]->branch_value_prefix * sizeof(*entry->values)) != 0)
            return false;
        for (size_t j = 0; j < bindings; ++j) {
            const NLSemanticBindingView b = w->bindings[j].view;
            const NLPlaceId place = b.place;
            if (memcmp(&b, &entry->bindings[j].view, sizeof(b)) != 0 ||
                w->bindings[j].hidden || b.availability != NL_AVAILABLE ||
                place == 0 || place > w->place_count ||
                b.type != c->bindings[j].view.type ||
                b.place != c->bindings[j].view.place ||
                !w->places[place - 1].live ||
                !w->places[place - 1].independent_root ||
                w->places[place - 1].current_value != b.value)
                return false;
        }
        for (size_t j = 0; j < places; ++j) {
            const NLSemanticPlaceView place = w->places[j];
            if (!place.live || place.incarnation == 0 ||
                place.current_fact == 0 ||
                place.current_fact > w->last_value_fact ||
                place.type != c->places[j].type ||
                place.governing_domain != 0 || place.placement.region != 0 ||
                place.parent_sum != 0 || place.payload_occurrence != 0 ||
                place.incarnation != c->places[j].incarnation)
                return false;
        }
        if (original.current_value != aggregate->results[0].value ||
            e->parent_incarnation != original.incarnation ||
            e->parent_fact != original.current_fact ||
            e->child_incarnation !=
                w->places[original.fixed_fields[target] - 1].incarnation ||
            e->child_fact !=
                w->places[original.fixed_fields[target] - 1].current_fact ||
            e->old_value !=
                w->places[original.fixed_fields[target] - 1].current_value)
            return false;
        for (size_t j = 0; j < arms[a]->branch_value_prefix; ++j) {
            NLSemanticValueView value = w->values[j];
            const NLSemanticValueView final = c->values[j];
            if (value.type != final.type ||
                value.scalar_known != final.scalar_known ||
                value.scalar_value != final.scalar_value)
                return false;
            if (value.type == p->aggregate) {
                if (j + 1 != original.current_value || value.field_count != 2 ||
                    value.carrier != NL_CARRIER_PLACE ||
                    value.owner_place != original_place)
                    return false;
                value.field_count = 0;
            }
            if (value.carrier == NL_CARRIER_AGGREGATE) {
                if ((j + 1 != w->places[original.fixed_fields[0] - 1]
                                  .current_value &&
                     j + 1 != w->places[original.fixed_fields[1] - 1]
                                  .current_value) ||
                    value.aggregate_owner != original.current_value)
                    return false;
                value.aggregate_owner = 0;
            }
            if (!copy_if_plain(value, final.type))
                return false;
        }
        if (nl_sem_validate(w) != NL_CHECK_OK)
            return false;
    }
    for (NLCheckedNodeId child = aggregate->first_argument; child != 0;) {
        const NLCheckedNodeView *field = nl_checked_node_view(f, child);
        const NLCheckedNodeView *literal =
            field == NULL ? NULL : nl_checked_node_view(f, field->initializer);
        if (field == NULL || field->field_index >= 2 ||
            !copy_if_literal(f, literal) ||
            literal->results[0].value !=
                entry->places[original.fixed_fields[field->field_index] - 1]
                    .current_value)
            return false;
        child = field->next_argument;
    }
    size_t intermediate_bindings = 0;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        if (n->kind == NL_CHECKED_BINDING &&
            n->span.end_byte >= choice->span.end_byte &&
            n->span.end_byte < loan->span.start_byte) {
            if (!copy_if_u8(f, n->initializer, id, p))
                return false;
            ++intermediate_bindings;
        }
    }
    /* Fresh sequential facts: joined Copy bindings, one ref binder, then
     * child and parent Change facts. Arm-private facts never enter parent. */
    if (intermediate_bindings == 0 ||
        e->child_post_fact != arms[0]->branch_fact_prefix +
                                  intermediate_bindings + call_bindings + 2 ||
        e->parent_post_fact != e->child_post_fact + 1 ||
        e->parent_post_fact > c->last_value_fact)
        return false;
    for (size_t i = 0; i < f->count; ++i) {
        const NLCheckedNodeView *n = &f->nodes[i];
        if (n->kind == NL_CHECKED_BINDING &&
            n->span.end_byte <= choice->span.start_byte) {
            const NLCheckedNodeView *init =
                nl_checked_node_view(f, n->initializer);
            if (init == NULL || n->symbol > bindings || n->symbol == 0 ||
                entry->bindings[n->symbol - 1].view.value !=
                    init->results[0].value ||
                (init != aggregate && !quantity_scalar(f, n->initializer, p) &&
                 !boolean_scalar(f, n->initializer, p) &&
                 !copy_if_u8(f, n->initializer, id, p)))
                return false;
        }
    }
    const NLCheckedField *fields[3] = {&loan->field, &reads[target]->field,
                                       &reads[sibling]->field};
    for (size_t i = 0; i < 3; ++i) {
        const NLCheckedField *r = fields[i];
        const size_t index = i == 2 ? sibling : target;
        const NLPlaceId child = original.fixed_fields[index];
        const NLSemanticPlaceView before = entry->places[child - 1];
        if (r->base != e->base || r->nominal != e->nominal ||
            r->parent_post_fact != 0 || r->child_post_fact != 0 ||
            r->index != index || r->payload_occurrence != 0 ||
            r->post_payload_occurrence != 0 || r->parent != e->parent ||
            r->parent_incarnation != e->parent_incarnation ||
            r->child != child || r->child_incarnation != before.incarnation ||
            r->parent_fact != (i == 0 ? e->parent_fact : e->parent_post_fact) ||
            r->child_fact !=
                (i == 1 ? e->child_post_fact : before.current_fact) ||
            r->old_value != (i == 1 ? e->new_value : before.current_value))
            return false;
    }
    for (size_t i = 0; i < 2; ++i) {
        NLSemanticValueView observed, expected;
        if (reads[i]->result_count != 1 ||
            !nl_semantic_value_view(c, reads[i]->results[0].value, &observed) ||
            !nl_semantic_value_view(c, reads[i]->field.old_value, &expected) ||
            !copy_if_plain(observed, p->u8) ||
            observed.scalar_known != expected.scalar_known ||
            observed.scalar_value != expected.scalar_value)
            return false;
    }
    const NLSemanticBindingView retained =
        c->bindings[declaration->symbol - 1].view;
    NLSemanticValueView recomposed;
    NLSemanticScopeView scope;
    return nl_semantic_scope_view(c, loan->loan.scope, &scope) &&
           !scope.active &&
           nl_semantic_value_view(c, retained.value, &recomposed) &&
           recomposed.type == p->aggregate && recomposed.field_count == 2 &&
           recomposed.fields[target] == e->new_value &&
           recomposed.fields[sibling] ==
               entry->places[original.fixed_fields[sibling] - 1]
                   .current_value &&
           recomposed.carrier == NL_CARRIER_ENDED;
}

/* Two original records, one pure IF, two closed writes. This cursor contains
 * existing issued IDs only: no semantic-world replay, allocation or authority.
 */
typedef struct {
    const NLCheckedNodeView *decl, *aggregate, *loan;
    NLSemanticPlaceView root, child[2];
    NLValueId value[2];
    NLValueFactId fact, child_fact[2];
    NLCheckedNodeId reads[2];
    bool changed;
} CopyPairStep;

static bool copy_pair_equal(const NLSemanticContext *c, NLValueId a,
                            NLValueId b, NLTypeId type)
{
    NLSemanticValueView x, y;
    return nl_semantic_value_view(c, a, &x) &&
           nl_semantic_value_view(c, b, &y) && copy_if_plain(x, type) &&
           copy_if_plain(y, type) && x.scalar_known == y.scalar_known &&
           x.scalar_value == y.scalar_value;
}
static bool copy_pair_scalar(const NLCheckedFragment *f, NLCheckedNodeId id,
                             NLCheckedNodeId selection, const V0Program *p,
                             const CopyPairStep rows[2],
                             NLCheckedNodeId required)
{
    const NLSemanticContext *c = nl_checked_context(f);
    NLValueId first = 0;
    size_t remaining = nl_checked_node_count(f);
    while (id && remaining--) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, id);
        NLSemanticValueView value;
        if (!v || v->terminates || v->type != p->u8 || v->result_count != 1 ||
            v->results[0].type != p->u8 ||
            !nl_semantic_value_view(c, v->results[0].value, &value) ||
            !copy_if_plain(value, p->u8) || value.carrier != NL_CARRIER_ENDED ||
            value.owner_place != 0)
            return false;
        if (!first)
            first = v->results[0].value;
        if (!copy_pair_equal(c, first, v->results[0].value, p->u8))
            return false;
        if (id == selection)
            return (!required || required == id) && v->kind == NL_CHECKED_IF &&
                   !value.scalar_known;
        if (v->kind == NL_CHECKED_U8_LITERAL)
            return (!required || required == id) && copy_if_literal(f, v);
        for (size_t k = 0; k < 2; ++k) {
            if (v == rows[k].loan)
                return (!required || required == id) && rows[k].changed;
            for (size_t j = 0; j < 2; ++j)
                if (id == rows[k].reads[j])
                    return !required || required == id;
        }
        const NLCheckedNodeId from = bool_source_origin(f, id);
        if (!from || from >= id)
            return false;
        id = from;
    }
    return false;
}
static bool copy_pair_field(const NLCheckedField *e, const CopyPairStep *r,
                            NLAccessSyntax access)
{
    const size_t j = e->index;
    return e->present && e->dependency_compatible && j < 2 &&
           e->base == r->decl->symbol && e->nominal == r->aggregate->type &&
           e->type == r->child[j].type && e->access == access &&
           e->parent == r->child[j].parent_aggregate &&
           e->parent_incarnation == r->root.incarnation &&
           e->child == r->root.fixed_fields[j] &&
           e->child_incarnation == r->child[j].incarnation &&
           e->parent_fact == r->fact && e->child_fact == r->child_fact[j] &&
           e->old_value == r->value[j] && !e->payload_occurrence &&
           !e->post_payload_occurrence;
}
static bool copy_if_two_pair_frame(const NLCheckedFragment *f,
                                   NLCheckedNodeId id, V0Program *p,
                                   size_t bindings)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *choice = nl_checked_node_view(f, id);
    const NLCheckedNodeView *cond =
        nl_checked_node_view(f, choice->initializer);
    const NLCheckedFragment *arms[2] = {nl_checked_if_arm(f, id, 0),
                                        nl_checked_if_arm(f, id, 1)};
    const NLCheckedNodeView *block =
        nl_checked_node_view(f, nl_checked_root(f));
    CopyPairStep rows[2] = {0};
    size_t roots = 0, locals[2] = {0};
    const size_t places = bindings + 4;
    if (!arms[0] || !arms[1] || !block || block->kind != NL_CHECKED_BLOCK ||
        c->scope_count != 2 || bindings > c->binding_count ||
        places > c->place_count || nl_sem_validate(c) != NL_CHECK_OK)
        return false;
    /* Authenticate both nominal arm origins before reading either world. */
    for (size_t a = 0; a < 2; ++a)
        if (!copy_if_arm_origin(f, id, a, arms[a]) ||
            !copy_if_arm_local_places(f, id, arms[a], bindings, places, p,
                                      &locals[a]))
            return false;
    const NLSemanticContext *entry = nl_checked_context(arms[0]);
    for (size_t a = 0; a < 2; ++a) {
        const NLSemanticContext *w = nl_checked_context(arms[a]);
        if (w == c || (a && w == entry) ||
            arms[a]->branch_value_prefix != cond->results[0].value ||
            w->value_count != cond->results[0].value + 1 + locals[a] ||
            w->binding_count != bindings + locals[a] ||
            w->place_count != places + locals[a] || w->scope_count ||
            w->domain_count || w->region_count || w->occurrence_count ||
            arms[a]->branch_fact_prefix != places ||
            w->last_value_fact != places + locals[a] ||
            nl_sem_validate(w) != NL_CHECK_OK ||
            memcmp(w->places, entry->places, places * sizeof(*w->places)) ||
            memcmp(w->values, entry->values,
                   arms[a]->branch_value_prefix * sizeof(*w->values)))
            return false;
        for (size_t j = 0; j < bindings; ++j) {
            const NLSemanticBindingView b = w->bindings[j].view;
            if (memcmp(&b, &entry->bindings[j].view, sizeof(b)) ||
                w->bindings[j].hidden || b.availability != NL_AVAILABLE ||
                !b.place || b.place > places ||
                b.type != c->bindings[j].view.type ||
                b.place != c->bindings[j].view.place ||
                !w->places[b.place - 1].independent_root ||
                w->places[b.place - 1].current_value != b.value)
                return false;
        }
        for (size_t j = 0; j < places; ++j) {
            const NLSemanticPlaceView v = w->places[j], final = c->places[j];
            if (!v.live || v.incarnation != j + 1 || v.current_fact != j + 1 ||
                v.type != final.type || v.incarnation != final.incarnation ||
                v.governing_domain || v.placement.region || v.parent_sum ||
                v.payload_occurrence || final.live || final.current_fact ||
                final.current_value || final.governing_domain ||
                final.placement.region ||
                final.parent_aggregate != v.parent_aggregate ||
                final.parent_incarnation != v.parent_incarnation ||
                final.parent_field_index != v.parent_field_index ||
                final.independent_root != v.independent_root ||
                final.implicit_local != v.implicit_local)
                return false;
        }
    }
    /* Bind original roots to actual source declarations, not matching values.
     */
    for (NLCheckedNodeId item = block->first_item; item;) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, item);
        const NLCheckedNodeView *v =
            n ? nl_checked_node_view(f, n->initializer) : NULL;
        if (!n || (n->next_item && n->next_item <= item))
            return false;
        if (n->span.end_byte <= choice->span.start_byte) {
            if (n->kind != NL_CHECKED_BINDING || !v || !n->symbol ||
                n->symbol > bindings || v->result_count != 1 ||
                entry->bindings[n->symbol - 1].view.value !=
                    v->results[0].value)
                return false;
            if (v->kind == NL_CHECKED_AGGREGATE) {
                if (roots == 2 || !avs_construction(f, n->initializer, p))
                    return false;
                CopyPairStep *r = &rows[roots++];
                r->decl = n;
                r->aggregate = v;
                const NLPlaceId place =
                    entry->bindings[n->symbol - 1].view.place;
                r->root = entry->places[place - 1];
                r->fact = r->root.current_fact;
                if (r->root.type != p->aggregate || !r->root.independent_root ||
                    !r->root.implicit_local || r->root.parent_aggregate ||
                    r->root.fixed_field_count != 2 ||
                    r->root.current_value != v->results[0].value ||
                    (roots == 2 && place == rows[0].child[0].parent_aggregate))
                    return false;
                for (size_t j = 0; j < 2; ++j) {
                    const NLPlaceId child = r->root.fixed_fields[j];
                    if (!child || child > places || child == place ||
                        (j && child == r->root.fixed_fields[0]))
                        return false;
                    r->child[j] = entry->places[child - 1];
                    r->child_fact[j] = r->child[j].current_fact;
                    r->value[j] = r->child[j].current_value;
                    if (r->child[j].independent_root ||
                        r->child[j].parent_aggregate != place ||
                        r->child[j].parent_incarnation != r->root.incarnation ||
                        r->child[j].parent_field_index != j)
                        return false;
                }
                for (NLCheckedNodeId field = v->first_argument; field;) {
                    const NLCheckedNodeView *member =
                        nl_checked_node_view(f, field);
                    const NLCheckedNodeView *lit =
                        member ? nl_checked_node_view(f, member->initializer)
                               : NULL;
                    if (!member || member->field_index >= 2 ||
                        !copy_if_literal(f, lit) ||
                        lit->results[0].value != r->value[member->field_index])
                        return false;
                    field = member->next_argument;
                }
            } else if (!quantity_scalar(f, n->initializer, p) &&
                       !boolean_scalar(f, n->initializer, p) &&
                       !copy_pair_scalar(f, n->initializer, id, p, rows, 0))
                return false;
        }
        item = n->next_item;
    }
    if (roots != 2)
        return false;
    for (size_t j = 0; j < arms[0]->branch_value_prefix; ++j) {
        NLSemanticValueView v = entry->values[j];
        const NLSemanticValueView final = c->values[j];
        if (v.type != final.type || v.scalar_known != final.scalar_known ||
            v.scalar_value != final.scalar_value)
            return false;
        if (v.type == p->aggregate) {
            bool matched = false;
            for (size_t k = 0; k < 2; ++k)
                if (j + 1 == rows[k].root.current_value) {
                    matched =
                        v.field_count == 2 && v.carrier == NL_CARRIER_PLACE &&
                        v.owner_place == rows[k].child[0].parent_aggregate &&
                        v.fields[0] == rows[k].value[0] &&
                        v.fields[1] == rows[k].value[1];
                }
            if (!matched)
                return false;
            v.field_count = 0;
        }
        if (v.carrier == NL_CARRIER_AGGREGATE) {
            bool matched = false;
            for (size_t k = 0; k < 2; ++k)
                for (size_t m = 0; m < 2; ++m)
                    if (j + 1 == rows[k].value[m])
                        matched =
                            v.aggregate_owner == rows[k].root.current_value;
            if (!matched)
                return false;
            v.aggregate_owner = 0;
        }
        if (!copy_if_plain(v, final.type))
            return false;
    }
    size_t facts = places, next_place = places, symbols = bindings, writes = 0;
    bool selected = false;
    for (NLCheckedNodeId item = block->first_item; item;) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, item);
        const NLCheckedNodeView *v = nl_checked_node_view(f, n->initializer);
        if (n->span.end_byte <= choice->span.start_byte) {
            item = n->next_item;
            continue;
        }
        if (n->kind == NL_CHECKED_BINDING) {
            if (!v)
                return false;
            if (v->kind == NL_CHECKED_IF) {
                if (selected || n->initializer != id)
                    return false;
                selected = true;
            } else if (v->kind == NL_CHECKED_LOAN_HEADER) {
                if (!selected || writes == 2 || !gate_loan(f, v, p) ||
                    v->loan.scope != writes + 1 || v->loan.domain ||
                    v->loan.ref_symbol != symbols + 1)
                    return false;
                size_t k = 0;
                while (k < 2 && v->field.base != rows[k].decl->symbol)
                    ++k;
                if (k == 2 || rows[k].changed || v->field.index != 0 ||
                    !copy_pair_field(&v->field, &rows[k], NL_ACCESS_WRITE) ||
                    v->field.parent_post_fact || v->field.child_post_fact)
                    return false;
                CopyPairStep *r = &rows[k];
                const NLCheckedNodeView *body =
                    nl_checked_node_view(f, v->initializer);
                const NLCheckedNodeView *write =
                    body ? nl_checked_node_view(f, body->tail) : NULL;
                const NLCheckedNodeView *ref =
                    write ? nl_checked_node_view(f, write->first_argument)
                          : NULL;
                const NLCheckedNodeView *input =
                    ref ? nl_checked_node_view(f, ref->next_argument) : NULL;
                NLSemanticScopeView scope;
                NLCheckedNodeId required = id;
                if (writes != 0)
                    for (size_t prior = 0; prior < 2; ++prior)
                        if (rows[prior].loan)
                            required =
                                (NLCheckedNodeId)(rows[prior].loan - f->nodes) +
                                1;
                if (!body || body->first_item || body->item_count || !write ||
                    !ref || !input ||
                    !gate_replace(f, body->tail, p, v->loan.ref_symbol) ||
                    !copy_pair_field(&write->field, r, NL_ACCESS_WRITE) ||
                    !copy_pair_scalar(f, ref->next_argument, id, p, rows,
                                      required) ||
                    write->field.index != 0 ||
                    write->field.new_value != input->results[0].value ||
                    v->result_count != 1 ||
                    write->field.old_value != v->results[0].value ||
                    !nl_semantic_scope_view(c, v->loan.scope, &scope) ||
                    scope.active || scope.parent || scope.parent_authority)
                    return false;
                NLSemanticValueView reference;
                ++facts;
                ++symbols;
                ++next_place;
                if (symbols > c->binding_count || next_place > c->place_count ||
                    c->bindings[symbols - 1].view.place != next_place ||
                    c->places[next_place - 1].live ||
                    c->places[next_place - 1].current_fact ||
                    c->places[next_place - 1].current_value ||
                    c->places[next_place - 1].incarnation != next_place ||
                    !nl_semantic_value_view(c, ref->results[0].value,
                                            &reference) ||
                    reference.dependencies != NL_DEPENDENCY_FREE ||
                    reference.value_dependency_count ||
                    reference.reference_count || reference.domain ||
                    reference.allocation_region || reference.slot_place ||
                    reference.occupancy.region || reference.field_count ||
                    reference.aggregate_owner || reference.sum_owner ||
                    reference.sum_payload ||
                    reference.reference.place != write->field.child ||
                    reference.reference.incarnation !=
                        write->field.child_incarnation ||
                    reference.reference.scope != v->loan.scope ||
                    reference.reference.provenance != NL_PROVENANCE_VALID ||
                    !reference.reference.readable ||
                    !reference.reference.writable ||
                    reference.reference.occurrence_dependency ||
                    reference.carrier != NL_CARRIER_ENDED ||
                    reference.owner_place ||
                    write->field.child_post_fact != ++facts ||
                    write->field.parent_post_fact != ++facts)
                    return false;
                r->child_fact[0] = write->field.child_post_fact;
                r->fact = write->field.parent_post_fact;
                r->value[0] = write->field.new_value;
                r->changed = true;
                r->loan = v;
                ++writes;
            } else if (v->kind == NL_CHECKED_FIELD_READ) {
                size_t k = 0;
                while (k < 2 && v->field.base != rows[k].decl->symbol)
                    ++k;
                if (writes != 2 || k == 2 ||
                    !copy_pair_field(&v->field, &rows[k], NL_ACCESS_READ) ||
                    v->field.parent_post_fact || v->field.child_post_fact ||
                    rows[k].reads[v->field.index] || v->result_count != 1 ||
                    !copy_pair_equal(c, v->results[0].value, v->field.old_value,
                                     p->u8))
                    return false;
                rows[k].reads[v->field.index] = n->initializer;
            } else if (!selected ||
                       (!quantity_scalar(f, n->initializer, p) &&
                        !boolean_scalar(f, n->initializer, p) &&
                        !copy_pair_scalar(f, n->initializer, id, p, rows, 0)))
                return false;
            ++facts;
            ++symbols;
            ++next_place;
            NLSemanticBindingView bound;
            NLSemanticPlaceView place;
            if (n->symbol != symbols ||
                !nl_semantic_binding_view(c, symbols, &bound) ||
                bound.place != next_place || bound.type != v->type ||
                v->result_count != 1 || bound.value != v->results[0].value ||
                bound.availability != NL_CONSUMED ||
                !c->bindings[symbols - 1].hidden ||
                !nl_semantic_place_view(c, next_place, &place) ||
                place.type != bound.type || !place.independent_root ||
                place.implicit_local !=
                    nl_ordinary_scalar_loan_type(c, bound.type) ||
                place.incarnation != next_place || place.live ||
                place.current_fact || place.current_value)
                return false;
        } else if (n->kind != NL_CHECKED_STATEMENT ||
                   !copy_pair_scalar(f, n->initializer, id, p, rows, 0))
            return false;
        item = n->next_item;
    }
    const NLCheckedNodeView *tail = nl_checked_node_view(f, block->tail);
    if (!selected || writes != 2 || facts != c->last_value_fact ||
        next_place != c->place_count || next_place != c->last_incarnation ||
        symbols != c->binding_count || !tail || tail->kind != NL_CHECKED_UNIT)
        return false;
    for (size_t k = 0; k < 2; ++k) {
        CopyPairStep *r = &rows[k];
        NLSemanticBindingView bound;
        NLSemanticValueView recomposed;
        const NLPlaceId place = r->child[0].parent_aggregate;
        if (!r->changed || !r->reads[0] || !r->reads[1] ||
            c->places[place - 1].live || c->places[place - 1].current_fact ||
            c->places[place - 1].current_value ||
            !nl_semantic_binding_view(c, r->decl->symbol, &bound) ||
            !nl_semantic_value_view(c, bound.value, &recomposed) ||
            bound.place != place || bound.availability != NL_CONSUMED ||
            recomposed.type != p->aggregate ||
            recomposed.carrier != NL_CARRIER_ENDED ||
            recomposed.field_count != 2 ||
            recomposed.fields[0] != r->value[0] ||
            recomposed.fields[1] != r->value[1])
            return false;
    }
    return true;
}

/* Driver-private proof: the actual owned synchronous body must belong to
 * this exact registration. Copy arguments retain package identity when bound
 * to the fresh formal. Names locate that binding in the immutable registry;
 * neither source tokens nor scalar_known can supply runtime arguments. */
static bool v1_call_parameter_kind(const NLCheckedFragment *f,
                                   NLCheckedNodeId id, const V0Program *p,
                                   NLSymbolId *parameter, bool allow_quantity)
{
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedFragment *body = nl_checked_call_body(f, id);
    if (call == NULL || c == NULL || c->functions == NULL || body == NULL ||
        call->function == 0 || call->function > c->function_count ||
        nl_checked_context(body) != c)
        return false;
    const NLFunctionEntry *fn = &c->functions[call->function - 1];
    if (fn->kind != NL_CHECKED_REGISTERED_CALL || fn->body == NULL ||
        body->body_owner != fn->body || body->source != fn->body->source ||
        fn->result != call->type || fn->count != call->argument_count ||
        fn->body->count != fn->count || fn->count > 2 ||
        (fn->count && !fn->parameters) || fn->caller_effects ||
        fn->hidden_dependencies || fn->owner_receiver)
        return false;
    *parameter = 0;
    if (fn->count == 0)
        return (call->type == p->unit || call->type == p->u8) &&
               call->first_argument == 0;
    if (fn->count == 2) {
        NLCopyBodyParameters parameters;
        if (!nl_checked_copy_body_parameters(f, id, &parameters) ||
            !gate_ref_type(f, fn->parameters[0], NL_ACCESS_WRITE, p) ||
            fn->parameters[1] != p->u8 ||
            (call->type != p->u8 && call->type != p->unit))
            return false;
        const NLCheckedNodeView *ref =
            nl_checked_node_view(f, parameters.arguments[0]);
        const bool scoped_copy =
            call->type == p->u8 && ref && ref->kind == NL_CHECKED_IDENTIFIER &&
            ref->value_use == NL_VALUE_COPIED && ref->type == fn->parameters[0];
        if ((!gate_identifier(f, ref, p) && !scoped_copy) ||
            !v1_scalar(f, parameters.arguments[1], p))
            return false;
        *parameter = parameters.parameters[1];
        return *parameter != 0;
    }
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, call->first_argument);
    const NLTypeId type = fn->parameters[0];
    const bool quantity =
        allow_quantity && type == nl_semantic_core_type(c, NL_TYPE_USIZE);
    const bool scalar_unit = call->type == p->unit && type == p->u8;
    if ((!quantity && type != p->u8) || (call->type != p->u8 && !scalar_unit) ||
        arg == NULL || arg->next_argument != 0 || arg->parameter_type != type ||
        fn->body->parameter_names[0] == NULL)
        return false;
    if (quantity) {
        V0Program operands = *p;
        if (!loop_quantity_scalar(f, call->first_argument, &operands))
            return false;
    } else if (!v1_scalar(f, call->first_argument, p))
        return false;
    for (size_t i = 0; i < c->binding_count; ++i) {
        const NLBindingEntry *binding = &c->bindings[i];
        if (binding->view.value == arg->results[0].value &&
            binding->view.type == type && binding->hidden && binding->name &&
            strcmp(binding->name, fn->body->parameter_names[0]) == 0) {
            if (*parameter != 0)
                return false;
            *parameter = i + 1;
        }
    }
    return *parameter != 0;
}

static bool v1_call_parameter(const NLCheckedFragment *f, NLCheckedNodeId id,
                              const V0Program *p, NLSymbolId *parameter)
{
    return v1_call_parameter_kind(f, id, p, parameter, false);
}

#include "c17_predicate_internal.h"

/* Find the initializer of the actual preceding root declaration and confirm
 * that the Copy reads its checked binding and scalar value. */
static NLCheckedNodeId widening_copy_initializer(const NLCheckedFragment *f,
                                                 NLCheckedNodeId id,
                                                 NLTypeId type)
{
    const NLCheckedNodeView *use = nl_checked_node_view(f, id);
    if (!address_name(use, type))
        return 0;
    const NLCheckedNodeId origin = bool_source_origin(f, id);
    const NLCheckedNodeView *source = nl_checked_node_view(f, origin);
    NLSemanticBindingView binding;
    NLSemanticValueView copied, original;
    if (!predicate_value(f, use, &copied) ||
        !predicate_value(f, source, &original) || source->type != type ||
        !nl_semantic_binding_view(nl_checked_context(f), use->symbol,
                                  &binding) ||
        binding.type != type || binding.value != source->results[0].value ||
        copied.scalar_known != original.scalar_known ||
        copied.scalar_value != original.scalar_value)
        return 0;
    return origin;
}

/* The only new quantity-result call in this dispatcher is an ordinary
 * widening in the actual unit entry. Borrow its existing BODY/result seal
 * and revalidate the Copy actual and typed body before allocating a C name. */
static bool widening_call(const NLCheckedFragment *f, NLCheckedNodeId id,
                          V0Program *p)
{
    if (!ordinary_scalar_entry(f, p) || !nl_h_custody_result_valid(f, id) ||
        !bool_root_value(f, id))
        return false;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId quantity = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLSymbolId formal =
        nl_scalar_invocation_formal_at(f, id, c, p->u8, quantity);
    if (!formal)
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const NLCheckedFragment *body = nl_checked_call_body(f, id);
    if (!widening_copy_initializer(f, call->first_argument, p->u8) ||
        !nl_pure_widening_body_at(body, formal, c))
        return false;
    for (NLCheckedNodeId i = 1; i <= body->count; ++i) {
        if (body->nodes[i - 1].kind != NL_CHECKED_NUMERIC_CONVERSION)
            continue;
        const NLCheckStatus status =
            nl_integer_conversion_validate(body, i, body);
        if (status != NL_CHECK_OK) {
            if (status == NL_CHECK_OUT_OF_MEMORY ||
                status == NL_CHECK_RESOURCE_LIMIT)
                p->copy_body_status = status;
            return false;
        }
    }
    V0Function *prior = v0_find_function(p, call->function);
    if (prior)
        return prior->result == quantity && !prior->quantity_parameter;
    if (p->count == NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS)
        return false;
    p->functions[p->count++] = (V0Function){.function = call->function,
                                            .body = body,
                                            .result = quantity,
                                            .parameter = formal};
    p->uses_usize = true;
    return true;
}

/* Unit statements borrow the same finished BODY receipt as scalar result
 * calls. Admit a real preceding Copy binding in the actual unit entry. */
static bool v1_scalar_unit_statement(const NLCheckedFragment *f,
                                     NLCheckedNodeId id,
                                     const NLCheckedFragment *body,
                                     NLSymbolId formal, const V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    if (p->u8_export || p->aggregate || !c || !c->functions ||
        !p->entry_function || p->entry_function > c->function_count ||
        f->body_owner != c->functions[p->entry_function - 1].body ||
        !nl_h_custody_result_valid(f, id))
        return false;
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    if (!root || root->kind != NL_CHECKED_BLOCK)
        return false;
    bool statement = false;
    for (NLCheckedNodeId i = root->first_item; i;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, i);
        if (!item || (item->next_item && item->next_item <= i))
            return false;
        if (item->kind == NL_CHECKED_STATEMENT && item->initializer == id &&
            !item->terminates && item->type == p->unit && !item->result_count) {
            statement = true;
            break;
        }
        i = item->next_item;
    }
    if (!statement)
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, call->first_argument);
    const NLCheckedNodeView *source =
        nl_checked_node_view(f, bool_source_origin(f, call->first_argument));
    NLSemanticBindingView bound;
    NLSemanticValueView actual, original;
    return address_name(arg, p->u8) && predicate_value(f, arg, &actual) &&
           predicate_value(f, source, &original) && original.type == p->u8 &&
           nl_semantic_binding_view(c, arg->symbol, &bound) &&
           bound.type == p->u8 && bound.value == source->results[0].value &&
           actual.scalar_known == original.scalar_known &&
           actual.scalar_value == original.scalar_value &&
           nl_pure_u8_unit_body_at(body, formal, c);
}

static bool widening_if_copy_of(const NLCheckedFragment *f, NLCheckedNodeId id,
                                NLCheckedNodeId choice, NLTypeId u8)
{
    while (id) {
        const NLCheckedNodeView *use = nl_checked_node_view(f, id);
        id = widening_copy_initializer(f, id, u8);
        const NLCheckedNodeView *origin = nl_checked_node_view(f, id);
        if (!origin || use->copied_from != origin->results[0].value)
            return false;
        if (id == choice)
            return true;
    }
    return false;
}

/* Compose the retained unit statement with this exact root IF. Its borrowed
 * body shares the caller world, but its Copy results are fresh suffix slots. */
static bool widening_if_unit_use(const NLCheckedFragment *f,
                                 NLCheckedNodeId choice, NLCheckedNodeId id,
                                 const V0Program *p, bool *body_values)
{
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    if (!call || id <= choice || call->type != p->unit ||
        call->argument_count != 1 || call->result_count ||
        !widening_if_copy_of(f, call->first_argument, choice, p->u8))
        return false;
    const NLCheckedFragment *body = nl_checked_call_body(f, id);
    NLSymbolId formal = 0;
    if (!v1_call_parameter(f, id, p, &formal) ||
        !v1_scalar_unit_statement(f, id, body, formal, p))
        return false;

    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    bool after_call = false, copied = false;
    for (NLCheckedNodeId i = root->first_item; i;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, i);
        if (!item || (item->next_item && item->next_item <= i))
            return false;
        if (after_call && item->kind == NL_CHECKED_BINDING &&
            item->initializer > id && item->initializer < i &&
            widening_if_copy_of(f, item->initializer, choice, p->u8)) {
            copied = true;
            break;
        }
        if (item->kind == NL_CHECKED_STATEMENT && item->initializer == id)
            after_call = true;
        i = item->next_item;
    }
    if (!copied)
        return false;

    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, call->first_argument);
    const NLSemanticContext *c = nl_checked_context(f);
    NLValueId previous = arg->results[0].value;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(body); ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(body, i);
        if (!n)
            return false;
        if (!n->result_count)
            continue;
        const NLValueId own = n->results[0].value;
        NLSemanticValueView value;
        if (own != previous + 1 || own > c->value_count || body_values[own] ||
            n->type != p->u8 || !predicate_value(body, n, &value) ||
            value.carrier != NL_CARRIER_ENDED || value.owner_place)
            return false;
        body_values[own] = true;
        previous = own;
    }
    return true;
}

/* Follow the same root-local Copy chain for both widening producers. The
 * producer then supplies its own call receipt or numeric conversion proof. */
static NLCheckedNodeId widening_comparison_origin(const NLCheckedFragment *f,
                                                  NLCheckedNodeId id,
                                                  bool allow_local_widening,
                                                  V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId quantity = nl_semantic_core_type(c, NL_TYPE_USIZE);
    for (id = widening_copy_initializer(f, id, quantity); id != 0;
         id = widening_copy_initializer(f, id, quantity)) {
        const NLCheckedNodeView *source = nl_checked_node_view(f, id);
        if (source->kind == NL_CHECKED_REGISTERED_CALL)
            return v0_find_function(p, source->function) &&
                           widening_call(f, id, p)
                       ? id
                       : 0;
        if (source->kind == NL_CHECKED_NUMERIC_CONVERSION)
            return allow_local_widening && ordinary_scalar_entry(f, p) &&
                           widening_copy_initializer(f, source->first_argument,
                                                     p->u8) &&
                           gate_numeric_conversion(f, id, p)
                       ? id
                       : 0;
    }
    return 0;
}

/* Each hop uses an earlier source binding and the matching Copy package. */
static NLCheckedNodeId v1_named_copy_source(const NLCheckedFragment *f,
                                            NLCheckedNodeId id, NLTypeId type)
{
    NLCheckedNodeId source;
    while ((source = widening_copy_initializer(f, id, type)) != 0)
        id = source;
    return id;
}

static bool octet_decoder_call(const NLCheckedFragment *, NLCheckedNodeId,
                               const NLCheckedFragment *, V0Program *);

/* Forward an actual entry field or a checked octet decoder's named result.
 * The outer invocation supplies its own BODY and formal. The inner leaf
 * already carries a finished readonly result seal. */
static bool v1_bound_readonly_call(const NLCheckedFragment *caller,
                                   NLCheckedNodeId invocation,
                                   const NLCheckedFragment *body,
                                   NLCheckedNodeId bound_call, V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(caller);
    if (p->u8_export || p->scalar_depth != 1 || !p->formal || !p->aggregate ||
        !p->entry_function || p->entry_function > c->function_count ||
        caller->body_owner != c->functions[p->entry_function - 1].body ||
        caller->arm_count || body->arm_count || body->body_count != 1 ||
        nl_scalar_invocation_formal_at(caller, invocation, c, p->u8, p->u8) !=
            p->formal)
        return false;
    const NLCheckedNodeView *outer = nl_checked_node_view(caller, invocation);
    const NLCheckedNodeId origin =
        v1_named_copy_source(caller, outer->first_argument, p->u8);
    const NLCheckedNodeView *source = nl_checked_node_view(caller, origin);
    if (origin == outer->first_argument || !source)
        return false;
    const bool decoded = source->kind == NL_CHECKED_REGISTERED_CALL;
    if (!decoded && (source->kind != NL_CHECKED_FIELD_READ ||
                     !v1_scalar(caller, origin, p)))
        return false;

    size_t records = 0;
    NLCheckedNodeId write_tail = 0, replace = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(caller); ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(caller, id);
        if (node->kind == NL_CHECKED_AGGREGATE && ++records > 1)
            return false;
        if (node->kind == NL_CHECKED_LOAN_HEADER) {
            const NLCheckedNodeView *scope_body =
                nl_checked_node_view(caller, node->initializer);
            NLSemanticScopeView scope;
            /* The entry walk validates the original field Change. Only its
             * completed root-level loan can precede this decoder. */
            if (!decoded || write_tail || id >= origin ||
                node->loan.access != NL_ACCESS_WRITE ||
                !bool_root_value(caller, id) ||
                !nl_c17_completed_loan(node, scope_body) ||
                scope_body->item_count || !scope_body->tail ||
                !nl_semantic_scope_view(c, node->loan.scope, &scope) ||
                scope.active)
                return false;
            write_tail = scope_body->tail;
        } else if (node->kind == NL_CHECKED_REPLACE) {
            if (!decoded || replace)
                return false;
            replace = id;
        }
    }
    if (!records || (replace && replace != write_tail) ||
        (decoded &&
         (!bool_root_value(caller, invocation) ||
          !octet_decoder_call(caller, origin,
                              nl_checked_call_body(caller, origin), p))))
        return false;
    const NLCheckedNodeView *inner = nl_checked_node_view(body, bound_call);
    const NLCheckedNodeId actual =
        v1_named_copy_source(body, inner->first_argument, p->u8);
    const NLCheckedNodeView *formal = nl_checked_node_view(body, actual);
    NLPureU8Call leaf;
    if (!address_name(formal, p->u8) || formal->symbol != p->formal ||
        !nl_h_custody_result_valid(body, bound_call) ||
        !nl_readonly_u8_contents(body, bound_call, &leaf))
        return false;
    const NLCheckedNodeView *root =
        nl_checked_node_view(leaf.body, nl_checked_root(leaf.body));
    const NLCheckedNodeView *returned = nl_checked_node_view(
        leaf.body, v1_named_copy_source(leaf.body, root->tail, p->u8));
    return address_name(returned, p->u8) && returned->symbol == leaf.formal &&
           v0_validate_call(body, bound_call, p);
}

static bool v1_copy_body_value(const NLCheckedFragment *f, NLCheckedNodeId id,
                               V0Program *p, NLTypeId type)
{
    if (type == p->u8)
        return v1_scalar(f, id, p);
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *use = nl_checked_node_view(f, id);
    NLSemanticValueView actual, original;
    if (!address_name(use, type) || !predicate_value(f, use, &actual) ||
        actual.scalar_value > 1)
        return false;
    if (use->symbol != p->formal)
        return widening_copy_initializer(f, id, type) != 0;
    const NLBindingEntry *formal = &c->bindings[p->formal - 1];
    return predicate_name(f, use->name, formal->name) &&
           nl_semantic_value_view(c, formal->view.value, &original) &&
           copy_if_plain(original, type) &&
           actual.scalar_known == original.scalar_known &&
           actual.scalar_value == original.scalar_value;
}

/* A straight-line scalar body may forward one authenticated call's result.
 * The scalar invocation dispatcher bounds the depth to a relay and a leaf. */
static bool v1_copy_body(const NLCheckedFragment *f, V0Program *p,
                         NLTypeId type, NLCheckedNodeId *result,
                         const NLCheckedFragment *caller,
                         NLCheckedNodeId invocation)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    const bool boolean = type != p->u8;
    if (root == NULL || root->kind != NL_CHECKED_BLOCK ||
        (boolean && (f->arm_count || f->body_count > 1)))
        return false;
    NLCheckedNodeId last = 0, bound_call = 0;
    size_t count = 0;
    for (NLCheckedNodeId i = root->first_item; i != 0;) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, i);
        if (v == NULL || ++count > nl_checked_node_count(f))
            return false;
        if (v->kind == NL_CHECKED_BINDING) {
            const NLCheckedNodeView *r =
                nl_checked_node_view(f, v->first_argument);
            if (v->argument_count != 1 || r == NULL ||
                r->kind != NL_CHECKED_RECEIVER || r->next_argument != 0 ||
                r->type != type || r->symbol != v->symbol)
                return false;
            if (!v1_copy_body_value(f, v->initializer, p, type)) {
                const NLCheckedNodeView *init =
                    nl_checked_node_view(f, v->initializer);
                if (bound_call || !init ||
                    init->kind != NL_CHECKED_REGISTERED_CALL ||
                    (boolean && init->type != type))
                    return false;
                bound_call = v->initializer;
            }
        } else if (v->kind == NL_CHECKED_STATEMENT) {
            if (!v1_copy_body_value(f, v->initializer, p, type))
                return false;
        } else if (v->kind == NL_CHECKED_RETURN) {
            if (v->next_item != 0 || !v->terminates ||
                v->returned.type != type ||
                !v1_copy_body_value(f, v->initializer, p, type))
                return false;
        } else {
            return false;
        }
        last = i;
        i = v->next_item;
    }
    if (count != root->item_count)
        return false;
    const NLControlExits *exits = nl_checked_control_exits(f);
    if (root->terminates) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, last);
        if (v == NULL || v->kind != NL_CHECKED_RETURN || root->tail != 0 ||
            root->result_count != 0 || nl_control_exits_count(exits) != 1 ||
            !nl_control_exits_only_return(exits, f->function_target))
            return false;
        *result = v->initializer;
        const NLCheckedNodeView *r = nl_checked_node_view(f, *result);
        if (v->returned.value != r->results[0].value ||
            (boolean &&
             (!predicate_return_exit(f, v, r, 0, f->function_target) ||
              !bool_return_matches_source(f, root, v, r))))
            return false;
    } else {
        *result = root->tail;
        const NLCheckedNodeView *tail = nl_checked_node_view(f, *result);
        if (nl_control_exits_count(exits) || root->type != type ||
            root->result_count != 1 || root->results[0].type != type || !tail ||
            (boolean && tail->type != type) ||
            (!v1_copy_body_value(f, *result, p, type) &&
             (bound_call || p->scalar_depth != 1 ||
              tail->kind != NL_CHECKED_REGISTERED_CALL ||
              !v0_validate_call(f, *result, p))) ||
            root->results[0].value != tail->results[0].value)
            return false;
    }
    return !bound_call ||
           (v1_named_copy_source(f, *result, type) == bound_call &&
            (boolean ? v0_validate_call(f, bound_call, p)
                     : v1_bound_readonly_call(caller, invocation, f, bound_call,
                                              p)));
}

static bool v0_record_function(V0Program *p, const V0Function *function)
{
    const V0Function *prior = v0_find_function(p, function->function);
    if (prior)
        return prior->result == function->result &&
               (prior->parameter != 0) == (function->parameter != 0) &&
               (prior->ref_parameter != 0) == (function->ref_parameter != 0) &&
               (prior->second_quantity_parameter != 0) ==
                   (function->second_quantity_parameter != 0);
    if (p->count == NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS)
        return false;
    p->functions[p->count++] = *function;
    return true;
}

/* A named byte actual consumes the existing registered invocation. Its
 * retained body has only byte Copies, one explicit decode, and u8 Copies of
 * that decode through the actual normal/Return result. */
static bool octet_decoder_body(const NLCheckedFragment *body, V0Program *p,
                               NLSymbolId formal, NLValueId result)
{
    const NLCheckedNodeView *root =
        nl_checked_node_view(body, nl_checked_root(body));
    if (!root || root->kind != NL_CHECKED_BLOCK || body->body_count ||
        body->arm_count)
        return false;
    const NLTypeId byte =
        nl_semantic_core_type(nl_checked_context(body), NL_TYPE_BYTE);
    size_t count = 0;
    NLCheckedNodeId conversion = 0, returned = root->tail;
    for (NLCheckedNodeId i = root->first_item; i;) {
        const NLCheckedNodeView *item = nl_checked_node_view(body, i);
        if (!item || ++count > root->item_count ||
            (item->next_item && item->next_item <= i) || !item->initializer ||
            item->initializer >= i)
            return false;
        if (item->kind == NL_CHECKED_RETURN) {
            if (item->next_item || !root->terminates || root->tail ||
                root->result_count || !item->terminates ||
                item->returned.type != p->u8 || item->returned.value != result)
                return false;
            returned = item->initializer;
            break;
        }
        const NLCheckedNodeView *init =
            nl_checked_node_view(body, item->initializer);
        const NLCheckedNodeView *receiver =
            nl_checked_node_view(body, item->first_argument);
        if (item->kind != NL_CHECKED_BINDING || item->type != p->unit ||
            item->terminates || item->result_count ||
            item->argument_count != 1 || !receiver ||
            receiver->kind != NL_CHECKED_RECEIVER || receiver->next_argument ||
            !receiver->symbol || receiver->symbol != item->symbol || !init ||
            receiver->type != init->type)
            return false;
        if (init->type == byte) {
            if (!octet_byte_copy(body, item->initializer, formal))
                return false;
        } else if (init->type == p->u8) {
            if (init->kind == NL_CHECKED_NUMERIC_CONVERSION) {
                if (conversion || !gate_numeric_conversion_in(
                                      body, item->initializer, p, formal))
                    return false;
                conversion = item->initializer;
            } else if (!widening_copy_initializer(body, item->initializer,
                                                  p->u8)) {
                return false;
            }
        } else {
            return false;
        }
        i = item->next_item;
    }
    const NLCheckedNodeView *value = nl_checked_node_view(body, returned);
    const NLControlExits *exits = nl_checked_control_exits(body);
    if (!conversion || count != root->item_count || !value ||
        value->type != p->u8 || value->result_count != 1 ||
        value->results[0].value != result ||
        (root->terminates
             ? (nl_control_exits_count(exits) != 1 ||
                !nl_control_exits_only_return(exits, body->function_target))
             : (root->type != p->u8 || root->result_count != 1 ||
                nl_control_exits_count(exits) != 0)))
        return false;
    NLCheckedNodeId origin = widening_copy_initializer(body, returned, p->u8);
    while (origin && origin != conversion)
        origin = widening_copy_initializer(body, origin, p->u8);
    return origin == conversion;
}

static bool octet_decoder_call(const NLCheckedFragment *f, NLCheckedNodeId id,
                               const NLCheckedFragment *body, V0Program *p)
{
    if (!body || !octet_record_entry(f, p) || !bool_root_value(f, id))
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId byte = nl_semantic_core_type(c, NL_TYPE_BYTE);
    /* CHECK reserves the call node before filling its argument. Use the
     * registered linkage and the actual's preceding declaration instead. */
    const NLSymbolId formal =
        nl_scalar_invocation_formal_at(f, id, c, byte, p->u8);
    if (!formal || !octet_byte_copy(f, call->first_argument, 0) ||
        !octet_decoder_body(body, p, formal, call->results[0].value))
        return false;
    const V0Function fn = {.function = call->function,
                           .body = body,
                           .result = p->u8,
                           .parameter = formal};
    return v0_record_function(p, &fn);
}

/* Recognize the selected direct Return with either no reads or one bound
 * Read of each original field. The field-Return validator still validates
 * the event payloads, worlds, and actual Return before C admission. */
static bool scoped_return_terminal_items(const NLCheckedFragment *f,
                                         NLCheckedNodeId id,
                                         const NLIfReturnView *view,
                                         NLTypeId u8)
{
    const NLIfFieldArm *terminal = &view->field.arms[0];
    const NLCheckedFragment *arm = terminal->artifact;
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    const NLCheckedNodeView *block =
        root ? nl_checked_node_view(arm, root->initializer) : NULL;
    if (!block || block->kind != NL_CHECKED_BLOCK || block->tail ||
        terminal->change_count)
        return false;
    if (!terminal->event_count)
        return block->item_count == 1 && block->first_item == view->return_node;
    if (terminal->event_count != 2 || block->item_count < 3 ||
        block->item_count > 5)
        return false;

    NLSymbolId copies[2] = {0};
    NLCheckedNodeId item = block->first_item;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedNodeView *binding = nl_checked_node_view(arm, item);
        const NLCheckedNodeView *read =
            binding ? nl_checked_node_view(arm, binding->initializer) : NULL;
        NLIfFieldEvent event;
        if (!binding || binding->kind != NL_CHECKED_BINDING ||
            !binding->symbol || !read || read->kind != NL_CHECKED_FIELD_READ ||
            read->type != u8 ||
            !nl_checked_if_return_event(f, id, 0, i, &event) || event.change ||
            event.node != binding->initializer ||
            event.field.access != NL_ACCESS_READ ||
            event.field.base != view->field.base ||
            event.field.parent != view->field.root || event.field.index >= 2 ||
            event.field.child != (event.field.index == view->field.index
                                      ? view->field.child
                                      : view->field.sibling) ||
            copies[event.field.index])
            return false;
        copies[event.field.index] = binding->symbol;
        item = binding->next_item;
    }
    bool discarded[2] = {false, false};
    for (size_t i = 3; i < block->item_count; ++i) {
        const NLCheckedNodeView *statement = nl_checked_node_view(arm, item);
        const NLCheckedNodeView *copy =
            statement ? nl_checked_node_view(arm, statement->initializer)
                      : NULL;
        if (!statement || statement->kind != NL_CHECKED_STATEMENT || !copy ||
            copy->kind != NL_CHECKED_IDENTIFIER || copy->type != u8 ||
            copy->value_use != NL_VALUE_COPIED)
            return false;
        const size_t index = copy->symbol == copies[0] ? 0 : 1;
        if (copy->symbol != copies[index] || discarded[index])
            return false;
        discarded[index] = true;
        item = statement->next_item;
    }
    const NLCheckedNodeView *ret = nl_checked_node_view(arm, item);
    return item == view->return_node && ret && ret->kind == NL_CHECKED_RETURN &&
           !ret->next_item;
}

/* Each issuing graph must place its original-field Copy before the sole
 * write loan. The existing Return validator checks the events' worlds,
 * field incarnations, values and cleanup. */
static bool scoped_return_prewrite_read(const NLCheckedFragment *f,
                                        NLCheckedNodeId id,
                                        const NLIfReturnView *view,
                                        size_t stream, bool staged_sibling)
{
    const NLIfFieldView *field = &view->field;
    NLIfFieldEvent read, change;
    if (!nl_checked_if_return_event(f, id, stream, 0, &read) || read.change ||
        !nl_checked_if_return_event(f, id, stream, 1, &change) ||
        !change.change || read.field.access != NL_ACCESS_READ ||
        read.field.base != field->base || read.field.parent != field->root ||
        read.field.parent_incarnation != field->incarnation ||
        read.field.index >= 2 ||
        read.field.child != (read.field.index == field->index
                                 ? field->child
                                 : field->sibling) ||
        read.field.parent_fact != change.field.parent_fact)
        return false;

    const NLCheckedFragment *graph = f;
    NLCheckedNodeId block_id = view->replay_root;
    if (stream == view->normal_arm) {
        graph = field->arms[stream].artifact;
        const NLCheckedNodeView *root =
            nl_checked_node_view(graph, nl_checked_root(graph));
        if (!root || root->kind != NL_CHECKED_IF_ARM || root->terminates)
            return false;
        block_id = root->initializer;
    }
    const NLCheckedNodeView *block = nl_checked_node_view(graph, block_id);
    if (!block || block->kind != NL_CHECKED_BLOCK || block->item_count < 1 ||
        block->item_count > 2)
        return false;
    const NLCheckedNodeView *binding =
        nl_checked_node_view(graph, block->first_item);
    const NLCheckedNodeView *value = nl_checked_node_view(graph, read.node);
    const NLTypeId u8 = field->result.type;
    if (!binding || binding->kind != NL_CHECKED_BINDING || !binding->symbol ||
        binding->initializer != read.node || !value ||
        value->kind != NL_CHECKED_FIELD_READ || value->type != u8 ||
        value->value_use != NL_VALUE_COPIED)
        return false;
    if (block->item_count == 2) {
        const NLCheckedNodeView *discard =
            nl_checked_node_view(graph, binding->next_item);
        const NLCheckedNodeView *copy =
            discard ? nl_checked_node_view(graph, discard->initializer) : NULL;
        if (!discard || discard->kind != NL_CHECKED_STATEMENT ||
            discard->next_item || !copy ||
            copy->kind != NL_CHECKED_IDENTIFIER ||
            copy->symbol != binding->symbol || copy->type != u8 ||
            copy->value_use != NL_VALUE_COPIED)
            return false;
    } else if (binding->next_item)
        return false;

    const NLCheckedNodeView *loan = nl_checked_node_view(graph, block->tail);
    if (!loan || loan->kind != NL_CHECKED_LOAN_HEADER ||
        loan->loan.access != NL_ACCESS_WRITE)
        return false;
    const NLCheckedNodeView *body =
        nl_checked_node_view(graph, loan->initializer);
    if (!nl_c17_completed_loan(loan, body) || body->item_count ||
        body->tail != change.node)
        return false;
    if (!staged_sibling)
        return true;

    /* The checked identifier copies this binding into a fresh value slot.
     * The Return validator already walks this operand and the Read event. */
    const NLCheckedNodeView *replace = nl_checked_node_view(graph, change.node);
    const NLCheckedNodeView *ref =
        replace ? nl_checked_node_view(graph, replace->first_argument) : NULL;
    const NLCheckedNodeView *incoming =
        ref ? nl_checked_node_view(graph, ref->next_argument) : NULL;
    return read.field.index != field->index && incoming &&
           incoming->kind == NL_CHECKED_IDENTIFIER &&
           incoming->symbol == binding->symbol &&
           incoming->value_use == NL_VALUE_COPIED &&
           incoming->result_count == 1 &&
           incoming->results[0].value == change.incoming;
}

static bool scoped_return_only_write(const NLCheckedFragment *f,
                                     const NLIfFieldView *field,
                                     NLCheckedNodeId change)
{
    size_t loans = 0;
    for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *node = nl_checked_node_view(f, i);
        if (node->kind == NL_CHECKED_LOAN_HEADER &&
            (++loans != 1 || node->loan.access != NL_ACCESS_WRITE ||
             !node->field.present || node->field.parent != field->root ||
             node->field.child != field->child))
            return false;
        if (node->kind == NL_CHECKED_REPLACE && i != change)
            return false;
    }
    return loans == 1;
}

static bool scoped_return_staged_input(const NLCheckedFragment *f,
                                       const NLIfReturnView *view)
{
    const NLCheckedNodeId id = view->field.conditional;
    NLIfFieldEvent change;
    return view->normal_arm == 1 && !view->field.arms[0].event_count &&
           scoped_return_prewrite_read(f, id, view, 1, true) &&
           scoped_return_prewrite_read(f, id, view, 2, true) &&
           nl_checked_if_return_event(f, id, 2, 1, &change) &&
           scoped_return_only_write(f, &view->field, change.node);
}

/* A predicate used by this selected field IF can use the ordinary call
 * plan. The existing IF validator still checks the original and both exits. */
static bool scoped_return_predicate(const NLCheckedFragment *f,
                                    NLCheckedNodeId call, const V0Program *p)
{
    if (p->formal_body || p->unit_parameters || f->body_count != 1 ||
        f->body_calls[0] != call || f->arm_count != 2 ||
        f->arms[0].match != f->arms[1].match)
        return false;
    const NLCheckedNodeId id = f->arms[0].match;
    const NLTypeId boolean =
        nl_semantic_core_type(nl_checked_context(f), NL_TYPE_BOOL);
    NLIfReturnView view;
    NLIfFieldEvent change;
    if (!bool_root_value(f, id) || !nl_checked_if_return_view(f, id, &view) ||
        view.normal_arm != 1 || view.field.nominal != p->aggregate ||
        view.field.result.type != p->u8 ||
        v1_named_copy_source(f, view.field.condition, boolean) != call)
        return false;

    const size_t events = view.field.arms[1].event_count;
    if ((events != 1 && events != 2) || view.replay_events != events ||
        !nl_checked_if_return_event(f, id, 2, events - 1, &change) ||
        !change.change || !scoped_return_terminal_items(f, id, &view, p->u8))
        return false;
    if (events == 2 &&
        (view.field.arms[1].change_count != 1 || view.replay_changes != 1 ||
         !scoped_return_prewrite_read(f, id, &view, 1, false) ||
         !scoped_return_prewrite_read(f, id, &view, 2, false)))
        return false;

    /* Keep the scoped replace as the only write in the caller. The terminal
     * arm contains no Change. The normal replay owns this change. */
    return scoped_return_only_write(f, &view.field, change.node);
}

static bool v1_two_quantity_bool_call(const NLCheckedFragment *f,
                                      NLCheckedNodeId id, V0Program *p)
{
    NLDivisionUsizePlan plan;
    const bool field_return = p->aggregate != 0;
    if (!ordinary_entry_body(f, p) || p->scalar_depth ||
        (field_return && !scoped_return_predicate(f, id, p)) ||
        !nl_quantity_report_predicate_call_plan(f, id, &plan))
        return false;
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    /* The shared plan ties both named Copies to the ordered formals and to
     * the real comparison result. A field Return starts with a checked
     * available length. Its required width may also be a checked difference. */
    for (NLCheckedNodeId actual = call->first_argument; actual;) {
        const NLCheckedNodeId origin = v1_named_copy_source(f, actual, usize);
        const NLCheckedNodeView *source = nl_checked_node_view(f, origin);
        if (origin == actual || !source ||
            (source->kind != NL_CHECKED_USIZE_LITERAL &&
             source->kind != NL_CHECKED_USIZE_SUBTRACTION) ||
            (field_return && actual == call->first_argument &&
             source->kind != NL_CHECKED_USIZE_SUBTRACTION) ||
            !quantity_scalar(f, actual, p))
            return false;
        actual = nl_checked_node_view(f, actual)->next_argument;
    }
    const V0Function fn = {.function = plan.function,
                           .body = plan.body,
                           .result = call->type,
                           .parameter = plan.formal,
                           .quantity_parameter = true,
                           .second_quantity_parameter = plan.second_formal};
    return v0_record_function(p, &fn);
}

static bool v1_bool_call(const NLCheckedFragment *f, NLCheckedNodeId id,
                         NLCheckedNodeId condition_of, V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId type = nl_semantic_core_type(c, NL_TYPE_BOOL);
    const NLCheckedFragment *body = nl_checked_call_body(f, id);
    if (!body || body->linear_breaks || p->scalar_depth >= 2)
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const NLCheckedNodeView *selection = nl_checked_node_view(f, condition_of);
    if (!call || call->kind != NL_CHECKED_REGISTERED_CALL ||
        !call->body_backed || call->owner_call.definition.definition_checked ||
        call->terminates ||
        (!bool_root_value(f, id) &&
         (p->scalar_depth || !selection || selection->kind != NL_CHECKED_IF ||
          selection->initializer != id || !bool_root_value(f, condition_of))))
        return false;
    if (call->argument_count == 2)
        return v1_two_quantity_bool_call(f, id, p);
    const NLCheckedNodeId actual = call->first_argument;
    const NLCheckedNodeView *argument = nl_checked_node_view(f, actual);
    if (!argument)
        return false;
    const NLTypeId parameter = argument->type;
    const bool comparison =
        parameter == nl_semantic_core_type(c, NL_TYPE_USIZE);
    if (parameter != type && (!comparison || p->scalar_depth))
        return false;
    const NLSymbolId formal =
        nl_scalar_invocation_formal_at(f, id, c, parameter, type);
    if (!formal)
        return false;
    if (p->scalar_depth) {
        if (p->formal_body != f || !v1_copy_body_value(f, actual, p, type))
            return false;
    } else {
        const NLCheckedNodeId origin =
            v1_named_copy_source(f, actual, parameter);
        const NLCheckedNodeView *source = nl_checked_node_view(f, origin);
        if (!ordinary_scalar_entry(f, p) || origin == actual || !source)
            return false;
        const bool valid =
            comparison ? source->kind == NL_CHECKED_USIZE_LITERAL &&
                             quantity_scalar(f, origin, p)
                       : nl_checked_usize_comparison_kind(source->kind) &&
                             boolean_scalar(f, origin, p);
        if (!valid)
            return false;
    }
    const V0Function function = {.function = call->function,
                                 .body = body,
                                 .result = type,
                                 .parameter = formal,
                                 .quantity_parameter = comparison};
    if (comparison)
        return nl_scalar_formals_at(body, formal, p->unit, p->u8, type, c,
                                    false, parameter, 0, false, NULL) &&
               v0_record_function(p, &function);
    const NLCheckedFragment *saved_body = p->formal_body;
    const NLSymbolId saved_formal = p->formal;
    p->formal_body = body;
    p->formal = formal;
    ++p->scalar_depth;
    NLCheckedNodeId returned = 0;
    const bool valid =
        v1_copy_body(body, p, type, &returned, f, id) &&
        call->results[0].value ==
            nl_checked_node_view(body, returned)->results[0].value;
    --p->scalar_depth;
    p->formal = saved_formal;
    p->formal_body = saved_body;
    return valid && v0_record_function(p, &function);
}

static bool v0_validate_call(const NLCheckedFragment *fragment,
                             NLCheckedNodeId id, V0Program *program)
{
    /* Authenticate retained root/body allocation bases before any call-node
     * view access. The getter itself borrows canonical historical custody. */
    const NLCheckedFragment *retained = nl_checked_call_body(fragment, id);
    if (retained && retained->linear_breaks) {
        const NLCheckStatus status = nl_linear_break_owner_validate(retained);
        if (status != NL_CHECK_OK) {
            if (status == NL_CHECK_OUT_OF_MEMORY ||
                status == NL_CHECK_RESOURCE_LIMIT)
                program->copy_body_status = status;
            return false;
        }
    }
    const NLCheckedNodeView *call = nl_checked_node_view(fragment, id);
    if (call == NULL || call->kind != NL_CHECKED_REGISTERED_CALL ||
        !call->body_backed || call->owner_call.definition.definition_checked ||
        call->terminates)
        return false;
    if (call->type ==
        nl_semantic_core_type(nl_checked_context(fragment), NL_TYPE_BOOL))
        return v1_bool_call(fragment, id, 0, program);
    if (predicate_call(fragment, id, program))
        return true;
    const NLCheckedNodeView *actual =
        nl_checked_node_view(fragment, call->first_argument);
    if (call->argument_count == 1 && actual &&
        actual->type ==
            nl_semantic_core_type(nl_checked_context(fragment), NL_TYPE_BYTE))
        return octet_decoder_call(fragment, id, retained, program);
    NLSymbolId parameter = 0;
    if (!v1_call_parameter(fragment, id, program, &parameter))
        return false;
    const bool scalar = call->type == program->u8;
    if (scalar
            ? (call->result_count != 1 || call->results[0].type != program->u8)
            : (call->result_count != 0))
        return false;
    const NLCheckedFragment *body = nl_checked_call_body(fragment, id);
    NLCopyUnitView unit_proof;
    const bool unit_formals =
        !scalar && nl_checked_copy_unit_view(fragment, id, &unit_proof);
    const bool scalar_unit =
        call->type == program->unit && call->argument_count == 1;
    if ((scalar_unit &&
         !v1_scalar_unit_statement(fragment, id, body, parameter, program)) ||
        (!scalar && call->argument_count && !unit_formals && !scalar_unit))
        return false;
    if (unit_formals) {
        NLCheckStatus status =
            nl_checked_copy_unit_validate(fragment, id, &unit_proof);
        if (status == NL_CHECK_OUT_OF_MEMORY ||
            status == NL_CHECK_RESOURCE_LIMIT)
            program->copy_body_status = status;
        if (status != NL_CHECK_OK || program->u8_export ||
            program->scalar_depth)
            return false;
        const NLCheckedFragment *saved_body = program->formal_body;
        NLSymbolId saved = program->formal;
        program->formal_body = body;
        program->formal = parameter;
        const NLCopyBodyParameters *saved_unit = program->unit_parameters;
        program->unit_parameters = &unit_proof.parameters;
        const bool valid =
            v0_validate_node(body, nl_checked_root(body), program);
        program->formal_body = saved_body;
        program->formal = saved;
        program->unit_parameters = saved_unit;
        if (!valid)
            return false;
        NLIfFieldView joined;
        if (nl_if_call_two_normal_view(body, &joined))
            program->two_normal_unit = true;
    }
    if (scalar) {
        if (program->scalar_depth >= 2)
            return false;
        ++program->scalar_depth;
        const NLCheckedFragment *saved_body = program->formal_body;
        const NLSymbolId saved_formal = program->formal;
        program->formal_body = body;
        program->formal = parameter;
        NLCheckedNodeId returned = 0;
        NLCopyBodyView proof;
        const bool temporal = nl_checked_copy_body_view(fragment, id, &proof);
        bool valid =
            !temporal &&
            v1_copy_body(body, program, program->u8, &returned, fragment, id) &&
            call->results[0].value ==
                nl_checked_node_view(body, returned)->results[0].value;
        /* Borrow the retained Copy history for the remaining dedicated
         * callers. Ordinary scoped Changes use the common Copy plan. */
        NLCopyBodyParameters parameters;
        const bool write_formals =
            nl_checked_copy_body_parameters(fragment, id, &parameters);
        const bool readonly_formal =
            body->copy_body && !body->copy_body->formal_write && parameter &&
            body->copy_body->readonly_parameter == parameter;
        if (temporal && !program->u8_export &&
            (parameter == 0 || write_formals || readonly_formal)) {
            const NLSemanticContext *context = nl_checked_context(fragment);
            const bool direct =
                program->scalar_depth == 1 && !parameter &&
                program->entry_function &&
                program->entry_function <= context->function_count &&
                fragment->body_owner ==
                    context->functions[program->entry_function - 1].body;
            const NLCheckStatus status =
                direct ? nl_copy_body_c17_validate(fragment, id, &proof)
                       : nl_checked_copy_body_validate(fragment, id, &proof);
            if (status == NL_CHECK_OUT_OF_MEMORY ||
                status == NL_CHECK_RESOURCE_LIMIT)
                program->copy_body_status = status;
            valid = status == NL_CHECK_OK &&
                    (!readonly_formal || nl_copy_body_readonly_valid(body));
            for (size_t i = 1; valid && i <= nl_checked_node_count(body); ++i) {
                const NLCheckedNodeView *v = nl_checked_node_view(body, i);
                if (v->kind == NL_CHECKED_AGGREGATE)
                    valid = avs_shape(body, v->type, program);
            }
            if (valid && body->copy_body && body->copy_body->current_loop)
                valid = current_copy_selection(
                    body, body->copy_body->current_loop, program);
            if (valid && body->copy_body && body->copy_body->current_call)
                valid = program->scalar_depth == 1 &&
                        nl_copy_body_forward_origin(body) &&
                        v0_validate_call(body, body->copy_body->current_call,
                                         program);
        }
        program->formal_body = saved_body;
        program->formal = saved_formal;
        --program->scalar_depth;
        if (!valid)
            return false;
    }
    NLCopyBodyParameters parameters;
    const NLSymbolId ref_parameter =
        nl_checked_copy_body_parameters(fragment, id, &parameters)
            ? parameters.parameters[0]
            : 0;
    const V0Function function = {.function = call->function,
                                 .body = body,
                                 .result = call->type,
                                 .parameter = parameter,
                                 .ref_parameter = ref_parameter};
    const size_t previous_count = program->count;
    if (!v0_record_function(program, &function))
        return false;
    return program->count == previous_count || scalar || unit_formals ||
           scalar_unit ||
           v0_validate_node(body, nl_checked_root(body), program);
}

static bool v0_validate_block(const NLCheckedFragment *fragment,
                              const NLCheckedNodeView *block,
                              V0Program *program)
{
    size_t count = 0;
    NLCheckedNodeId item = block->first_item;
    while (item != 0) {
        const NLCheckedNodeView *view = nl_checked_node_view(fragment, item);
        if (view == NULL || !v0_validate_node(fragment, item, program))
            return false;
        item = view->next_item;
        ++count;
    }
    if (count != block->item_count)
        return false;
    return block->tail == 0 || v0_validate_node(fragment, block->tail, program);
}

static bool if_original_carrier(const NLCheckedFragment *f, NLCheckedNodeId id,
                                const NLCheckedIfParts *control,
                                const NLIfFieldView *proof, V0Program *p)
{
    const NLIfFieldView view = *proof;
    /* The current validators establish the normal/RETURN worlds. Require
     * the same owned branch structure and condition for any field result. */
    if (p->u8_export || p->scalar_depth || !avs_shape(f, view.nominal, p) ||
        !runtime_boolean_scalar_at(f, view.condition, p, id))
        return false;
    /* The formal pointer maps to the caller original only through a validated
     * actual->formal handoff. No callee constructor or copied byte is a
     * carrier. */
    if (f == p->formal_body && p->unit_parameters) {
        const NLCopyBodyParameters *a = p->unit_parameters;
        return a->field.parent == view.root && a->field.child == view.child &&
               a->field.index == view.index && a->field.base == view.base &&
               a->field.parent_incarnation == view.incarnation &&
               a->field.child_incarnation == view.child_incarnation;
    }
    /* Source-issued entry binding establishes the physical C carrier. */
    const NLCheckedNodeView *declaration = NULL;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, i);
        if (n->kind == NL_CHECKED_BINDING && n->symbol == view.base) {
            if (declaration)
                return false;
            declaration = n;
        }
    }
    if (!declaration ||
        declaration->span.end_byte > control->choice->span.start_byte ||
        !avs_construction(f, declaration->initializer, p))
        return false;
    NLSemanticBindingView binding;
    NLSemanticPlaceView root;
    return nl_semantic_binding_view(view.entry, view.base, &binding) &&
           nl_semantic_place_view(view.entry, view.root, &root) &&
           binding.place == view.root && binding.availability == NL_AVAILABLE &&
           root.incarnation == view.incarnation && root.type == view.nominal &&
           root.fixed_fields[view.index] == view.child;
}

/* The replay has verified the arms, original field, and actual Return. Check
 * each node in the rendering role used by v0_emit_profile_selection and
 * gate_emit_loan. In this profile scalar operands are u8 leaves, even when
 * CHECK can prove the same value through a block. Statement blocks use
 * v0_emit_block. */
static bool if_return_scalar_emittable(const NLCheckedNodeView *node)
{
    return node && (node->kind == NL_CHECKED_U8_LITERAL ||
                    node->kind == NL_CHECKED_IDENTIFIER ||
                    node->kind == NL_CHECKED_FIELD_READ);
}

static bool if_return_statement_emittable(const NLCheckedFragment *,
                                          NLCheckedNodeId);

static bool if_return_items_emittable(const NLCheckedFragment *arm,
                                      const NLCheckedNodeView *block)
{
    for (NLCheckedNodeId id = block->first_item; id;) {
        if (!if_return_statement_emittable(arm, id))
            return false;
        id = nl_checked_node_view(arm, id)->next_item;
    }
    return true;
}

static bool if_return_statement_emittable(const NLCheckedFragment *arm,
                                          NLCheckedNodeId id)
{
    const NLCheckedNodeView *node = nl_checked_node_view(arm, id);
    if (!node)
        return false;
    switch (node->kind) {
    case NL_CHECKED_UNIT:
        return true;
    case NL_CHECKED_STATEMENT:
    case NL_CHECKED_RETURN:
        return if_return_statement_emittable(arm, node->initializer);
    case NL_CHECKED_BLOCK:
        return if_return_items_emittable(arm, node) &&
               (!node->tail || if_return_statement_emittable(arm, node->tail));
    case NL_CHECKED_BINDING: {
        const NLCheckedNodeView *init =
            nl_checked_node_view(arm, node->initializer);
        return if_return_scalar_emittable(init) ||
               (init &&
                (init->kind == NL_CHECKED_REPLACE ||
                 init->kind == NL_CHECKED_LOAN_HEADER) &&
                if_return_statement_emittable(arm, node->initializer));
    }
    case NL_CHECKED_LOAN_HEADER: {
        const NLCheckedNodeView *body =
            nl_checked_node_view(arm, node->initializer);
        const NLCheckedNodeView *tail = nl_checked_node_view(arm, body->tail);
        if (node->result_count && (!tail || tail->kind != NL_CHECKED_REPLACE))
            return false;
        return if_return_statement_emittable(arm, node->initializer);
    }
    case NL_CHECKED_REPLACE: {
        const NLCheckedNodeView *ref =
            nl_checked_node_view(arm, node->first_argument);
        return ref && if_return_scalar_emittable(
                          nl_checked_node_view(arm, ref->next_argument));
    }
    default:
        return if_return_scalar_emittable(node);
    }
}

static bool if_return_arm_emittable(const NLCheckedFragment *arm, bool value)
{
    const NLCheckedNodeView *root =
        nl_checked_node_view(arm, nl_checked_root(arm));
    const NLCheckedNodeView *block =
        nl_checked_node_view(arm, root->initializer);
    if (!if_return_items_emittable(arm, block))
        return false;
    /* The terminal tail was already checked by if_return_terminal_emittable. */
    if (root->terminates)
        return true;
    if (!value)
        return !block->tail || if_return_statement_emittable(arm, block->tail);
    const NLCheckedNodeView *tail = nl_checked_node_view(arm, block->tail);
    return if_return_scalar_emittable(tail) ||
           (tail && tail->kind == NL_CHECKED_LOAN_HEADER &&
            if_return_statement_emittable(arm, block->tail));
}

/* The field-IF C writer emits a terminating arm's block items, but has no
 * terminal-tail lowering. Reject that shape before opening generated output;
 * a genuine Return reached through a block item remains supported. */
static bool if_return_terminal_emittable(const NLIfReturnView *v)
{
    if (v->normal_arm > 1)
        return false;
    const NLCheckedFragment *arm = v->field.arms[1 - v->normal_arm].artifact;
    const NLCheckedNodeView *root =
        arm ? nl_checked_node_view(arm, nl_checked_root(arm)) : NULL;
    const NLCheckedNodeView *block =
        root ? nl_checked_node_view(arm, root->initializer) : NULL;
    return root && root->kind == NL_CHECKED_IF_ARM && root->terminates &&
           block && block->kind == NL_CHECKED_BLOCK && !block->tail;
}

static NLCheckedNodeId widening_if_condition(const NLCheckedFragment *f,
                                             NLCheckedNodeId condition,
                                             NLCheckedNodeId selection,
                                             V0Program *p,
                                             NLCheckedNodeId producers[2])
{
    const NLTypeId boolean =
        nl_semantic_core_type(nl_checked_context(f), NL_TYPE_BOOL);
    NLCheckedNodeId id = condition;
    const NLCheckedNodeView *test = nl_checked_node_view(f, id);
    while (address_name(test, boolean)) {
        id = widening_copy_initializer(f, id, boolean);
        test = nl_checked_node_view(f, id);
    }
    if (!test || (test->kind != NL_CHECKED_USIZE_EQUALITY &&
                  test->kind != NL_CHECKED_USIZE_LESS_THAN))
        return 0;
    V0Program check = *p;
    if (!runtime_boolean_scalar_impl(f, condition, &check, selection, true))
        return 0;
    const NLCheckedNodeView *left =
        nl_checked_node_view(f, test->first_argument);
    if (!left)
        return 0;
    const NLCheckedNodeId lhs =
        widening_comparison_origin(f, test->first_argument, true, &check);
    const NLCheckedNodeId rhs =
        widening_comparison_origin(f, left->next_argument, true, &check);
    producers[0] = lhs ? lhs : rhs;
    producers[1] = lhs && rhs != lhs ? rhs : 0;
    return producers[0] ? id : 0;
}

static bool scalar_if_binding(const NLSemanticContext *c, NLSymbolId symbol,
                              NLCheckedResult value, bool ended,
                              ScalarIfPrefix *prefix)
{
    if (!symbol || symbol != prefix->bindings + 1 ||
        symbol > c->binding_count || symbol > NL_SEMANTIC_MAX_ENTRIES)
        return false;
    const NLBindingEntry *item = &c->bindings[symbol - 1];
    if (!item->hidden || item->view.availability != NL_CONSUMED ||
        item->view.type != value.type || item->view.value != value.value ||
        item->view.place != symbol)
        return false;
    prefix->ended[prefix->bindings++] = ended;
    return true;
}

static bool scalar_if_declaration(const NLCheckedFragment *f,
                                  const NLCheckedNodeView *decl, bool ended,
                                  ScalarIfPrefix *prefix)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(f, decl->first_argument);
    const NLCheckedNodeView *init = nl_checked_node_view(f, decl->initializer);
    NLSemanticValueView value;
    return decl->kind == NL_CHECKED_BINDING && decl->argument_count == 1 &&
           !decl->terminates && !decl->result_count && decl->symbol &&
           decl->symbol <= c->binding_count && receiver &&
           receiver->kind == NL_CHECKED_RECEIVER &&
           receiver->symbol == decl->symbol && !receiver->next_argument &&
           predicate_value(f, init, &value) && receiver->type == value.type &&
           predicate_name(f, receiver->name,
                          c->bindings[decl->symbol - 1].name) &&
           scalar_if_binding(c, decl->symbol, init->results[0], ended, prefix);
}

/* After call validation, count its ended formals, locals and value slots in
 * the checked caller context. The root and tail can share a result slot. */
static bool scalar_if_call_frame(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 NLSymbolId formal, NLSymbolId second_formal,
                                 ScalarIfPrefix *prefix, bool *body_values,
                                 bool bool_relay)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, call->first_argument);
    const NLCheckedFragment *body = nl_checked_call_body(f, id);
    if (!formal || !arg || !body ||
        !scalar_if_binding(c, formal, arg->results[0], true, prefix))
        return false;
    if (second_formal) {
        arg = nl_checked_node_view(f, arg->next_argument);
        if (!arg ||
            !scalar_if_binding(c, second_formal, arg->results[0], true, prefix))
            return false;
    }
    /* A callee's value slots follow the last evaluated actual. */
    const NLValueId first = arg->results[0].value;
    const NLValueId last = call->results[0].value;
    if (!first || first >= last || last > c->value_count)
        return false;
    for (NLCheckedNodeId j = 1; j <= nl_checked_node_count(body); ++j) {
        const NLCheckedNodeView *n = nl_checked_node_view(body, j);
        NLSemanticValueView value;
        if (!n || (n->kind == NL_CHECKED_BINDING &&
                   !scalar_if_declaration(body, n, true, prefix)))
            return false;
        if (n->kind == NL_CHECKED_REGISTERED_CALL) {
            if (!bool_relay)
                return false;
            const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
            const NLSymbolId inner =
                nl_scalar_invocation_formal_at(body, j, c, boolean, boolean);
            if (!scalar_if_call_frame(body, j, inner, 0, prefix, body_values,
                                      false))
                return false;
        }
        if (n->result_count) {
            const NLValueId own = n->results[0].value;
            if (own <= first || own > last ||
                !predicate_value(body, n, &value) ||
                value.carrier != NL_CARRIER_ENDED || value.owner_place)
                return false;
            body_values[own] = true;
        }
    }
    for (NLValueId own = first + 1; own <= last; ++own)
        if (!body_values[own])
            return false;
    return true;
}

static bool scalar_if_bool_frame(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 ScalarIfPrefix *prefix, bool *body_values)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    if (call->argument_count == 2) {
        NLDivisionUsizePlan plan;
        return nl_quantity_report_predicate_call_plan(f, id, &plan) &&
               scalar_if_call_frame(f, id, plan.formal, plan.second_formal,
                                    prefix, body_values, false);
    }
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, call->first_argument);
    const NLSymbolId formal =
        nl_scalar_invocation_formal_at(f, id, c, arg->type, boolean);
    return scalar_if_call_frame(f, id, formal, 0, prefix, body_values,
                                arg->type == boolean);
}

static bool widening_if_call(const NLCheckedFragment *f, NLCheckedNodeId id,
                             bool producer, bool before_widening,
                             const V0Program *p, ScalarIfPrefix *prefix,
                             bool *body_values)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    V0Program check = *p;
    NLTypeId parameter;
    if (producer && call->type == usize && widening_call(f, id, &check)) {
        parameter = p->u8;
    } else if (!producer && before_widening && call->type == p->u8 &&
               !prefix->seed && predicate_call(f, id, &check)) {
        parameter = usize;
        prefix->seed = id;
    } else {
        return false;
    }
    const NLSymbolId formal =
        nl_scalar_invocation_formal_at(f, id, c, parameter, call->type);
    return scalar_if_call_frame(f, id, formal, 0, prefix, body_values, false);
}

static bool scalar_if_prefix(const NLCheckedFragment *f, NLCheckedNodeId choice,
                             const NLCheckedNodeId producers[2],
                             NLCheckedNodeId bool_call, const V0Program *p,
                             ScalarIfPrefix *prefix, bool *body_values)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    if (!root || root->kind != NL_CHECKED_BLOCK)
        return false;
    /* Follow the binding order. The two bits identify the condition's
     * producers even when evaluation order differs from operand order. */
    const unsigned expected = producers[1] ? 3u : 1u;
    unsigned seen = 0;
    for (NLCheckedNodeId id = root->first_item; id;) {
        const NLCheckedNodeView *decl = nl_checked_node_view(f, id);
        if (!decl || decl->kind != NL_CHECKED_BINDING || !decl->initializer ||
            decl->initializer >= id ||
            (decl->next_item && decl->next_item <= id))
            return false;
        if (decl->initializer == choice) {
            if (bool_call &&
                nl_checked_node_view(f, choice)->initializer == bool_call)
                return seen == 0 &&
                       scalar_if_bool_frame(f, bool_call, prefix, body_values);
            return seen == expected;
        }
        const NLCheckedNodeView *init =
            nl_checked_node_view(f, decl->initializer);
        const unsigned bit = decl->initializer == producers[0]   ? 1u
                             : decl->initializer == producers[1] ? 2u
                                                                 : 0u;
        if (!init || (seen & bit))
            return false;
        if (init->kind == NL_CHECKED_REGISTERED_CALL) {
            const bool valid =
                bool_call ? bit && scalar_if_bool_frame(f, bool_call, prefix,
                                                        body_values)
                          : widening_if_call(f, decl->initializer, bit != 0,
                                             seen == 0, p, prefix, body_values);
            if (!valid)
                return false;
        } else if ((init->kind == NL_CHECKED_NUMERIC_CONVERSION) !=
                   (bit != 0)) {
            return false;
        }
        if (!scalar_if_declaration(f, decl, false, prefix))
            return false;
        seen |= bit;
        id = decl->next_item;
    }
    return false;
}

/* Extend the checked caller frame through one ordinary readonly call.
 * Follow the two caller Copies to their separate checked initializers. */
static bool widening_if_scalar_use(const NLCheckedFragment *f,
                                   NLCheckedNodeId choice, NLCheckedNodeId id,
                                   const V0Program *p, ScalarIfPrefix *prefix,
                                   bool *body_values)
{
    NLPureU8Call pure;
    if (id <= choice || !ordinary_scalar_entry(f, p) ||
        !nl_h_custody_result_valid(f, id) ||
        !nl_readonly_u8_contents(f, id, &pure))
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(f, id);
    if (!widening_if_copy_of(f, call->first_argument, choice, p->u8))
        return false;

    const NLSemanticContext *c = nl_checked_context(f);
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    const size_t first = prefix->bindings;
    bool after_if = false, bound = false, result_copy = false, original = false;
    for (NLCheckedNodeId i = root->first_item; i;) {
        const NLCheckedNodeView *item = nl_checked_node_view(f, i);
        if (!item || (item->next_item && item->next_item <= i))
            return false;
        const NLCheckedNodeId init = item->initializer;
        after_if = after_if || init == choice;
        if (after_if && item->kind != NL_CHECKED_RETURN) {
            if (!init || init >= i)
                return false;
            if (init == id) {
                if (bound || !scalar_if_call_frame(f, id, pure.formal, 0,
                                                   prefix, body_values, false))
                    return false;
                bound = true;
            } else if (init != choice) {
                if (bound && widening_if_copy_of(f, init, id, p->u8))
                    result_copy = true;
                else {
                    if (!widening_if_copy_of(f, init, choice, p->u8))
                        return false;
                    original |= bound;
                }
            }
            if (!scalar_if_declaration(f, item, false, prefix))
                return false;
        }
        i = item->next_item;
    }
    if (!bound || !result_copy || !original ||
        prefix->bindings != c->binding_count ||
        c->place_count != c->binding_count)
        return false;
    for (size_t i = first; i < c->place_count; ++i) {
        const NLSemanticPlaceView place = c->places[i];
        if (place.live || place.current_fact || place.current_value ||
            place.type != c->bindings[i].view.type)
            return false;
    }
    return true;
}

/* This independent field profile emits scalar leaves. The ordinary lowering
 * handles complete checked scalar expressions. */
static bool profile_if_field_emittable(const NLCheckedIfParts *control)
{
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = control->arms[a].fragment;
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(arm); ++id)
            if (nl_if_field_scalar_operation(
                    nl_checked_node_view(arm, id)->kind))
                return false;
    }
    return true;
}

static bool v0_profile_selection(const NLCheckedFragment *f, NLCheckedNodeId id,
                                 V0Program *p, bool binding)
{
    NLCheckedIfParts control;
    if (!nl_checked_if_parts(f, id, &control))
        return false;

    NLIfFieldView field;
    NLIfReturnView returned;
    NLCheckStatus status;
    if (nl_checked_if_return_view(f, id, &returned)) {
        status = nl_checked_if_return_validate(f, id, &returned);
        field = returned.field;
        if (status == NL_CHECK_OK &&
            (!if_return_terminal_emittable(&returned) ||
             !if_return_arm_emittable(control.arms[0].fragment,
                                      field.result.value != 0) ||
             !if_return_arm_emittable(control.arms[1].fragment,
                                      field.result.value != 0)))
            return false;
    } else if (nl_checked_if_field_view(f, id, &field)) {
        status = nl_checked_if_field_validate(f, id, &field);
        if (status == NL_CHECK_OK && control.choice->normal_arms == 2 &&
            !profile_if_field_emittable(&control))
            return false;
    } else {
        return binding && copy_if_selection(f, id, &control, p);
    }

    if (status == NL_CHECK_OUT_OF_MEMORY || status == NL_CHECK_RESOURCE_LIMIT)
        p->copy_body_status = status;
    return status == NL_CHECK_OK &&
           if_original_carrier(f, id, &control, &field, p);
}

/* Unit has no C carrier. Keep this shape gate shared with emission; the
 * initializer still needs the complete scoped loan/call proof walk below. */
static bool v0_unit_loan_binding(const NLCheckedFragment *fragment,
                                 const NLCheckedNodeView *view)
{
    const NLTypeId unit = nl_semantic_unit_type(nl_checked_context(fragment));
    const NLCheckedNodeView *receiver =
        nl_checked_node_view(fragment, view->first_argument);
    const NLCheckedNodeView *initializer =
        nl_checked_node_view(fragment, view->initializer);
    return view->kind == NL_CHECKED_BINDING && view->type == unit &&
           view->result_count == 0 && view->argument_count == 1 &&
           view->symbol != 0 && receiver != NULL && initializer != NULL &&
           receiver->kind == NL_CHECKED_RECEIVER &&
           receiver->symbol == view->symbol && receiver->type == unit &&
           initializer->kind == NL_CHECKED_LOAN_HEADER &&
           initializer->type == unit && initializer->result_count == 0;
}

/* Both scalar-result and field-result loop admission paths collect the
 * same authenticated helper. No Program placement guard is removed. */
static bool current_helper_selection(const NLLinearBreakView *v, V0Program *p)
{
    if (v->incoming_call) {
        NLPureU8Call pure;
        bool local_copy = false;
        /* v is the immediately preceding successful loop validation. Its
         * private records authenticate all helper return worlds; standalone
         * predicate admission deliberately remains normal-arm-only. */
        if (!nl_h_custody_result_valid(v->iteration, v->incoming_call))
            return false;
        if (!nl_pure_u8_contents(v->iteration, v->incoming_call, &pure) &&
            !nl_readonly_u8_contents(v->iteration, v->incoming_call, &pure)) {
            NLCopyLocalCall local;
            if (!nl_copy_body_local_contents(v->iteration, v->incoming_call,
                                             &local))
                return false;
            /* Consume the already-issued Copy replay, including its exact
             * entry, local ending and completed caller seal. The borrowed
             * metadata alone never admits a callee or substitutes a root. */
            const NLCheckStatus status =
                nl_copy_body_local_validate(v->iteration, v->incoming_call);
            if (status != NL_CHECK_OK) {
                if (status == NL_CHECK_OUT_OF_MEMORY ||
                    status == NL_CHECK_RESOURCE_LIMIT)
                    p->copy_body_status = status;
                return false;
            }
            /* The CLI has one two-u8 C carrier declaration. Preserve that
             * existing nominal/layout boundary for this local as well. */
            for (NLCheckedNodeId i = 1; i <= nl_checked_node_count(local.body);
                 ++i) {
                const NLCheckedNodeView *n =
                    nl_checked_node_view(local.body, i);
                if (n->kind == NL_CHECKED_AGGREGATE &&
                    !avs_shape(local.body, n->type, p))
                    return false;
            }
            pure = (NLPureU8Call){.body = local.body,
                                  .formal = local.formal,
                                  .function = local.function};
            local_copy = true;
            p->current_local_copy = true;
        }
        const bool quantity = pure.selection != 0;
        p->current_readonly_call |= !quantity;
        V0Function *prior = v0_find_function(p, pure.function);
        if (prior) {
            if (prior->quantity_parameter != quantity || prior->result != p->u8)
                return false;
            if (local_copy) {
                if (prior->ref_parameter)
                    return false;
                /* Keep the representative body/formal of the exact replay
                 * just validated, not an unrelated prior call instance. */
                prior->body = pure.body;
                prior->parameter = pure.formal;
                prior->current_local_copy = true;
            }
        } else {
            if (p->count == NL_SEMANTIC_MAX_FUNCTION_DECLARATIONS)
                return false;
            p->functions[p->count++] =
                (V0Function){.function = pure.function,
                             .body = pure.body,
                             .result = p->u8,
                             .parameter = pure.formal,
                             .ref_parameter = 0,
                             .quantity_parameter = quantity,
                             .current_local_copy = local_copy};
        }
    }
    return true;
}

/* Borrow the already validated current relation's actual loan target. The
 * normal loan emitter uses this source/index too; an observation cannot
 * substitute the primary field for the second field's real store. */
static bool current_loan_field(const NLLinearBreakView *p,
                               const NLCheckedNodeView *loan, size_t *index)
{
    const NLSemanticContext *entry = p->entry_world;
    if (!entry || !p->root || p->root > entry->place_count || !loan ||
        loan->kind != NL_CHECKED_LOAN_HEADER || !loan->field.present ||
        loan->loan.source != p->base || loan->field.parent != p->root ||
        loan->field.nominal != p->nominal || loan->field.index >= 2 ||
        loan->field.child != loan->loan.place || !loan->loan.place ||
        loan->loan.place > entry->place_count)
        return false;
    const NLSemanticPlaceView root = entry->places[p->root - 1],
                              child = entry->places[loan->loan.place - 1];
    if (root.fixed_fields[loan->field.index] != loan->loan.place ||
        loan->field.parent_incarnation != root.incarnation ||
        loan->field.child_incarnation != child.incarnation)
        return false;
    *index = loan->field.index;
    return true;
}

/* Transport only the existing successfully validated current relation.
 * In particular a numeric node ID in another owner is not this call. */
static bool current_terminal_call_shape(const NLLinearBreakView *p)
{
    if (!p->terminal_call)
        return true;
    if (p->paired_current || !p->iteration || !p->breaking ||
        !p->terminal_helper_body || !p->terminal_helper_formal ||
        !p->terminal_helper_selection)
        return false;
    const NLCheckedNodeView *call =
        nl_checked_node_view(p->breaking, p->terminal_call);
    const NLCheckedNodeView *actual =
        call ? nl_checked_node_view(p->breaking, call->first_argument) : NULL;
    const NLCheckedNodeView *incoming =
        nl_checked_node_view(p->iteration, p->incoming_call);
    const NLCheckedNodeView *root = nl_checked_node_view(
        p->terminal_helper_body, nl_checked_root(p->terminal_helper_body));
    const NLCheckedNodeView *choice = nl_checked_node_view(
        p->terminal_helper_body, p->terminal_helper_selection);
    const NLTypeId u8 =
        nl_semantic_core_type(nl_checked_context(p->breaking), NL_TYPE_U8);
    return call && incoming && actual && root && choice &&
           call->kind == NL_CHECKED_REGISTERED_CALL &&
           call->function == incoming->function && call->argument_count == 1 &&
           call->result_count == 1 && call->type == u8 &&
           actual->kind == NL_CHECKED_IDENTIFIER &&
           actual->symbol == p->phase_symbol &&
           actual->value_use == NL_VALUE_COPIED && !actual->next_argument &&
           actual->type ==
               nl_semantic_core_type(nl_checked_context(p->breaking),
                                     NL_TYPE_USIZE) &&
           nl_checked_context(p->terminal_helper_body) ==
               nl_checked_context(p->breaking) &&
           !root->terminates && root->tail == p->terminal_helper_selection &&
           choice->normal_arms == 2;
}

/* A borrow of the already validated cyclic proof. Keep admission and
 * serialization on the same typed terminal-result subset; the separate
 * H/current consumer still declines paired relations. */
static bool current_old_result_shape(const NLLinearBreakView *p)
{
    if (!p->changing_current || !p->terminal_old || p->scalar_loop ||
        !p->breaking || !p->terminal_loan || !current_terminal_call_shape(p))
        return false;
    size_t loans = 0, index = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(p->iteration);
         ++id) {
        const NLCheckedNodeView *loan = nl_checked_node_view(p->iteration, id);
        if (loan && loan->kind == NL_CHECKED_LOAN_HEADER) {
            if (!current_loan_field(p, loan, &index))
                return false;
            ++loans;
        }
    }
    if (loans != (p->paired_current ? 2u : 1u) ||
        !current_loan_field(
            p, nl_checked_node_view(p->breaking, p->terminal_loan), &index) ||
        index != p->index)
        return false;
    const NLTypeId u8 =
        nl_semantic_core_type(nl_checked_context(p->breaking), NL_TYPE_U8);
    const NLCheckedNodeView *root =
        nl_checked_node_view(p->breaking, nl_checked_root(p->breaking));
    const NLCheckedNodeView *block =
        root ? nl_checked_node_view(p->breaking, root->initializer) : NULL;
    if (p->result.type != u8 || p->terminal_change.type != u8 || !block ||
        block->kind != NL_CHECKED_BLOCK || block->tail)
        return false;
    size_t count = 0;
    bool terminal_call_seen = false;
    for (NLCheckedNodeId id = block->first_item; id;) {
        const NLCheckedNodeView *n = nl_checked_node_view(p->breaking, id);
        const NLCheckedNodeView *value =
            n ? nl_checked_node_view(p->breaking, n->initializer) : NULL;
        if (!n || !value || ++count > block->item_count)
            return false;
        if (n->kind == NL_CHECKED_BREAK)
            return !n->next_item && count == block->item_count &&
                   terminal_call_seen == (p->terminal_call != 0) &&
                   n->initializer == p->break_value && value->type == u8 &&
                   (value->kind == NL_CHECKED_IDENTIFIER ||
                    (value->kind == NL_CHECKED_LOAN_HEADER &&
                     n->initializer == p->terminal_loan));
        if (n->kind != NL_CHECKED_BINDING ||
            (value->kind != NL_CHECKED_IDENTIFIER &&
             value->kind != NL_CHECKED_U8_LITERAL &&
             value->kind != NL_CHECKED_USIZE_LITERAL &&
             value->kind != NL_CHECKED_FIELD_READ &&
             !(value->kind == NL_CHECKED_REGISTERED_CALL &&
               n->initializer == p->terminal_call && !terminal_call_seen) &&
             !(value->kind == NL_CHECKED_LOAN_HEADER &&
               n->initializer == p->terminal_loan)))
            return false;
        if (value->kind == NL_CHECKED_REGISTERED_CALL)
            terminal_call_seen = true;
        id = n->next_item;
    }
    return false;
}

static bool current_copy_selection(const NLCheckedFragment *f,
                                   NLCheckedNodeId loop, V0Program *p)
{
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    const NLSymbolId readonly =
        f->copy_body ? f->copy_body->readonly_parameter : 0;
    const NLCopyBodyProof *copy = f->copy_body;
    const bool wrapper = copy && copy->caller && p->scalar_depth == 2 &&
                         nl_copy_body_forward_origin(copy->caller) &&
                         copy->caller->copy_body->current_call == copy->call;
    if (p->u8_export || (p->scalar_depth != 1 && !wrapper) ||
        p->formal_body != f || p->formal != readonly ||
        (readonly && !nl_copy_body_readonly_valid(f)) || !root ||
        root->kind != NL_CHECKED_BLOCK || root->terminates || !root->tail ||
        f->body_count || f->arm_count != 1 ||
        copy_origin(f, root->tail) != loop)
        return false;
    NLLinearBreakView v = {0};
    NLCheckStatus status = nl_linear_break_owner_validate(f);
    if (status == NL_CHECK_OK)
        status = nl_linear_break_validate(f, loop, &v);
    if (status == NL_CHECK_OUT_OF_MEMORY || status == NL_CHECK_RESOURCE_LIMIT)
        p->copy_body_status = status;
    if (status != NL_CHECK_OK || !v.changing_current || !v.terminal_old ||
        v.readonly_parameter != readonly || v.paired_current || v.scalar_loop ||
        v.preloop_call || v.incoming_if || v.incoming_call || v.terminal_call ||
        v.result.type != p->u8 || !current_old_result_shape(&v) ||
        !avs_shape(f, v.nominal, p))
        return false;
    p->uses_usize = p->current_loop = p->linear_break = true;
    p->current_callee = true;
    return true;
}

static bool linear_break_selection(const NLCheckedFragment *f,
                                   NLCheckedNodeId id, V0Program *p)
{
    NLLinearBreakView v;
    if (p->u8_export || p->scalar_depth || p->formal_body)
        return false;
    const NLCheckStatus status = nl_linear_break_validate(f, id, &v);
    if (status == NL_CHECK_OK && v.paired_current && !v.terminal_old)
        return false;
    if (status == NL_CHECK_OUT_OF_MEMORY || status == NL_CHECK_RESOURCE_LIMIT)
        p->copy_body_status = status;
    if (status != NL_CHECK_OK || !avs_shape(f, v.nominal, p))
        return false;
    if (v.call && !v0_validate_call(v.caller, v.call, p))
        return false;
    if (!current_helper_selection(&v, p))
        return false;
    if (v.changing_current && v.terminal_old) {
        if (!current_old_result_shape(&v))
            return false;
        p->current_loop = true;
        p->uses_usize = true;
    }
    p->linear_break = true;
    if (v.stuttering) {
        p->stuttering_loop = true;
        p->uses_usize = true;
    }
    return true;
}

static bool v0_validate_node(const NLCheckedFragment *fragment,
                             NLCheckedNodeId id, V0Program *program)
{
    const NLCheckedNodeView *view = nl_checked_node_view(fragment, id);
    if (view == NULL)
        return false;

    switch (view->kind) {
    case NL_CHECKED_FIELD_READ:
    case NL_CHECKED_U8_LITERAL:
    case NL_CHECKED_USIZE_LITERAL:
    case NL_CHECKED_USIZE_ADDITION:
    case NL_CHECKED_USIZE_SUBTRACTION:
    case NL_CHECKED_USIZE_MULTIPLICATION:
    case NL_CHECKED_USIZE_EQUALITY:
    case NL_CHECKED_USIZE_LESS_THAN:
    case NL_CHECKED_USIZE_COMPARISON:
    case NL_CHECKED_IDENTIFIER:
        return v1_scalar(fragment, id, program) ||
               loop_quantity_scalar(fragment, id, program) ||
               boolean_scalar(fragment, id, program) ||
               gate_ptr(fragment, id, program);
    case NL_CHECKED_IF:
        return v0_profile_selection(fragment, id, program, false);
    case NL_CHECKED_PTR_FROM_REF:
        return gate_ptr(fragment, id, program);
    case NL_CHECKED_REPLACE:
        return gate_replace(fragment, id, program, 0);
    case NL_CHECKED_LOAN_HEADER:
        return gate_loan(fragment, view, program);
    case NL_CHECKED_AGGREGATE_BINDING:
        return avs_destructuring(fragment, view, program);
    case NL_CHECKED_BINDING: {
        const NLCheckedNodeView *receiver =
            nl_checked_node_view(fragment, view->first_argument);
        const NLCheckedNodeView *initializer =
            nl_checked_node_view(fragment, view->initializer);
        return view->type == program->unit && view->argument_count == 1 &&
               view->symbol != 0 && receiver != NULL && initializer != NULL &&
               receiver->kind == NL_CHECKED_RECEIVER &&
               receiver->symbol == view->symbol &&
               receiver->type == initializer->type &&
               ((v0_unit_loan_binding(fragment, view) &&
                 v0_validate_node(fragment, view->initializer, program)) ||
                loop_quantity_scalar(fragment, view->initializer, program) ||
                gate_numeric_conversion(fragment, view->initializer, program) ||
                (initializer->type ==
                     nl_semantic_core_type(nl_checked_context(fragment),
                                           NL_TYPE_BYTE) &&
                 octet_record_entry(fragment, program) &&
                 octet_byte_copy(fragment, view->initializer, 0)) ||
                gate_address_data(fragment, initializer, program) ||
                runtime_boolean_scalar_at(fragment, view->initializer, program,
                                          0) ||
                (receiver->type == program->u8 &&
                 ((initializer->kind == NL_CHECKED_IF &&
                   v0_profile_selection(fragment, view->initializer, program,
                                        true)) ||
                  (initializer->kind == NL_CHECKED_LOOP &&
                   linear_break_selection(fragment, view->initializer,
                                          program)) ||
                  v1_scalar(fragment, view->initializer, program) ||
                  (initializer->kind == NL_CHECKED_REGISTERED_CALL &&
                   initializer->type == program->u8 &&
                   v0_validate_call(fragment, view->initializer, program)) ||
                  (initializer->kind == NL_CHECKED_LOAN_HEADER &&
                   initializer->loan.access == NL_ACCESS_WRITE &&
                   v0_validate_node(fragment, view->initializer, program)))) ||
                (avs_shape(fragment, receiver->type, program) &&
                 avs_construction(fragment, view->initializer, program)) ||
                (gate_type(fragment, receiver->type, NL_TYPE_PTR, program) &&
                 v0_validate_node(fragment, view->initializer, program)));
    }
    case NL_CHECKED_BLOCK:
        return v0_validate_block(fragment, view, program);
    case NL_CHECKED_STATEMENT:
        return view->initializer != 0 &&
               v0_validate_node(fragment, view->initializer, program);
    case NL_CHECKED_REGISTERED_CALL:
        return v0_validate_call(fragment, id, program);
    case NL_CHECKED_RETURN:
        return view->terminates && view->initializer != 0 &&
               view->returned.type == program->unit &&
               v0_validate_node(fragment, view->initializer, program);
    case NL_CHECKED_UNIT:
        return view->type == program->unit && view->result_count == 0;
    default:
        return false;
    }
}

static bool v0_indent(FILE *stream, size_t depth)
{
    for (size_t i = 0; i < depth; ++i)
        if (fputs("    ", stream) < 0)
            return false;
    return true;
}

static bool v0_emit_node(FILE *, const NLCheckedFragment *, NLCheckedNodeId,
                         size_t);

static bool emit_current_binding(FILE *stream, const NLCheckedFragment *f,
                                 const NLCheckedNodeView *binding, size_t depth)
{
    if (binding->kind != NL_CHECKED_BINDING)
        return true;
    /* Optional observations of the already-admitted caller frame. This
     * selects C carrier names only; it neither admits a call nor issues a
     * current proof. Literal-input and zero-argument output stays identical. */
    NLSymbolId caller = 0;
    for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
        const NLCheckedNodeView *call = nl_checked_node_view(f, id);
        if (call->kind != NL_CHECKED_REGISTERED_CALL ||
            call->argument_count != 1 || !current_caller_value(f, id))
            continue;
        const NLCheckedNodeView *input =
            nl_checked_node_view(f, copy_origin(f, call->first_argument));
        if (input && input->kind == NL_CHECKED_FIELD_READ)
            caller = input->field.base;
    }
    /* The admitted wrapper can take an independent scalar while its result
     * later updates a live caller original. Select that existing C carrier
     * from the exact checked return/Change dataflow, not from the actual's
     * spelling or value. This only emits optional observations. */
    if (!caller)
        for (NLCheckedNodeId id = 1; id <= nl_checked_node_count(f); ++id) {
            const NLCheckedNodeView *call = nl_checked_node_view(f, id);
            const NLCheckedFragment *body =
                call->kind == NL_CHECKED_REGISTERED_CALL
                    ? nl_checked_call_body(f, id)
                    : NULL;
            if (!body || !body->copy_body || !body->copy_body->current_call ||
                !body->copy_body->readonly_parameter)
                continue;
            for (NLCheckedNodeId i = id + 1; i <= nl_checked_node_count(f);
                 ++i) {
                const NLCheckedNodeView *n = nl_checked_node_view(f, i);
                const NLCheckedNodeView *ref =
                    n->kind == NL_CHECKED_REPLACE
                        ? nl_checked_node_view(f, n->first_argument)
                        : NULL;
                if (ref && n->field.present &&
                    n->field.access == NL_ACCESS_WRITE &&
                    copy_origin(f, ref->next_argument) == id) {
                    if (caller && caller != n->field.base)
                        return false;
                    caller = n->field.base;
                }
            }
        }
    if (!f->linear_breaks && !caller)
        return true;
    const NLCheckedNodeView *value =
        nl_checked_node_view(f, binding->initializer);
    if (value->kind == NL_CHECKED_AGGREGATE &&
        (f->linear_breaks || binding->symbol == caller) &&
        (!v0_indent(stream, depth) ||
         fprintf(stream, "NL_LOOP_BIND(&nl_local_%zu.f0, &nl_local_%zu.f1);\n",
                 binding->symbol, binding->symbol) < 0))
        return false;
    if (caller && value->kind == NL_CHECKED_LOAN_HEADER &&
        value->loan.source == caller && value->loan.access == NL_ACCESS_WRITE &&
        (!v0_indent(stream, depth) ||
         fprintf(stream, "NL_CURRENT_LOCAL(%zu, nl_local_%zu);\n",
                 binding->symbol, binding->symbol) < 0))
        return false;
    return value->kind != NL_CHECKED_FIELD_READ ||
           (v0_indent(stream, depth) &&
            fprintf(stream, "NL_LOOP_READ(&nl_local_%zu.f%zu, nl_local_%zu);\n",
                    value->field.base, value->field.index,
                    binding->symbol) >= 0);
}

static bool v0_emit_items(FILE *stream, const NLCheckedFragment *fragment,
                          const NLCheckedNodeView *block, size_t depth,
                          bool observe)
{
    NLCheckedNodeId item = block->first_item;
    while (item != 0) {
        const NLCheckedNodeView *view = nl_checked_node_view(fragment, item);
        if (view == NULL || !v0_emit_node(stream, fragment, item, depth))
            return false;
        /* Optional native observations read the caller's original live C
         * carrier after the actual source operation, never a model copy. */
        if (observe && view->kind == NL_CHECKED_BINDING) {
            const NLCheckedNodeView *value =
                nl_checked_node_view(fragment, view->initializer);
            if (value->kind == NL_CHECKED_AGGREGATE &&
                (!v0_indent(stream, depth) ||
                 fprintf(stream,
                         "NL_UNIT_CALL_BIND(&nl_local_%zu.f0, "
                         "&nl_local_%zu.f1);\n",
                         view->symbol, view->symbol) < 0))
                return false;
            if (value->kind == NL_CHECKED_FIELD_READ &&
                (!v0_indent(stream, depth) ||
                 fprintf(stream,
                         "NL_UNIT_CALL_READ(&nl_local_%zu.f%zu, "
                         "nl_local_%zu);\n",
                         value->field.base, value->field.index,
                         view->symbol) < 0))
                return false;
        }
        if (!emit_current_binding(stream, fragment, view, depth))
            return false;
        item = view->next_item;
    }
    if (block->tail != 0 && !v0_emit_node(stream, fragment, block->tail, depth))
        return false;
    return true;
}
static bool v0_emit_block(FILE *stream, const NLCheckedFragment *fragment,
                          const NLCheckedNodeView *block, size_t depth)
{
    if (!v0_indent(stream, depth) || fputs("{\n", stream) < 0 ||
        !v0_emit_items(stream, fragment, block, depth + 1, false))
        return false;
    return v0_indent(stream, depth) && fputs("}\n", stream) >= 0;
}

static bool v0_emit_unit_body(FILE *stream, const V0Function *fn,
                              const NLCheckedNodeView *root, bool observe)
{
    /* Discardable source formals need not be read. As in the scalar body
     * emitter, suppress strict-C unused warnings without a guest operation. */
    return fputs("{\n", stream) >= 0 &&
           (!fn->parameter ||
            fprintf(stream, "    (void)nl_local_%zu;\n", fn->parameter) >= 0) &&
           (!fn->ref_parameter || fprintf(stream, "    (void)nl_local_%zu;\n",
                                          fn->ref_parameter) >= 0) &&
           v0_emit_items(stream, fn->body, root, 1, observe) &&
           fputs("}\n", stream) >= 0;
}

static const char *v1_c_scalar_type(const NLSemanticContext *, NLTypeId);
static bool emit_numeric_conversion(FILE *, const NLCheckedFragment *,
                                    const NLCheckedNodeView *, const char *);

static bool avs_has_inline_conversion(const NLCheckedFragment *fragment,
                                      const NLCheckedNodeView *aggregate)
{
    for (NLCheckedNodeId id = aggregate->first_argument; id;) {
        const NLCheckedNodeView *field = nl_checked_node_view(fragment, id);
        const NLCheckedNodeView *value =
            nl_checked_node_view(fragment, field->initializer);
        if (value->kind == NL_CHECKED_NUMERIC_CONVERSION)
            return true;
        id = field->next_argument;
    }
    return false;
}

/* C initializer evaluation order is unspecified. Compute the checked
 * inline values as full expressions in the source's field order. */
static bool avs_emit_field_values(FILE *stream,
                                  const NLCheckedFragment *fragment,
                                  const NLCheckedNodeView *aggregate,
                                  size_t depth)
{
    for (NLCheckedNodeId id = aggregate->first_argument; id;) {
        const NLCheckedNodeView *field = nl_checked_node_view(fragment, id);
        const NLCheckedNodeView *value =
            nl_checked_node_view(fragment, field->initializer);
        const char *carrier =
            v1_c_scalar_type(nl_checked_context(fragment), value->type);
        if (!v0_indent(stream, depth) ||
            fprintf(stream, "const %s nl_field_value_%zu = ", carrier, id) <
                0 ||
            !(value->kind == NL_CHECKED_NUMERIC_CONVERSION
                  ? emit_numeric_conversion(stream, fragment, value, carrier)
                  : v1_emit_scalar(stream, value)) ||
            fputs(";\n", stream) < 0)
            return false;
        id = field->next_argument;
    }
    return true;
}

static bool avs_emit_initializer(FILE *stream,
                                 const NLCheckedFragment *fragment,
                                 const NLCheckedNodeView *aggregate,
                                 bool staged)
{
    if (fputs("{ ", stream) < 0)
        return false;
    for (NLCheckedNodeId id = aggregate->first_argument; id != 0;) {
        const NLCheckedNodeView *field = nl_checked_node_view(fragment, id);
        const NLCheckedNodeView *value =
            nl_checked_node_view(fragment, field->initializer);
        if (fprintf(stream, ".f%zu = ", field->field_index) < 0 ||
            (staged ? fprintf(stream, "nl_field_value_%zu", id) < 0
                    : !v1_emit_scalar(stream, value)) ||
            fputs(", ", stream) < 0)
            return false;
        id = field->next_argument;
    }
    return fputs("}", stream) >= 0;
}

static bool gate_emit_ptr(FILE *stream, const NLCheckedFragment *f,
                          const NLCheckedNodeView *v)
{
    if (v->kind == NL_CHECKED_LOAN_HEADER)
        return fprintf(stream, "nl_loan_result_%zu", v->loan.scope) >= 0;
    if (v->kind == NL_CHECKED_PTR_FROM_REF)
        v = nl_checked_node_view(f, v->first_argument);
    return v != NULL && v->kind == NL_CHECKED_IDENTIFIER &&
           fprintf(stream, "nl_local_%zu", v->symbol) >= 0;
}

static bool emit_address_data(FILE *stream, const NLCheckedFragment *f,
                              const NLCheckedNodeView *v)
{
    if (v->kind == NL_CHECKED_IDENTIFIER)
        return fprintf(stream, "nl_local_%zu", v->symbol) >= 0;
    const NLCheckedNodeView *left = nl_checked_node_view(f, v->first_argument);
    if (left == NULL)
        return false;
    if (v->kind == NL_CHECKED_ADDR_FROM_PTR)
        return fputs("(uintptr_t)(const void *)", stream) >= 0 &&
               gate_emit_ptr(stream, f, left);
    if (v->kind == NL_CHECKED_ADDRESS_DATA_CONVERSION)
        return fprintf(stream, "(uintptr_t)nl_local_%zu", left->symbol) >= 0;
    const NLCheckedNodeView *right =
        nl_checked_node_view(f, left->next_argument);
    if (right == NULL)
        return false;
    if (nl_coordinate_operation(v->kind)) {
        const bool remainder = v->kind == NL_CHECKED_UINTPTR_REMAINDER;
        const char op = remainder                                ? '%'
                        : v->kind == NL_CHECKED_UINTPTR_ADDITION ? '+'
                                                                 : '-';
        return fprintf(stream, "(%s)((uintmax_t)nl_local_%zu %c (uintmax_t)",
                       remainder ? "size_t" : "uintptr_t", left->symbol,
                       op) >= 0 &&
               (right->kind == NL_CHECKED_USIZE_LITERAL
                    ? fprintf(stream, "UINTMAX_C(%zu)",
                              right->scalar_result.value)
                    : fprintf(stream, "nl_local_%zu", right->symbol)) >= 0 &&
               fputc(')', stream) != EOF;
    }
    const bool equal = v->kind == NL_CHECKED_ADDR_EQUALITY ||
                       v->kind == NL_CHECKED_UINTPTR_EQUALITY;
    return fprintf(stream, "(nl_local_%zu %s nl_local_%zu)", left->symbol,
                   equal ? "==" : "!=", right->symbol) >= 0;
}
static bool gate_emit_replace(FILE *stream, const NLCheckedFragment *f,
                              NLCheckedNodeId id, size_t depth, bool discard)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    const NLCheckedNodeView *ref =
        v == NULL ? NULL : nl_checked_node_view(f, v->first_argument);
    const NLCheckedNodeView *value =
        ref == NULL ? NULL : nl_checked_node_view(f, ref->next_argument);
    if (v == NULL || ref == NULL || value == NULL)
        return false;
    if (!v0_indent(stream, depth) ||
        fprintf(stream, "const uint8_t nl_replace_old_%zu = *nl_local_%zu;\n",
                id, ref->symbol) < 0 ||
        !v0_indent(stream, depth) ||
        fprintf(stream, "*nl_local_%zu = ", ref->symbol) < 0 ||
        !v1_emit_scalar(stream, value) || fputs(";\n", stream) < 0)
        return false;
    return !discard ||
           (v0_indent(stream, depth) &&
            fprintf(stream, "(void)nl_replace_old_%zu;\n", id) >= 0);
}
static bool v1_emit_call(FILE *, const NLCheckedFragment *, NLCheckedNodeId,
                         size_t);
static bool gate_emit_loan(FILE *stream, const NLCheckedFragment *f,
                           const NLCheckedNodeView *v, size_t depth)
{
    const NLCheckedNodeView *body = nl_checked_node_view(f, v->initializer);
    const bool write = v->loan.access == NL_ACCESS_WRITE;
    if (v->result_count == 1) {
        if (!v0_indent(stream, depth))
            return false;
        if (write) {
            if (fprintf(stream, "uint8_t nl_loan_result_%zu;\n",
                        v->loan.scope) < 0)
                return false;
        } else if (fprintf(stream, "const uint8_t *nl_loan_result_%zu;\n",
                           v->loan.scope) < 0) {
            return false;
        }
    }
    if (!v0_indent(stream, depth) || fputs("{\n", stream) < 0 ||
        !v0_indent(stream, depth + 1))
        return false;
    if (write) {
        if (fprintf(stream, "uint8_t *const nl_local_%zu = &nl_local_%zu",
                    v->loan.ref_symbol, v->loan.source) < 0 ||
            (v->field.present &&
             fprintf(stream, ".f%zu", v->field.index) < 0) ||
            fputs(";\n", stream) < 0)
            return false;
    } else if (fprintf(stream,
                       "const uint8_t *const nl_local_%zu = %snl_local_%zu;\n",
                       v->loan.ref_symbol, v->loan.from_ptr ? "" : "&",
                       v->loan.source) < 0) {
        return false;
    }
    if (!v0_indent(stream, depth + 1) ||
        fprintf(stream, "(void)nl_local_%zu;\n", v->loan.ref_symbol) < 0)
        return false;
    for (NLCheckedNodeId i = body->first_item; i != 0;) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, i);
        if (!v0_emit_node(stream, f, i, depth + 1))
            return false;
        i = n->next_item;
    }
    if (v->result_count == 1) {
        if (write) {
            const NLCheckedNodeView *tail = nl_checked_node_view(f, body->tail);
            if (!tail)
                return false;
            if (tail->kind == NL_CHECKED_IDENTIFIER) {
                /* The binding's producer was emitted in block-item order. */
                if (!v0_indent(stream, depth + 1) ||
                    fprintf(stream, "nl_loan_result_%zu = ", v->loan.scope) <
                        0 ||
                    !v1_emit_scalar(stream, tail) || fputs(";\n", stream) < 0)
                    return false;
            } else {
                const bool call = tail->kind == NL_CHECKED_REGISTERED_CALL;
                if ((!call && tail->kind != NL_CHECKED_REPLACE) ||
                    !(call ? v1_emit_call(stream, f, body->tail, depth + 1)
                           : gate_emit_replace(stream, f, body->tail, depth + 1,
                                               false)) ||
                    !v0_indent(stream, depth + 1) ||
                    fprintf(stream,
                            call ? "nl_loan_result_%zu = nl_call_%zu;\n"
                                 : "nl_loan_result_%zu = nl_replace_old_%zu;\n",
                            v->loan.scope, body->tail) < 0)
                    return false;
            }
        } else {
            if (!v0_indent(stream, depth + 1))
                return false;
            if (fprintf(stream, "nl_loan_result_%zu = ", v->loan.scope) < 0)
                return false;
            if (!gate_emit_ptr(stream, f,
                               nl_checked_node_view(f, body->tail)) ||
                fputs(";\n", stream) < 0)
                return false;
        }
    } else if (body->tail != 0 &&
               !v0_emit_node(stream, f, body->tail, depth + 1)) {
        return false;
    }
    if (!v0_indent(stream, depth) || fputs("}\n", stream) < 0)
        return false;
    return v->result_count == 0 ||
           (v0_indent(stream, depth) &&
            fprintf(stream, "(void)nl_loan_result_%zu;\n", v->loan.scope) >= 0);
}
static NLCheckStatus gate_symbol_written(const NLCheckedFragment *f,
                                         NLSymbolId symbol, bool *out)
{
    *out = false;
    for (size_t i = 1; i <= nl_checked_node_count(f); ++i) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, i);
        NLLinearBreakView changed;
        if (n && n->kind == NL_CHECKED_LOOP) {
            const NLCheckStatus status =
                nl_linear_break_validate(f, i, &changed);
            /* OOM must never look like "not written" and select const
             * storage for an original that a later real call mutates. */
            if (status != NL_CHECK_OK)
                return status;
            if (changed.base == symbol) {
                *out = true;
                return NL_CHECK_OK;
            }
        }
        NLIfReturnView returned;
        if (n && n->kind == NL_CHECKED_IF &&
            nl_checked_if_return_view(f, i, &returned) &&
            returned.field.base == symbol) {
            *out = true;
            return NL_CHECK_OK;
        }
        NLIfFieldView joined;
        if (n && n->kind == NL_CHECKED_IF &&
            nl_checked_if_field_view(f, i, &joined) && joined.base == symbol) {
            *out = true;
            return NL_CHECK_OK;
        }
        if (n != NULL && n->kind == NL_CHECKED_LOAN_HEADER &&
            n->loan.implicit_local && !n->loan.from_ptr &&
            n->loan.access == NL_ACCESS_WRITE && n->loan.source == symbol) {
            *out = true;
            return NL_CHECK_OK;
        }
    }
    return NL_CHECK_OK;
}

static const char *v1_c_scalar_type(const NLSemanticContext *c, NLTypeId type)
{
    if (type == nl_semantic_core_type(c, NL_TYPE_BOOL))
        return "_Bool";
    NLSemanticTypeView view;
    const NLIntegerType *integer = nl_semantic_type_view(c, type, &view)
                                       ? nl_integer_kind(view.kind)
                                       : NULL;
    if (integer)
        return integer->c_type;
    return type == nl_semantic_core_type(c, NL_TYPE_ADDR) ? "uintptr_t"
                                                          : "uint8_t";
}

static bool v1_emit_call(FILE *stream, const NLCheckedFragment *f,
                         NLCheckedNodeId id, size_t depth)
{
    const NLCheckedNodeView *v = nl_checked_node_view(f, id);
    const bool scalar = v->result_count == 1;
    const char *type = v1_c_scalar_type(nl_checked_context(f), v->type);
    if (!v0_indent(stream, depth) ||
        (scalar ? fprintf(stream, "const %s nl_call_%zu = nl_fn_%zu(", type, id,
                          v->function)
                : fprintf(stream, "nl_fn_%zu(", v->function)) < 0)
        return false;
    if (v->argument_count == 2) {
        const NLCheckedNodeView *a = nl_checked_node_view(f, v->first_argument);
        if (fprintf(stream, "nl_local_%zu, ", a->symbol) < 0 ||
            !v1_emit_scalar(stream, nl_checked_node_view(f, a->next_argument)))
            return false;
    } else if (v->argument_count &&
               !v1_emit_scalar(stream,
                               nl_checked_node_view(f, v->first_argument)))
        return false;
    if (fputs(");\n", stream) < 0)
        return false;
    if (scalar && current_caller_value(f, id) &&
        (!v0_indent(stream, depth) ||
         fprintf(stream, "NL_CURRENT_CALL_RESULT(%zu, %zu, nl_call_%zu);\n",
                 v->function, id, id) < 0))
        return false;
    return !scalar || (v0_indent(stream, depth) &&
                       fprintf(stream, "(void)nl_call_%zu;\n", id) >= 0);
}

static NLCheckedNodeId numeric_conversion_call(const NLCheckedFragment *f,
                                               const NLCheckedNodeView *value)
{
    if (value->kind != NL_CHECKED_NUMERIC_CONVERSION)
        return 0;
    const NLCheckedNodeView *operand =
        nl_checked_node_view(f, value->first_argument);
    return operand->kind == NL_CHECKED_REGISTERED_CALL ? value->first_argument
                                                       : 0;
}

static bool emit_numeric_conversion(FILE *stream, const NLCheckedFragment *f,
                                    const NLCheckedNodeView *value,
                                    const char *type)
{
    const NLCheckedNodeId call = numeric_conversion_call(f, value);
    return fprintf(stream, "(%s)", type) >= 0 &&
           (call ? fprintf(stream, "nl_call_%zu", call) >= 0
                 : v1_emit_scalar(
                       stream, nl_checked_node_view(f, value->first_argument)));
}

/* Stage actual operands in source order. The locals also avoid diagnostics
 * for unsigned zero-constant comparisons on GCC. */
static bool emit_quantity_operands(FILE *stream, const NLCheckedFragment *f,
                                   const NLCheckedNodeView *value, size_t depth)
{
    const char *prefix = value->kind == NL_CHECKED_USIZE_COMPARISON  ? "cmp"
                         : value->kind == NL_CHECKED_USIZE_LESS_THAN ? "less"
                         : value->kind == NL_CHECKED_USIZE_MULTIPLICATION
                             ? "mul"
                             : NULL;
    if (!prefix)
        return true;
    const NLCheckedNodeView *left =
        nl_checked_node_view(f, value->first_argument);
    const NLCheckedNodeView *right =
        nl_checked_node_view(f, left->next_argument);
    return v0_indent(stream, depth) &&
           fprintf(stream, "const size_t nl_%s_left_%zu = ", prefix,
                   value->first_argument) >= 0 &&
           v1_emit_scalar(stream, left) && fputs(";\n", stream) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream, "const size_t nl_%s_right_%zu = ", prefix,
                   value->first_argument) >= 0 &&
           v1_emit_scalar(stream, right) && fputs(";\n", stream) >= 0;
}

static bool emit_scalar_if_condition(FILE *stream, const NLCheckedFragment *f,
                                     NLCheckedNodeId id)
{
    const NLCheckedNodeView *condition = nl_checked_node_view(f, id);
    return condition->kind == NL_CHECKED_REGISTERED_CALL
               ? fprintf(stream, "nl_call_%zu", id) >= 0
               : emit_quantity_bool(stream, f, condition);
}

/* This is C evaluation after the caller's value, exit and effect checks.
 * A returning arm contributes no normal value to the join. */
static const NLCheckedNodeView *
v0_if_expression_arm(const NLCheckedIfArmParts *arm, bool returning)
{
    const NLCheckedNodeView *block = arm->block;
    if (!block->first_item)
        return nl_checked_node_view(arm->fragment, block->tail);
    if (returning && arm->root->terminates && block->item_count == 1 &&
        !block->tail) {
        const NLCheckedNodeView *item =
            nl_checked_node_view(arm->fragment, block->first_item);
        if (item && item->kind == NL_CHECKED_RETURN && !item->next_item)
            return nl_checked_node_view(arm->fragment, item->initializer);
    }
    return NULL;
}

static bool v0_if_scalar(FILE *stream, const NLCheckedFragment *f,
                         const NLCheckedNodeView *value)
{
    if (!value)
        return false;
    if (value->kind == NL_CHECKED_NUMERIC_CONVERSION)
        return fputs("(uint8_t)", stream) >= 0 &&
               v1_emit_scalar(stream,
                              nl_checked_node_view(f, value->first_argument));
    return v1_emit_scalar(stream, value);
}

static bool v0_if_inline_value(const NLCheckedNodeView *value)
{
    return if_return_scalar_emittable(value) ||
           (value && value->kind == NL_CHECKED_NUMERIC_CONVERSION);
}

typedef struct {
    const NLCheckedFragment *parent;
    NLCheckedNodeId id;
    const char *destination;
    size_t slot;
    bool result, returning, observe;
} V0ProfileIf;

static bool v0_emit_profile_arm(FILE *stream, const NLCheckedIfArmParts *part,
                                size_t index, size_t inside,
                                const V0ProfileIf *format)
{
    const NLCheckedFragment *arm = part->fragment;
    const NLCheckedNodeView *block = part->block;
    for (NLCheckedNodeId item = block->first_item; item;) {
        const NLCheckedNodeView *n = nl_checked_node_view(arm, item);
        if (n->kind == NL_CHECKED_RETURN &&
            n->returned.type != nl_semantic_unit_type(arm->context)) {
            if (!v0_indent(stream, inside) || fputs("return ", stream) < 0 ||
                !v0_if_scalar(stream, arm,
                              nl_checked_node_view(arm, n->initializer)) ||
                fputs(";\n", stream) < 0)
                return false;
        } else if (!v0_emit_node(stream, arm, item, inside))
            return false;
        item = n->next_item;
    }
    if (!part->root->terminates) {
        const NLCheckedNodeView *tail = nl_checked_node_view(arm, block->tail);
        if (format->result || format->returning) {
            if (tail->kind == NL_CHECKED_LOAN_HEADER &&
                !gate_emit_loan(stream, arm, tail, inside))
                return false;
            if (!v0_indent(stream, inside) ||
                (format->returning
                     ? fputs("return ", stream)
                     : fprintf(stream, "%s%zu = ", format->destination,
                               format->slot)) < 0)
                return false;
            if (tail->kind == NL_CHECKED_LOAN_HEADER) {
                if (fprintf(stream, "nl_loan_result_%zu", tail->loan.scope) < 0)
                    return false;
            } else if (!v0_if_scalar(stream, arm, tail))
                return false;
            if (fputs(";\n", stream) < 0)
                return false;
        } else if (block->tail &&
                   !v0_emit_node(stream, arm, block->tail, inside))
            return false;
    }
    if (format->observe) {
        NLIfFieldEvent event;
        if (!nl_checked_if_field_event(format->parent, format->id, index, 0,
                                       &event))
            return false;
        const NLCheckedNodeView *change = nl_checked_node_view(arm, event.node);
        const NLCheckedNodeView *ref =
            change ? nl_checked_node_view(arm, change->first_argument) : NULL;
        if (!ref || !v0_indent(stream, inside) ||
            fprintf(stream,
                    "NL_UNIT_CALL_CHANGE(nl_local_%zu, "
                    "nl_replace_old_%zu);\n",
                    ref->symbol, event.node) < 0)
            return false;
    }
    return true;
}

static bool v0_emit_profile_selection(FILE *stream, const NLCheckedFragment *f,
                                      NLCheckedNodeId id, NLSymbolId binding,
                                      bool returning, size_t depth)
{
    NLCheckedIfParts parts;
    if (!nl_checked_if_parts(f, id, &parts))
        return false;
    const NLCheckedNodeView *choice = parts.choice;
    const NLCheckedNodeId test = choice->initializer;
    const char *type = v1_c_scalar_type(f->context, choice->type);
    NLIfFieldView joined;
    const bool observe =
        nl_if_call_two_normal_view(f, &joined) && joined.conditional == id;
    if (!emit_quantity_operands(stream, f, parts.condition, depth) ||
        (parts.condition->kind == NL_CHECKED_REGISTERED_CALL &&
         !v1_emit_call(stream, f, test, depth)))
        return false;

    /* An effect-free expression in each arm needs no C join temporary. An
     * enclosing function result can also return either direct Return operand.
     */
    const NLCheckedNodeView *yes =
        v0_if_expression_arm(&parts.arms[0], returning);
    const NLCheckedNodeView *no =
        v0_if_expression_arm(&parts.arms[1], returning);
    if ((returning || (binding && choice->normal_arms == 2)) && !observe &&
        v0_if_inline_value(yes) && v0_if_inline_value(no)) {
        if (!v0_indent(stream, depth) ||
            (returning ? fputs("return (", stream)
                       : fprintf(stream, "const %s nl_local_%zu = (", type,
                                 binding)) < 0 ||
            !emit_scalar_if_condition(stream, f, test) ||
            fputs(" ? ", stream) < 0 ||
            !v0_if_scalar(stream, parts.arms[0].fragment, yes) ||
            fputs(" : ", stream) < 0 ||
            !v0_if_scalar(stream, parts.arms[1].fragment, no) ||
            fputs(");\n", stream) < 0)
            return false;
        return returning ||
               (v0_indent(stream, depth) &&
                fprintf(stream, "(void)nl_local_%zu;\n", binding) >= 0);
    }

    const bool result = !returning && choice->result_count;
    /* A single normal scalar edge can initialize the binding directly when
     * the other edge simply returns a scalar. Field joins still have their
     * normal result carrier for the subsequent Copy. */
    const bool direct_binding =
        result && binding && choice->normal_arms == 1 &&
        v0_if_inline_value(v0_if_expression_arm(&parts.arms[0], true)) &&
        v0_if_inline_value(v0_if_expression_arm(&parts.arms[1], true));
    const char *destination = direct_binding ? "nl_local_" : "nl_if_result_";
    const size_t slot = direct_binding ? binding : id;
    const bool fallthrough = returning && no && !parts.arms[1].root->terminates;
    if ((result &&
         (!v0_indent(stream, depth) ||
          fprintf(stream, "%s %s%zu;\n", type, destination, slot) < 0)) ||
        !v0_indent(stream, depth) || fputs("if (", stream) < 0 ||
        !emit_scalar_if_condition(stream, f, test) ||
        fputs(") {\n", stream) < 0)
        return false;
    const V0ProfileIf format = {f,      id,        destination, slot,
                                result, returning, observe};
    for (size_t i = 0; i < 2; ++i) {
        const size_t inside = depth + (i == 0 || !fallthrough);
        if (!v0_emit_profile_arm(stream, &parts.arms[i], i, inside, &format))
            return false;
        if (!(i == 1 && fallthrough) &&
            (!v0_indent(stream, depth) ||
             fputs(i == 0 && !fallthrough ? "} else {\n" : "}\n", stream) < 0))
            return false;
    }
    if (!result)
        return true;
    if (direct_binding)
        return v0_indent(stream, depth) &&
               fprintf(stream, "(void)nl_local_%zu;\n", binding) >= 0;
    if (binding)
        return v0_indent(stream, depth) &&
               fprintf(stream, "const %s nl_local_%zu = nl_if_result_%zu;\n",
                       type, binding, id) >= 0 &&
               v0_indent(stream, depth) &&
               fprintf(stream, "(void)nl_local_%zu;\n", binding) >= 0;
    return v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_if_result_%zu;\n", id) >= 0;
}

static bool emit_scalar_loop(FILE *stream, const NLLinearBreakView *p,
                             NLCheckedNodeId id, NLSymbolId result,
                             size_t depth)
{
    return v0_indent(stream, depth) &&
           fprintf(stream, "size_t nl_local_%zu;\n", result) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream,
                   "size_t nl_loop_carry_%zu = (size_t)UINTMAX_C(%zu);\n", id,
                   p->initial_phase) >= 0 &&
           v0_indent(stream, depth) && fputs("for (;;) {\n", stream) >= 0 &&
           v0_indent(stream, depth + 1) &&
           fprintf(stream,
                   "const size_t nl_loop_phase_%zu = nl_loop_carry_%zu;\n", id,
                   id) >= 0 &&
           v0_indent(stream, depth + 1) &&
           fprintf(stream, "NL_SCALAR_PHASE(nl_loop_phase_%zu);\n", id) >= 0 &&
           v0_indent(stream, depth + 1) &&
           fprintf(stream,
                   "if (%snl_loop_phase_%zu %s (size_t)UINTMAX_C(%zu)%s) {\n",
                   p->continue_on_true ? "" : "!(", id,
                   p->less ? "<" : "==", p->limit,
                   p->continue_on_true ? "" : ")") >= 0 &&
           v0_indent(stream, depth + 2) &&
           (p->computed_carry
                ? fprintf(stream,
                          "nl_loop_carry_%zu = nl_loop_phase_%zu %c "
                          "(size_t)UINTMAX_C(%zu);\n",
                          id, id, p->subtract_carry ? '-' : '+', p->next_phase)
                : fprintf(stream,
                          "nl_loop_carry_%zu = (size_t)UINTMAX_C(%zu);\n", id,
                          p->next_phase)) >= 0 &&
           v0_indent(stream, depth + 2) && fputs("continue;\n", stream) >= 0 &&
           v0_indent(stream, depth + 1) && fputs("}\n", stream) >= 0 &&
           v0_indent(stream, depth + 1) &&
           fprintf(stream, "nl_local_%zu = nl_loop_phase_%zu;\n", result, id) >=
               0 &&
           v0_indent(stream, depth + 1) &&
           fprintf(stream, "NL_SCALAR_RESULT(nl_local_%zu);\n", result) >= 0 &&
           v0_indent(stream, depth + 1) && fputs("break;\n", stream) >= 0 &&
           v0_indent(stream, depth) && fputs("}\n", stream) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n", result) >= 0;
}

/* The distinct current consumer already checked the complete ordered body.
 * Use the same loan/scalar emitter for its source items, in the actual native
 * iteration scope. No abstract header/phi operation is emitted. */
static bool emit_current_selection(FILE *stream, const NLLinearBreakView *p,
                                   NLCheckedNodeId loop, NLSymbolId binding,
                                   size_t depth)
{
    const NLCheckedFragment *f = p->iteration;
    const NLCheckedNodeView *choice = nl_checked_node_view(f, p->incoming_if);
    const NLCheckedNodeView *test =
        choice ? nl_checked_node_view(f, choice->initializer) : NULL;
    const NLCheckedNodeView *left =
        test ? nl_checked_node_view(f, test->first_argument) : NULL;
    const NLCheckedNodeView *right =
        left ? nl_checked_node_view(f, left->next_argument) : NULL;
    if (!choice || !test || !left || !right ||
        left->symbol != p->phase_symbol ||
        (test->kind != NL_CHECKED_USIZE_LESS_THAN &&
         test->kind != NL_CHECKED_USIZE_EQUALITY) ||
        !v0_indent(stream, depth) ||
        fprintf(stream,
                "const uint8_t nl_local_%zu = (nl_loop_phase_%zu %s "
                "(size_t)UINTMAX_C(%zu) ? ",
                binding, loop,
                test->kind == NL_CHECKED_USIZE_LESS_THAN ? "<" : "==",
                right->scalar_result.value) < 0)
        return false;
    for (size_t a = 0; a < 2; ++a) {
        const NLCheckedFragment *arm = nl_checked_if_arm(f, p->incoming_if, a);
        const NLCheckedNodeView *root =
            arm ? nl_checked_node_view(arm, nl_checked_root(arm)) : NULL;
        const NLCheckedNodeView *block =
            root ? nl_checked_node_view(arm, root->initializer) : NULL;
        const NLCheckedNodeView *tail =
            block ? nl_checked_node_view(arm, block->tail) : NULL;
        if (!tail || !v1_emit_scalar(stream, tail) ||
            (a == 0 && fputs(" : ", stream) < 0))
            return false;
    }
    return fputs(");\n", stream) >= 0 && v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n", binding) >= 0;
}

static bool emit_current_quantity(FILE *stream, const NLLinearBreakView *p,
                                  NLCheckedNodeId loop,
                                  const NLCheckedNodeView *value)
{
    return value && value->kind == NL_CHECKED_IDENTIFIER &&
                   value->symbol == p->phase_symbol
               ? fprintf(stream, "nl_loop_phase_%zu", loop) >= 0
               : value && v1_emit_scalar(stream, value);
}

static bool emit_current_copy(FILE *stream, const NLLinearBreakView *p,
                              NLCheckedNodeId loop,
                              const NLCheckedFragment *fragment,
                              const NLCheckedNodeView *binding, size_t depth)
{
    const NLCheckedNodeView *init =
        nl_checked_node_view(fragment, binding->initializer);
    return v0_indent(stream, depth) &&
           fprintf(stream, "const size_t nl_local_%zu = ", binding->symbol) >=
               0 &&
           emit_current_quantity(stream, p, loop, init) &&
           fputs(";\n", stream) >= 0 && v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n", binding->symbol) >= 0;
}

static bool emit_current_discard(FILE *stream, const NLLinearBreakView *p,
                                 NLCheckedNodeId loop,
                                 const NLCheckedNodeView *value, size_t depth)
{
    return v0_indent(stream, depth) && fputs("(void)", stream) >= 0 &&
           emit_current_quantity(stream, p, loop, value) &&
           fputs(";\n", stream) >= 0;
}

static bool emit_current_helper(FILE *stream, const NLLinearBreakView *p,
                                const NLCheckedFragment *owner,
                                NLCheckedNodeId call_id, NLCheckedNodeId loop,
                                NLSymbolId binding, size_t depth)
{
    if (!((owner == p->iteration && call_id == p->incoming_call) ||
          (owner == p->breaking && call_id == p->terminal_call &&
           !p->paired_current)))
        return false;
    const NLCheckedNodeView *call = nl_checked_node_view(owner, call_id);
    const NLCheckedNodeView *actual =
        call ? nl_checked_node_view(owner, call->first_argument) : NULL;
    const bool readonly_u8 =
        actual && actual->type == nl_semantic_core_type(
                                      nl_checked_context(owner), NL_TYPE_U8);
    if (!(call && actual && v0_indent(stream, depth) &&
          fprintf(stream, "const uint8_t nl_local_%zu = nl_fn_%zu(", binding,
                  call->function) >= 0 &&
          (readonly_u8 ? v1_emit_scalar(stream, actual)
                       : emit_current_quantity(stream, p, loop, actual)) &&
          fputs(");\n", stream) >= 0 && v0_indent(stream, depth) &&
          fprintf(stream, "(void)nl_local_%zu;\n", binding) >= 0))
        return false;
    if (readonly_u8 &&
        !(v0_indent(stream, depth) &&
          fprintf(stream, "NL_CURRENT_CALL_RESULT(%zu, %zu, nl_local_%zu);\n",
                  call->function, call_id, binding) >= 0))
        return false;
    return owner != p->breaking ||
           (v0_indent(stream, depth) &&
            fprintf(stream, "NL_CURRENT_LOCAL(%zu, nl_local_%zu);\n", binding,
                    binding) >= 0);
}

static bool emit_current_loan_observation(FILE *stream,
                                          const NLLinearBreakView *p,
                                          const NLCheckedNodeView *loan,
                                          size_t depth, NLSymbolId old)
{
    size_t index = 0;
    return current_loan_field(p, loan, &index) && v0_indent(stream, depth) &&
           (old ? fprintf(stream,
                          "NL_LOOP_AFTER(&nl_local_%zu.f0, &nl_local_%zu.f1, "
                          "%zu, nl_local_%zu);\n",
                          loan->loan.source, loan->loan.source, index, old)
                : fprintf(stream,
                          "NL_LOOP_BEFORE(&nl_local_%zu.f0, "
                          "&nl_local_%zu.f1, %zu);\n",
                          loan->loan.source, loan->loan.source, index)) >= 0;
}

static bool emit_current_old_terminal(FILE *stream, const NLLinearBreakView *p,
                                      NLCheckedNodeId loop, NLSymbolId result,
                                      size_t depth)
{
    const NLCheckedFragment *f = p->breaking;
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    const NLCheckedNodeView *block = nl_checked_node_view(f, root->initializer);
    for (NLCheckedNodeId id = block->first_item; id;) {
        const NLCheckedNodeView *n = nl_checked_node_view(f, id);
        const NLCheckedNodeView *value =
            nl_checked_node_view(f, n->initializer);
        if (n->kind == NL_CHECKED_BREAK) {
            const bool direct = value->kind == NL_CHECKED_LOAN_HEADER;
            if (direct &&
                (!emit_current_loan_observation(stream, p, value, depth, 0) ||
                 !gate_emit_loan(stream, f, value, depth)))
                return false;
            if (!v0_indent(stream, depth) ||
                fprintf(stream, "nl_local_%zu = ", result) < 0 ||
                !(direct ? fprintf(stream, "nl_loan_result_%zu",
                                   value->loan.scope) >= 0
                         : v1_emit_scalar(stream, value)) ||
                fputs(";\n", stream) < 0 ||
                (direct && !emit_current_loan_observation(stream, p, value,
                                                          depth, result)))
                return false;
            return v0_indent(stream, depth) &&
                   fprintf(stream, "NL_CURRENT_RESULT(nl_local_%zu);\n",
                           result) >= 0 &&
                   v0_indent(stream, depth) && fputs("break;\n", stream) >= 0;
        }
        const bool loan = value->kind == NL_CHECKED_LOAN_HEADER;
        if (loan && !emit_current_loan_observation(stream, p, value, depth, 0))
            return false;
        if (!(value->type == nl_semantic_core_type(nl_checked_context(f),
                                                   NL_TYPE_USIZE)
                  ? emit_current_copy(stream, p, loop, f, n, depth)
              : value->kind == NL_CHECKED_REGISTERED_CALL &&
                      n->initializer == p->terminal_call
                  ? emit_current_helper(stream, p, f, p->terminal_call, loop,
                                        n->symbol, depth)
                  : v0_emit_node(stream, f, id, depth)) ||
            (loan && !emit_current_loan_observation(stream, p, value, depth,
                                                    n->symbol)))
            return false;
        id = n->next_item;
    }
    return false;
}

static bool emit_current_loop(FILE *stream, const NLLinearBreakView *p,
                              const NLCheckedFragment *caller,
                              NLCheckedNodeId id, NLSymbolId result,
                              size_t depth)
{
    if (p->paired_current && (!p->terminal_old || p->scalar_loop))
        return false;
    const NLCheckedFragment *arm = p->iteration;
    const NLCheckedNodeView *wrapper =
        nl_checked_node_view(arm, nl_checked_root(arm));
    const NLCheckedNodeView *block =
        wrapper ? nl_checked_node_view(arm, wrapper->initializer) : NULL;
    const NLCheckedNodeView *initial =
        nl_checked_node_view(caller, p->initial_node);
    const NLCheckedNodeView *result_value =
        nl_checked_node_view(p->breaking, p->break_value);
    if (!block || !initial || !result_value ||
        (p->terminal_old && !current_old_result_shape(p)) ||
        !v0_indent(stream, depth) ||
        fprintf(stream, "%s nl_local_%zu;\n",
                p->terminal_old ? "uint8_t" : "size_t", result) < 0 ||
        !v0_indent(stream, depth) ||
        fprintf(stream, "size_t nl_loop_carry_%zu = ", id) < 0 ||
        !(initial->kind == NL_CHECKED_USIZE_LITERAL
              ? fprintf(stream, "(size_t)UINTMAX_C(%zu)",
                        initial->scalar_result.value) >= 0
              : v1_emit_scalar(stream, initial)) ||
        fputs(";\n", stream) < 0 || !v0_indent(stream, depth) ||
        fputs("for (;;) {\n", stream) < 0 || !v0_indent(stream, depth + 1) ||
        fprintf(stream, "const size_t nl_loop_phase_%zu = nl_loop_carry_%zu;\n",
                id, id) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(stream,
                "NL_CURRENT_PHASE(nl_loop_phase_%zu, &nl_local_%zu.f0, "
                "&nl_local_%zu.f1);\n",
                id, p->base, p->base) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(stream, "if (nl_loop_phase_%zu < (size_t)UINTMAX_C(%zu)) {\n",
                id, p->limit) < 0)
        return false;
    NLCheckedNodeId item = block->first_item;
    while (item && item != p->continue_node) {
        const NLCheckedNodeView *n = nl_checked_node_view(arm, item);
        const NLCheckedNodeView *receiver =
            n && n->kind == NL_CHECKED_BINDING
                ? nl_checked_node_view(arm, n->first_argument)
                : NULL;
        const NLCheckedNodeView *discard =
            n && n->kind == NL_CHECKED_STATEMENT
                ? nl_checked_node_view(arm, n->initializer)
                : NULL;
        const NLCheckedNodeView *initializer =
            n ? nl_checked_node_view(arm, n->initializer) : NULL;
        const bool observe_loan = p->terminal_old && receiver && initializer &&
                                  initializer->kind == NL_CHECKED_LOAN_HEADER;
        if (observe_loan && !emit_current_loan_observation(
                                stream, p, initializer, depth + 2, 0))
            return false;
        if (!n ||
            !(discard && discard->type ==
                             nl_semantic_core_type(arm->context, NL_TYPE_USIZE)
                  ? emit_current_discard(stream, p, id, discard, depth + 2)
              : receiver && receiver->type == nl_semantic_core_type(
                                                  arm->context, NL_TYPE_USIZE)
                  ? emit_current_copy(stream, p, id, arm, n, depth + 2)
              : p->incoming_if && n->kind == NL_CHECKED_BINDING &&
                      n->initializer == p->incoming_if
                  ? emit_current_selection(stream, p, id, n->symbol, depth + 2)
              : p->incoming_call && n->kind == NL_CHECKED_BINDING &&
                      n->initializer == p->incoming_call
                  ? emit_current_helper(stream, p, arm, p->incoming_call, id,
                                        n->symbol, depth + 2)
                  : v0_emit_node(stream, arm, item, depth + 2)))
            return false;
        if (observe_loan && !emit_current_loan_observation(
                                stream, p, initializer, depth + 2, n->symbol))
            return false;
        if (n->kind == NL_CHECKED_BINDING &&
            (!v0_indent(stream, depth + 2) ||
             fprintf(stream, "NL_CURRENT_LOCAL(%zu, nl_local_%zu);\n",
                     n->symbol, n->symbol) < 0))
            return false;
        item = n->next_item;
    }
    if (!(item == p->continue_node && v0_indent(stream, depth + 2) &&
          fprintf(stream,
                  "nl_loop_carry_%zu = nl_loop_phase_%zu + "
                  "(size_t)UINTMAX_C(%zu);\n",
                  id, id, p->next_phase) >= 0 &&
          v0_indent(stream, depth + 2) && fputs("continue;\n", stream) >= 0 &&
          v0_indent(stream, depth + 1) && fputs("}\n", stream) >= 0))
        return false;
    if (p->terminal_old)
        return emit_current_old_terminal(stream, p, id, result, depth + 1) &&
               v0_indent(stream, depth) && fputs("}\n", stream) >= 0 &&
               v0_indent(stream, depth) &&
               fprintf(stream, "(void)nl_local_%zu;\n", result) >= 0;
    return v0_indent(stream, depth + 1) &&
           fprintf(stream, "nl_local_%zu = ", result) >= 0 &&
           (result_value->kind == NL_CHECKED_USIZE_LITERAL
                ? fprintf(stream, "(size_t)UINTMAX_C(%zu)",
                          result_value->scalar_result.value) >= 0
                : result_value->kind == NL_CHECKED_IDENTIFIER &&
                      result_value->symbol == p->phase_symbol &&
                      fprintf(stream, "nl_loop_phase_%zu", id) >= 0) &&
           fputs(";\n", stream) >= 0 && v0_indent(stream, depth + 1) &&
           fprintf(stream, "NL_CURRENT_RESULT(nl_local_%zu);\n", result) >= 0 &&
           v0_indent(stream, depth + 1) && fputs("break;\n", stream) >= 0 &&
           v0_indent(stream, depth) && fputs("}\n", stream) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n", result) >= 0;
}

static bool emit_stuttering_loop(FILE *stream, const NLLinearBreakView *p,
                                 NLCheckedNodeId id, NLSymbolId result,
                                 size_t depth)
{
    if (!v0_indent(stream, depth) ||
        fprintf(stream, "uint8_t nl_local_%zu;\n", result) < 0 ||
        !v0_indent(stream, depth) ||
        fprintf(stream, "size_t nl_loop_carry_%zu = (size_t)UINTMAX_C(%zu);\n",
                id, p->initial_phase) < 0 ||
        !v0_indent(stream, depth) || fputs("for (;;) {\n", stream) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(stream, "const size_t nl_loop_phase_%zu = nl_loop_carry_%zu;\n",
                id, id) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(stream,
                "NL_LOOP_PHASE(nl_loop_phase_%zu, &nl_local_%zu.f0, "
                "&nl_local_%zu.f1);\n",
                id, p->base, p->base) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(
            stream, "if (%snl_loop_phase_%zu %s (size_t)UINTMAX_C(%zu)%s) {\n",
            p->continue_on_true ? "" : "!(", id, p->less ? "<" : "==", p->limit,
            p->continue_on_true ? "" : ")") < 0 ||
        !v0_indent(stream, depth + 2) ||
        (p->computed_carry
             ? fprintf(stream,
                       "nl_loop_carry_%zu = nl_loop_phase_%zu %c "
                       "(size_t)UINTMAX_C(%zu);\n",
                       id, id, p->subtract_carry ? '-' : '+', p->next_phase)
             : fprintf(stream, "nl_loop_carry_%zu = (size_t)UINTMAX_C(%zu);\n",
                       id, p->next_phase)) < 0 ||
        !v0_indent(stream, depth + 2) ||
        fprintf(stream,
                "NL_LOOP_CONTINUE(nl_loop_phase_%zu, nl_loop_carry_%zu, "
                "&nl_local_%zu.f0, &nl_local_%zu.f1);\n",
                id, id, p->base, p->base) < 0 ||
        !v0_indent(stream, depth + 2) || fputs("continue;\n", stream) < 0 ||
        !v0_indent(stream, depth + 1) || fputs("}\n", stream) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(stream,
                "NL_LOOP_BEFORE(&nl_local_%zu.f0, &nl_local_%zu.f1, %zu);\n",
                p->base, p->base, p->index) < 0 ||
        !v0_indent(stream, depth + 1) ||
        fprintf(stream, "nl_local_%zu = ", result) < 0)
        return false;
    if (p->call) {
        const NLCheckedNodeView *call =
            nl_checked_node_view(p->caller, p->call);
        const NLCheckedNodeView *ref =
            nl_checked_node_view(p->caller, call->first_argument);
        const NLCheckedNodeView *incoming =
            nl_checked_node_view(p->caller, ref->next_argument);
        if (fprintf(stream, "nl_fn_%zu(&nl_local_%zu.f%zu, ", call->function,
                    p->base, p->index) < 0 ||
            !v1_emit_scalar(stream, incoming) || fputs(");\n", stream) < 0)
            return false;
    } else if (fprintf(stream, "nl_local_%zu.f%zu;\n", p->base, p->index) < 0 ||
               !v0_indent(stream, depth + 1) ||
               fprintf(stream, "nl_local_%zu.f%zu = %zu;\n", p->base, p->index,
                       p->incoming) < 0) {
        return false;
    }
    return v0_indent(stream, depth + 1) &&
           fprintf(stream,
                   "NL_LOOP_AFTER(&nl_local_%zu.f0, &nl_local_%zu.f1, "
                   "%zu, nl_local_%zu);\n",
                   p->base, p->base, p->index, result) >= 0 &&
           v0_indent(stream, depth + 1) && fputs("break;\n", stream) >= 0 &&
           v0_indent(stream, depth) && fputs("}\n", stream) >= 0 &&
           v0_indent(stream, depth) &&
           fprintf(stream, "(void)nl_local_%zu;\n", result) >= 0;
}

static bool v0_emit_node(FILE *stream, const NLCheckedFragment *fragment,
                         NLCheckedNodeId id, size_t depth)
{
    const NLCheckedNodeView *view = nl_checked_node_view(fragment, id);
    if (view == NULL)
        return false;

    switch (view->kind) {
    case NL_CHECKED_FIELD_READ:
    case NL_CHECKED_U8_LITERAL:
    case NL_CHECKED_USIZE_LITERAL:
    case NL_CHECKED_USIZE_ADDITION:
    case NL_CHECKED_USIZE_SUBTRACTION:
    case NL_CHECKED_USIZE_MULTIPLICATION:
    case NL_CHECKED_USIZE_EQUALITY:
    case NL_CHECKED_USIZE_LESS_THAN:
    case NL_CHECKED_USIZE_COMPARISON:
    case NL_CHECKED_IDENTIFIER:
    case NL_CHECKED_PTR_FROM_REF:
        return emit_quantity_operands(stream, fragment, view, depth) &&
               v0_indent(stream, depth) && fputs("(void)", stream) >= 0 &&
               (view->kind == NL_CHECKED_PTR_FROM_REF
                    ? gate_emit_ptr(stream, fragment, view)
                    : emit_quantity_bool(stream, fragment, view)) &&
               fputs(";\n", stream) >= 0;
    case NL_CHECKED_IF:
        return v0_emit_profile_selection(stream, fragment, id, 0, false, depth);
    case NL_CHECKED_REPLACE:
        return gate_emit_replace(stream, fragment, id, depth, true);
    case NL_CHECKED_LOAN_HEADER:
        return gate_emit_loan(stream, fragment, view, depth);
    case NL_CHECKED_AGGREGATE_BINDING: {
        const NLCheckedNodeView *rhs =
            nl_checked_node_view(fragment, view->initializer);
        if (!v0_indent(stream, depth) ||
            fprintf(stream,
                    "const nl_type_%zu nl_destructure_%zu = nl_local_%zu;\n",
                    rhs->type, id, rhs->symbol) < 0)
            return false;
        for (NLCheckedNodeId receiver = view->first_argument; receiver != 0;) {
            const NLCheckedNodeView *v =
                nl_checked_node_view(fragment, receiver);
            if (!v0_indent(stream, depth) ||
                fprintf(stream,
                        "const %s nl_local_%zu = nl_destructure_%zu.f%zu;\n",
                        v1_c_scalar_type(nl_checked_context(fragment), v->type),
                        v->symbol, id, v->field_index) < 0 ||
                !v0_indent(stream, depth) ||
                fprintf(stream, "(void)nl_local_%zu;\n", v->symbol) < 0)
                return false;
            receiver = v->next_argument;
        }
        return true;
    }
    case NL_CHECKED_BINDING: {
        const NLCheckedNodeView *initializer =
            nl_checked_node_view(fragment, view->initializer);
        bool written;
        if (gate_symbol_written(fragment, view->symbol, &written) !=
            NL_CHECK_OK)
            return false;
        const char *const scalar_qualifier = written ? "" : "const ";
        if (initializer == NULL)
            return false;
        if (initializer->kind == NL_CHECKED_LOOP) {
            NLLinearBreakView proof;
            if (nl_linear_break_validate(fragment, view->initializer, &proof) !=
                NL_CHECK_OK)
                return false;
            if (proof.changing_current)
                return emit_current_loop(stream, &proof, fragment,
                                         view->initializer, view->symbol,
                                         depth);
            if (proof.scalar_loop)
                return emit_scalar_loop(stream, &proof, view->initializer,
                                        view->symbol, depth);
            if (proof.stuttering)
                return emit_stuttering_loop(stream, &proof, view->initializer,
                                            view->symbol, depth);
            /* The old load and sole store use the SAME already declared
             * parent original. No body-world ID names a C storage object. */
            if (proof.call) {
                const NLCheckedNodeView *call =
                    nl_checked_node_view(proof.caller, proof.call);
                const NLCheckedNodeView *ref =
                    nl_checked_node_view(proof.caller, call->first_argument);
                const NLCheckedNodeView *incoming =
                    nl_checked_node_view(proof.caller, ref->next_argument);
                return v0_indent(stream, depth) &&
                       fprintf(stream,
                               "NL_LOOP_BEFORE(&nl_local_%zu.f0, "
                               "&nl_local_%zu.f1, %zu);\n",
                               proof.base, proof.base, proof.index) >= 0 &&
                       v0_indent(stream, depth) &&
                       fprintf(stream,
                               "%suint8_t nl_local_%zu = "
                               "nl_fn_%zu(&nl_local_%zu.f%zu, ",
                               scalar_qualifier, view->symbol, call->function,
                               proof.base, proof.index) >= 0 &&
                       v1_emit_scalar(stream, incoming) &&
                       fputs(");\n", stream) >= 0 && v0_indent(stream, depth) &&
                       fprintf(stream,
                               "NL_LOOP_AFTER(&nl_local_%zu.f0, "
                               "&nl_local_%zu.f1, %zu, nl_local_%zu);\n",
                               proof.base, proof.base, proof.index,
                               view->symbol) >= 0 &&
                       v0_indent(stream, depth) &&
                       fprintf(stream, "(void)nl_local_%zu;\n", view->symbol) >=
                           0;
            }
            return v0_indent(stream, depth) &&
                   fprintf(stream,
                           "NL_LOOP_BEFORE(&nl_local_%zu.f0, &nl_local_%zu.f1, "
                           "%zu);\n",
                           proof.base, proof.base, proof.index) >= 0 &&
                   v0_indent(stream, depth) &&
                   fprintf(stream,
                           "%suint8_t nl_local_%zu = nl_local_%zu.f%zu;\n",
                           scalar_qualifier, view->symbol, proof.base,
                           proof.index) >= 0 &&
                   v0_indent(stream, depth) &&
                   fprintf(stream, "nl_local_%zu.f%zu = %zu;\n", proof.base,
                           proof.index, proof.incoming) >= 0 &&
                   v0_indent(stream, depth) &&
                   fprintf(stream,
                           "NL_LOOP_AFTER(&nl_local_%zu.f0, &nl_local_%zu.f1, "
                           "%zu, nl_local_%zu);\n",
                           proof.base, proof.base, proof.index,
                           view->symbol) >= 0 &&
                   v0_indent(stream, depth) &&
                   fprintf(stream, "(void)nl_local_%zu;\n", view->symbol) >= 0;
        }
        /* Evaluate the authentic loan once at the binding's source position.
         * A zero-result unit loan neither declares nor reads a u8 result. */
        if (v0_unit_loan_binding(fragment, view))
            return gate_emit_loan(stream, fragment, initializer, depth);
        if (initializer->kind == NL_CHECKED_IF)
            return v0_emit_profile_selection(stream, fragment,
                                             view->initializer, view->symbol,
                                             false, depth);
        if (initializer->kind == NL_CHECKED_REPLACE &&
            !gate_emit_replace(stream, fragment, view->initializer, depth,
                               false))
            return false;
        const NLCheckedNodeId call =
            initializer->kind == NL_CHECKED_REGISTERED_CALL
                ? view->initializer
                : numeric_conversion_call(fragment, initializer);
        if (call && !v1_emit_call(stream, fragment, call, depth))
            return false;
        if (initializer->kind == NL_CHECKED_LOAN_HEADER &&
            !gate_emit_loan(stream, fragment, initializer, depth))
            return false;
        const bool staged_fields =
            initializer->kind == NL_CHECKED_AGGREGATE &&
            (nl_nominal_instance(nl_checked_context(fragment),
                                 initializer->type) ||
             avs_has_inline_conversion(fragment, initializer));
        if (!emit_quantity_operands(stream, fragment, initializer, depth) ||
            (staged_fields &&
             !avs_emit_field_values(stream, fragment, initializer, depth)) ||
            !v0_indent(stream, depth))
            return false;
        if (initializer->kind == NL_CHECKED_AGGREGATE) {
            if (fprintf(stream,
                        "%snl_type_%zu nl_local_%zu = ", scalar_qualifier,
                        initializer->type, view->symbol) < 0 ||
                !avs_emit_initializer(stream, fragment, initializer,
                                      staged_fields))
                return false;
        } else if (initializer->kind == NL_CHECKED_NUMERIC_CONVERSION) {
            const NLSemanticContext *c = nl_checked_context(fragment);
            const bool octet =
                initializer->type == nl_semantic_core_type(c, NL_TYPE_U8) ||
                initializer->type == nl_semantic_core_type(c, NL_TYPE_BYTE);
            const char *type =
                octet ? "uint8_t"
                : initializer->type == nl_semantic_core_type(c, NL_TYPE_USIZE)
                    ? "size_t"
                    : "uintptr_t";
            if (fprintf(stream, "%s%s nl_local_%zu = ",
                        octet ? scalar_qualifier : "const ", type,
                        view->symbol) < 0 ||
                !emit_numeric_conversion(stream, fragment, initializer, type))
                return false;
        } else if (initializer->type ==
                       nl_semantic_core_type(nl_checked_context(fragment),
                                             NL_TYPE_ADDR) ||
                   initializer->type ==
                       nl_semantic_core_type(nl_checked_context(fragment),
                                             NL_TYPE_UINTPTR) ||
                   initializer->kind == NL_CHECKED_ADDR_EQUALITY ||
                   initializer->kind == NL_CHECKED_ADDR_INEQUALITY ||
                   initializer->kind == NL_CHECKED_UINTPTR_EQUALITY ||
                   initializer->kind == NL_CHECKED_UINTPTR_INEQUALITY ||
                   initializer->kind == NL_CHECKED_UINTPTR_REMAINDER) {
            const char *type =
                initializer->type ==
                        nl_semantic_core_type(nl_checked_context(fragment),
                                              NL_TYPE_BOOL)
                    ? "_Bool"
                : initializer->kind == NL_CHECKED_UINTPTR_REMAINDER
                    ? "size_t"
                    : "uintptr_t";
            if (fprintf(stream, "const %s nl_local_%zu = ", type,
                        view->symbol) < 0 ||
                !emit_address_data(stream, fragment, initializer))
                return false;
        } else if (initializer->type ==
                       nl_semantic_core_type(nl_checked_context(fragment),
                                             NL_TYPE_USIZE) ||
                   initializer->type ==
                       nl_semantic_core_type(nl_checked_context(fragment),
                                             NL_TYPE_BOOL)) {
            const char *type = v1_c_scalar_type(nl_checked_context(fragment),
                                                initializer->type);
            if (fprintf(stream, "const %s nl_local_%zu = ", type,
                        view->symbol) < 0 ||
                (initializer->kind == NL_CHECKED_REGISTERED_CALL
                     ? fprintf(stream, "nl_call_%zu", view->initializer) < 0
                     : !emit_quantity_bool(stream, fragment, initializer)))
                return false;
        } else if ((initializer->kind == NL_CHECKED_LOAN_HEADER &&
                    initializer->loan.access == NL_ACCESS_READ) ||
                   initializer->kind == NL_CHECKED_PTR_FROM_REF ||
                   (initializer->kind == NL_CHECKED_IDENTIFIER &&
                    !initializer->has_scalar_result &&
                    initializer->type !=
                        nl_semantic_core_type(nl_checked_context(fragment),
                                              NL_TYPE_U8) &&
                    initializer->type !=
                        nl_semantic_core_type(nl_checked_context(fragment),
                                              NL_TYPE_BYTE))) {
            /* Scoped write-ref Copies have already been replayed against
             * the formal. Their C carrier retains the same writable target. */
            const NLSemanticContext *c = nl_checked_context(fragment);
            const bool writable =
                initializer->kind == NL_CHECKED_IDENTIFIER &&
                nl_c17_scalar_ref(c, initializer->type,
                                  nl_semantic_core_type(c, NL_TYPE_U8),
                                  NL_ACCESS_WRITE);
            if (fprintf(stream, "%suint8_t *const nl_local_%zu = ",
                        writable ? "" : "const ", view->symbol) < 0 ||
                !gate_emit_ptr(stream, fragment, initializer))
                return false;
        } else if (initializer->kind == NL_CHECKED_LOAN_HEADER &&
                   initializer->loan.access == NL_ACCESS_WRITE) {
            if (fprintf(stream, "%suint8_t nl_local_%zu = nl_loan_result_%zu",
                        scalar_qualifier, view->symbol,
                        initializer->loan.scope) < 0)
                return false;
        } else if (initializer->kind == NL_CHECKED_REPLACE) {
            if (fprintf(stream,
                        "const uint8_t nl_local_%zu = nl_replace_old_%zu",
                        view->symbol, view->initializer) < 0)
                return false;
        } else if (initializer->kind == NL_CHECKED_REGISTERED_CALL) {
            if (fprintf(stream, "const uint8_t nl_local_%zu = nl_call_%zu",
                        view->symbol, view->initializer) < 0)
                return false;
        } else if (fprintf(stream, "%suint8_t nl_local_%zu = ",
                           scalar_qualifier, view->symbol) < 0 ||
                   !v1_emit_scalar(stream, initializer))
            return false;
        if (fputs(";\n", stream) < 0)
            return false;
        if (current_caller_value(fragment, view->initializer) &&
            (!v0_indent(stream, depth) ||
             fprintf(stream, "NL_CURRENT_CALLER_COPY(%zu, nl_local_%zu);\n",
                     view->symbol, view->symbol) < 0))
            return false;
        /* Suppress C unused-local warnings even when NewLang never reads this
         * Discardable binding. This emits no language-level operation. */
        return v0_indent(stream, depth) &&
               fprintf(stream, "(void)nl_local_%zu;\n", view->symbol) >= 0;
    }
    case NL_CHECKED_BLOCK:
        return v0_emit_block(stream, fragment, view, depth);
    case NL_CHECKED_STATEMENT:
        return v0_emit_node(stream, fragment, view->initializer, depth);
    case NL_CHECKED_REGISTERED_CALL:
        if (view->result_count == 1 || view->argument_count)
            return v1_emit_call(stream, fragment, id, depth);
        return v0_indent(stream, depth) &&
               fprintf(stream, "nl_fn_%zu();\n", view->function) >= 0;
    case NL_CHECKED_RETURN:
        if (!v0_emit_node(stream, fragment, view->initializer, depth))
            return false;
        return v0_indent(stream, depth) && fputs("return;\n", stream) >= 0;
    case NL_CHECKED_UNIT:
        return v0_indent(stream, depth) && fputs("(void)0;\n", stream) >= 0;
    default:
        return false;
    }
}

static bool v1_emit_return_value(FILE *stream, const NLCheckedFragment *f,
                                 const NLCheckedNodeView *value)
{
    return emit_quantity_operands(stream, f, value, 1) &&
           fputs("    return ", stream) >= 0 &&
           emit_quantity_bool(stream, f, value) && fputs(";\n", stream) >= 0;
}

static bool v1_emit_body(FILE *stream, const V0Function *fn)
{
    const NLCheckedFragment *f = fn->body;
    const bool local = fn->current_local_copy;
    if (local && (!f->copy_body || !f->copy_body->readonly_local))
        return false;
    NLPureU8Plan pure = {0};
    const bool selection =
        fn->quantity_parameter &&
        fn->result !=
            nl_semantic_core_type(nl_checked_context(f), NL_TYPE_BOOL);
    if (selection &&
        !nl_pure_u8_body(f, fn->parameter,
                         nl_semantic_unit_type(nl_checked_context(f)),
                         fn->result, &pure))
        return false;
    const NLCheckedNodeView *root = nl_checked_node_view(f, nl_checked_root(f));
    if (fputs("{\n", stream) < 0 ||
        (fn->parameter != 0 &&
         fprintf(stream, "    (void)nl_local_%zu;\n", fn->parameter) < 0))
        return false;
    if (fn->ref_parameter &&
        fprintf(stream, "    (void)nl_local_%zu;\n", fn->ref_parameter) < 0)
        return false;
    if (local && fprintf(stream,
                         "    NL_CURRENT_CALLEE_INPUT(%zu, "
                         "nl_local_%zu);\n",
                         fn->function, fn->parameter) < 0)
        return false;
    for (NLCheckedNodeId i = root->first_item; i != 0;) {
        const NLCheckedNodeView *v = nl_checked_node_view(f, i);
        if (v->kind == NL_CHECKED_RETURN) {
            const NLCheckedNodeView *returned =
                nl_checked_node_view(f, v->initializer);
            if (selection && returned->kind == NL_CHECKED_IF) {
                if (!v0_emit_profile_selection(stream, f, v->initializer, 0,
                                               true, 1))
                    return false;
                i = v->next_item;
                continue;
            }
            if (returned->kind == NL_CHECKED_REPLACE) {
                if (!gate_emit_replace(stream, f, v->initializer, 1, false) ||
                    fprintf(stream, "    return nl_replace_old_%zu;\n",
                            v->initializer) < 0)
                    return false;
                i = v->next_item;
                continue;
            }
            if (!v1_emit_return_value(stream, f, returned))
                return false;
        } else {
            const NLCheckedNodeView *init =
                nl_checked_node_view(f, v->initializer);
            if (!v0_emit_node(stream, f, i, 1) ||
                !emit_current_binding(stream, f, v, 1))
                return false;
            /* Passive observations of this admitted local carrier only.
             * The ordinary aggregate/loan/old-load/store/Copy emitters above
             * remain responsible for the actual C dataflow. */
            if (local && v->kind == NL_CHECKED_BINDING && init) {
                if (init->kind == NL_CHECKED_AGGREGATE &&
                    fprintf(stream,
                            "    NL_CURRENT_CALLEE_BIND(&nl_local_%zu.f0, "
                            "&nl_local_%zu.f1);\n",
                            v->symbol, v->symbol) < 0)
                    return false;
                if (init->kind == NL_CHECKED_FIELD_READ &&
                    fprintf(stream,
                            "    NL_CURRENT_CALLEE_READ(&nl_local_%zu.f%zu, "
                            "nl_local_%zu);\n",
                            init->field.base, init->field.index, v->symbol) < 0)
                    return false;
                if (init->kind == NL_CHECKED_LOAN_HEADER &&
                    init->loan.access == NL_ACCESS_WRITE &&
                    fprintf(stream,
                            "    NL_CURRENT_CALLEE_CHANGE(&nl_local_%zu.f0, "
                            "&nl_local_%zu.f1, %zu, nl_local_%zu);\n",
                            init->loan.source, init->loan.source,
                            init->field.index, v->symbol) < 0)
                    return false;
                if (init->kind == NL_CHECKED_IDENTIFIER &&
                    fprintf(stream,
                            "    NL_CURRENT_CALLEE_COPY(%zu, nl_local_%zu);\n",
                            v->symbol, v->symbol) < 0)
                    return false;
            }
        }
        i = v->next_item;
    }
    if (root->tail != 0) {
        const NLCheckedNodeView *tail = nl_checked_node_view(f, root->tail);
        /* The admitted local profile has a normal identifier Copy tail.
         * Clear any passive borrowed C pointers while the local is live. */
        if (local &&
            (fputs("    NL_CURRENT_CALLEE_END(", stream) < 0 ||
             !v1_emit_scalar(stream, tail) || fputs(");\n", stream) < 0))
            return false;
        if (selection && tail->kind == NL_CHECKED_IF) {
            if (!v0_emit_profile_selection(stream, f, root->tail, 0, true, 1))
                return false;
        } else if (tail->kind == NL_CHECKED_REPLACE) {
            if (!gate_emit_replace(stream, f, root->tail, 1, false) ||
                fprintf(stream, "    return nl_replace_old_%zu;\n",
                        root->tail) < 0)
                return false;
        } else if (tail->kind == NL_CHECKED_REGISTERED_CALL) {
            if (!v1_emit_call(stream, f, root->tail, 1) ||
                fprintf(stream, "    return nl_call_%zu;\n", root->tail) < 0)
                return false;
        } else if (tail->kind == NL_CHECKED_NUMERIC_CONVERSION) {
            if (fputs("    return ", stream) < 0 ||
                !emit_numeric_conversion(stream, f, tail, "size_t") ||
                fputs(";\n", stream) < 0)
                return false;
        } else if (!v1_emit_return_value(stream, f, tail)) {
            return false;
        }
    }
    return fputs("}\n", stream) >= 0;
}

static bool v0_emit_signature(FILE *stream, const V0Function *fn, NLTypeId u8)
{
    if (fn->ref_parameter != 0)
        return fprintf(stream,
                       "static %s nl_fn_%zu(uint8_t *nl_local_%zu, "
                       "uint8_t nl_local_%zu)",
                       fn->result == u8 ? "uint8_t" : "void", fn->function,
                       fn->ref_parameter, fn->parameter) >= 0;
    if (fn->parameter != 0) {
        const NLSemanticContext *c = nl_checked_context(fn->body);
        const bool boolean =
            fn->result == nl_semantic_core_type(c, NL_TYPE_BOOL);
        const char *result =
            boolean || fn->result == u8 ||
                    fn->result == nl_semantic_core_type(c, NL_TYPE_USIZE)
                ? v1_c_scalar_type(c, fn->result)
                : "void";
        const char *parameter = fn->quantity_parameter ? "size_t"
                                : boolean              ? "_Bool"
                                                       : "uint8_t";
        return fprintf(stream, "static %s nl_fn_%zu(%s nl_local_%zu", result,
                       fn->function, parameter, fn->parameter) >= 0 &&
               (!fn->second_quantity_parameter ||
                fprintf(stream, ", size_t nl_local_%zu",
                        fn->second_quantity_parameter) >= 0) &&
               fputc(')', stream) != EOF;
    }
    return fprintf(stream,
                   fn->result == u8 ? "static uint8_t nl_fn_%zu(void)"
                                    : "static void nl_fn_%zu(void)",
                   fn->function) >= 0;
}

#include "c17_nominal_internal.h"

static bool emit_usize_target(FILE *stream, const NLNominalUsizeTarget *target,
                              bool layout)
{
    if (fprintf(stream,
                "#include <stddef.h>\n"
                "_Static_assert(SIZE_MAX == UINTMAX_C(%zu), "
                "\"NewLang usize target mismatch\");\n\n",
                target->maximum) < 0)
        return false;
    return !layout || fprintf(stream,
                              "_Static_assert(sizeof(size_t) == %zu, "
                              "\"NewLang usize target size\");\n"
                              "_Static_assert(_Alignof(size_t) == %zu, "
                              "\"NewLang usize target alignment\");\n\n",
                              target->size, target->alignment) >= 0;
}

static bool v0_emit_c(FILE *stream, const V0Program *program)
{
    /* Wide nominal layout and C17 use facts from the same checked body. */
    const bool nominal_usize = program->nominal_body && program->uses_usize;
    const NLNominalUsizeTarget native = nl_native_usize_target();
    const NLNominalUsizeTarget *target =
        nominal_usize
            ? nl_nominal_usize_target(nl_checked_context(program->nominal_body))
            : &native;
    if (!target)
        return false;

    bool local_observations = false;
    for (size_t i = 0; i < program->count; ++i)
        local_observations |= program->functions[i].current_local_copy;
    if (local_observations != program->current_local_copy)
        return false;
    if (fputs(
            NL_C17_GCC_VERSION_GUARD
            "/* North Star V0/V1/AVS Checked-C reference output. */\n#include "
            "<stdint.h>\n\n" NL_C17_U8_TARGET_GUARD,
            stream) < 0)
        return false;

    if (program->u8_export &&
        fputs("#include \"newlang/experimental_c17_u8_export_v0.h\"\n",
              stream) < 0)
        return false;

    /* The frontend currently has a native-size_t quantity target, not a
     * cross-target integer model. Refuse mismatched C targets explicitly. */
    if (program->uses_usize &&
        !emit_usize_target(stream, target, nominal_usize))
        return false;
    if (program->uses_uintptr &&
        fprintf(stream,
                "_Static_assert(UINTPTR_MAX == UINTMAX_C(%ju), "
                "\"NewLang uintptr target mismatch\");\n\n",
                (uintmax_t)UINTPTR_MAX) < 0)
        return false;

    if (!emit_nominal_types(stream, program))
        return false;

    if (program->aggregate != 0 &&
        fprintf(stream,
                "typedef struct { uint8_t f0; uint8_t f1; } nl_type_%zu;\n\n",
                program->aggregate) < 0)
        return false;

    if (program->current_loop &&
        fputs("#ifdef NEWLANG_CURRENT_LOOP_OBSERVER\n"
              "#include NEWLANG_CURRENT_LOOP_OBSERVER\n#endif\n"
              "#ifndef NL_CURRENT_PHASE\n#define NL_CURRENT_PHASE(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_LOCAL\n#define NL_CURRENT_LOCAL(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_RESULT\n#define NL_CURRENT_RESULT(...) "
              "((void)0)\n#endif\n\n",
              stream) < 0)
        return false;

    if ((program->current_callee || program->current_readonly_call) &&
        fputs("#ifndef NL_CURRENT_CALL_RESULT\n"
              "#define NL_CURRENT_CALL_RESULT(...) ((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_CALLER_COPY\n"
              "#define NL_CURRENT_CALLER_COPY(...) ((void)0)\n#endif\n\n",
              stream) < 0)
        return false;

    if (local_observations &&
        fputs("#ifndef NL_CURRENT_CALLEE_INPUT\n"
              "#define NL_CURRENT_CALLEE_INPUT(...) ((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_CALLEE_BIND\n"
              "#define NL_CURRENT_CALLEE_BIND(...) ((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_CALLEE_READ\n"
              "#define NL_CURRENT_CALLEE_READ(...) ((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_CALLEE_CHANGE\n"
              "#define NL_CURRENT_CALLEE_CHANGE(...) ((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_CALLEE_COPY\n"
              "#define NL_CURRENT_CALLEE_COPY(...) ((void)0)\n#endif\n"
              "#ifndef NL_CURRENT_CALLEE_END\n"
              "#define NL_CURRENT_CALLEE_END(...) ((void)0)\n#endif\n\n",
              stream) < 0)
        return false;

    if ((program->linear_break ||
         (program->scalar_loop && program->aggregate)) &&
        fputs("#ifdef NEWLANG_LOOP_OBSERVER\n"
              "#include NEWLANG_LOOP_OBSERVER\n#endif\n"
              "#ifndef NL_LOOP_BIND\n#define NL_LOOP_BIND(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_LOOP_READ\n#define NL_LOOP_READ(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_LOOP_BEFORE\n#define NL_LOOP_BEFORE(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_LOOP_AFTER\n#define NL_LOOP_AFTER(...) "
              "((void)0)\n#endif\n\n",
              stream) < 0)
        return false;

    if (program->scalar_loop &&
        fputs("#ifdef NEWLANG_SCALAR_LOOP_OBSERVER\n"
              "#include NEWLANG_SCALAR_LOOP_OBSERVER\n#endif\n"
              "#ifndef NL_SCALAR_PHASE\n#define NL_SCALAR_PHASE(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_SCALAR_RESULT\n#define NL_SCALAR_RESULT(...) "
              "((void)0)\n#endif\n\n",
              stream) < 0)
        return false;
    if (program->stuttering_loop &&
        fputs("#ifndef NL_LOOP_PHASE\n#define NL_LOOP_PHASE(...) "
              "((void)0)\n#endif\n"
              "#ifndef NL_LOOP_CONTINUE\n#define NL_LOOP_CONTINUE(...) "
              "((void)0)\n#endif\n\n",
              stream) < 0)
        return false;

    if (program->two_normal_unit &&
        fputs("#ifdef NEWLANG_UNIT_CALL_OBSERVER\n"
              "#include NEWLANG_UNIT_CALL_OBSERVER\n#endif\n"
              "#ifndef NL_UNIT_CALL_BIND\n"
              "#define NL_UNIT_CALL_BIND(...) ((void)0)\n#endif\n"
              "#ifndef NL_UNIT_CALL_CHANGE\n"
              "#define NL_UNIT_CALL_CHANGE(...) ((void)0)\n#endif\n"
              "#ifndef NL_UNIT_CALL_READ\n"
              "#define NL_UNIT_CALL_READ(...) ((void)0)\n#endif\n\n",
              stream) < 0)
        return false;

    for (size_t i = 0; i < program->count; ++i)
        if (!v0_emit_signature(stream, &program->functions[i], program->u8) ||
            fputs(";\n", stream) < 0)
            return false;
    if (fputc('\n', stream) == EOF)
        return false;

    for (size_t i = 0; i < program->count; ++i) {
        const V0Function function = program->functions[i];
        const NLCheckedNodeView *root =
            nl_checked_node_view(function.body, nl_checked_root(function.body));
        if (root == NULL ||
            !v0_emit_signature(stream, &function, program->u8) ||
            fputc('\n', stream) == EOF ||
            !(function.result != program->unit
                  ? v1_emit_body(stream, &function)
                  : v0_emit_unit_body(stream, &function, root,
                                      program->two_normal_unit &&
                                          function.function ==
                                              program->entry_function)) ||
            fputc('\n', stream) == EOF)
            return false;
    }

    if (program->u8_export)
        return fprintf(stream,
                       "uint8_t newlang_c17_u8_export_v0(void)\n{\n"
                       "    return nl_fn_%zu();\n}\n",
                       program->entry_function) >= 0;

    return fputs("int main(void)\n{\n", stream) >= 0 &&
           fprintf(stream, "    nl_fn_%zu();\n", program->entry_function) >=
               0 &&
           fputs("    return 0;\n}\n", stream) >= 0;
}

static int render_parse_failure(const NLSource *source,
                                const NLParseDiagnostic *diagnostic)
{
    if (kept_refusal && source == kept_source &&
        diagnostic->diagnostic.code != NULL)
        *kept_refusal =
            (NLRefusal){.diagnostic = {.diagnostic = diagnostic->diagnostic,
                                       .span = diagnostic->span}};
    if (diagnostic->diagnostic.code != NULL &&
        nl_parse_diagnostic_render(diagnostics ? diagnostics : stderr, source,
                                   diagnostic))
        return 3;
    return report_error("V0-PARSE", "source parsing failed",
                        nl_source_name(source), 3);
}

static int render_check_failure(const NLSource *source,
                                const NLCheckDiagnostic *diagnostic,
                                const NLDiagnosticPath *path)
{
    if (kept_refusal && source == kept_source &&
        diagnostic->diagnostic.code != NULL)
        *kept_refusal = (NLRefusal){
            .diagnostic = *diagnostic, .path = *path, .parsed = true};
    if (diagnostic->diagnostic.code != NULL &&
        nl_check_diagnostic_render_with_path(diagnostics ? diagnostics : stderr,
                                             source, diagnostic, path))
        return 3;
    return report_error("V0-CHECK", "semantic validation failed",
                        nl_source_name(source), 3);
}

/* Selection is only a target policy prefilter. Admission still requires a
 * fresh parser/checker-issued named call and the unchanged body/result gate. */
static size_t v0_export_function(const NLSemanticContext *c, const char *name)
{
    size_t selected = 0;
    if (c == NULL || c->functions == NULL || strcmp(name, "main") == 0)
        return 0;
    for (size_t i = 0; i < c->function_count; ++i) {
        const NLFunctionEntry *fn = &c->functions[i];
        if (strcmp(fn->name, name) != 0)
            continue;
        if (selected || fn->kind != NL_CHECKED_REGISTERED_CALL ||
            fn->body == NULL || fn->count != 0 ||
            fn->result != nl_semantic_core_type(c, NL_TYPE_U8))
            return 0;
        selected = i + 1;
    }
    return selected;
}

#include "c17_export_internal.h"
#include "c17_grant_internal.h"

/* The comparison consumer owns the selected scalar prefix and any suffix.
 * Find the inputs from the checked graph before choosing that consumer. A
 * failed consumer plan must never fall through to an ordinary Copy plan. */
static bool scalar_comparison_input(const NLCheckedFragment *f,
                                    NLCheckedNodeId id, NLTypeId usize,
                                    NLTypeId u8, bool selected)
{
    const NLCheckedNodeId origin = v1_named_copy_source(f, id, usize);
    const NLCheckedNodeView *node = nl_checked_node_view(f, origin);
    if (!node || node->type != usize)
        return false;
    if (node->kind == NL_CHECKED_REGISTERED_CALL) {
        const NLCheckedFragment *body = nl_checked_call_body(f, origin);
        const NLCheckedNodeView *input = nl_checked_node_view(
            f, v1_named_copy_source(f, node->first_argument, u8));
        if (!body || node->argument_count != 1 || !input || input->type != u8 ||
            (input->kind != NL_CHECKED_REGISTERED_CALL &&
             input->kind != NL_CHECKED_U8_LITERAL))
            return false;
        for (size_t i = 0; i < body->count; ++i)
            if (body->nodes[i].kind == NL_CHECKED_NUMERIC_CONVERSION &&
                body->nodes[i].type == usize)
                return true;
    }
    if (node->kind != NL_CHECKED_NUMERIC_CONVERSION)
        return false;
    const NLCheckedNodeView *arg =
        nl_checked_node_view(f, node->first_argument);
    const NLCheckedNodeView *input = nl_checked_node_view(
        f, v1_named_copy_source(f, node->first_argument, u8));
    return arg && arg->type == u8 && input &&
           (input->kind == NL_CHECKED_REGISTERED_CALL ||
            (selected && input->kind == NL_CHECKED_U8_LITERAL));
}

static bool scalar_quantity_comparison(const NLCheckedFragment *f,
                                       const NLCheckedNodeView *test,
                                       NLTypeId usize)
{
    if (!test)
        return false;
    if (nl_checked_usize_comparison_kind(test->kind))
        return true;
    if (test->kind != NL_CHECKED_INTEGER_BINARY ||
        !nl_integer_comparison(nl_integer_read_op(f->source, test->name)))
        return false;
    const NLCheckedNodeView *left =
        nl_checked_node_view(f, test->first_argument);
    const NLCheckedNodeView *right =
        left ? nl_checked_node_view(f, left->next_argument) : NULL;
    return right && left->type == usize && right->type == usize;
}

static bool retained_scalar_comparison(const NLCheckedFragment *f,
                                       const V0Program *p)
{
    const NLSemanticContext *c = nl_checked_context(f);
    const NLTypeId usize = nl_semantic_core_type(c, NL_TYPE_USIZE);
    const NLTypeId boolean = nl_semantic_core_type(c, NL_TYPE_BOOL);
    if (!usize || !p->u8 || !ordinary_scalar_entry(f, p))
        return false;
    for (NLCheckedNodeId id = 1; id <= f->count; ++id) {
        const NLCheckedNodeView *node = nl_checked_node_view(f, id);
        const bool selected = node->kind == NL_CHECKED_IF &&
                              (node->type == p->u8 || node->type == usize);
        const NLCheckedNodeView *test =
            selected
                ? nl_checked_node_view(
                      f, v1_named_copy_source(f, node->initializer, boolean))
                : node;
        if (!scalar_quantity_comparison(f, test, usize) ||
            !bool_root_value(f, id))
            continue;
        const NLCheckedNodeView *left =
            nl_checked_node_view(f, test->first_argument);
        if (left && (scalar_comparison_input(f, test->first_argument, usize,
                                             p->u8, selected) ||
                     scalar_comparison_input(f, left->next_argument, usize,
                                             p->u8, selected)))
            return true;
    }
    return false;
}

#include "c17_guarded_usize_internal.h"

/* The generated files of a C library begin with what made them. */
#ifdef NEWLANG_HAVE_SOURCE_IDENTITY
#include "newlang_source_identity.h"
#else
#define NEWLANG_SOURCE_IDENTITY "unidentified"
#endif

static int report_export_failure(const NLSource *source,
                                 const NLSyntaxView *function,
                                 NLCheckStatus status,
                                 NLCheckDiagnostic diagnostic)
{
    diagnostic.span = function->data.function.name;
    if (!diagnostic.diagnostic.code)
        return status == NL_CHECK_OUT_OF_MEMORY
                   ? report_error("P3-OUT-OF-MEMORY",
                                  "host allocation failed during semantic "
                                  "checking",
                                  nl_source_name(source), 3)
                   : report_error("P3-RESOURCE-LIMIT",
                                  "the arguments from C exceed the resource "
                                  "budget",
                                  nl_source_name(source), 3);
    return render_check_failure(source, &diagnostic, &(NLDiagnosticPath){0});
}

static int emit_library(const char *path, const ExportLibrary *library,
                        const CopyCallPlan *plan,
                        const NLSemanticContext *context,
                        const ExportCall *calls, size_t count)
{
    const char *const slash = strrchr(path, '/');
    char *origin = NULL;
    size_t length = 0;
    FILE *const stream = open_memstream(&origin, &length);
    bool ok = stream != NULL;
    if (ok) {
        ok = fprintf(stream,
                     "/* Generated from %s. Change that file, not this one.\n"
                     " * newlangc " NEWLANG_VERSION
                     ", sources " NEWLANG_SOURCE_IDENTITY "\n"
                     " * --emit-c-library --contracts=%s */\n",
                     slash ? slash + 1 : path,
                     plan->assume_contracts ? "assume" : "check") >= 0;
        ok =
            fclose(stream) == 0 && ok && origin &&
            export_emit_library(library, plan, context, calls, count, origin) &&
            fflush(library->source) == 0 && fflush(library->header) == 0 &&
            (!library->foreign || fflush(library->foreign) == 0);
        free(origin);
    }
    return ok ? 0
              : report_error("V0-C-OUTPUT", "failed to emit the C library",
                             path, 1);
}

/* Checks every exported function as C calls it (section 31.1). With a library,
 * it then emits the functions, their C definitions and the header. */
static int compile_exports(const char *path, const NLSource *source,
                           const NLSyntaxTree *unit, NLSemanticContext *context,
                           const ExportLibrary *library, bool assume_contracts,
                           NLCheckStatus *failure)
{
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(unit));
    ExportCall *const calls =
        calloc(root->data.function_unit.count, sizeof(*calls));
    CopyCallPlan plan = {.assume_contracts = assume_contracts,
                         .source = nl_syntax_tree_source(unit),
                         .library = library ? library->name : NULL};
    ExportCall *cycles = NULL;
    size_t count = 0, cycle_count = 0;
    int result = 1;
    if (!calls)
        return report_error("V0-C-RESOURCE", "cannot plan the C entries", path,
                            1);
    for (const NLSyntaxNode *n = root->data.function_unit.declarations; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *const declaration = nl_syntax_node_view(n);
        if (declaration->kind != NL_SYNTAX_FUNCTION ||
            !declaration->data.function.exported)
            continue;
        ExportCall *const call = &calls[count++];
        call->declaration = declaration;
        for (size_t i = 0; i < context->function_count; ++i)
            if (nl_array4_word(source, declaration->data.function.name,
                               context->functions[i].name))
                call->function = i + 1;
        NLCheckDiagnostic diagnostic = {0};
        /* A C library keeps every checked entry in one context. Otherwise
         * nothing that is checked for one entry is visible to another one. */
        NLSemanticContext *alone = NULL;
        NLCheckStatus status =
            library ? NL_CHECK_OK : nl_sem_clone(context, &alone);
        if (status == NL_CHECK_OK)
            status =
                export_call_check(call, library ? context : alone, &diagnostic);
        if (alone) {
            nl_checked_destroy(call->entry);
            call->entry = NULL;
            nl_semantic_destroy(alone);
        }
        if (status != NL_CHECK_OK) {
            *failure = status;
            result =
                report_export_failure(source, declaration, status, diagnostic);
            goto done;
        }
        if (!library)
            continue;
        const CopyCallAdmission admission = copy_call_enter(
            &plan, call->entry, nl_h_custody_entry_evidence(call->entry), true,
            true);
        if (admission != COPY_CALL_READY) {
            result =
                admission == COPY_CALL_RESOURCE
                    ? report_error("V0-C-RESOURCE",
                                   "integer range replay workspace unavailable",
                                   path, 1)
                : admission == COPY_CALL_INVALID
                    ? report_error("V0-C-EVIDENCE",
                                   "invalid checked entry evidence", path, 1)
                    : report_error("V1-BACKEND-UNSUPPORTED",
                                   "the exported function uses a construct "
                                   "outside the C17 backend",
                                   context->functions[call->function - 1].name,
                                   4);
            goto done;
        }
        /* The next call extends the context. This one is already validated. */
        nl_h_custody_hold(call->entry);
    }
    if (!library) {
        result = 0;
        goto done;
    }
    if (!count) {
        result = report_error(
            "EXPORT-NONE", "a C library needs an export(c) function", path, 4);
        goto done;
    }
    const CopyCallAdmission bodies =
        export_told(&plan, context, NULL, &cycles, &cycle_count);
    if (bodies == COPY_CALL_RESOURCE) {
        result = report_error("V0-C-RESOURCE",
                              "cannot plan the recursive functions", path, 1);
        goto done;
    }
    if (bodies != COPY_CALL_READY ||
        copy_call_complete(&plan, context) != COPY_CALL_READY) {
        result = report_error("V1-BACKEND-UNSUPPORTED",
                              "a type of the unit has no C17 carrier", path, 4);
        goto done;
    }
    result = emit_library(path, library, &plan, context, calls, count);
done:
    export_calls_destroy(cycles, cycle_count);
    export_calls_destroy(calls, count);
    return result;
}

static bool called_from_c(const ExportCall *call)
{
    return call->declaration->data.function.exported;
}

/* Whether the function is the entry of a program (section 31). */
static bool starts(const NLSemanticContext *c, size_t function)
{
    const NLFunctionEntry *const f = &c->functions[function - 1];
    return !f->count && f->result == nl_semantic_unit_type(c) &&
           strcmp(f->name, "main") == 0;
}

/* Checks the entries and plans the C where the summaries proved every
 * definition: main, and what C calls. Each function is looked at once, and its
 * calls go by the summaries. Negative where that does not do. Then the ordinary
 * way, which opens the body of every call, decides from the start.
 *
 * Where the summaries save nothing, the ordinary way comes first: *later
 * becomes true, and the call after its refusal has it true. Which of the
 * two comes first changes no verdict: the size of a unit does not matter. */
static int compile_told(const char *path, const NLSource *source,
                        const NLSyntaxTree *unit, NLSemanticContext *context,
                        NLSummaries *told, const ExportLibrary *library,
                        bool check_only, bool assume_contracts, FILE *output,
                        bool *later)
{
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(unit));
    ExportCall *const calls =
        calloc(root->data.function_unit.count, sizeof(*calls));
    CopyCallPlan plan = {.assume_contracts = assume_contracts,
                         .source = source,
                         .library = library ? library->name : NULL};
    ExportCall *rest = NULL;
    size_t count = 0, rest_count = 0;
    CopyCallAdmission admission = calls ? COPY_CALL_READY : COPY_CALL_RESOURCE;
    for (const NLSyntaxNode *n = root->data.function_unit.declarations;
         n && admission == COPY_CALL_READY; n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *const declaration = nl_syntax_node_view(n);
        if (declaration->kind != NL_SYNTAX_FUNCTION)
            continue;
        ExportCall call = {.declaration = declaration};
        for (size_t i = 0; i < context->function_count; ++i)
            if (nl_array4_word(source, declaration->data.function.name,
                               context->functions[i].name))
                call.function = i + 1;
        if (called_from_c(&call) ? library || check_only
                                 : !library && starts(context, call.function))
            calls[count++] = call;
    }
    /* The ordinary way says what a unit without an entry lacks. */
    if (admission == COPY_CALL_READY && !count)
        admission = COPY_CALL_UNSUPPORTED;
    if (admission == COPY_CALL_READY && !*later)
        admission = export_walks_again(context, told, calls, count, later);
    for (size_t i = 0; i < count && admission == COPY_CALL_READY; ++i)
        admission = export_enter(check_only ? NULL : &plan, context, told,
                                 &calls[i], called_from_c(&calls[i]));
    if (admission == COPY_CALL_READY && !check_only)
        admission = export_told(&plan, context, told, &rest, &rest_count);
    if (admission == COPY_CALL_READY && !check_only)
        admission = copy_call_complete(&plan, context);
    int result = -1;
    if (admission == COPY_CALL_RESOURCE)
        result =
            report_error("V0-C-RESOURCE", "cannot plan the C entries", path, 1);
    else if (admission == COPY_CALL_READY && check_only)
        result = 0;
    else if (admission == COPY_CALL_READY && library)
        result = emit_library(path, library, &plan, context, calls, count);
    else if (admission == COPY_CALL_READY)
        result = copy_call_emit(output, &plan, plan.entry_function) &&
                         fflush(output) == 0
                     ? 0
                     : report_error("V0-C-OUTPUT", "failed to emit Checked-C",
                                    path, 1);
    export_calls_destroy(rest, rest_count);
    export_calls_destroy(calls, count);
    return result;
}

/* One reading of the unit. The first one offers each part to the specialized
 * routes, which take programs of selected shapes. The ordinary one offers
 * nothing to them: a bounded recursive declaration is a product whose members
 * include links, a loop is an ordinary loop, and the ordinary emitter writes
 * the C. */
typedef struct {
    const NLSource *source; /* input: loaded once, for both readings */
    bool ordinary;          /* input: the reading to use */
    bool with_bodies;       /* input: no definition goes by a summary */
    FILE *definition_trace; /* input: optional definition proof attempts */
    bool defined;           /* output: every definition passes, so a refusal is
                             * of an entry that is there */
    bool retained;          /* output: the unit has a bounded declaration */
    bool vouched;           /* output: the unit has an `unchecked` */
    bool specialized;       /* output: a specialized route took a loop */
    bool undeclared;        /* output: it refused that declaration itself */
    bool recursive; /* output: only the ordinary reading has its functions */
    NLCheckStatus status;      /* output: why CHECK or C17 refused the unit */
    NLUnenteredArms unentered; /* output: what to tell where it is accepted */
    NLPromises promises;       /* output: what the C says is not proved */
    NLSummaries *summaries;    /* input: to audit, or NULL */
    NLSummaries *told; /* they proved every definition; owned, or NULL */
    bool later;        /* output: they can decide if the ordinary way refuses */
} UnitReading;

/* An accepted unit that does not become C. A main with another result is one of
 * its functions, and only not the entry of a program (section 31). */
/* The name in the declaration of a function; false if the unit has none. */
static bool declared_name(const NLSource *source, const NLSyntaxTree *unit,
                          const char *name, NLSourceSpan *span)
{
    const NLSyntaxView *const root =
        nl_syntax_node_view(nl_syntax_tree_root(unit));
    for (const NLSyntaxNode *n = root->data.function_unit.declarations; n;
         n = nl_syntax_next_argument(n)) {
        const NLSyntaxView *const declaration = nl_syntax_node_view(n);
        if (declaration->kind == NL_SYNTAX_FUNCTION &&
            nl_array4_word(source, declaration->data.function.name, name)) {
            *span = declaration->data.function.name;
            return true;
        }
    }
    return false;
}

static int report_unsupported(const NLSource *source, const NLSyntaxTree *unit,
                              const NLSemanticContext *context,
                              const char *message, const char *path)
{
    NLSourceSpan name;
    for (size_t i = 0; i < context->function_count; ++i)
        if (!strcmp(context->functions[i].name, "main") &&
            context->functions[i].result != nl_semantic_unit_type(context) &&
            declared_name(source, unit, "main", &name)) {
            const NLCheckDiagnostic entry = {
                .diagnostic = {.severity = NL_DIAG_ERROR,
                               .category = "unsupported",
                               .code = "V1-BACKEND-UNSUPPORTED",
                               .message =
                                   "a program starts at fn main() -> unit, "
                                   "and this main returns another type"},
                .span = name};
            return render_check_failure(source, &entry,
                                        &(NLDiagnosticPath){0}) == 3
                       ? 4
                       : 1;
        }
    return report_error("V1-BACKEND-UNSUPPORTED", message, path, 4);
}

/* CHECK retained each complete path, including the continuation that receives
 * the selected owner. Publish one C17 program only if every authenticated
 * graph lowers to it. In particular, a tag-specialized callee cannot stand
 * for another path that needs different code. */
static int emit_custody_paths(FILE *output, const NLCheckedFragment *entry,
                              const NLSource *source, const char *path)
{
    char *common = NULL;
    size_t length = 0;
    int result = 0;
    for (size_t i = 0; i <= entry->custody_path_count; ++i) {
        const NLCheckedFragment *world =
            i ? entry->custody_paths[i - 1] : entry;
        const NLEntryEvidence evidence = nl_h_custody_entry_evidence(world);
        CopyCallLocalNames names;
        CopyCallPlan plan = {.compare_custody_paths = true,
                             .source = source,
                             .local_names = &names};
        const CopyCallAdmission admission =
            copy_call_prepare(&plan, world, evidence, true);
        if (admission != COPY_CALL_READY) {
            if (admission == COPY_CALL_INVALID)
                result = report_error(
                    "V0-C-EVIDENCE", "invalid checked entry evidence", path, 1);
            else if (admission == COPY_CALL_RESOURCE)
                result = report_error(
                    "V0-C-RESOURCE",
                    "integer range replay workspace unavailable", path, 1);
            else
                result = report_error(
                    "V1-BACKEND-UNSUPPORTED",
                    "an owner continuation has no checked C17 plan", path, 4);
            break;
        }
        char *text = NULL;
        size_t size = 0;
        FILE *stage = open_memstream(&text, &size);
        bool emitted = false;
        if (stage) {
            nl_h_custody_hold(world);
            emitted = copy_call_emit(stage, &plan, plan.entry_function);
            nl_h_custody_release(world);
            emitted = fclose(stage) == 0 && emitted;
        }
        if (!emitted)
            result = report_error("V0-C-OUTPUT", "failed to stage Checked-C",
                                  path, 1);
        else if (!common) {
            common = text;
            length = size;
            text = NULL;
        } else if (size != length || memcmp(common, text, size))
            result = report_error(
                "V1-BACKEND-UNSUPPORTED",
                "owner continuations need different C17 plans", path, 4);
        free(text);
        if (result)
            break;
    }
    if (!result &&
        (fwrite(common, 1, length, output) != length || fflush(output) != 0))
        result =
            report_error("V0-C-OUTPUT", "failed to emit Checked-C", path, 1);
    free(common);
    return result;
}

/* The contract modes differ only in an assertion. Every one that the unit
 * writes counts, also one in a function that nothing calls. */
static bool unit_asserts(const NLSyntaxTree *unit)
{
    for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next) {
        const NLToken callee = {.span = n->view.data.call.callee};
        if (n->view.kind == NL_SYNTAX_EXPR_CALL &&
            copy_if_source_is(unit->source, callee, "assert"))
            return true;
    }
    return false;
}

static int compile_v0_reading(const char *path, bool check_only,
                              const char *export_name, FILE *output,
                              const ExportLibrary *library,
                              bool assume_contracts, UnitReading *reading)
{
    reading->status = NL_CHECK_SEMANTIC_UNSUPPORTED;
    static const char entry_text[] = "main()";
    char *export_call = NULL;
    size_t selected = 0;
    const NLSource *const source = reading->source;
    NLSource *entry_source = NULL;
    NLParser *parser = NULL, *entry_parser = NULL;
    NLSyntaxTree *unit = NULL, *entry_tree = NULL;
    NLSemanticContext *context = NULL, *by_summaries = NULL;
    NLCheckedFragment *entry = NULL;
    ExportCall *cycles = NULL;
    size_t cycle_count = 0;
    int result = 1;

    NLParseDiagnostic parse_diagnostic = {0};
    NLParseStatus parse = nl_parser_create(source, &parser);
    if (parse != NL_PARSE_OK) {
        result = report_error("V0-PARSER", "cannot create parser", path, 1);
        goto cleanup;
    }
    parse = nl_parser_parse_function_unit(parser, &unit, &parse_diagnostic);
    if (parse != NL_PARSE_OK) {
        if (parse == NL_PARSE_OUT_OF_MEMORY)
            reading->status = NL_CHECK_OUT_OF_MEMORY;
        result = render_parse_failure(source, &parse_diagnostic);
        goto cleanup;
    }
    if (reading->ordinary)
        nl_syntax_ordinary_links(unit);
    for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next) {
        reading->retained |= n->view.kind == NL_SYNTAX_RECURSIVE_STRUCT;
        reading->vouched |= n->unchecked_read;
    }

    if (nl_semantic_create(&context) != NL_CHECK_OK) {
        result = report_error("V0-CHECKER", "cannot create semantic context",
                              path, 1);
        goto cleanup;
    }
    context->ordinary_only = reading->ordinary;
    context->with_bodies = reading->with_bodies;
    context->specialized = &reading->specialized;
    context->unentered = &reading->unentered;
    context->promises = &reading->promises;
    context->definition_trace = reading->definition_trace;
    context->summaries = reading->summaries;
    context->told = &reading->told;

    const NLSyntaxTree *inputs[] = {unit};
    NLFunctionUnitDiagnostic unit_diagnostic = {0};
    NLDiagnosticPath diagnostic_path;
    const NLCheckStatus registered =
        nl_semantic_register_function_unit_with_path(
            context, inputs, 1, &unit_diagnostic, &diagnostic_path);
    if (registered != NL_CHECK_OK) {
        reading->status = registered;
        const NLSourceSpan at = unit_diagnostic.diagnostic.span;
        for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next)
            reading->undeclared |= n->view.kind == NL_SYNTAX_RECURSIVE_STRUCT &&
                                   n->view.span.start_byte == at.start_byte &&
                                   n->view.span.end_byte == at.end_byte;
        result = render_check_failure(source, &unit_diagnostic.diagnostic,
                                      &diagnostic_path);
        goto cleanup;
    }
    reading->defined = true;

    for (size_t i = 0; i < context->function_count; ++i)
        reading->recursive |= context->functions[i].summary != NULL;
    if (reading->recursive && !reading->ordinary) {
        result = report_unsupported(source, unit, context,
                                    "a recursive function has no specialized "
                                    "route",
                                    path);
        goto cleanup;
    }

    if (!check_only && (!library || !library->header_count))
        for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next)
            if ((n->view.kind == NL_SYNTAX_FUNCTION &&
                 n->view.data.function.foreign) ||
                (n->view.kind == NL_SYNTAX_AVS_STRUCT &&
                 n->view.data.avs_struct.foreign)) {
                result = report_error(
                    "EXTERN-HEADER",
                    library ? "extern(c) needs --c-header with the header "
                              "that declares it"
                            : "extern(c) needs --emit-c-library",
                    path, 4);
                goto cleanup;
            }
    if (reading->told && !export_name &&
        (library || !assume_contracts || !unit_asserts(unit))) {
        /* Each way has a context of its own from here on. A way changes it as
         * it checks, also where it refuses, and nothing of that may reach the
         * other one. */
        if (nl_sem_clone(context, &by_summaries) != NL_CHECK_OK) {
            result = report_error("V0-C-RESOURCE", "cannot plan the C entries",
                                  path, 1);
            goto cleanup;
        }
        result = compile_told(path, source, unit, by_summaries, reading->told,
                              library, check_only, assume_contracts, output,
                              &reading->later);
        if (result >= 0)
            goto cleanup;
        result = 1;
    }
    if (library || check_only) {
        bool exports = library != NULL;
        for (const NLSyntaxNode *n = unit->nodes; n; n = n->owned_next)
            exports |= n->view.kind == NL_SYNTAX_FUNCTION &&
                       n->view.data.function.exported;
        if (exports) {
            result = compile_exports(path, source, unit, context, library,
                                     assume_contracts, &reading->status);
            if (result || library)
                goto cleanup;
        }
    }

    if (export_name == NULL) {
        bool sum = false, entry_point = false;
        for (NLTypeId i = 1; i <= context->type_count; ++i)
            sum |= context->types[i - 1].name &&
                   nl_ordinary_copy_sum_type(context, i);
        for (size_t i = 0; i < context->function_count; ++i)
            entry_point |=
                context->functions[i].body &&
                strcmp(context->functions[i].name, "main") == 0 &&
                !context->functions[i].count &&
                context->functions[i].result == nl_semantic_unit_type(context);
        /* Registration already completed every definition using symbolic
         * formals. A unit without an entry has nothing else to check. */
        if (check_only && !entry_point) {
            result = 0;
            goto cleanup;
        }
        /* No body tells more about a main that is not there. */
        reading->defined = entry_point;
        if (sum && !entry_point) {
            result =
                report_error("C17-ENTRY-SIGNATURE",
                             "executable requires fn main() -> unit", path, 4);
            goto cleanup;
        }
    }

    if (export_name != NULL) {
        selected = v0_export_function(context, export_name);
        if (!selected) {
            result = report_error("C17-U8-EXPORT-SELECTOR",
                                  "select one non-main zero-formal u8 function",
                                  export_name, 4);
            goto cleanup;
        }
        /* Exact registered ordinary source name, not arbitrary CLI syntax. */
        const char *name = context->functions[selected - 1].name;
        const size_t length = strlen(name);
        if (length > SIZE_MAX - 3 ||
            (export_call = malloc(length + 3)) == NULL) {
            result = report_error("V0-ENTRY",
                                  "cannot create checked entry call", path, 1);
            goto cleanup;
        }
        memcpy(export_call, name, length);
        memcpy(export_call + length, "()", 3);
    }
    const char *call_text = export_call ? export_call : entry_text;
    if (nl_source_create(call_text, strlen(call_text), "<v0-entry>",
                         &entry_source) != NL_SOURCE_OK ||
        nl_parser_create(entry_source, &entry_parser) != NL_PARSE_OK) {
        result = report_error("V0-ENTRY", "cannot create checked entry call",
                              path, 1);
        goto cleanup;
    }

    parse_diagnostic = (NLParseDiagnostic){0};
    parse = nl_parser_parse_expression_fragment(entry_parser, &entry_tree,
                                                &parse_diagnostic);
    if (parse != NL_PARSE_OK) {
        if (parse == NL_PARSE_OUT_OF_MEMORY)
            reading->status = NL_CHECK_OUT_OF_MEMORY;
        result = render_parse_failure(entry_source, &parse_diagnostic);
        goto cleanup;
    }

    NLCheckDiagnostic check_diagnostic = {0};
    const NLCheckStatus checked = nl_semantic_check_expression(
        context, entry_tree, &entry, &check_diagnostic);
    if (checked != NL_CHECK_OK) {
        reading->status = checked;
        /* Nothing calls the entry in the source, so its name stands for that.
         */
        const bool named =
            check_diagnostic.diagnostic.code &&
            declared_name(source, unit, export_name ? export_name : "main",
                          &check_diagnostic.span);
        result =
            render_check_failure(named ? source : entry_source,
                                 &check_diagnostic, &(NLDiagnosticPath){0});
        goto cleanup;
    }

    /* A real owned entry has been checked. No backend admission or output is
     * needed in this mode; keep the same destruction order on every exit. */
    if (check_only) {
        result = 0;
        goto cleanup;
    }

    const NLEntryEvidence evidence = nl_h_custody_entry_evidence(entry);
    if (evidence == NL_ENTRY_EVIDENCE_INVALID ||
        (evidence == NL_ENTRY_EVIDENCE_UNSEALED &&
         !nl_h_unchecked_machine_only(entry)))
        goto invalid_evidence;

    const bool refuses_assume = assume_contracts && unit_asserts(unit);
    if (entry->custody_path_count) {
        if (refuses_assume)
            goto unsupported_contracts;
        result = emit_custody_paths(output, entry, source, path);
        goto cleanup;
    }
    const NLCheckedNodeId root = nl_checked_root(entry);
    const NLCheckedNodeView *root_view = nl_checked_node_view(entry, root);
    const NLCheckedFragment *entry_body = nl_checked_call_body(entry, root);
    CopyCallPlan copy_calls = {0};
    CopyCallAdmission admission = COPY_CALL_UNSUPPORTED;
    bool guarded_formal = false;
    if (reading->ordinary && !export_name) {
        if (refuses_assume &&
            (nl_h_origin_has_sites(entry) || context->domain_count))
            goto unsupported_contracts;
        /* The entry of a process returns unit. */
        if (root_view && root_view->type == nl_semantic_unit_type(context))
            admission =
                copy_call_enter(&copy_calls, entry, evidence, true, false);
        if (admission == COPY_CALL_READY) {
            nl_h_custody_hold(entry);
            admission =
                export_told(&copy_calls, context, NULL, &cycles, &cycle_count);
            nl_h_custody_release(entry);
        }
        if (admission == COPY_CALL_READY)
            admission = copy_call_complete(&copy_calls, context);
        if (admission == COPY_CALL_INVALID)
            goto invalid_evidence;
        goto copy_call;
    }

    const bool needs_copy_emitter =
        entry_body && nl_control_requires_copy_emitter(entry_body, 0);
    if (needs_copy_emitter &&
        (export_name || !root_view ||
         root_view->type != nl_semantic_unit_type(context))) {
        result = report_unsupported(
            source, unit, context,
            "checked control needs the ordinary unit entry emitter", path);
        goto cleanup;
    }

    /* Only the ordinary emitter records an author premise. */
    if (!nl_h_unchecked_machine_only(entry)) {
        if (refuses_assume)
            goto unsupported_contracts;
        goto copy_call;
    }

    if (!export_name && entry_body && root_view &&
        root_view->type == nl_semantic_unit_type(context) &&
        nl_h_origin_has_sites(entry) && nl_h_origin_validate(entry) &&
        nl_allocated_copy_body(entry_body, entry_body->context)) {
        if (refuses_assume)
            goto unsupported_contracts;
        if (emit_grants(output, entry, entry_body, path, &result))
            goto cleanup;
    }

    if (!export_name && root_view &&
        root_view->type == nl_semantic_core_type(context, NL_TYPE_USIZE)) {
        result = guarded_usize_emit(output, entry) && fflush(output) == 0 ? 0
                 : ferror(output)
                     ? report_error("V0-C-OUTPUT", "failed to emit Checked-C",
                                    path, 1)
                     : report_unsupported(source, unit, context,
                                          "usize result has no authenticated "
                                          "guarded quantity C17 plan",
                                          path);
        goto cleanup;
    }
    V0Program program = {.unit = nl_semantic_unit_type(context),
                         .u8 = nl_semantic_core_type(context, NL_TYPE_U8),
                         .entry_function = root_view ? root_view->function : 0,
                         .u8_export = export_name != NULL};
    const NLCheckedFragment *body =
        !program.u8_export && root_view && root_view->type == program.unit
            ? entry_body
            : NULL;
    /* A Domain needs no allocation to exist. */
    if (body && (nl_h_origin_has_sites(entry) ? nl_h_origin_copy_sites(entry)
                                              : context->domain_count != 0)) {
        if (refuses_assume)
            goto unsupported_contracts;
        admission = copy_call_prepare(&copy_calls, entry, evidence, true);
        if (admission == COPY_CALL_RESOURCE) {
            result = report_error("V0-C-RESOURCE",
                                  "integer range replay workspace unavailable",
                                  path, 1);
            goto cleanup;
        }
        if (admission == COPY_CALL_INVALID)
            goto invalid_evidence;
        goto copy_call;
    }
    if (body) {
        NLOrdinaryControlProfile profile;
        const NLCheckStatus profile_status =
            nl_control_profile(body, context, &profile);
        if (profile_status == NL_CHECK_RESOURCE_LIMIT) {
            result = report_error(
                "V0-C-RESOURCE",
                "checked control profile exceeds the depth limit", path, 1);
            goto cleanup;
        }
        if (profile_status != NL_CHECK_OK)
            goto invalid_evidence;
        /* The retained scalar loops and addresses have existing native
         * observers. Prefer that complete plan where it applies. Assertions and
         * other ordinary compositions still require authenticated ordinary
         * lowering.
         */
        if (!profile.dedicated && !needs_copy_emitter &&
            (profile.retained_scalar_loop || profile.address ||
             (!profile.scoped_loan && !profile.product_value &&
              !profile.result_value &&
              retained_scalar_comparison(body, &program)))) {
            V0Program retained = program;
            if (v0_validate_call(entry, root, &retained)) {
                program = retained;
                goto emit;
            }
            if (retained.copy_body_status == NL_CHECK_OUT_OF_MEMORY ||
                retained.copy_body_status == NL_CHECK_RESOURCE_LIMIT) {
                result =
                    report_error("COPY-BODY-C-RESOURCE",
                                 "scalar consumer validation failed", path, 1);
                goto cleanup;
            }
            if (!profile.retained_scalar_loop)
                goto copy_call;
        }
        guarded_formal = profile.guarded_formal;
        const bool ordinary_control = nl_control_profile_needs_world(profile);
        const bool ordinary_values =
            !profile.dedicated && !profile.selection &&
            (profile.product_value || !profile.scalar_operation);
        if (ordinary_control || ordinary_values)
            admission = copy_call_prepare(&copy_calls, entry, evidence,
                                          ordinary_control);
        if (admission == COPY_CALL_RESOURCE) {
            result = report_error("V0-C-RESOURCE",
                                  "integer range replay workspace unavailable",
                                  path, 1);
            goto cleanup;
        }
        if (admission == COPY_CALL_INVALID)
            goto invalid_evidence;
        /* The shared ordinary control and scoped Change profile owns the
         * decision. Quantity and other dedicated consumers are disjoint. */
        if (ordinary_control || needs_copy_emitter)
            goto copy_call;
    }
    if (!export_name) {
        char *quantity_c = NULL;
        size_t quantity_length = 0;
        NLCheckStatus status =
            nl_division_usize_c17(entry, &quantity_c, &quantity_length);
        const char *failure = "division emission resource failure";
        if (status == NL_CHECK_SEMANTIC_UNSUPPORTED) {
            failure = "remainder emission resource failure";
            status =
                nl_remainder_usize_c17(entry, &quantity_c, &quantity_length);
        }
        if (status == NL_CHECK_SEMANTIC_UNSUPPORTED) {
            failure = "quantity composition emission resource failure";
            status =
                nl_quantity_usize_c17(entry, &quantity_c, &quantity_length);
        }
        if (status == NL_CHECK_OK) {
            result = fwrite(quantity_c, 1, quantity_length, output) ==
                                 quantity_length &&
                             fflush(output) == 0
                         ? 0
                         : report_error("V0-C-OUTPUT",
                                        "failed to emit Checked-C", path, 1);
            free(quantity_c);
            goto cleanup;
        }
        if (status == NL_CHECK_OUT_OF_MEMORY ||
            status == NL_CHECK_RESOURCE_LIMIT) {
            result = report_error("V0-C-RESOURCE", failure, path, 1);
            goto cleanup;
        }
    }
    if (context->nominal_family && context->nominal_family->function) {
        if (!nominal_c17_main(entry, root, &program)) {
            result = report_unsupported(
                source, unit, context, "nominal main has no qualified C17 body",
                path);
            goto cleanup;
        }
        goto emit;
    }
    if (program.u8_export) {
        if (root_view == NULL || root_view->function != selected ||
            root_view->type != program.u8 || root_view->argument_count != 0 ||
            !v0_validate_call(entry, root, &program)) {
            result = report_error("C17-U8-EXPORT-UNSUPPORTED",
                                  "checked function is outside the finite "
                                  "Copy u8 export body profile",
                                  path, 4);
            goto cleanup;
        }
        goto emit;
    }
    /* Preserve the existing unit-only CLI entry. Ordinary helper return
     * support does not select a process-entry/result transport contract. */
    if (root_view == NULL || root_view->type != program.unit ||
        root_view->result_count != 0 ||
        !v0_validate_call(entry, root, &program)) {
        if (program.copy_body_status == NL_CHECK_OUT_OF_MEMORY ||
            program.copy_body_status == NL_CHECK_RESOURCE_LIMIT) {
            result =
                report_error("COPY-BODY-C-RESOURCE",
                             "stateful Copy proof validation failed", path, 1);
            goto cleanup;
        }
        char *node_c = NULL;
        size_t node_length = 0;
        const NLCheckStatus array_status =
            nl_checked_array4_c17(entry, &node_c, &node_length);
        if (array_status == NL_CHECK_OK) {
            result = fwrite(node_c, 1, node_length, output) == node_length &&
                             fflush(output) == 0
                         ? 0
                         : report_error("V0-C-OUTPUT",
                                        "failed to emit Checked-C", path, 1);
            free(node_c);
            goto cleanup;
        }
        if (array_status == NL_CHECK_OUT_OF_MEMORY ||
            array_status == NL_CHECK_RESOURCE_LIMIT ||
            array_status == NL_CHECK_INTERNAL_ERROR) {
            result =
                report_error("ARRAY4-C-RESOURCE",
                             "speculative Array C17 emission failed", path, 1);
            goto cleanup;
        }
        goto copy_call;
    }
emit:
    if (!v0_emit_c(output, &program) || fflush(output) != 0) {
        result =
            report_error("V0-C-OUTPUT", "failed to emit Checked-C", path, 1);
        goto cleanup;
    }
    result = 0;
    goto cleanup;

copy_call:
    if (guarded_formal && admission == COPY_CALL_UNSUPPORTED)
        admission = copy_call_prepare(&copy_calls, entry, evidence, true);
    if (admission == COPY_CALL_RESOURCE) {
        result =
            report_error("V0-C-RESOURCE",
                         "integer range replay workspace unavailable", path, 1);
        goto cleanup;
    }
    if (admission == COPY_CALL_READY) {
        copy_calls.assume_contracts = assume_contracts;
        copy_calls.source = source;
        /* Emission only reads the graph that the plan has validated. */
        nl_h_custody_hold(entry);
        const bool emitted =
            copy_call_emit(output, &copy_calls, copy_calls.entry_function);
        nl_h_custody_release(entry);
        result = emitted && fflush(output) == 0
                     ? 0
                     : report_error("V0-C-OUTPUT", "failed to emit Checked-C",
                                    path, 1);
    } else {
        result =
            report_unsupported(source, unit, context,
                               "accepted program uses a construct outside the "
                               "V0/V1 Checked-C spine",
                               path);
    }
    goto cleanup;

unsupported_contracts:
    result = report_unsupported(source, unit, context,
                                "contracts=assume needs qualified ordinary C17 "
                                "assertion lowering",
                                path);
    goto cleanup;

invalid_evidence:
    result = report_error("V0-C-EVIDENCE", "invalid checked entry evidence",
                          path, 1);
cleanup:
    export_calls_destroy(cycles, cycle_count);
    free(export_call);
    nl_checked_destroy(entry);
    if (reading->later && result > 1 &&
        reading->status != NL_CHECK_OUT_OF_MEMORY) {
        const int told = compile_told(
            path, source, unit, by_summaries, reading->told, library,
            check_only, assume_contracts, output, &reading->later);
        if (told >= 0)
            result = told;
    }
    nl_semantic_destroy(by_summaries);
    nl_syntax_tree_destroy(entry_tree);
    nl_parser_destroy(entry_parser);
    nl_source_destroy(entry_source);
    nl_semantic_destroy(context);
    nl_syntax_tree_destroy(unit);
    nl_parser_destroy(parser);
    return result;
}

/* The diagnostics of one reading. They stay in memory, because an output
 * failure can be the thing to report. */
typedef struct {
    FILE *stream;
    char *text;
    size_t length;
} DiagnosticStage;

static bool open_stage(DiagnosticStage *stage)
{
    return (stage->stream = open_memstream(&stage->text, &stage->length));
}

/* Writes the text to the stream, if there is one, and ends the stage. */
static bool close_stage(DiagnosticStage *stage, FILE *stream)
{
    if (!stage->stream)
        return true;
    bool ok = fclose(stage->stream) == 0;
    if (ok && stream)
        ok = fwrite(stage->text, 1, stage->length, stream) == stage->length;
    free(stage->text);
    return ok;
}

/* The specialized routes keep every program that they already compile. Where
 * they refuse one, the ordinary route decides the same source: what CHECK
 * accepts does not depend on a route that happens to recognize the shape. The
 * second reading is left out where it could only repeat the first. A definite
 * error of either reading is the answer. Otherwise a program that either CHECK
 * accepts was refused by code generation alone, which --check would confirm;
 * that refusal is reported before one by CHECK. Of two refusals by CHECK, the
 * ordinary one tells about a loop and about what an author vouches for, unless
 * it knows no such operation, and the first about a declaration. A host failure
 * is no refusal: it is reported as it is. */
static int compile_unit(const char *path, const NLSource *source,
                        bool check_only, const char *export_name, FILE *output,
                        const ExportLibrary *library, bool assume_contracts,
                        FILE *stream, NLRefusal *refusal, FILE *audit,
                        FILE *definition_trace)
{
    UnitReading readings[2] = {
        {.source = source, .definition_trace = definition_trace},
        {.source = source,
         .ordinary = true,
         .definition_trace = definition_trace}};
    DiagnosticStage stages[2] = {{0}};
    NLRefusal refusals[2] = {{0}};
    int results[2] = {1, 1};
    size_t selected = 0;
    if (!open_stage(&stages[0]) || !open_stage(&stages[1])) {
        (void)close_stage(&stages[0], NULL);
        return report_error("V0-C-OUTPUT", "cannot stage diagnostics", path, 1);
    }
    enum {
        CHECK_REFUSED = 3,
        GENERATION_REFUSED = 4,
        SUMMARY_DENIED = 5
    };
    kept_source = source;
    for (size_t i = 0; i < 2; ++i) {
        if (audit && !(readings[i].summaries = nl_summaries_create(true))) {
            results[i] =
                report_error("SUMMARY-AUDIT", "out of memory", path, 1);
            selected = i;
            break;
        }
        /* An entry can be refused where every definition passes by the
         * summaries. The check with the bodies then tells the place in them. */
        for (bool again = true; again;) {
            diagnostics = stages[i].stream;
            kept_refusal = &refusals[i];
            results[i] =
                compile_v0_reading(path, check_only, export_name, output,
                                   library, assume_contracts, &readings[i]);
            diagnostics = NULL;
            kept_refusal = NULL;
            again = results[i] == CHECK_REFUSED && readings[i].defined &&
                    readings[i].status != NL_CHECK_OUT_OF_MEMORY &&
                    !readings[i].with_bodies && !audit &&
                    close_stage(&stages[i], NULL) && open_stage(&stages[i]);
            if (again) {
                refusals[i] = (NLRefusal){0};
                nl_summaries_destroy(readings[i].told);
                free(readings[i].promises.items);
                readings[i] =
                    (UnitReading){.source = source,
                                  .ordinary = i == 1,
                                  .with_bodies = true,
                                  .definition_trace = definition_trace};
            }
        }
        const NLCheckStatus status = readings[i].status;
        const bool decided = results[i] <= 1 ||
                             status == NL_CHECK_SEMANTIC_ERROR ||
                             status == NL_CHECK_OUT_OF_MEMORY;
        if (decided || readings[0].undeclared || readings[0].recursive ||
            (results[0] == CHECK_REFUSED &&
             (results[i] == GENERATION_REFUSED || !readings[0].retained ||
              (readings[0].vouched &&
               (status != NL_CHECK_SEMANTIC_UNSUPPORTED ||
                readings[0].status == status)))))
            selected = i;
        if (decided || (!readings[0].retained && !readings[0].recursive &&
                        (results[0] == CHECK_REFUSED ? !readings[0].specialized
                                                     : export_name != NULL)))
            break;
    }
    for (size_t i = 0; i < 2; ++i)
        if (!close_stage(&stages[i],
                         i == selected && results[i] ? stream : NULL))
            results[selected] = 1;
    *refusal = refusals[selected];
    /* A changed copy has no stream, and tells nothing of its own. */
    if (!results[selected] && stream)
        (void)nl_unentered_arms_render(stream, source,
                                       &readings[selected].unentered);
    if (readings[selected].summaries) {
        size_t wrong;
        if (!nl_summaries_render(readings[selected].summaries,
                                 !results[selected], audit, &wrong))
            results[selected] = report_error("SUMMARY-AUDIT",
                                             "cannot tell the result", path, 1);
        else if (wrong)
            results[selected] = SUMMARY_DENIED;
    }
    for (size_t i = 0; i < 2; ++i) {
        nl_summaries_destroy(readings[i].summaries);
        nl_summaries_destroy(readings[i].told);
        free(readings[i].promises.items);
    }
    return results[selected];
}

typedef struct {
    const char *path;
    bool assume_contracts;
} CopyCheck;

/* A copy only gives findings. Its result does not reach the caller of the
 * compiler. */
static NLRecheck check_copy(void *context, const NLSource *copy, NLRefusal *out)
{
    const CopyCheck *const check = context;
    const int result =
        compile_unit(check->path, copy, true, NULL, NULL, NULL,
                     check->assume_contracts, NULL, out, NULL, NULL);
    return result == 0 ? NL_RECHECK_ACCEPTED
           : result == 3 && out->diagnostic.diagnostic.code ? NL_RECHECK_REFUSED
                                                            : NL_RECHECK_FAILED;
}

/* The verdict is known. The search runs in a process of its own: it cannot
 * change the verdict, and a check that takes too long can be stopped. */
static void show_more(const NLSource *source, const NLRefusal *refusal,
                      CopyCheck *check)
{
    enum {
        SECONDS = 9
    };
    int status = 0;
    fflush(NULL);
    const pid_t child = fork();
    if (child == 0) {
        /* The caller may have started the compiler with the signal ignored or
         * blocked. */
        sigset_t alarms;
        (void)sigemptyset(&alarms);
        (void)sigaddset(&alarms, SIGALRM);
        (void)signal(SIGALRM, SIG_DFL);
        (void)sigprocmask(SIG_UNBLOCK, &alarms, NULL);
        alarm(SECONDS);
        nl_diagnose_more(stderr, source, refusal, findings, check_copy, check);
        fflush(stderr);
        _exit(0);
    }
    if (child > 0)
        while (waitpid(child, &status, 0) < 0 && errno == EINTR)
            ;
    if (child < 0 || status != 0)
        fprintf(stderr, "note: the search for more refusals stopped here%s\n",
                child > 0 && WIFSIGNALED(status) && WTERMSIG(status) == SIGALRM
                    ? ", because it took too long"
                    : ", because of a failure in the compiler");
}

static void show_check_notes(const char *path, const NLSource *source,
                             const NLRefusal *refusal, bool assume_contracts)
{
    nl_diagnose_arithmetic_hint(stderr, source, refusal);
    if (findings == 1) {
        nl_diagnose_first(stderr, source, refusal);
    } else if (refusal->diagnostic.diagnostic.code) {
        CopyCheck check = {path, assume_contracts};
        show_more(source, refusal, &check);
    }
}

static int compile_v0_to_with_contracts(const char *path, bool check_only,
                                        const char *export_name, FILE *output,
                                        const ExportLibrary *library,
                                        bool assume_contracts,
                                        FILE *definition_trace)
{
    NLSource *source = NULL;
    NLRefusal refusal = {0};
    if (nl_source_load(path, &source) != NL_SOURCE_OK)
        return report_error("V0-SOURCE-IO", "cannot read source", path, 1);
    const int result = compile_unit(path, source, check_only, export_name,
                                    output, library, assume_contracts, stderr,
                                    &refusal, NULL, definition_trace);
    if (result == 3)
        show_check_notes(path, source, &refusal, assume_contracts);
    nl_source_destroy(source);
    return result;
}

static int audit_summaries(const char *path)
{
    NLSource *source = NULL;
    NLRefusal refusal = {0};
    if (nl_source_load(path, &source) != NL_SOURCE_OK)
        return report_error("V0-SOURCE-IO", "cannot read source", path, 1);
    const int result = compile_unit(path, source, true, NULL, stdout, NULL,
                                    false, stderr, &refusal, stdout, NULL);
    nl_source_destroy(source);
    return fflush(stdout) == 0 ? result : 1;
}

static int compile_v0_to(const char *path, bool check_only,
                         const char *export_name, FILE *output)
{
    return compile_v0_to_with_contracts(path, check_only, export_name, output,
                                        NULL, false, NULL);
}

static int compile_v0_with_contracts(const char *path, bool check_only,
                                     const char *export_name,
                                     bool assume_contracts)
{
    if (check_only)
        return compile_v0_to(path, true, export_name, stdout);

    /* Checked output can fail after a renderer has generated a prefix. The
     * named-output path already stages it in a sibling file. Stage stdout
     * too and publish only after admission, emission and flush succeed. */
    FILE *stage = tmpfile();
    if (!stage)
        return report_error("V0-C-OUTPUT", "cannot stage Checked-C", path, 1);
    int result = compile_v0_to_with_contracts(path, false, export_name, stage,
                                              NULL, assume_contracts, NULL);
    if (result == 0) {
        char buffer[8192];
        size_t count;
        bool published = fseek(stage, 0, SEEK_SET) == 0;
        while (published && (count = fread(buffer, 1, sizeof(buffer), stage)))
            published = fwrite(buffer, 1, count, stdout) == count;
        if (!published || ferror(stage) || fflush(stdout) != 0)
            result = report_error("V0-C-OUTPUT", "failed to publish Checked-C",
                                  path, 1);
    }
    if (fclose(stage) != 0 && result == 0)
        result = report_error("V0-C-OUTPUT", "cannot close Checked-C staging",
                              path, 1);
    return result;
}

static int compile_v0(const char *path, bool check_only,
                      const char *export_name)
{
    return compile_v0_with_contracts(path, check_only, export_name, false);
}

static int fix_source(const char *path)
{
    NLSource *source = NULL;
    if (nl_source_load(path, &source) != NL_SOURCE_OK)
        return report_error("V0-SOURCE-IO", "cannot read source", path, 1);
    CopyCheck check = {.path = path};
    const NLRecheck result =
        nl_fix_source(stdout, stderr, source, check_copy, &check);
    int status;
    if (result == NL_RECHECK_REFUSED) {
        NLRefusal refusal = {0};
        status = compile_unit(path, source, true, NULL, NULL, NULL, false,
                              stderr, &refusal, NULL, NULL);
        if (status == 3)
            show_check_notes(path, source, &refusal, false);
    } else if (result == NL_RECHECK_ACCEPTED) {
        status = 0;
    } else {
        status =
            report_error("V0-SOURCE-FIX",
                         "cannot verify or write corrected source", path, 1);
    }
    nl_source_destroy(source);
    return status;
}

/* Local POSIX files only. The compiler never changes cwd. Parent resolution
 * is fixed before staging; hostile concurrent path mutation is not supported.
 * Final symlinks/special files and every source inode alias are refused. */
static bool output_target_safe(const char *target, const char *source)
{
    struct stat input, destination;
    if (stat(source, &input) != 0 || !S_ISREG(input.st_mode))
        return false;
    if (lstat(target, &destination) != 0)
        return errno == ENOENT;
    return S_ISREG(destination.st_mode) &&
           (input.st_dev != destination.st_dev ||
            input.st_ino != destination.st_ino);
}

/* A named output appears only after everything was written to its sibling. */
typedef struct {
    char *target, *temporary;
    FILE *stream;
    bool created;
} StagedOutput;

static bool staged_open(StagedOutput *staged, const char *output,
                        const char *source)
{
    char *directory = NULL, *parent = NULL;
    int fd = -1;
    bool ok = false;
    const char *slash = strrchr(output, '/');
    const char *leaf = slash ? slash + 1 : output;
    if (*leaf == '\0' || strcmp(leaf, ".") == 0 || strcmp(leaf, "..") == 0)
        goto done;
    directory = strdup(output);
    if (directory == NULL)
        goto done;
    if (slash == NULL) {
        directory[0] = '.';
        directory[1] = '\0';
    } else {
        directory[slash - output + (slash == output)] = '\0';
    }
    parent = realpath(directory, NULL);
    if (parent == NULL)
        goto done;
    size_t length = strlen(parent), name_length = strlen(leaf);
    if (name_length > SIZE_MAX - sizeof("/.tmp.XXXXXX") ||
        length > SIZE_MAX - name_length - sizeof("/.tmp.XXXXXX"))
        goto done;
    staged->target = malloc(length + name_length + 2);
    staged->temporary = malloc(length + name_length + sizeof("/.tmp.XXXXXX"));
    if (staged->target == NULL || staged->temporary == NULL)
        goto done;
    memcpy(staged->target, parent, length);
    if (staged->target[length - 1] != '/')
        staged->target[length++] = '/';
    memcpy(staged->target + length, leaf, name_length + 1);
    if (!output_target_safe(staged->target, source))
        goto done;
    strcpy(staged->temporary, staged->target);
    strcat(staged->temporary, ".tmp.XXXXXX");
    /* exclusive, unpredictable, mode0600 sibling */
    fd = mkstemp(staged->temporary);
    if (fd < 0)
        goto done;
    staged->created = true;
    staged->stream = fdopen(fd, "wb");
    if (staged->stream == NULL)
        goto done;
    fd = -1; /* stream owns the descriptor */
    ok = true;
done:
    if (fd >= 0)
        (void)close(fd);
    free(parent);
    free(directory);
    return ok;
}

static bool staged_close(StagedOutput *staged)
{
    FILE *const stream = staged->stream;
    staged->stream = NULL;
    return fclose(stream) == 0;
}

static bool staged_publish(StagedOutput *staged, const char *source)
{
    if (!output_target_safe(staged->target, source) ||
        rename(staged->temporary, staged->target) != 0)
        return false;
    staged->created = false;
    return true;
}

static int staged_destroy(StagedOutput *staged, int result)
{
    if (staged->stream != NULL)
        (void)fclose(staged->stream);
    if (staged->created && unlink(staged->temporary) != 0)
        result = report_error("V0-C-FILE-CLEANUP",
                              "cannot remove temporary C17 output",
                              staged->temporary, 1);
    free(staged->temporary);
    free(staged->target);
    return result;
}

static int emit_c17_to_with_contracts(const char *output, const char *source,
                                      bool assume_contracts)
{
    StagedOutput staged = {0};
    int result = 1;
    bool ok = staged_open(&staged, output, source);
    if (ok) {
        result = compile_v0_to_with_contracts(
            source, false, NULL, staged.stream, NULL, assume_contracts, NULL);
        ok = staged_close(&staged) || result != 0;
        if (ok && result == 0)
            ok = staged_publish(&staged, source);
    }
    if (!ok)
        result = report_error(
            "V0-C-FILE", "cannot safely write named C17 output", output, 1);
    return staged_destroy(&staged, result);
}

/* The leaf name of the output also stands in an include line and in a macro. */
static bool library_name_safe(const char *name)
{
    static const char allowed[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                  "abcdefghijklmnopqrstuvwxyz0123456789_-.";
    return *name && *name != '.' && name[strspn(name, allowed)] == '\0';
}

/* Writes OUTPUT.c and OUTPUT.h, and OUTPUT_extern.c for calls of C. */
static int emit_c_library(const char *output, const char *source,
                          const char *const *headers, size_t header_count,
                          bool assume_contracts)
{
    static const char *const suffixes[] = {".c", ".h", "_extern.c"};
    StagedOutput staged[3] = {{0}};
    const size_t files = header_count ? 3 : 2;
    const char *const slash = strrchr(output, '/');
    const size_t length = strlen(output);
    char *const path = malloc(length + sizeof("_extern.c"));
    int result = 1;
    bool ok = path != NULL && library_name_safe(slash ? slash + 1 : output);
    for (size_t i = 0; ok && i < files; ++i) {
        memcpy(path, output, length);
        strcpy(path + length, suffixes[i]);
        ok = staged_open(&staged[i], path, source);
    }
    if (ok) {
        const ExportLibrary library = {.source = staged[0].stream,
                                       .header = staged[1].stream,
                                       .foreign = staged[2].stream,
                                       .name = slash ? slash + 1 : output,
                                       .headers = headers,
                                       .header_count = header_count};
        result = compile_v0_to_with_contracts(source, false, NULL, NULL,
                                              &library, assume_contracts, NULL);
        bool closed = true;
        for (size_t i = 0; i < files; ++i)
            closed = staged_close(&staged[i]) && closed;
        ok = closed || result != 0;
        for (size_t i = 0; ok && result == 0 && i < files; ++i)
            ok = staged_publish(&staged[i], source);
    }
    if (!ok)
        result = report_error("V0-C-FILE", "cannot safely write the C library",
                              output, 1);
    free(path);
    for (size_t i = 0; i < files; ++i)
        result = staged_destroy(&staged[i], result);
    return result;
}

static int emit_c17_to(const char *output, const char *source)
{
    return emit_c17_to_with_contracts(output, source, false);
}

int main(int argc, char **argv)
{
    bool explicit_contracts = false, assume_contracts = false;
    /* Embedded callers may supply exactly argc slots. Keep that vector intact.
     */
    const char *arguments[4] = {NULL};
    enum {
        MAX_C_HEADERS = 32
    };
    const char *headers[MAX_C_HEADERS];
    size_t header_count = 0;
    int positional = 1;
    for (int i = 1; i < argc; ++i) {
        static const char option[] = "--contracts=";
        if (strcmp(argv[i], "--c-header") == 0) {
            if (++i == argc || header_count == MAX_C_HEADERS || !*argv[i] ||
                strpbrk(argv[i], "\"\\\n\r"))
                return report_error("P0-CLI-C-HEADER",
                                    "expected the name of a C header",
                                    i < argc ? argv[i] : "--c-header", 2);
            headers[header_count++] = argv[i];
            continue;
        }
        if (strcmp(argv[i], "--errors=some") == 0 ||
            strcmp(argv[i], "--errors=one") == 0) {
            findings = argv[i][9] == 's' ? 5 : 1;
            continue;
        }
        if (strncmp(argv[i], option, sizeof(option) - 1) != 0) {
            if (positional < 4)
                arguments[positional] = argv[i];
            ++positional;
            continue;
        }
        const char *mode = argv[i] + sizeof(option) - 1;
        const bool assume = strcmp(mode, "assume") == 0;
        if (!assume && strcmp(mode, "check") != 0)
            return report_error("P0-CLI-CONTRACTS",
                                "expected contracts=check or contracts=assume",
                                argv[i], 2);
        if (explicit_contracts && assume != assume_contracts)
            return report_error("P0-CLI-CONTRACTS",
                                "conflicting contracts modes", argv[i], 2);
        explicit_contracts = true;
        assume_contracts = assume;
    }
    argc = positional;
    if (header_count &&
        (argc != 4 || strcmp(arguments[1], "--emit-c-library") != 0))
        return report_error("P0-CLI-C-HEADER",
                            "--c-header needs --emit-c-library", headers[0], 2);
    if (explicit_contracts && argc == 1)
        return report_error("P0-CLI-ARGUMENT", "contracts mode needs a source",
                            "use --help", 2);
    if (argc == 1 || (argc == 2 && strcmp(arguments[1], "--help") == 0)) {
        return fputs(help, stdout) >= 0 && fflush(stdout) == 0 ? 0 : 1;
    }
    if (argc == 3 && strcmp(arguments[1], "--check") == 0 &&
        arguments[2][0] != '-') {
        return compile_v0(arguments[2], true, NULL);
    }
    if (argc == 3 && strcmp(arguments[1], "--fix") == 0 &&
        arguments[2][0] != '-')
        return fix_source(arguments[2]);
    if (argc == 3 && strcmp(arguments[1], "--trace-definition-proofs") == 0 &&
        arguments[2][0] != '-') {
        const int result = compile_v0_to_with_contracts(
            arguments[2], true, NULL, stdout, NULL, false, stdout);
        return fflush(stdout) == 0 && !ferror(stdout) ? result : 1;
    }
    if (argc == 3 && strcmp(arguments[1], "--audit-summaries") == 0 &&
        arguments[2][0] != '-')
        return audit_summaries(arguments[2]);
    if (argc == 4 && strcmp(arguments[1], "--emit-c17-to") == 0 &&
        arguments[2][0] != '-' && arguments[3][0] != '-') {
        return assume_contracts ? emit_c17_to_with_contracts(arguments[2],
                                                             arguments[3], true)
                                : emit_c17_to(arguments[2], arguments[3]);
    }
    if (argc == 4 && strcmp(arguments[1], "--emit-c-library") == 0 &&
        arguments[2][0] != '-' && arguments[2][0] != '\0' &&
        arguments[3][0] != '-')
        return emit_c_library(arguments[2], arguments[3], headers, header_count,
                              assume_contracts);
    if (argc == 4 &&
        strcmp(arguments[1], "--experimental-c17-u8-export") == 0 &&
        arguments[3][0] != '-') {
        if (assume_contracts)
            return report_error("P0-CLI-CONTRACTS",
                                "assume mode requires an ordinary entry",
                                arguments[1], 2);
        return compile_v0(arguments[3], false, arguments[2]);
    }
    if (argc != 2) {
        return report_error("P0-CLI-ARGUMENT", "expected exactly one argument",
                            "use --help for usage", 2);
    }
    if (strcmp(arguments[1], "--version") == 0) {
        return fputs("newlangc " NEWLANG_VERSION "\n", stdout) >= 0 &&
                       fflush(stdout) == 0
                   ? 0
                   : 1;
    }
    if (arguments[1][0] == '-') {
        return report_error("P0-CLI-OPTION", "unknown option", arguments[1], 2);
    }
    return assume_contracts
               ? compile_v0_with_contracts(arguments[1], false, NULL, true)
               : compile_v0(arguments[1], false, NULL);
}
