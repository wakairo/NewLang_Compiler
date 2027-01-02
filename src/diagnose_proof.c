#include "diagnose.h"
#include "newlang/parser.h"
#include "ordinary_integer_internal.h"
#include "syntax_internal.h"

#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* A place whose condition has no proof. The syntax says which condition that
 * is, so the checker does not have to. The copy states the condition just
 * before the statement and goes on. The author gets the condition itself, and
 * decides what the program does without it.
 *
 * What is written before a statement runs before all of it. Where a part of
 * the statement before the place can change something, leave, or keep the place
 * from running, the condition stands in a block at the place instead. */

enum {
    TYPE_DEPTH = 16,
    SHOWN_OPERAND = 40,
    OPERAND = 512
};

typedef struct {
    const char *name;
    unsigned bits;
    bool is_signed;
} Number;

static const Number numbers[] = {
    {"usize", sizeof(size_t) * CHAR_BIT, false},
    {"u8", 8, false},
    {"u16", 16, false},
    {"u32", 32, false},
    {"u64", 64, false},
    {"i8", 8, true},
    {"i16", 16, true},
    {"i32", 32, true},
    {"i64", 64, true},
};
enum {
    NUMBERS = sizeof(numbers) / sizeof(*numbers)
};

typedef struct {
    const NLRefusal *refusal;
    const NLSyntaxTree *tree;
} Text;

static const char *bytes(const Text *t, NLSourceSpan at)
{
    return t->refusal->text + at.start_byte;
}

static int width(NLSourceSpan at)
{
    return (int)(at.end_byte - at.start_byte);
}

static bool same_text(const Text *t, NLSourceSpan a, NLSourceSpan b)
{
    return width(a) == width(b) &&
           !memcmp(bytes(t, a), bytes(t, b), (size_t)width(a));
}

static bool word(const Text *t, NLSourceSpan at, const char *text)
{
    return (size_t)width(at) == strlen(text) &&
           !memcmp(bytes(t, at), text, strlen(text));
}

static const Number *number_named(const Text *t, NLSourceSpan at)
{
    for (size_t i = 0; i < NUMBERS; ++i)
        if (word(t, at, numbers[i].name))
            return &numbers[i];
    return NULL;
}

static bool inside(NLSourceSpan outer, NLSourceSpan inner)
{
    return outer.start_byte <= inner.start_byte &&
           inner.end_byte <= outer.end_byte;
}

static bool same_span(NLSourceSpan a, NLSourceSpan b)
{
    return a.start_byte == b.start_byte && a.end_byte == b.end_byte;
}

static bool operation(const NLSyntaxView *v)
{
    switch (v->kind) {
    case NL_SYNTAX_USIZE_ADDITION:
    case NL_SYNTAX_USIZE_SUBTRACTION:
    case NL_SYNTAX_USIZE_MULTIPLICATION:
    case NL_SYNTAX_USIZE_DIVISION:
    case NL_SYNTAX_USIZE_REMAINDER:
    case NL_SYNTAX_SHIFT:
        return true;
    default:
        return false;
    }
}

/* ---- the type of an operand, as far as the text tells it ---- */

static const NLSyntaxNode *type_of(const Text *, const NLSyntaxNode *,
                                   unsigned depth);

static const NLSyntaxNode *function_around(const Text *t, NLSourceSpan at)
{
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next)
        if (n->view.kind == NL_SYNTAX_FUNCTION && n->view.data.function.body &&
            inside(n->view.data.function.body->view.span, at))
            return n;
    return NULL;
}

/* The nearest introduction of the name before its use. */
static const NLSyntaxNode *type_of_name(const Text *t, NLSourceSpan name,
                                        unsigned depth)
{
    const NLSyntaxNode *best = NULL;
    const NLSyntaxNode *const function = function_around(t, name);
    if (!function)
        return NULL;
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next) {
        const NLSyntaxKind kind = n->view.kind;
        if ((kind == NL_SYNTAX_BINDING || kind == NL_SYNTAX_LOOP_PARAMETER) &&
            n->view.data.binding.initializer &&
            inside(function->view.span, n->view.span) &&
            n->view.data.binding.initializer->view.span.end_byte <=
                name.start_byte &&
            same_text(t, n->view.data.binding.name, name) &&
            (!best || best->view.span.start_byte < n->view.span.start_byte))
            best = n;
    }
    if (best)
        return type_of(t, best->view.data.binding.initializer, depth + 1);
    for (const NLSyntaxNode *p = function->view.data.function.parameters; p;
         p = p->argument_next)
        if (same_text(t, p->view.data.parameter.name, name))
            return p->view.data.parameter.type;
    return NULL;
}

static const NLSyntaxNode *declared(const Text *t, NLSyntaxKind kind,
                                    NLSourceSpan name)
{
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next)
        if (n->view.kind == kind &&
            same_text(t,
                      kind == NL_SYNTAX_FUNCTION ? n->view.data.function.name
                                                 : n->view.data.avs_struct.name,
                      name))
            return n;
    return NULL;
}

static const NLSyntaxNode *element_type(const NLSyntaxNode *type)
{
    if (!type)
        return NULL;
    switch (type->view.kind) {
    case NL_SYNTAX_TYPE_REF:
    case NL_SYNTAX_TYPE_SPAN:
        return type->view.data.ref_type.target;
    case NL_SYNTAX_FIXED_ARRAY_TYPE:
        return type->view.data.array.type;
    default:
        return NULL;
    }
}

