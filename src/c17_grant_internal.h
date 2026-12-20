#ifndef NL_C17_GRANT_INTERNAL_H
#define NL_C17_GRANT_INTERNAL_H
#include "allocated_node_internal.h"
#include "control.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "integer_guard_internal.h"
#include "numeric_conversion_internal.h"
#include "scalar_comparison_internal.h"
#include "scalar_view_internal.h"
#include <ctype.h>
#include <stdarg.h>

/* Private CLI consumer of the just-checked allocation tree. Bindings carry
 * region indices through raw/slot/ptr/ref copies. Only a checked access
 * evaluates the C pointer, so copying an expired ptr cannot read freed storage.
 */
typedef struct {
    const NLCheckedFragment *entry;
    NLHCopyGrantView helper;
    size_t used, selections;
    bool uses_product, uses_sum, uses_assertion;
    bool full;
    char text[131072];
} GrantEmitter;

static bool grant_put(GrantEmitter *e, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    size_t cap = sizeof(e->text) - e->used;
    int n = vsnprintf(e->text + e->used, cap, fmt, args);
    va_end(args);
    if (n < 0 || (size_t)n >= cap) {
        e->full = true;
        return false;
    }
    e->used += (size_t)n;
    return true;
}

/* The ordinary caller and the grant body use the same sum carrier. */
static bool c17_sum_member_name(const NLTypeEntry *sum, size_t index,
                                char *name, size_t capacity)
{
    int size;
    if (sum->name) {
        size = snprintf(name, capacity, "variant_%zu", index + 1);
    } else {
        const char *label = sum->variant_names[index];
        if (!label || !*label)
            return false;
        size = snprintf(name, capacity, "%c%s", tolower((unsigned char)*label),
                        label + 1);
    }
    return size >= 0 && (size_t)size < capacity;
}

static bool grant_type(GrantEmitter *e, const NLSemanticContext *c, NLTypeId t)
{
    NLSemanticTypeView v;
    if (!nl_semantic_type_view(c, t, &v))
        return false;
    const NLIntegerType *integer = nl_integer_kind(v.kind);
    if (integer)
        return grant_put(e, "%s", integer->c_type);
    if (v.kind == NL_TYPE_BOOL)
        return grant_put(e, "_Bool");
    if (v.kind == NL_TYPE_BYTE || t == nl_semantic_unit_type(c))
        return grant_put(e, "uint8_t");
    if (nl_ordinary_copy_product_type(c, t)) {
        if (!e->helper.body)
            return grant_put(e, "struct g%zu", t);
        e->uses_product = true;
        return grant_put(e, "nl_type_%zu", t);
    }
    if (e->helper.body && nl_ordinary_copy_sum_type(c, t)) {
        e->uses_sum = true;
        return grant_put(e, "nl_type_%zu", t);
    }
    if (v.kind == NL_TYPE_PTR || v.kind == NL_TYPE_REF ||
        v.kind == NL_TYPE_SLOT || v.kind == NL_TYPE_ALLOCATION ||
        v.kind == NL_TYPE_STORAGE || v.kind == NL_TYPE_USIZE ||
        t == nl_semantic_domain_type(c) || c->types[t - 1].one_backing_target)
        return grant_put(e, "size_t");
    return false;
}

static bool grant_layout(GrantEmitter *e, const NLSemanticContext *c,
                         NLTypeId t)
{
    const NLTypeEntry *type = &c->types[t - 1];
    NLNominalLayout layout;
    if (!nl_nominal_layout(c, type->field_types, type->view.field_count,
                           &layout) ||
        layout.size != type->view.size ||
        layout.alignment != type->view.alignment ||
        !grant_put(e, "struct g%zu {\n", t))
        return false;
    for (size_t i = 0; i < type->view.field_count; i++)
        if (!grant_type(e, c, type->field_types[i]) ||
            !grant_put(e, " f%zu;\n", i))
            return false;
    if (!grant_put(e,
                   "};\n_Static_assert(sizeof(struct g%zu)==%zu && "
                   "_Alignof(struct g%zu)==%zu, \"layout\");\n",
                   t, layout.size, t, layout.alignment))
        return false;
    for (size_t i = 0; i < type->view.field_count; i++)
        if (!grant_put(e,
                       "_Static_assert(offsetof(struct g%zu, f%zu)==%zu, "
                       "\"offset\");\n",
                       t, i, layout.field_offsets[i]))
            return false;
    return true;
}

