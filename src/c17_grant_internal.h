#ifndef NL_C17_GRANT_INTERNAL_H
#define NL_C17_GRANT_INTERNAL_H
#include "allocated_node_internal.h"
#include "checked_c_target.h"
#include "control.h"
#include "fixed_field_internal.h"
#include "h_origin_internal.h"
#include "integer_guard_internal.h"
#include "numeric_conversion_internal.h"
#include <ctype.h>
#include <stdarg.h>

/* Private CLI consumer of the just-checked allocation tree. Bindings carry
 * region indices through raw/slot/ptr/ref copies. Only a checked access
 * evaluates the C pointer, so copying an expired ptr cannot read freed storage.
 */
typedef struct {
    const NLCheckedFragment *entry;
    size_t used;
    bool full;
    char text[131072];
} GrantEmitter;

/* A release names one allocation twice: by its Allocation and by its Storage.
 * The generated C needs only the first, so nothing later could notice that the
 * checked evidence joins two different ones. */
static bool c17_release_region(const NLSemanticContext *c,
                               const NLCheckedNodeView *allocation,
                               const NLCheckedNodeView *storage)
{
    NLSemanticValueView owner, bytes;
    return allocation->result_count == 1 && storage->result_count == 1 &&
           nl_semantic_value_view(c, allocation->results[0].value, &owner) &&
           nl_semantic_value_view(c, storage->results[0].value, &bytes) &&
           owner.allocation_region &&
           owner.allocation_region <= c->region_count &&
           bytes.occupancy.region == owner.allocation_region &&
           bytes.occupancy.start == 0 &&
           bytes.occupancy.length ==
               c->regions[owner.allocation_region - 1].view.size;
}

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
    if (nl_ordinary_copy_product_type(c, t))
        return grant_put(e, "struct g%zu", t);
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

static bool grant_match(GrantEmitter *e, const NLCheckedFragment *f,
                        NLCheckedNodeId id, const NLCheckedNodeView *n)
{
    const NLCheckedNodeView *trial = nl_checked_node_view(f, n->initializer);
    const NLSemanticContext *c = f->context;
    if (!trial || trial->kind != NL_CHECKED_TRY_ALLOCATE_ONE ||
        !nl_allocated_copy_type(c, trial->allocation_target))
        return false;
    if (n->type != nl_semantic_unit_type(c))
        return false;
    const NLTypeId t = trial->allocation_target;
    const NLSemanticTypeView type = f->context->types[t - 1].view;
    if (type.size != trial->allocation_size ||
        type.alignment != trial->allocation_alignment)
        return false;
    /* Products already have complete size, alignment and offset assertions.
     * Scalar roots use their actual C object type and malloc alignment. */
    if (!type.field_count &&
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
        if (!nl_h_origin_edge(e->entry, f, id, k, arm))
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
        if (!grant_node(e, arm, a->tail) || !grant_put(e, "}\n"))
            return false;
    }
    return true;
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
        return grant_node(e, f, init) &&
               grant_put(e,
                         "if(!t%zu){fputs(\"NewLang: assertion "
                         "failed\\n\",stderr);abort();}\n",
                         init);
    case NL_CHECKED_DOMAIN_FINALIZE:
        return a && a->kind == NL_CHECKED_IDENTIFIER;
    case NL_CHECKED_DEALLOCATE:
        return a && b && c17_release_region(c, a, b) && grant_node(e, f, arg) &&
               grant_node(e, f, second) &&
               grant_put(e, "free(heap[t%zu]);\n", arg);
    case NL_CHECKED_LOAN_HEADER:
        /* This emitter's refs are grant handles. A lexical ref is a C
         * pointer and belongs to the ordinary Copy plan. */
        if (n->loan.implicit_local)
            return false;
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
    case NL_CHECKED_LINK_READ:
    case NL_CHECKED_REF_FROM_PTR:
    case NL_CHECKED_BOOL_NEGATION:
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
    case NL_CHECKED_BOOL_NEGATION:
        ok = grant_put(e, "!t%zu", arg);
        break;
    case NL_CHECKED_INTEGER_BINARY:
    case NL_CHECKED_USIZE_EQUALITY: {
        const NLIntegerOp op = nl_integer_read_op(f->source, n->name);
        ok =
            nl_integer_comparison(op) &&
            grant_put(e, "t%zu %s t%zu", arg, nl_integer_operators[op], second);
        break;
    }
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

/* Leave the output untouched when the ordinary Copy plan has to lower it. */
static bool emit_grants(FILE *out, const NLCheckedFragment *entry,
                        const NLCheckedFragment *body, const char *path,
                        int *result)
{
    GrantEmitter *e = calloc(1, sizeof(*e));
    if (!e) {
        *result =
            report_error("GRANT-C-RESOURCE", "allocation failed", path, 1);
        return true;
    }
    e->entry = entry;
    const NLSemanticContext *c = body->context;
    const NLNominalUsizeTarget native = nl_native_usize_target();
    bool ok = nl_h_origin_validate(entry) &&
              nl_checked_proof_class(entry) == NL_CHECKED_MACHINE_PROVED &&
              grant_put(e,
                        NL_C17_GCC_VERSION_GUARD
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
    const bool lowered = ok || e->full;
    if (e->full)
        *result = report_error("GRANT-C-RESOURCE", "output limit", path, 1);
    else if (ok && (fwrite(e->text, 1, e->used, out) != e->used || fflush(out)))
        *result =
            report_error("V0-C-OUTPUT", "failed to emit Checked-C", path, 1);
    else if (ok)
        *result = 0;
    free(e);
    return lowered;
}
#endif