/* A type node, or a node that a number type names (a literal). */
static const NLSyntaxNode *type_of(const Text *t, const NLSyntaxNode *n,
                                   unsigned depth)
{
    if (!n || depth == TYPE_DEPTH)
        return NULL;
    const NLSyntaxView *const v = &n->view;
    switch (v->kind) {
    case NL_SYNTAX_EXPR_NAME:
        return type_of_name(t, v->data.name, depth);
    case NL_SYNTAX_BLOCK:
        return type_of(t, v->data.block.tail, depth + 1);
    case NL_SYNTAX_IF:
        return type_of(t, v->data.conditional.then_block, depth + 1);
    case NL_SYNTAX_FIELD_DESIGNATOR: {
        const NLSyntaxNode *const base =
            type_of_name(t, v->data.field_designator.base, depth);
        const NLSyntaxNode *const record =
            base ? declared(t, NL_SYNTAX_AVS_STRUCT, base->view.span) : NULL;
        for (const NLSyntaxNode *f =
                 record ? record->view.data.avs_struct.fields : NULL;
             f; f = f->argument_next)
            if (same_text(t, f->view.data.parameter.name,
                          v->data.field_designator.field))
                return f->view.data.parameter.type;
        return NULL;
    }
    case NL_SYNTAX_EXPR_CALL: {
        const NLSourceSpan callee = v->data.call.callee;
        if (number_named(t, callee) || word(t, callee, "len"))
            return n;
        if (word(t, callee, "read") || word(t, callee, "element") ||
            word(t, callee, "subspan")) {
            const NLSyntaxNode *const of =
                type_of(t, v->data.call.arguments, depth + 1);
            /* element(s, i) has the type of a reference to what s holds. */
            return word(t, callee, "subspan") || !of      ? of
                   : of->view.kind == NL_SYNTAX_TYPE_NAME ? of
                                                          : element_type(of);
        }
        const NLSyntaxNode *const f = declared(t, NL_SYNTAX_FUNCTION, callee);
        return f ? f->view.data.function.result : NULL;
    }
    case NL_SYNTAX_USIZE_LITERAL:
    case NL_SYNTAX_U8_LITERAL:
    case NL_SYNTAX_U16_LITERAL:
    case NL_SYNTAX_INTEGER_LITERAL:
        return n;
    default:
        if (operation(v)) {
            const NLSyntaxNode *const left =
                type_of(t, v->data.equality.left, depth + 1);
            return left ? left : type_of(t, v->data.equality.right, depth + 1);
        }
        return NULL;
    }
}

static const Number *number_of(const Text *t, const NLSyntaxNode *n)
{
    const NLSyntaxNode *const type = type_of(t, n, 0);
    if (!type)
        return NULL;
    switch (type->view.kind) {
    case NL_SYNTAX_USIZE_LITERAL:
        return &numbers[0];
    case NL_SYNTAX_U8_LITERAL:
        return &numbers[1];
    case NL_SYNTAX_U16_LITERAL:
        return &numbers[2];
    case NL_SYNTAX_INTEGER_LITERAL:
        return number_named(t, type->view.data.integer_literal.type);
    case NL_SYNTAX_EXPR_CALL:
        return word(t, type->view.data.call.callee, "len")
                   ? &numbers[0]
                   : number_named(t, type->view.data.call.callee);
    default:
        return number_named(t, type->view.span);
    }
}

static bool literal(const Text *t, const NLSyntaxNode *n, bool *negative,
                    uint64_t *magnitude)
{
    const NLSyntaxView *const v = &n->view;
    NLSourceSpan digits;
    *negative = false;
    if (v->kind == NL_SYNTAX_USIZE_LITERAL)
        digits = v->data.usize_digits;
    else if (v->kind == NL_SYNTAX_U8_LITERAL)
        digits = v->data.u8_digits;
    else if (v->kind == NL_SYNTAX_U16_LITERAL)
        digits = v->data.u16_digits;
    else if (v->kind == NL_SYNTAX_INTEGER_LITERAL) {
        digits = v->data.integer_literal.digits;
        *negative = v->data.integer_literal.negative;
    } else
        return false;
    *magnitude = 0;
    for (size_t i = digits.start_byte; i < digits.end_byte; ++i) {
        const char c = t->refusal->text[i];
        if (c == '_')
            continue;
        const unsigned digit = (unsigned)(c - '0');
        if (digit > 9 || *magnitude > (UINT64_MAX - digit) / 10)
            return false;
        *magnitude = *magnitude * 10 + digit;
    }
    return true;
}

/* Running this part early, or not at all, changes nothing. The parts inside it
 * are looked at on their own. */
static bool quiet(const Text *t, const NLSyntaxNode *n)
{
    static const char *const calls[] = {"read",    "byte",    "len",
                                        "element", "subspan", "storage_len"};
    switch (n->view.kind) {
    case NL_SYNTAX_TYPE_NAME:
    case NL_SYNTAX_TYPE_PTR:
    case NL_SYNTAX_TYPE_REF:
    case NL_SYNTAX_TYPE_SPAN:
    case NL_SYNTAX_TYPE_APPLICATION:
    case NL_SYNTAX_FIXED_ARRAY_TYPE:
    case NL_SYNTAX_OPTION_BACKING:
    case NL_SYNTAX_OPTION_PTR:
    case NL_SYNTAX_OPTION_U8:
    case NL_SYNTAX_EXPR_NAME:
    case NL_SYNTAX_FIELD_DESIGNATOR:
    case NL_SYNTAX_BOOL_LITERAL:
    case NL_SYNTAX_USIZE_LITERAL:
    case NL_SYNTAX_U8_LITERAL:
    case NL_SYNTAX_U16_LITERAL:
    case NL_SYNTAX_INTEGER_LITERAL:
    case NL_SYNTAX_USIZE_EQUALITY:
    case NL_SYNTAX_USIZE_LESS_THAN:
    case NL_SYNTAX_USIZE_ORDERING:
    case NL_SYNTAX_ADDR_INEQUALITY:
    case NL_SYNTAX_LOGICAL_IF:
    case NL_SYNTAX_SHORT_CIRCUIT_BOOL:
    case NL_SYNTAX_NEGATION:
    case NL_SYNTAX_NOT:
    case NL_SYNTAX_AGGREGATE:
    case NL_SYNTAX_FIELD:
    case NL_SYNTAX_SUM_CONSTRUCTOR:
    case NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR:
    case NL_SYNTAX_BLOCK:
    case NL_SYNTAX_IF:
    case NL_SYNTAX_MATCH:
    case NL_SYNTAX_MATCH_ARM:
    case NL_SYNTAX_BINDING:
    case NL_SYNTAX_MULTI_BINDING:
    case NL_SYNTAX_AGGREGATE_BINDING:
    case NL_SYNTAX_RECEIVER: /* the name that a let gives */
    case NL_SYNTAX_LOOP_PARAMETER:
        return true;
    case NL_SYNTAX_EXPR_CALL:
        if (number_named(t, n->view.data.call.callee))
            return true;
        for (size_t i = 0; i < sizeof(calls) / sizeof(*calls); ++i)
            if (word(t, n->view.data.call.callee, calls[i]))
                return true;
        return false;
    default:
        return operation(&n->view);
    }
}