static bool grant_access(GrantEmitter *e, const NLSemanticContext *c,
                         const NLCheckedNodeView *operand, NLCheckedNodeId id,
                         NLTypeId type, NLSemanticTypeKind operand_kind,
                         NLAccessSyntax access)
{
    NLSemanticTypeView address;
    return operand && nl_semantic_type_view(c, operand->type, &address) &&
           address.kind == operand_kind && address.target == type &&
           !address.is_exclusive &&
           (access == NL_ACCESS_READ || address.access == NL_ACCESS_WRITE) &&
           nl_allocated_copy_type(c, type) && grant_put(e, "*(") &&
           grant_type(e, c, type) && grant_put(e, " *)heap[t%zu]", id);
}

static bool grant_literal(GrantEmitter *e, const NLSemanticContext *c,
                          const NLCheckedNodeView *n)
{
    if (!n->has_scalar_result || !n->scalar_result.known ||
        !grant_put(e, "(") || !grant_type(e, c, n->type) || !grant_put(e, ")"))
        return false;
    const NLIntegerType *integer =
        nl_integer_kind(c->types[n->type - 1].view.kind);
    const uint64_t bits = n->scalar_result.value;
    if (integer && (bits & nl_integer_sign(integer)))
        return grant_put(e, "(-INTMAX_C(%ju) - INTMAX_C(1))",
                         (uintmax_t)(nl_integer_mask(integer) - bits));
    return grant_put(e, "UINTMAX_C(%ju)", (uintmax_t)bits);
}

static bool grant_node(GrantEmitter *, const NLCheckedFragment *,
                       NLCheckedNodeId);
static bool grant_value(GrantEmitter *, const NLCheckedFragment *,
                        NLCheckedNodeId);

static bool grant_selection(GrantEmitter *e, const NLCheckedFragment *f,
                            NLCheckedNodeId id)
{
    NLCheckedIfParts parts;
    if (!e->helper.body || !nl_checked_if_parts(f, id, &parts))
        return false;
    const NLCheckedNodeView *choice = parts.choice;
    const NLSemanticContext *c = f->context;
    if (choice->normal_arms != 2 || choice->tail || choice->result_count != 1 ||
        !(nl_ordinary_copy_member_type(c, choice->type) ||
          nl_ordinary_copy_sum_type(c, choice->type)))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedIfArmParts *arm = &parts.arms[i];
        const NLCheckedResult result = arm->root->results[0];
        if (arm->root->type != choice->type || arm->root->result_count != 1 ||
            arm->block->result_count != 1 ||
            arm->block->results[0].type != result.type ||
            arm->block->results[0].value != result.value ||
            nl_control_exits_count(arm->fragment->exits) ||
            nl_control_exits_count(arm->fragment->loop_returns) ||
            !nl_h_custody_normal_if_edge(f, id, i, arm->fragment,
                                         arm->fragment->context, result))
            return false;
    }
    /* ARM node IDs are local to their fragments. The join storage must be
     * distinct from temporaries in either arm and in any nested selection. */
    const size_t selection = ++e->selections;
    if (!grant_node(e, f, choice->initializer) ||
        !grant_type(e, c, choice->type) ||
        !grant_put(e, " selection%zu;\nif (t%zu) {\n", selection,
                   choice->initializer))
        return false;
    for (size_t i = 0; i < 2; ++i) {
        const NLCheckedIfArmParts *arm = &parts.arms[i];
        const NLCheckedNodeId block = arm->root->initializer;
        if (!grant_node(e, arm->fragment, block) ||
            !grant_put(e, "selection%zu=", selection) ||
            !grant_value(e, arm->fragment, block) ||
            !grant_put(e, i == 0 ? ";\n} else {\n" : ";\n}\n"))
            return false;
    }
    return grant_type(e, c, choice->type) &&
           grant_put(e, " t%zu=selection%zu; (void)t%zu;\n", id, selection, id);
}