/* Everything inside is quiet. */
static bool all_quiet(const Text *t, NLSourceSpan at)
{
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next)
        if (inside(at, n->view.span) && !quiet(t, n))
            return false;
    return true;
}

/* Something here lends a local, and so can change what its name gives. */
static bool lends(const Text *t, NLSourceSpan at)
{
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next)
        if (inside(at, n->view.span) &&
            (n->view.kind == NL_SYNTAX_LOAN ||
             n->view.kind == NL_SYNTAX_LOCAL_READ_LOAN ||
             n->view.kind == NL_SYNTAX_LOCAL_WRITE_LOAN))
            return true;
    return false;
}

/* ---- the condition ---- */

typedef struct {
    Text text;
    NLRepair *out;
    bool human;       /* the lines are for the author, not for the copy */
    size_t end;       /* where the operation ends */
    size_t before;    /* where the lines go */
    bool here;        /* in a block around the place, not at the statement */
    char lines[2048]; /* what to write there */
    size_t used;
    NLSourceSpan moved[3]; /* operands that got a name first */
    char names[3][48];
    size_t move_count;
    bool later;    /* the place is on the right of && or || */
    bool stricter; /* the lines ask for more than the operation needs */
} Writer;

__attribute__((format(printf, 2, 3))) static void put(Writer *w,
                                                      const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(w->lines + w->used, sizeof(w->lines) - w->used,
                                 format, arguments);
    va_end(arguments);
    if (length < 0 || (size_t)length >= sizeof(w->lines) - w->used)
        w->out->failed = true;
    else
        w->used += (size_t)length;
}

/* The words for a person use what the author wrote. Nothing that the copy has
 * more than the source is in them. A part that got a name is that name. False
 * when it does not fit in one line. */
static bool source_words(const Text *t, NLSourceSpan at, const Writer *named,
                         char *out, size_t size)
{
    const NLSourceSpan place = nl_original_place(t->refusal, at);
    const char *const text = t->refusal->source;
    size_t length = 0;
    for (size_t i = place.start_byte; i < place.end_byte; ++i) {
        for (size_t k = 0; named && k < named->move_count; ++k) {
            const NLSourceSpan part =
                nl_original_place(t->refusal, named->moved[k]);
            const size_t name = strlen(named->names[k]);
            if (part.start_byte != i || part.end_byte <= i)
                continue;
            if (length + name + 1 >= size)
                return false;
            memcpy(out + length, named->names[k], name);
            length += name;
            i = part.end_byte;
        }
        if (i >= place.end_byte)
            break;
        const bool space = strchr(" \t\r\n", text[i]) != NULL;
        if (!text[i] || (text[i] == '/' && text[i + 1] == '/') ||
            length + 1 >= size)
            return false;
        if (!space)
            out[length++] = text[i];
        else if (length && out[length - 1] != ' ')
            out[length++] = ' ';
    }
    while (length && out[length - 1] == ' ')
        --length;
    out[length] = '\0';
    return length != 0;
}

static bool source_text(const Text *t, NLSourceSpan at, char *out, size_t size)
{
    return source_words(t, at, NULL, out, size);
}

static void written(const Text *t, const NLSyntaxNode *n, char *out,
                    size_t size)
{
    char text[OPERAND];
    if (source_text(t, n->view.span, text, sizeof(text)) &&
        strlen(text) <= SHOWN_OPERAND)
        (void)snprintf(out, size, "%s", text);
    else
        (void)snprintf(out, size, "{ ... }");
}

/* An assertion can compute with names, fields, constants and lengths. An
 * operand that the copy changed still counts as the one of the source. */
static bool computes(const Writer *w, const NLSyntaxNode *n, unsigned depth)
{
    const NLSyntaxView *const v = &n->view;
    bool negative;
    uint64_t magnitude;
    if (depth == TYPE_DEPTH)
        return false;
    if (v->kind == NL_SYNTAX_EXPR_NAME || v->kind == NL_SYNTAX_FIELD_DESIGNATOR)
        return !w->human ||
               nl_original_byte(w->text.refusal, v->span.start_byte);
    if (literal(&w->text, n, &negative, &magnitude))
        return true;
    if (v->kind == NL_SYNTAX_BLOCK) {
        for (const NLSyntaxNode *i = v->data.block.items; i;
             i = i->argument_next)
            if (!w->human ||
                nl_original_byte(w->text.refusal, i->view.span.start_byte))
                return false;
        return v->data.block.tail && computes(w, v->data.block.tail, depth + 1);
    }
    if (v->kind == NL_SYNTAX_EXPR_CALL)
        return word(&w->text, v->data.call.callee, "len") &&
               v->data.call.arguments &&
               v->data.call.arguments->view.kind == NL_SYNTAX_EXPR_NAME;
    return operation(v) && v->kind != NL_SYNTAX_SHIFT &&
           computes(w, v->data.equality.left, depth + 1) &&
           computes(w, v->data.equality.right, depth + 1);
}

/* How an assertion before the statement writes the operand. One that it cannot
 * compute gets a name first. `term` is an operand of another operator. */
static bool operand_as(Writer *w, const NLSyntaxNode *n, char *out, size_t size,
                       bool term)
{
    const NLSourceSpan at = n->view.span;
    char text[OPERAND];
    if (w->human) {
        if (!source_text(&w->text, at, text, sizeof(text)))
            return false;
    } else {
        if ((size_t)width(at) >= sizeof(text))
            return false;
        (void)snprintf(text, sizeof(text), "%.*s", width(at),
                       bytes(&w->text, at));
    }
    bool negative;
    uint64_t magnitude;
    /* A name that a later operand changes is read before it. */
    const bool changes = w->end > at.end_byte &&
                         !literal(&w->text, n, &negative, &magnitude) &&
                         lends(&w->text, (NLSourceSpan){at.end_byte, w->end});
    if (!changes && computes(w, n, 0)) {
        const bool group =
            term && text[0] != '{' &&
            (operation(&n->view) || n->view.kind == NL_SYNTAX_BLOCK);
        const int length = snprintf(out, size, group ? "{ %s }" : "%s", text);
        return length > 0 && (size_t)length < size;
    }
    if (w->move_count == sizeof(w->moved) / sizeof(*w->moved))
        return false;
    /* The first operand is `part`, and another one `part2`. The names of the
     * copy have a number too, because it gets such lines more than once. */
    char *const kept = w->names[w->move_count];
    const char *const which = w->move_count == 0   ? ""
                              : w->move_count == 1 ? "2"
                                                   : "3";
    if (w->human && !nl_has_word(w->text.refusal->text, w->text.refusal->length,
                                 "part", strlen("part")))
        (void)snprintf(kept, sizeof(w->names[0]), "part%s", which);
    else
        (void)snprintf(kept, sizeof(w->names[0]), "part%s_%zu", which,
                       w->before);
    (void)snprintf(out, size, "%s", kept);
    put(w, "let %s = %s; ", kept, text);
    nl_repair_edit(w->out, at, "%s", kept);
    w->moved[w->move_count++] = at;
    return true;
}

static bool operand(Writer *w, const NLSyntaxNode *n, char *out, size_t size)
{
    return operand_as(w, n, out, size, false);
}

static uint64_t largest(const Number *n)
{
    return UINT64_MAX >> (64 - n->bits + n->is_signed);
}

static void between(Writer *w, const Number *n, const char *name,
                    uint64_t bound)
{
    w->stricter = true;
    put(w, "assert(%s <= %s(%" PRIu64 ")); ", name, n->name, bound);
    if (n->is_signed)
        put(w, "assert(%s >= %s(-%" PRIu64 ")); ", name, n->name, bound);
}

/* The text as the operand of a minus. */
static void subtracted(const NLSyntaxNode *n, const char *text, char *out,
                       size_t size)
{
    const bool simple =
        text[0] == '{' || !strchr(text, ' ') ||
        (!operation(&n->view) && n->view.kind != NL_SYNTAX_BLOCK);
    (void)snprintf(out, size, simple ? "%s" : "{ %s }", text);
}

/* `strong` asks for more than the operation needs, where the exact condition
 * was not enough for the checker. */
static bool arithmetic(Writer *w, const NLSyntaxView *v, const Number *n,
                       bool strong)
{
    const NLSyntaxNode *left = v->data.equality.left;
    const NLSyntaxNode *right = v->data.equality.right;
    char a[OPERAND], b[OPERAND], term[OPERAND];
    bool negative = false;
    uint64_t k = 0;
    /* The bound is about the operand that is not a constant. */
    if (left && right && literal(&w->text, left, &negative, &k) &&
        (v->kind == NL_SYNTAX_USIZE_ADDITION ||
         v->kind == NL_SYNTAX_USIZE_MULTIPLICATION)) {
        left = right;
        right = v->data.equality.left;
    }
    if (!left || !right || !operand(w, left, a, sizeof(a)) ||
        !operand(w, right, b, sizeof(b)))
        return false;
    const bool known = literal(&w->text, right, &negative, &k);
    const char *const type = n->name;
    const uint64_t top = largest(n);
    const bool adds = v->kind == NL_SYNTAX_USIZE_ADDITION;
    switch (v->kind) {
    case NL_SYNTAX_USIZE_DIVISION:
    case NL_SYNTAX_USIZE_REMAINDER:
        put(w,
            strong || n->is_signed ? "assert(%s > %s(0)); "
                                   : "assert(%s != %s(0)); ",
            b, type);
        return true;
    case NL_SYNTAX_SHIFT:
        put(w, "assert(%s < usize(%u)); ", b, n->bits);
        return true;
    case NL_SYNTAX_USIZE_MULTIPLICATION: {
        const uint64_t root =
            ((uint64_t)1 << ((n->bits - n->is_signed) / 2)) - 1;
        if (known && k && !strong) {
            between(w, n, a, top / k);
            w->stricter = false;
            return true;
        }
        between(w, n, a, root);
        if (strcmp(a, b))
            between(w, n, b, root);
        return true;
    }
    default:
        break;
    }
    if (known && k <= top && !strong) {
        if (adds != negative) /* the result is not smaller */
            put(w, "assert(%s <= %s(%" PRIu64 ")); ", a, type, top - k);
        else if (n->is_signed)
            put(w, "assert(%s >= %s(-%" PRIu64 ")); ", a, type, top - k);
        else
            put(w, "assert(%s >= %s(%" PRIu64 ")); ", a, type, k);
        return true;
    }
    if (n->is_signed || (adds && strong)) {
        between(w, n, a, top / 2);
        between(w, n, b, top / 2);
    } else if (adds) {
        subtracted(right, b, term, sizeof(term));
        put(w, "assert(%s <= %s(%" PRIu64 ") - %s); ", a, type, top, term);
    } else {
        put(w, "assert(%s <= %s); ", b, a);
    }
    return true;
}