static bool grant_integer_value(GrantEmitter *e, const NLCheckedFragment *f,
                                NLCheckedNodeId id,
                                const NLCheckedNodeView *node)
{
    const NLCheckedNodeId left = node->first_argument;
    const NLCheckedNodeView *a = nl_checked_node_view(f, left);
    const NLCheckedNodeId right = a ? a->next_argument : 0;
    const NLIntegerOp op = nl_integer_read_op(f->source, node->name);
    if (nl_integer_comparison(op))
        return grant_put(e, "t%zu %s t%zu", left, nl_integer_operators[op],
                         right);

    NLSemanticTypeView view;
    NLCheckedUsizeOperands operands;
    if (!e->helper.body || node->kind != NL_CHECKED_INTEGER_BINARY ||
        !nl_integer_bounded_arithmetic(op) ||
        !nl_semantic_type_view(f->context, node->type, &view) ||
        !nl_checked_usize_operands(f, id, node, node->type, &operands))
        return false;
    const NLIntegerType *integer = nl_integer_kind(view.kind);
    if (!nl_integer_representation(integer) ||
        integer->family == NL_INTEGER_SIGNED)
        return false;
    /* The sealed CHECK world proves the mathematical range on reached edges.
     * Widen to unsigned C before the operation, including for promoted u8
     * and u16. The operands are the already evaluated runtime values. */
    return grant_put(e, "(%s)((uintmax_t)t%zu %s (uintmax_t)t%zu)",
                     integer->c_type, left, nl_integer_operators[op], right);
}