static bool call(Writer *w, const NLSyntaxView *v, const Number *source,
                 char *needed, size_t size, bool strong)
{
    const Text *const t = &w->text;
    const NLSourceSpan callee = v->data.call.callee;
    const NLSyntaxNode *const first = v->data.call.arguments;
    const NLSyntaxNode *const second = first ? first->argument_next : NULL;
    const NLSyntaxNode *const third = second ? second->argument_next : NULL;
    const Number *const target = number_named(t, callee);
    char a[OPERAND], b[OPERAND], c[OPERAND], term[OPERAND];
    if (!first)
        return false;
    written(t, first, a, sizeof(a));
    if (target) {
        const uint64_t top = largest(target);
        (void)snprintf(needed, size, "%s must fit in %s", a, target->name);
        /* A quotient fits when the value that is divided has a bound. */
        const NLSyntaxNode *whole = first;
        while (whole->view.kind == NL_SYNTAX_BLOCK &&
               !whole->view.data.block.items && whole->view.data.block.tail)
            whole = whole->view.data.block.tail;
        bool negative = false;
        uint64_t k = 0;
        if (whole->view.kind == NL_SYNTAX_USIZE_DIVISION &&
            !source->is_signed && !strong &&
            literal(t, whole->view.data.equality.right, &negative, &k) && k &&
            top < largest(source) / k) {
            const NLSyntaxNode *const divided = whole->view.data.equality.left;
            char shown[OPERAND];
            written(t, divided, shown, sizeof(shown));
            const uint64_t bound = top * k + (k - 1);
            (void)snprintf(needed, size,
                           "%s must fit in %s, so %s must be at most "
                           "%s(%" PRIu64 ")",
                           a, target->name, shown, source->name, bound);
            if (!operand(w, divided, a, sizeof(a)))
                return false;
            put(w, "assert(%s <= %s(%" PRIu64 ")); ", a, source->name, bound);
            return true;
        }
        if (!operand(w, first, a, sizeof(a)))
            return false;
        if (largest(source) >= top)
            put(w, "assert(%s <= %s(%" PRIu64 ")); ", a, source->name, top);
        if (source->is_signed)
            put(w, "assert(%s >= %s(%s%" PRIu64 ")); ", a, source->name,
                target->is_signed && target->bits < source->bits ? "-" : "",
                target->is_signed && target->bits < source->bits ? top : 0);
        return true;
    }
    if (word(t, callee, "element") && second) {
        written(t, second, b, sizeof(b));
        (void)snprintf(needed, size, "%s must be below len(%s)", b, a);
        if (!operand(w, first, a, sizeof(a)) ||
            !operand(w, second, b, sizeof(b)))
            return false;
        put(w, "assert(%s < len(%s)); ", b, a);
        return true;
    }
    if (word(t, callee, "subspan") && third) {
        written(t, second, b, sizeof(b));
        written(t, third, c, sizeof(c));
        (void)snprintf(needed, size, "%s + %s must be at most len(%s)", b, c,
                       a);
        if (!operand(w, first, a, sizeof(a)) ||
            !operand(w, second, b, sizeof(b)) ||
            !operand(w, third, c, sizeof(c)))
            return false;
        subtracted(strong ? second : third, strong ? b : c, term, sizeof(term));
        put(w, "assert(%s <= len(%s)); assert(%s <= len(%s) - %s); ",
            strong ? b : c, a, strong ? c : b, a, term);
        return true;
    }
    if (third && (word(t, callee, "storage_write_byte") ||
                  word(t, callee, "copy_raw_bytes"))) {
        /* An offset, then what is written. Or two such places and a count. */
        const NLSyntaxNode *const from = third->argument_next;
        const NLSyntaxNode *const count = from ? from->argument_next : NULL;
        const NLSyntaxNode *const storage[] = {first, third},
                                  *const offset[] = {second, from};
        if (count)
            written(t, count, c, sizeof(c));
        written(t, second, b, sizeof(b));
        (void)snprintf(needed, size,
                       count ? "%s + %s must be at most storage_len(%s), and "
                               "the same for the source"
                             : "%s%.0s must be below storage_len(%s)",
                       b, count ? c : "", a);
        char where[2][OPERAND], skip[2][OPERAND];
        for (size_t i = 0; i < (count ? 2 : 1); ++i)
            if (!operand(w, storage[i], where[i], sizeof(where[i])) ||
                !operand(w, offset[i], skip[i], sizeof(skip[i])))
                return false;
        /* The byte to write is computed before the write is refused. */
        if (count ? !operand(w, count, c, sizeof(c))
                  : !all_quiet(t, third->view.span) &&
                        !operand(w, third, c, sizeof(c)))
            return false;
        for (size_t i = 0; i < (count ? 2 : 1); ++i) {
            char name[48];
            (void)snprintf(name, sizeof(name), w->human ? "%s" : "%s_%zu",
                           i ? "other" : "count", w->before);
            if (count)
                put(w,
                    "let %s = storage_len(%s); assert(%s <= %s); "
                    "assert(%s <= %s - %s); ",
                    name, where[i], c, name, skip[i], name, c);
            else
                put(w, "let %s = storage_len(%s); assert(%s < %s); ", name,
                    where[i], skip[i], name);
        }
        return true;
    }
    if (word(t, callee, "storage_read_byte") && second) {
        written(t, second, b, sizeof(b));
        (void)snprintf(needed, size, "%s must be below storage_len(%s)", b, a);
        if (!operand(w, first, a, sizeof(a)) ||
            !operand(w, second, b, sizeof(b)))
            return false;
        char name[48];
        (void)snprintf(name, sizeof(name), w->human ? "%s" : "%s_%zu", "count",
                       w->before);
        put(w, "let %s = storage_len(%s); assert(%s < %s); ", name, a, b, name);
        return true;
    }
    if (word(t, callee, "copy_elements") && second) {
        written(t, second, b, sizeof(b));
        (void)snprintf(needed, size, "len(%s) must equal len(%s)", a, b);
        if (!operand(w, first, a, sizeof(a)) ||
            !operand(w, second, b, sizeof(b)))
            return false;
        put(w, "assert(len(%s) == len(%s)); ", a, b);
        return true;
    }
    return false;
}

static bool asked(const char *code)
{
    static const char *const codes[] = {"PROOF-SEARCH-LIMIT",
                                        "NUMERIC-CONVERSION-PRECISION",
                                        "USIZE-DIVISION-NONZERO",
                                        "INTEGER-ARITHMETIC-PRECISION",
                                        "INTEGER-SHIFT-PRECISION",
                                        "USIZE-ADDITION-PRECISION",
                                        "USIZE-SUBTRACTION-PRECISION",
                                        "USIZE-MULTIPLICATION-PRECISION",
                                        "SPAN-COPY-LENGTH",
                                        "SPAN-SUBSPAN-BOUNDS",
                                        "SPAN-ELEMENT-BOUNDS",
                                        "RAW-BOUNDS"};
    for (size_t i = 0; i < sizeof(codes) / sizeof(*codes); ++i)
        if (!strcmp(code, codes[i]))
            return true;
    return false;
}

static bool arithmetic_precision(const char *code)
{
    return !strcmp(code, "INTEGER-ARITHMETIC-PRECISION") ||
           !strcmp(code, "USIZE-ADDITION-PRECISION") ||
           !strcmp(code, "USIZE-SUBTRACTION-PRECISION") ||
           !strcmp(code, "USIZE-MULTIPLICATION-PRECISION");
}

static void show_endpoint(FILE *stream, const NLIntegerType *type,
                          uint64_t endpoint)
{
    const uint64_t sign = nl_integer_sign(type);
    if (endpoint < sign)
        fprintf(stream, "-%" PRIu64, sign - endpoint);
    else
        fprintf(stream, "%" PRIu64, endpoint - sign);
}

static void show_range(FILE *stream, const NLIntegerType *type, uint64_t lower,
                       uint64_t upper)
{
    fputc('[', stream);
    show_endpoint(stream, type, lower);
    fputs(", ", stream);
    show_endpoint(stream, type, upper);
    fputc(']', stream);
}

static void show_proved_ranges(FILE *stream,
                               const NLArithmeticProofDiagnostic *bounds)
{
    if (!bounds->operation)
        return;
    const NLIntegerType *const type = nl_integer_kind(bounds->type);
    fputs("note: on this path the left operand is bounded by ", stream);
    show_range(stream, type, bounds->lhs_min, bounds->lhs_max);
    fputs(" and the right operand by ", stream);
    show_range(stream, type, bounds->rhs_min, bounds->rhs_max);
    fprintf(stream,
            "\nnote: prove that the mathematical result of `left %c "
            "right` fits in %s ",
            bounds->operation, type->name);
    show_range(stream, type, 0, nl_integer_mask(type));
    fputc('\n', stream);
}

/* A typed literal tells the exact type without guessing which definition a
 * name refers to. Only repeat a plain name, so the comparison itself does
 * not run a call or move anything. */
static void show_constant_bound(FILE *stream, Writer *w, const NLSyntaxView *v)
{
    const bool commutes = v->kind == NL_SYNTAX_USIZE_ADDITION ||
                          v->kind == NL_SYNTAX_USIZE_MULTIPLICATION;
    const NLSyntaxNode *constant = v->data.equality.right;
    const NLSyntaxNode *name = v->data.equality.left;
    if (commutes && constant->view.kind == NL_SYNTAX_EXPR_NAME) {
        constant = name;
        name = v->data.equality.right;
    }
    bool negative;
    uint64_t amount;
    if (name->view.kind != NL_SYNTAX_EXPR_NAME ||
        !literal(&w->text, constant, &negative, &amount) || negative ||
        amount == 0)
        return;
    const Number *const n = number_of(&w->text, constant);
    if (!n || n->is_signed || n->bits > 64 || amount > largest(n) ||
        !arithmetic(w, v, n, false) || w->out->failed || w->used == 0)
        return;
    (void)fprintf(stream,
                  "note: check this bound on the path that evaluates the "
                  "operation. If a false condition should stop execution, "
                  "use `%.*s`\n",
                  (int)w->used - 1, w->lines);
}

void nl_diagnose_arithmetic_hint(FILE *stream, const NLSource *source,
                                 const NLRefusal *refusal)
{
    const char *const code = refusal->diagnostic.diagnostic.code;
    if (!refusal->parsed || !code || !arithmetic_precision(code))
        return;
    show_proved_ranges(stream, &refusal->diagnostic.arithmetic);
    NLSourceView all;
    const size_t length = nl_source_length(source);
    if (!nl_source_view(source, (NLSourceSpan){0, length}, &all))
        return;
    NLRefusal original = *refusal;
    original.text = (const char *)all.bytes;
    original.length = length;
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    NLParseDiagnostic ignored = {0};
    NLRepair unused = {0};
    if (nl_parser_create(source, &parser) == NL_PARSE_OK &&
        nl_parser_parse_function_unit(parser, &tree, &ignored) == NL_PARSE_OK) {
        Writer w = {.text = {&original, tree}, .out = &unused};
        for (const NLSyntaxNode *n = tree->nodes; n; n = n->owned_next) {
            const NLSyntaxView *const v = &n->view;
            if ((v->kind == NL_SYNTAX_USIZE_ADDITION ||
                 v->kind == NL_SYNTAX_USIZE_SUBTRACTION ||
                 v->kind == NL_SYNTAX_USIZE_MULTIPLICATION) &&
                same_span(v->data.equality.operator_span,
                          refusal->diagnostic.span)) {
                show_constant_bound(stream, &w, v);
                break;
            }
        }
    }
    nl_repair_clear(&unused);
    nl_syntax_tree_destroy(tree);
    nl_parser_destroy(parser);
}

/* The parser gives the right side of && and || a block without braces. */
static bool written_block(const NLSyntaxNode *n)
{
    const NLSyntaxNode *const tail =
        n->view.kind == NL_SYNTAX_BLOCK ? n->view.data.block.tail : NULL;
    return n->view.kind == NL_SYNTAX_BLOCK &&
           (!tail || n->view.data.block.items ||
            tail->view.span.start_byte > n->view.span.start_byte);
}

/* Each run that starts the statement comes to the place, and nothing that runs
 * before it can tell that a part of it ran earlier, or the other way round. An
 * assertion holds no block, and no such part either. */
static bool first_in_statement(const Text *t, NLSourceSpan at, size_t start)
{
    const bool changes = !all_quiet(t, at), lent = lends(t, at);
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next) {
        const NLSyntaxView *const v = &n->view;
        if (v->span.start_byte < start || v->span.start_byte > at.start_byte)
            continue;
        if (!inside(v->span, at)) {
            if (v->span.end_byte <= at.start_byte &&
                (!quiet(t, n) ||
                 (lent && (v->kind == NL_SYNTAX_EXPR_NAME ||
                           v->kind == NL_SYNTAX_FIELD_DESIGNATOR)) ||
                 (changes && v->kind == NL_SYNTAX_EXPR_CALL &&
                  word(t, v->data.call.callee, "read"))))
                return false;
        } else if (v->kind == NL_SYNTAX_IF) {
            if (!inside(v->data.conditional.condition->view.span, at))
                return false;
        } else if (v->kind == NL_SYNTAX_MATCH_ARM) {
            return false;
        }
    }
    return true;
}