static bool grant_match(GrantEmitter *e, const NLCheckedFragment *f,
                        NLCheckedNodeId id, const NLCheckedNodeView *n)
{
    const NLCheckedNodeView *trial = nl_checked_node_view(f, n->initializer);
    const NLSemanticContext *c = f->context;
    const bool result = e->helper.body != NULL;
    if (!trial || trial->kind != NL_CHECKED_TRY_ALLOCATE_ONE ||
        !nl_allocated_copy_type(c, trial->allocation_target))
        return false;
    if (result) {
        if (e->helper.body != f || e->helper.site != id ||
            n->normal_arms != 2 || !n->normal_frame_unchanged ||
            n->captured_frame_closed || n->terminates || n->result_count != 1 ||
            n->results[0].type != n->type ||
            (n->type != nl_semantic_core_type(c, NL_TYPE_U8) &&
             !nl_ordinary_copy_sum_type(c, n->type)) ||
            !grant_type(e, c, n->type) ||
            !grant_put(e, " grant_result_%zu;\n", id))
            return false;
    } else if (n->type != nl_semantic_unit_type(c))
        return false;
    const NLTypeId t = trial->allocation_target;
    const NLSemanticTypeView type = f->context->types[t - 1].view;
    if (type.size != trial->allocation_size ||
        type.alignment != trial->allocation_alignment)
        return false;
    /* Products already have complete size, alignment and offset assertions.
     * Scalar roots use their actual C object type and malloc alignment. */
    if ((result || !type.field_count) &&
        (!grant_put(e, "_Static_assert(sizeof(") ||
         !grant_type(e, f->context, t) ||
         !grant_put(e, ")==%zu && _Alignof(", type.size) ||
         !grant_type(e, f->context, t) ||
         !grant_put(e,
                    ")==%zu && _Alignof(max_align_t)>=%zu, "
                    "\"scalar grant layout\");\n",
                    type.alignment, type.alignment)))
        return false;
    if (!grant_put(e, "void *trial%zu=malloc(sizeof(", id) ||
        !grant_type(e, f->context, t) || !grant_put(e, "));\n"))
        return false;
    for (size_t k = 0; k < 2; k++) {
        const NLCheckedFragment *arm = nl_checked_match_arm(f, id, k);
        if (result ? arm != e->helper.arms[k]
                   : !nl_h_origin_edge(e->entry, f, id, k, arm))
            return false;
        const NLCheckedNodeView *a =
            nl_checked_node_view(arm, nl_checked_root(arm));
        const NLCheckedNodeView *g =
            a ? nl_checked_node_view(arm, a->initializer) : NULL;
        if (!g || g->allocation_target != t ||
            g->allocation_size != type.size ||
            g->allocation_alignment != type.alignment ||
            g->allocation_success != (k == 1) ||
            !grant_put(e, k ? "else {\n" : "if(!trial%zu){\n", id))
            return false;
        if (k &&
            (!g->backing || g->backing > 2 || !a->symbol ||
             !grant_put(e, "heap[%zu]=trial%zu; size_t b%zu=%zu; (void)b%zu;\n",
                        g->backing, id, a->symbol, g->backing, a->symbol)))
            return false;
        /* The arm result is the actual checked block result. Its typed
         * value belongs to this arm, and C carries only that value out. */
        const NLCheckedNodeView *tail = nl_checked_node_view(arm, a->tail);
        if (result && (!tail || a->terminates || !a->normal_frame_unchanged ||
                       a->type != n->type || a->result_count != 1 ||
                       tail->type != a->type || tail->result_count != 1 ||
                       tail->results[0].type != a->results[0].type ||
                       tail->results[0].value != a->results[0].value))
            return false;
        if (!grant_node(e, arm, a->tail) ||
            (result &&
             (!grant_put(e, "grant_result_%zu=", id) ||
              !grant_value(e, arm, a->tail) || !grant_put(e, ";\n"))) ||
            !grant_put(e, "}\n"))
            return false;
    }
    if (!result)
        return true;
    /* Arm node numbers are local to the arm. Publish the ordinary operand
     * name after both arm scopes have ended. */
    return grant_type(e, c, n->type) &&
           grant_put(e, " t%zu=grant_result_%zu; (void)t%zu;\n", id, id, id);
}

/* Expression lowering has already run the effects. Materialize the unique
 * unit value when a consumer needs a value from a normal zero-result node. */
static bool grant_value(GrantEmitter *e, const NLCheckedFragment *f,
                        NLCheckedNodeId id)
{
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    if (!n || n->terminates)
        return false;
    if (!n->result_count && n->type == nl_semantic_unit_type(f->context))
        return grant_put(e, "0");
    return n->result_count == 1 && grant_put(e, "t%zu", id);
}

static bool grant_node(GrantEmitter *e, const NLCheckedFragment *f,
                       NLCheckedNodeId id)
{
    const NLCheckedNodeView *n = nl_checked_node_view(f, id);
    if (!n)
        return false;
    const NLSemanticContext *c = f->context;
    size_t init = n->initializer, arg = n->first_argument;
    const NLCheckedNodeView *a = nl_checked_node_view(f, arg);
    size_t second = a ? a->next_argument : 0;
    const NLCheckedNodeView *b = nl_checked_node_view(f, second);
    /* Stability witnesses have no runtime representation. Never elide a
     * computation in the witness position. */
    if (n->kind == NL_CHECKED_INITIALIZE || n->kind == NL_CHECKED_DESTROY ||
        n->kind == NL_CHECKED_REF_FROM_PTR) {
        const NLCheckedNodeView *witness =
            n->kind == NL_CHECKED_INITIALIZE && b
                ? nl_checked_node_view(f, b->next_argument)
                : b;
        if (!witness || witness->kind != NL_CHECKED_IDENTIFIER)
            return false;
    }
    switch (n->kind) {
    case NL_CHECKED_IF:
        return grant_selection(e, f, id);
    case NL_CHECKED_MATCH:
        return grant_match(e, f, id, n);
    case NL_CHECKED_STATEMENT:
        return grant_node(e, f, init);
    case NL_CHECKED_BLOCK: {
        size_t child = n->first_item;
        for (size_t i = 0; i < n->item_count; i++) {
            if (!grant_node(e, f, child))
                return false;
            child = nl_checked_node_view(f, child)->next_item;
        }
        init = n->tail;
        if (!init)
            return !n->result_count;
        break;
    }
    case NL_CHECKED_BINDING:
        return n->symbol && grant_node(e, f, init) &&
               grant_type(e, c, nl_checked_node_view(f, init)->type) &&
               grant_put(e, " b%zu=", n->symbol) && grant_value(e, f, init) &&
               grant_put(e, "; (void)b%zu;\n", n->symbol);
    case NL_CHECKED_AGGREGATE_BINDING: {
        const NLCheckedNodeView *source = nl_checked_node_view(f, init);
        if (!source || !source->type || source->type > c->type_count ||
            !c->types[source->type - 1].one_backing_target ||
            !grant_node(e, f, init))
            return false;
        for (; a; a = nl_checked_node_view(f, a->next_argument))
            if (!grant_put(e, "size_t b%zu=t%zu; (void)b%zu;\n", a->symbol,
                           init, a->symbol))
                return false;
        return true;
    }
    case NL_CHECKED_ASSERT:
        e->uses_assertion = true;
        return grant_node(e, f, init) &&
               grant_put(e,
                         "if(!t%zu){fputs(\"NewLang: assertion "
                         "failed\\n\",stderr);abort();}\n",
                         init);
    case NL_CHECKED_DOMAIN_FINALIZE:
        return a && a->kind == NL_CHECKED_IDENTIFIER;
    case NL_CHECKED_DEALLOCATE:
        return a && b && grant_node(e, f, arg) && grant_node(e, f, second) &&
               grant_put(e, "free(heap[t%zu]);\n", arg);
    case NL_CHECKED_LOAN_HEADER:
        break;
    case NL_CHECKED_AGGREGATE:
        for (const NLCheckedNodeView *m = a; m;
             m = nl_checked_node_view(f, m->next_argument))
            if (m->kind != NL_CHECKED_AGGREGATE_FIELD ||
                !grant_node(e, f, m->initializer))
                return false;
        break;
    case NL_CHECKED_INITIALIZE:
    case NL_CHECKED_REPLACE:
    case NL_CHECKED_STORE:
    case NL_CHECKED_INTEGER_BINARY:
    case NL_CHECKED_USIZE_EQUALITY:
        if (!grant_node(e, f, arg) || !grant_node(e, f, second))
            return false;
        break;
    case NL_CHECKED_NUMERIC_CONVERSION: {
        NLSemanticTypeView from, to;
        if (!a || arg >= id || n->argument_count != 1 || second ||
            !nl_semantic_type_view(c, a->type, &from) ||
            !nl_semantic_type_view(c, n->type, &to) ||
            (!nl_byte_u8_conversion_pair(from.kind, to.kind) &&
             nl_integer_conversion_validate(f, id, f) != NL_CHECK_OK) ||
            !grant_node(e, f, arg))
            return false;
        break;
    }
    case NL_CHECKED_SUM_CONSTRUCTOR:
        if (!e->helper.body || (init && !grant_node(e, f, init)))
            return false;
        break;
    case NL_CHECKED_LINK_READ:
    case NL_CHECKED_REF_FROM_PTR:
    case NL_CHECKED_DESTROY:
    case NL_CHECKED_INTO_SLOT:
    case NL_CHECKED_ERASE_SLOT:
        if (!grant_node(e, f, arg))
            return false;
        break;
    default:
        break;
    }
    if (n->kind == NL_CHECKED_BLOCK || n->kind == NL_CHECKED_LOAN_HEADER) {
        if (!grant_node(e, f, init))
            return false;
        if (!n->result_count)
            return true;
    }
    if (n->kind == NL_CHECKED_STORE)
        return b &&
               grant_access(e, c, a, arg, b->type, NL_TYPE_REF,
                            NL_ACCESS_WRITE) &&
               grant_put(e, "=") && grant_value(e, f, second) &&
               grant_put(e, ";\n");
    if (!grant_type(e, c, n->type) || !grant_put(e, " t%zu=", id))
        return false;
    bool ok = false;
    switch (n->kind) {
    case NL_CHECKED_UNIT:
    case NL_CHECKED_DOMAIN_CREATE:
        ok = grant_put(e, "0");
        break;
    case NL_CHECKED_NUMERIC_CONVERSION:
        /* CHECK proves representability. Convert the evaluated operand once. */
        ok = grant_put(e, "(") && grant_type(e, c, n->type) &&
             grant_put(e, ")t%zu", arg);
        break;
    case NL_CHECKED_IDENTIFIER:
        ok = grant_put(e, "b%zu", n->symbol);
        break;
    case NL_CHECKED_FIELD_READ:
        ok = grant_put(e, "b%zu.f%zu", n->field.base, n->field.index);
        break;
    case NL_CHECKED_BLOCK:
    case NL_CHECKED_LOAN_HEADER:
        ok = grant_value(e, f, init);
        break;
    case NL_CHECKED_U8_LITERAL:
    case NL_CHECKED_U16_LITERAL:
    case NL_CHECKED_USIZE_LITERAL:
    case NL_CHECKED_INTEGER_LITERAL:
    case NL_CHECKED_BOOL_LITERAL:
        ok = grant_literal(e, c, n);
        break;
    case NL_CHECKED_AGGREGATE:
        if (!nl_ordinary_copy_product_type(c, n->type) || !grant_put(e, "(") ||
            !grant_type(e, c, n->type) || !grant_put(e, "){"))
            return false;
        for (; a; a = nl_checked_node_view(f, a->next_argument))
            if (!grant_put(e, ".f%zu=", a->field_index) ||
                !grant_value(e, f, a->initializer) || !grant_put(e, ","))
                return false;
        ok = grant_put(e, "}");
        break;
    case NL_CHECKED_SUM_CONSTRUCTOR: {
        const NLTypeEntry *sum = &c->types[n->type - 1];
        if (!nl_ordinary_copy_sum_type(c, n->type) || !n->variant ||
            n->variant > sum->view.variant_count ||
            !grant_put(e, "{.tag=%zu", n->variant))
            return false;
        const size_t index = n->variant - 1;
        const NLCheckedNodeView *payload = nl_checked_node_view(f, init);
        if (sum->variant_types[index]) {
            char name[64];
            if (!payload || payload->type != sum->variant_types[index] ||
                !c17_sum_member_name(sum, index, name, sizeof(name)) ||
                !grant_put(e, ", .%s=", name) || !grant_value(e, f, init))
                return false;
        } else if (init)
            return false;
        ok = grant_put(e, "}");
        break;
    }
    case NL_CHECKED_INTEGER_BINARY:
    case NL_CHECKED_USIZE_EQUALITY:
        ok = grant_integer_value(e, f, id, n);
        break;
    case NL_CHECKED_DESTROY:
    case NL_CHECKED_REF_FROM_PTR:
    case NL_CHECKED_INTO_SLOT:
    case NL_CHECKED_ERASE_SLOT:
        ok = grant_put(e, "t%zu", arg);
        break;
    case NL_CHECKED_INITIALIZE:
        ok =
            b && grant_put(e, "t%zu; ", arg) &&
            grant_access(e, c, a, arg, b->type, NL_TYPE_SLOT, NL_ACCESS_READ) &&
            grant_put(e, "=") && grant_value(e, f, second);
        break;
    case NL_CHECKED_LINK_READ:
    case NL_CHECKED_REPLACE:
        ok = grant_access(e, c, a, arg, n->type, NL_TYPE_REF, NL_ACCESS_READ);
        if (ok && n->kind == NL_CHECKED_REPLACE)
            ok = b && b->type == n->type && grant_put(e, "; ") &&
                 grant_access(e, c, a, arg, n->type, NL_TYPE_REF,
                              NL_ACCESS_WRITE) &&
                 grant_put(e, "=") && grant_value(e, f, second);
        break;
    default:
        return false;
    }
    return ok && grant_put(e, "; (void)t%zu;\n", id);
}