static bool in_assertion(const Text *t, NLSourceSpan at, size_t start)
{
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next)
        if (n->view.kind == NL_SYNTAX_EXPR_CALL &&
            n->view.span.start_byte >= start && inside(n->view.span, at) &&
            word(t, n->view.data.call.callee, "assert"))
            return true;
    return false;
}

/* Writes the lines into the copy. */
static void state(Writer *w, const NLSyntaxNode *place)
{
    const size_t end = place->view.span.end_byte;
    nl_repair_edit(w->out, (NLSourceSpan){w->before, w->before}, "%s%s",
                   w->here ? "{ " : "", w->lines);
    if (w->here)
        nl_repair_edit(w->out, (NLSourceSpan){end, end}, " }");
}

/* The smallest block around the place, and the item of it that has the place.
 * What is written there runs before the place, on the same path. */
static bool statement_start(const NLSyntaxTree *tree, NLSourceSpan at,
                            size_t *start)
{
    const NLSyntaxNode *block = NULL;
    for (const NLSyntaxNode *n = tree->nodes; n; n = n->owned_next)
        if (written_block(n) && inside(n->view.span, at) &&
            (!block || inside(block->view.span, n->view.span)))
            block = n;
    if (!block)
        return false;
    for (const NLSyntaxNode *n = block->view.data.block.items; n;
         n = n->argument_next)
        if (inside(n->view.span, at)) {
            *start = n->view.span.start_byte;
            return true;
        }
    const NLSyntaxNode *const tail = block->view.data.block.tail;
    if (!tail || !inside(tail->view.span, at))
        return false;
    *start = tail->view.span.start_byte;
    return true;
}

/* A block that gives the ref of an element has no C yet. The call that takes
 * the ref first can stand in the block with it. */
static bool call_with_first(const Text *t, const NLSyntaxNode *place,
                            NLSourceSpan *at)
{
    for (const NLSyntaxNode *n = t->tree->nodes; n; n = n->owned_next)
        if (n->view.kind == NL_SYNTAX_EXPR_CALL &&
            n->view.data.call.arguments == place) {
            *at = n->view.span;
            return true;
        }
    return false;
}

static void advice(NLRepair *out, const Writer *w, const NLSyntaxNode *place,
                   const char *needed, bool widens, bool stated)
{
    nl_repair_fix(
        out, NL_FIX_BRANCH, NL_FIX_PERSON,
        w->later  ? "needed here: %s; the comparisons on the left do not "
                    "say so. Add one there, or use an if of its own"
        : w->here ? "needed here: %s; compare it in an if at this place, "
                    "not before the statement, and choose what the other "
                    "branch does"
                  : "needed here: %s; compare it in an if before this, and "
                    "choose what the other branch does",
        needed);
    if (widens)
        nl_repair_fix(out, NL_FIX_TYPE, NL_FIX_PERSON,
                      "or compute in a wider type, if larger values are valid");
    /* Before the statement, the left side of && is not known yet. */
    if ((w->later && !w->here) || !stated)
        return;
    const char *const bound =
        w->stricter ? " (or a wider bound that is enough)" : "";
    int length = (int)w->used;
    while (length && w->lines[length - 1] == ' ')
        --length;
    if (w->here) {
        char rest[2 * OPERAND];
        NLSourceSpan at = place->view.span;
        const bool element =
            place->view.kind == NL_SYNTAX_EXPR_CALL &&
            word(&w->text, place->view.data.call.callee, "element");
        if (element && !call_with_first(&w->text, place, &at))
            return;
        if (!source_words(&w->text, at, w, rest, sizeof(rest)))
            return;
        nl_repair_fix(out, NL_FIX_ASSERT, NL_FIX_PERSON,
                      "or, if other values are a mistake that must stop the "
                      "program, write in the place of this %s: "
                      "{ %.*s %s }%s",
                      element ? "element and the call around it" : "operation",
                      length, w->lines, rest, bound);
        nl_fix_edit(out, at, "{ %.*s %s }", length, w->lines, rest);
        return;
    }
    nl_repair_fix(out, NL_FIX_ASSERT, NL_FIX_PERSON,
                  "or, if other values are a mistake that must stop the "
                  "program, write before this statement: %.*s%s%s",
                  length, w->lines, bound,
                  w->move_count ? " and use the new name here" : "");
    nl_fix_edit(out, (NLSourceSpan){w->before, w->before}, "%.*s ", length,
                w->lines);
    for (size_t i = 0; i < w->move_count; ++i)
        nl_fix_edit(out, w->moved[i], "%s", w->names[i]);
}

/* The last resort: an easier operation in the place of this one. A function of
 * C can return any value of the type. */
static bool replaced(Writer *w, const NLSyntaxNode *place, const Number *type)
{
    const NLSourceSpan end = {w->text.refusal->length, w->text.refusal->length};
    const NLSyntaxView *const v = &place->view;
    const NLSyntaxNode *const first =
        v->kind == NL_SYNTAX_EXPR_CALL ? v->data.call.arguments : NULL;
    const NLSyntaxNode *const second = first ? first->argument_next : NULL;
    const NLSyntaxNode *const third = second ? second->argument_next : NULL;
    if (first) {
        const NLSourceSpan callee = v->data.call.callee;
        type = number_named(&w->text, callee);
        if (word(&w->text, callee, "copy_elements")) {
            nl_repair_edit(w->out, v->span, "unit");
            return true;
        }
        if (word(&w->text, callee, "subspan") && third) {
            nl_repair_edit(w->out, second->view.span, "usize(0)");
            nl_repair_edit(w->out, third->view.span, "usize(0)");
            return true;
        }
        if (word(&w->text, callee, "element") && second) {
            char a[OPERAND];
            if (!operand(w, first, a, sizeof(a)))
                return false;
            put(w, "assert(usize(0) < len(%s)); ", a);
            state(w, place);
            nl_repair_edit(w->out, second->view.span, "usize(0)");
            return true;
        }
    }
    if (!type)
        return false;
    nl_repair_edit(w->out, v->span, "any_value_%zu()", w->before);
    nl_repair_edit(w->out, end,
                   "\nunchecked extern(c) fn any_value_%zu() -> %s;\n",
                   w->before, type->name);
    return true;
}