/* Stage this checked invocation before the ordinary caller writes any C.
 * The signature and result transport remain part of the ordinary call plan. */
static bool grant_helper_body(GrantEmitter *e, const NLCheckedFragment *body,
                              const NLCheckedNodeView *call)
{
    const NLCheckedNodeId root = nl_checked_root(body);
    const NLCheckedNodeView *block = nl_checked_node_view(body, root);
    if (e->helper.body != body || e->used || !block ||
        block->kind != NL_CHECKED_BLOCK || block->terminates ||
        body->body_count || nl_control_exits_count(body->exits) ||
        block->type != call->type || block->result_count != 1 ||
        call->result_count != 1 || block->results[0].type != call->type ||
        block->results[0].value != call->results[0].value)
        return false;
    return grant_put(e, "void *heap[3]={0}; (void)heap;\n") &&
           grant_node(e, body, root) && grant_put(e, "return ") &&
           grant_value(e, body, root) && grant_put(e, ";\n");
}

static int emit_grants(FILE *out, const NLCheckedFragment *entry,
                       const NLCheckedFragment *body, const char *path)
{
    GrantEmitter *e = calloc(1, sizeof(*e));
    if (!e)
        return report_error("GRANT-C-RESOURCE", "allocation failed", path, 1);
    e->entry = entry;
    const NLSemanticContext *c = body->context;
    const NLNominalUsizeTarget native = nl_native_usize_target();
    bool ok = nl_h_origin_validate(entry) &&
              nl_checked_proof_class(entry) == NL_CHECKED_MACHINE_PROVED &&
              grant_put(e,
                        "#include <stddef.h>\n#include <stdint.h>\n#include "
                        "<stdlib.h>\n#include <stdio.h>\n"
                        "_Static_assert(SIZE_MAX==UINTMAX_C(%zu) && "
                        "sizeof(size_t)==%zu && _Alignof(size_t)==%zu,"
                        " \"usize layout\");\n",
                        native.maximum, native.size, native.alignment);
    for (size_t i = 1; ok && i <= c->type_count; i++)
        if (nl_ordinary_copy_product_type(c, i) &&
            c->types[i - 1].view.layout_known)
            ok = grant_layout(e, c, i);
    ok = ok &&
         grant_put(e, "int main(void){void *heap[3]={0}; (void)heap;\n") &&
         grant_node(e, body, nl_checked_root(body)) &&
         grant_put(e, "return 0;}\n");
    int result = 0;
    if (!ok)
        result = e->full
                     ? report_error("GRANT-C-RESOURCE", "output limit", path, 1)
                     : report_error("V1-BACKEND-UNSUPPORTED",
                                    "unsupported checked allocation operation",
                                    path, 4);
    else if (fwrite(e->text, 1, e->used, out) != e->used || fflush(out))
        result =
            report_error("V0-C-OUTPUT", "failed to emit Checked-C", path, 1);
    free(e);
    return result;
}
#endif