static bool condition(Writer *w, const NLSyntaxNode *place, const Number *n,
                      bool strong, char *needed, size_t size, bool *widens)
{
    const NLSyntaxView *const v = &place->view;
    char a[OPERAND], b[OPERAND];
    *widens = false;
    if (v->kind == NL_SYNTAX_EXPR_CALL) {
        return call(w, v, n, needed, size, strong);
    }
    written(&w->text, v->data.equality.left, a, sizeof(a));
    written(&w->text, v->data.equality.right, b, sizeof(b));
    if (v->kind == NL_SYNTAX_USIZE_DIVISION && n->is_signed)
        (void)snprintf(needed, size,
                       "%s must not be 0, nor -1 if %s can be the least %s", b,
                       a, n->name);
    else if (v->kind == NL_SYNTAX_USIZE_DIVISION ||
             v->kind == NL_SYNTAX_USIZE_REMAINDER)
        (void)snprintf(needed, size, "%s must not be 0", b);
    else if (v->kind == NL_SYNTAX_SHIFT)
        (void)snprintf(needed, size, "%s must be below %u", b, n->bits);
    else if (v->kind == NL_SYNTAX_USIZE_SUBTRACTION && !n->is_signed)
        (void)snprintf(needed, size, "%s must be at most %s", b, a);
    else {
        *widens = n->bits < 64;
        (void)snprintf(needed, size, "%s %s %s must fit in %s", a,
                       v->kind == NL_SYNTAX_USIZE_ADDITION      ? "+"
                       : v->kind == NL_SYNTAX_USIZE_SUBTRACTION ? "-"
                                                                : "*",
                       b, n->name);
    }
    return arithmetic(w, v, n, strong);
}

static bool repair(Writer *w, const NLSyntaxNode *place, const Number *known,
                   unsigned attempt)
{
    const bool strong = attempt % 2;
    /* The type is usually told by the text. Otherwise the checker refuses a
     * wrong one in the inserted text, and the next one is tried. */
    if (known && attempt > 1)
        return attempt == 2 && replaced(w, place, known);
    if (!known && attempt / 2 >= NUMBERS)
        return false;
    const Number *const n = known ? known : &numbers[attempt / 2];
    char needed[4 * OPERAND];
    bool widens;
    if (!condition(w, place, n, strong, needed, sizeof(needed), &widens))
        return false;
    state(w, place);
    /* The same again in the words of the source. */
    NLRepair unused = {0};
    Writer words = {.text = w->text,
                    .out = &unused,
                    .human = true,
                    .end = w->end,
                    .before = w->before,
                    .here = w->here,
                    .later = w->later};
    const bool stated =
        condition(&words, place, n, strong, needed, sizeof(needed), &widens) &&
        !unused.failed;
    advice(w->out, &words, place, needed, widens, stated);
    nl_repair_clear(&unused);
    return true;
}

bool nl_diagnose_proof(const NLRefusal *refusal, unsigned attempt,
                       NLRepair *out)
{
    const NLSourceSpan at = refusal->diagnostic.span;
    NLSource *source = NULL;
    NLParser *parser = NULL;
    NLSyntaxTree *tree = NULL;
    NLParseDiagnostic ignored = {0};
    bool found = false;
    if (!refusal->parsed || !asked(refusal->diagnostic.diagnostic.code))
        return false;
    if (nl_source_create(refusal->text, refusal->length, "copy", &source) ==
            NL_SOURCE_OK &&
        nl_parser_create(source, &parser) == NL_PARSE_OK &&
        nl_parser_parse_function_unit(parser, &tree, &ignored) == NL_PARSE_OK) {
        Writer w = {.text = {refusal, tree}, .out = out};
        const NLSyntaxNode *place = NULL;
        const bool raw =
            !strcmp(refusal->diagnostic.diagnostic.code, "RAW-BOUNDS");
        for (const NLSyntaxNode *n = tree->nodes; n && !place;
             n = n->owned_next) {
            const NLSourceSpan span =
                operation(&n->view) ? n->view.data.equality.operator_span
                : n->view.kind == NL_SYNTAX_EXPR_CALL ? n->view.span
                                                      : (NLSourceSpan){0};
            if (span.end_byte && same_span(span, at))
                place = n;
            /* The place of a raw range is that of an offset. */
            if (raw && n->view.kind == NL_SYNTAX_EXPR_CALL)
                for (const NLSyntaxNode *a = n->view.data.call.arguments; a;
                     a = a->argument_next)
                    if (same_span(a->view.span, at) &&
                        (word(&w.text, n->view.data.call.callee,
                              "copy_raw_bytes") ||
                         word(&w.text, n->view.data.call.callee,
                              "storage_write_byte") ||
                         word(&w.text, n->view.data.call.callee,
                              "storage_read_byte")))
                        place = n;
        }
        if (place && statement_start(tree, place->view.span, &w.before)) {
            for (const NLSyntaxNode *n = tree->nodes; n; n = n->owned_next)
                w.later |= n->view.kind == NL_SYNTAX_LOGICAL_IF &&
                           n->view.span.start_byte >= w.before &&
                           inside(n->view.span, place->view.span) &&
                           n->view.data.conditional.logical_operator.end_byte <=
                               place->view.span.start_byte;
            const NLSourceSpan whole = place->view.span;
            w.end = whole.end_byte;
            w.here = !in_assertion(&w.text, whole, w.before) &&
                     (w.later || !first_in_statement(&w.text, whole, w.before));
            if (w.here)
                w.before = whole.start_byte;
            const NLSyntaxNode *const of =
                place->view.kind != NL_SYNTAX_EXPR_CALL
                    ? place
                    : place->view.data.call.arguments;
            const Number *known = number_of(&w.text, of);
            if (place->view.kind == NL_SYNTAX_EXPR_CALL &&
                !number_named(&w.text, place->view.data.call.callee))
                known = &numbers[0];
            found = repair(&w, place, known, attempt);
        }
    }
    nl_syntax_tree_destroy(tree);
    nl_parser_destroy(parser);
    nl_source_destroy(source);
    return found;
}
