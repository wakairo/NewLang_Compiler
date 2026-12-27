#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include "diagnose.h"

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The text is refused, so there is no tree of it. This reads tokens only, also
 * those that the lexer of the language does not have. */
typedef enum {
    WORD,
    NUMBER,
    PUNCTUATION,
    CHARACTER,
    STRING,
    COMMENT,
    END
} TokenKind;

typedef struct {
    size_t start, end;
    size_t match; /* the other bracket, or NONE */
    TokenKind kind;
} Token;

#define NONE SIZE_MAX

/* A change of the refused text, as small edits in order: what they leave in
 * place keeps its position, so that errors inside it can still be shown. */
typedef struct {
    NLEdit *edits; /* owned */
    size_t count;
    NLSourceSpan whole; /* what a reader should see changed as one */
    NLFixTrust trust;
    const char *kind;
    const char *hint; /* words of its own, or NULL */
    bool removes;     /* it leaves something out, so facts may miss later */
} Draft;

typedef struct {
    const char *text;
    size_t length;
    Token *tokens;
    size_t count; /* without the END after them */
    Draft *out;
    size_t capacity;
    bool failed;
} Repairer;

static void draft_clear(Draft *draft)
{
    for (size_t i = 0; i < draft->count; ++i)
        free(draft->edits[i].text);
    free(draft->edits);
    *draft = (Draft){0};
}

static bool letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

static bool digit(char c)
{
    return c >= '0' && c <= '9';
}

/* After the quote that starts at i; a line ends an unfinished one. */
static size_t quoted(const char *text, size_t length, size_t i)
{
    const char quote = text[i++];
    while (i < length && text[i] != quote && text[i] != '\n')
        i += text[i] == '\\' && i + 1 < length ? 2 : 1;
    return i < length && text[i] == quote ? i + 1 : i;
}

static bool read_tokens(Repairer *r)
{
    const char *const s = r->text;
    const size_t n = r->length;
    size_t open = NONE; /* the brackets that wait, linked through match */
    if (n >= SIZE_MAX / sizeof(Token) - 1 ||
        !(r->tokens = malloc((n + 1) * sizeof(Token))))
        return false;
    for (size_t i = 0; i < n;) {
        if (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r') {
            ++i;
            continue;
        }
        if (s[i] == '/' && i + 1 < n && s[i + 1] == '/') {
            while (i < n && s[i] != '\n')
                ++i;
            continue;
        }
        Token t = {.start = i, .match = NONE, .kind = PUNCTUATION};
        if (letter(s[i]) || digit(s[i])) {
            t.kind = digit(s[i]) ? NUMBER : WORD;
            while (i < n && (letter(s[i]) || digit(s[i])))
                ++i;
        } else if (s[i] == '\'' || s[i] == '"') {
            t.kind = s[i] == '"' ? STRING : CHARACTER;
            i = quoted(s, n, i);
        } else if (s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
            t.kind = COMMENT;
            for (i += 2;
                 i < n && !(s[i - 1] == '*' && s[i] == '/' && i > t.start + 2);)
                ++i;
            i += i < n;
        } else {
            const size_t self = r->count;
            if (strchr("([{", s[i]) && s[i]) {
                t.match = open;
                open = self;
            } else if (strchr(")]}", s[i]) && s[i]) {
                const char before = s[i] == ')' ? '(' : s[i] == ']' ? '[' : '{';
                /* A bracket of another kind stays without a partner. */
                while (open != NONE && s[r->tokens[open].start] != before &&
                       before == '{') {
                    const size_t outer = r->tokens[open].match;
                    r->tokens[open].match = NONE;
                    open = outer;
                }
                if (open != NONE && s[r->tokens[open].start] == before) {
                    const size_t outer = r->tokens[open].match;
                    r->tokens[open].match = self;
                    t.match = open;
                    open = outer;
                }
            }
            ++i;
        }
        t.end = i;
        r->tokens[r->count++] = t;
    }
    while (open != NONE) {
        const size_t outer = r->tokens[open].match;
        r->tokens[open].match = NONE;
        open = outer;
    }
    r->tokens[r->count] = (Token){n, n, NONE, END};
    return true;
}

static bool is(const Repairer *r, size_t i, const char *spelling)
{
    if (i >= r->count)
        return false;
    const Token t = r->tokens[i];
    const size_t length = strlen(spelling);
    return t.end - t.start == length &&
           memcmp(r->text + t.start, spelling, length) == 0;
}

static bool any(const Repairer *r, size_t i, const char *const *spellings)
{
    for (; *spellings; ++spellings)
        if (is(r, i, *spellings))
            return true;
    return false;
}

static bool same(const Repairer *r, size_t a, size_t b)
{
    const Token x = r->tokens[a], y = r->tokens[b];
    return x.end - x.start == y.end - y.start &&
           memcmp(r->text + x.start, r->text + y.start, x.end - x.start) == 0;
}

static bool word(const Repairer *r, size_t i)
{
    return i < r->count && r->tokens[i].kind == WORD;
}

/* The two marks stand together, as in == and ::. */
static bool pair(const Repairer *r, size_t i, const char *spelling)
{
    const char one[] = {spelling[0], '\0'}, two[] = {spelling[1], '\0'};
    return is(r, i, one) && is(r, i + 1, two) &&
           r->tokens[i].end == r->tokens[i + 1].start;
}

/* One edit, after those before it in the text. */
static void edit(Repairer *r, size_t start, size_t end, const char *format, ...)
{
    Draft *const out = r->out;
    va_list arguments;
    va_start(arguments, format);
    const int length = vsnprintf(NULL, 0, format, arguments);
    va_end(arguments);
    if (r->failed || length < 0 || end < start ||
        (out->count && out->edits[out->count - 1].at.end_byte > start)) {
        r->failed = true;
        return;
    }
    if (out->count == r->capacity) {
        const size_t capacity = r->capacity ? 2 * r->capacity : 8;
        NLEdit *const grown =
            realloc(out->edits, capacity * sizeof(*out->edits));
        if (!grown) {
            r->failed = true;
            return;
        }
        out->edits = grown;
        r->capacity = capacity;
    }
    char *const text = malloc((size_t)length + 1);
    if (!text) {
        r->failed = true;
        return;
    }
    va_start(arguments, format);
    (void)vsnprintf(text, (size_t)length + 1, format, arguments);
    va_end(arguments);
    out->edits[out->count++] = (NLEdit){{start, end}, text};
}

static bool done(Repairer *r, NLFixTrust trust, const char *kind)
{
    Draft *const out = r->out;
    if (r->failed || !out->count)
        return false;
    out->trust = trust;
    out->kind = kind;
    if (!out->whole.end_byte)
        out->whole = (NLSourceSpan){out->edits[0].at.start_byte,
                                    out->edits[out->count - 1].at.end_byte};
    return true;
}

static bool leave_out(Repairer *r, size_t first, size_t last, const char *kind,
                      const char *hint)
{
    edit(r, r->tokens[first].start, r->tokens[last].end, "%s", "");
    r->out->hint = hint;
    r->out->removes = true;
    return done(r, NL_FIX_PERSON, kind);
}

#define TEXT(r, a, b)                                                          \
    (int)((r)->tokens[b].end - (r)->tokens[a].start),                          \
        (r)->text + (r)->tokens[a].start

/* ------------------------------------------------------------------------- */
/* Where things begin and end. */

static const char *const keywords[] = {
    "let",    "return", "break", "continue", "else",    "fn",
    "struct", "sum",    "while", "for",      "mut",     "do",
    "const",  "static", "enum",  "switch",   "typedef", NULL};
static const char *const numbers[] = {"usize", "u8",  "u16", "u32", "u64",
                                      "isize", "i8",  "i16", "i32", "i64",
                                      "m8",    "m16", "m32", "m64", NULL};

/* The < > after a name, if they hold types; NONE otherwise. */
static size_t type_list_end(const Repairer *r, size_t i)
{
    size_t depth = 0;
    for (; i < r->count; ++i) {
        if (is(r, i, "<"))
            ++depth;
        else if (is(r, i, ">")) {
            if (!--depth)
                return i;
        } else if (!word(r, i) && !is(r, i, ","))
            return NONE;
    }
    return NONE;
}

static size_t type_end(const Repairer *r, size_t i)
{
    if (!word(r, i))
        return NONE;
    return is(r, i + 1, "<") ? type_list_end(r, i + 1) : i;
}

/* The last token of an if with all of its arms, also with else if. */
static size_t if_end(const Repairer *r, size_t i)
{
    for (;;) {
        if (!is(r, i, "if") || !is(r, i + 1, "(") ||
            r->tokens[i + 1].match == NONE)
            return NONE;
        i = r->tokens[i + 1].match + 1;
        if (!is(r, i, "{") || r->tokens[i].match == NONE)
            return NONE;
        i = r->tokens[i].match;
        if (!is(r, i + 1, "else"))
            return i;
        if (is(r, i + 2, "{"))
            return r->tokens[i + 2].match;
        i += 2;
    }
}

static bool upper(const Repairer *r, size_t i)
{
    const char c = r->text[r->tokens[i].start];
    return c >= 'A' && c <= 'Z';
}

/* The last token of an operand without a sign; NONE if none starts here. */
static size_t operand_end(const Repairer *r, size_t i)
{
    size_t end = i;
    if (i >= r->count || any(r, i, keywords))
        return NONE;
    if (is(r, i, "if")) {
        end = if_end(r, i);
    } else if (is(r, i, "match") || is(r, i, "loop")) {
        for (++i; i < r->count && !is(r, i, "{"); ++i)
            if ((is(r, i, "(") || is(r, i, "[")) &&
                (i = r->tokens[i].match) == NONE)
                return NONE;
        end = r->tokens[i].match;
    } else if (is(r, i, "{") || is(r, i, "(")) {
        end = r->tokens[i].match;
    } else if (word(r, i)) {
        if (is(r, i, "unchecked") && word(r, i + 1))
            return operand_end(r, i + 1);
        const size_t types = type_end(r, i);
        if (types != NONE && types != i &&
            (is(r, types + 1, "(") || is(r, types + 1, "{") ||
             pair(r, types + 1, "::")))
            end = types;
        if (pair(r, end + 1, "::") && word(r, end + 3))
            end += 3;
        if (is(r, end + 1, "(")) {
            const bool loan =
                is(r, end, "loan_read") || is(r, end, "loan_write");
            end = r->tokens[end + 1].match;
            if (end != NONE && loan && is(r, end + 1, "{"))
                end = r->tokens[end + 1].match;
        } else if (is(r, end + 1, "{") && upper(r, i) &&
                   !(i && is(r, i - 1, "match"))) {
            end = r->tokens[end + 1].match;
        }
    } else if (r->tokens[i].kind == PUNCTUATION ||
               r->tokens[i].kind == COMMENT) {
        return NONE;
    }
    while (end != NONE) {
        if ((is(r, end + 1, "@") || is(r, end + 1, ".")) && word(r, end + 2)) {
            end += 2;
            if (is(r, end + 1, "("))
                end = r->tokens[end + 1].match;
        } else if (is(r, end + 1, "[")) {
            end = r->tokens[end + 1].match;
        } else if (is(r, end + 1, "as") && type_end(r, end + 2) != NONE) {
            end = type_end(r, end + 2);
        } else {
            break;
        }
    }
    return end;
}

/* The first token of a name with what follows it, which ends at i. */
static size_t receiver_start(const Repairer *r, size_t i)
{
    for (;;) {
        if (is(r, i, ")") || is(r, i, "]")) {
            i = r->tokens[i].match;
            if (i == NONE || !i)
                return NONE;
            if (!word(r, i - 1) && !is(r, i - 1, ")") && !is(r, i - 1, "]"))
                return is(r, i, "(") ? i : NONE;
            --i;
        } else if (word(r, i) ||
                   (i < r->count && r->tokens[i].kind == NUMBER)) {
            if (i > 1 && (is(r, i - 1, "@") || is(r, i - 1, ".")))
                i -= 2;
            else
                return i;
        } else {
            return NONE;
        }
    }
}

/* The first token of the statement around i. */
static size_t statement_start(const Repairer *r, size_t i)
{
    while (i) {
        const size_t p = i - 1;
        if (is(r, p, ";") || is(r, p, "{"))
            return i;
        if (is(r, p, "}") && !is(r, i, "else")) {
            if (r->tokens[p].match == NONE)
                return i;
            /* A block ends a statement unless an operator goes on. */
            if (word(r, i) && !is(r, i, "as"))
                return i;
        }
        if (is(r, p, ")") || is(r, p, "]") || is(r, p, "}")) {
            if (r->tokens[p].match == NONE)
                return i;
            i = r->tokens[p].match;
        } else {
            i = p;
        }
    }
    return i;
}

/* The ; of the statement that goes on at i, or the bracket that closes the
 * block after it. */
static size_t statement_end(const Repairer *r, size_t i)
{
    for (; i < r->count; ++i) {
        if (is(r, i, ";") || is(r, i, "}") || is(r, i, ")") || is(r, i, "]"))
            return i;
        if (r->tokens[i].match != NONE && r->tokens[i].match > i)
            i = r->tokens[i].match;
    }
    return r->count;
}

/* The word fn of the function around i, or NONE. */
static size_t function_start(const Repairer *r, size_t i)
{
    for (++i; i--;)
        if (is(r, i, "fn"))
            return i;
        else if (is(r, i, "struct") || is(r, i, "sum"))
            return NONE;
    return NONE;
}

/* The type of the result of the function around i. */
static bool result_type(const Repairer *r, size_t i, size_t *first,
                        size_t *last)
{
    i = function_start(r, i);
    if (i == NONE || !is(r, i + 2, "(") || r->tokens[i + 2].match == NONE)
        return false;
    i = r->tokens[i + 2].match + 1;
    if (!pair(r, i, "->"))
        return false;
    *first = i + 2;
    *last = type_end(r, i + 2);
    return *last != NONE;
}

/* A name that the text does not have. */
static void fresh_name(const Repairer *r, char name[32])
{
    for (unsigned n = 1; n < 1000; ++n) {
        (void)snprintf(name, 32, "part%u", n);
        size_t i = 0;
        while (i < r->count && !is(r, i, name))
            ++i;
        if (i == r->count)
            return;
    }
}

/* ------------------------------------------------------------------------- */
/* Expressions with more operators than one. They are read with the ranks of C,
 * and the inner ones get braces. */

typedef enum {
    OPERAND,
    GROUP, /* ( e ) */
    NOT,
    BINARY
} NodeKind;

typedef struct {
    NodeKind kind;
    size_t first, last; /* tokens */
    size_t op;          /* of BINARY and NOT */
    unsigned rank;
    int left, right;
} Node;

enum {
    MAX_NODES = 256,
    RANK_OR = 1,
    RANK_AND,
    RANK_EQUAL,
    RANK_ORDER,
    RANK_SHIFT,
    RANK_ADD,
    RANK_MULTIPLY
};

typedef struct {
    Node nodes[MAX_NODES];
    int count;
} Tree;

static unsigned operator_rank(const Repairer *r, size_t i, size_t *length)
{
    static const struct {
        const char *spelling;
        unsigned rank;
    } operators[] = {
        {"||", RANK_OR},      {"&&", RANK_AND},     {"==", RANK_EQUAL},
        {"!=", RANK_EQUAL},   {"<=", RANK_ORDER},   {">=", RANK_ORDER},
        {"<<", RANK_SHIFT},   {">>", RANK_SHIFT},   {"<", RANK_ORDER},
        {">", RANK_ORDER},    {"+", RANK_ADD},      {"-", RANK_ADD},
        {"*", RANK_MULTIPLY}, {"/", RANK_MULTIPLY}, {"%", RANK_MULTIPLY}};
    for (size_t k = 0; k < sizeof(operators) / sizeof(*operators); ++k) {
        *length = strlen(operators[k].spelling);
        if (*length == 2 ? pair(r, i, operators[k].spelling)
                         : is(r, i, operators[k].spelling)) {
            /* += and the like assign. */
            if (*length == 1 && pair(r, i + 1, "==") == false &&
                is(r, i + 1, "=") && r->tokens[i].end == r->tokens[i + 1].start)
                return 0;
            return operators[k].rank;
        }
    }
    return 0;
}

static int new_node(Tree *tree, Node node)
{
    if (tree->count == MAX_NODES)
        return -1;
    tree->nodes[tree->count] = node;
    return tree->count++;
}

static int read_expression(const Repairer *r, Tree *tree, size_t i,
                           unsigned rank);

static int read_unary(const Repairer *r, Tree *tree, size_t i)
{
    if (is(r, i, "!")) {
        const int child = read_unary(r, tree, i + 1);
        return child < 0
                   ? -1
                   : new_node(tree, (Node){.kind = NOT,
                                           .first = i,
                                           .last = tree->nodes[child].last,
                                           .op = i,
                                           .left = child});
    }
    const size_t end = operand_end(r, i);
    if (end == NONE || end >= r->count)
        return -1;
    if (is(r, i, "(") && end == r->tokens[i].match) {
        const int child = read_expression(r, tree, i + 1, RANK_OR);
        if (child < 0 || tree->nodes[child].last + 1 != end)
            return -1;
        return new_node(
            tree,
            (Node){.kind = GROUP, .first = i, .last = end, .left = child});
    }
    return new_node(tree, (Node){.kind = OPERAND, .first = i, .last = end});
}

static int read_expression(const Repairer *r, Tree *tree, size_t i,
                           unsigned rank)
{
    int left = read_unary(r, tree, i);
    while (left >= 0) {
        size_t length;
        const size_t op = tree->nodes[left].last + 1;
        const unsigned next = operator_rank(r, op, &length);
        if (!next || next < rank)
            break;
        const int right = read_expression(r, tree, op + length, next + 1);
        if (right < 0)
            return -1;
        left = new_node(tree, (Node){.kind = BINARY,
                                     .first = tree->nodes[left].first,
                                     .last = tree->nodes[right].last,
                                     .op = op,
                                     .rank = next,
                                     .left = left,
                                     .right = right});
    }
    return left;
}

/* Whether the token is written by the tree itself, not inside an operand. */
static bool tree_has(const Tree *tree, int root, size_t token)
{
    for (int i = 0; i < tree->count; ++i) {
        const Node *const n = &tree->nodes[i];
        if ((n->kind == BINARY && (token == n->op || token == n->op + 1) &&
             token < tree->nodes[n->right].first) ||
            (n->kind == NOT && token == n->op) ||
            (n->kind == GROUP && (token == n->first || token == n->last)))
            return i <= root;
    }
    return false;
}

/* What the new text takes over from the old one, in order. The words between
 * two such parts are one edit. */
typedef struct {
    Repairer *r;
    const Tree *tree;
    size_t at; /* the old text is taken over up to here */
    char added[256];
    size_t added_length;
    size_t hoist; /* the token assert, or NONE */
    char *hoisted;
    size_t hoisted_length;
    unsigned names;
} Writer;

static void add_text(Writer *w, const char *text)
{
    const size_t length = strlen(text);
    if (length >= sizeof(w->added) - w->added_length) {
        w->r->failed = true;
        return;
    }
    memcpy(w->added + w->added_length, text, length + 1);
    w->added_length += length;
}

static void take_over(Writer *w, size_t start, size_t end)
{
    if (w->added_length || start != w->at) {
        /* A comment there would be lost. */
        for (size_t i = w->at; i + 1 < start; ++i)
            if (w->r->text[i] == '/' && w->r->text[i + 1] == '/')
                w->r->failed = true;
        edit(w->r, w->at, start, "%s", w->added);
        w->added_length = 0;
        w->added[0] = '\0';
    }
    w->at = end;
}

static int inside(const Tree *tree, int n)
{
    while (tree->nodes[n].kind == GROUP)
        n = tree->nodes[n].left;
    return n;
}

/* 1: true, 0: false, -1: another operand. */
static int truth(const Writer *w, int n)
{
    const Node *const node = &w->tree->nodes[inside(w->tree, n)];
    if (node->kind != OPERAND || node->first != node->last)
        return -1;
    return is(w->r, node->first, "true")    ? 1
           : is(w->r, node->first, "false") ? 0
                                            : -1;
}

/* The node that decides the value, without ( ), !, == true and the like. Each
 * of those that turns the answer turns `negate`. */
static int deciding(const Writer *w, int n, bool *negate)
{
    for (;;) {
        n = inside(w->tree, n);
        const Node *const node = &w->tree->nodes[n];
        if (node->kind == NOT) {
            *negate = !*negate;
            n = node->left;
            continue;
        }
        if (node->kind != BINARY || node->rank != RANK_EQUAL)
            return n;
        const int left = truth(w, node->left), right = truth(w, node->right);
        if (left < 0 && right < 0)
            return n;
        const bool value = left >= 0 ? left : right;
        *negate ^= is(w->r, node->op, "!") ^ !value;
        n = left >= 0 ? node->right : node->left;
    }
}

static bool compares(const Node *node)
{
    return node->kind == BINARY &&
           (node->rank == RANK_EQUAL || node->rank == RANK_ORDER);
}

/* The operator with the opposite answer. */
static const char *opposite(const Repairer *r, size_t op)
{
    return pair(r, op, "==")   ? "!="
           : pair(r, op, "!=") ? "=="
           : pair(r, op, "<=") ? ">"
           : pair(r, op, ">=") ? "<"
           : is(r, op, "<")    ? ">="
                               : "<=";
}

static void write_node(Writer *w, int n, bool negate)
{
    const Tree *const tree = w->tree;
    const Repairer *const r = w->r;
    n = deciding(w, n, &negate);
    const Node *const node = &tree->nodes[n];
    if (negate && !compares(node)) {
        add_text(w, "if (");
        write_node(w, n, false);
        add_text(w, ") { false } else { true }");
        return;
    }
    if (node->kind == OPERAND) {
        take_over(w, r->tokens[node->first].start, r->tokens[node->last].end);
        return;
    }
    const bool logical = node->rank <= RANK_AND;
    for (int k = 0; k < 2; ++k) {
        bool turned = false;
        const int n_side = deciding(w, k ? node->right : node->left, &turned);
        const Node *const side = &tree->nodes[n_side];
        const bool chain = k == 0 && !turned && logical &&
                           side->kind == BINARY && side->rank == node->rank;
        const bool plain = side->kind == OPERAND && !turned;
        const bool braces = !plain && !chain && !(logical && compares(side));
        if (braces)
            add_text(w, "{ ");
        write_node(w, n_side, turned);
        if (braces)
            add_text(w, " }");
        if (k == 0) {
            const size_t start = r->tokens[tree->nodes[node->left].last].end;
            const size_t end = r->tokens[tree->nodes[node->right].first].start;
            if (negate) {
                add_text(w, " ");
                add_text(w, opposite(r, node->op));
                add_text(w, " ");
            } else {
                take_over(w, start, end);
            }
        }
    }
}

/* assert takes comparisons of names. Everything else gets a name before it. */
static bool simple_term(const Repairer *r, const Node *node)
{
    if (node->kind != OPERAND)
        return false;
    if (node->first == node->last)
        return true;
    if (any(r, node->first, numbers) && is(r, node->first + 1, "(") &&
        node->last == node->first + 3)
        return true;
    for (size_t i = node->first; i <= node->last; ++i)
        if (!word(r, i) && !is(r, i, "@"))
            return false;
    return true;
}

/* The bytes of a part of the text with the edits that rewrite it. */
static char *rewritten(Repairer *r, const Tree *tree, int n)
{
    Draft inner = {0};
    Repairer part = *r;
    part.out = &inner;
    part.capacity = 0;
    const size_t start = r->tokens[tree->nodes[n].first].start;
    const size_t end = r->tokens[tree->nodes[n].last].end;
    Writer w = {.r = &part, .tree = tree, .at = start, .hoist = NONE};
    write_node(&w, n, false);
    take_over(&w, end, end);
    char *text = NULL;
    size_t length = 0;
    FILE *const stream = part.failed ? NULL : open_memstream(&text, &length);
    if (stream) {
        size_t at = start;
        for (size_t i = 0; i < inner.count; ++i) {
            (void)fwrite(r->text + at, 1, inner.edits[i].at.start_byte - at,
                         stream);
            (void)fputs(inner.edits[i].text, stream);
            at = inner.edits[i].at.end_byte;
        }
        (void)fwrite(r->text + at, 1, end - at, stream);
        const bool ok = !ferror(stream);
        if (fclose(stream) != 0 || !ok) {
            free(text);
            text = NULL;
        }
    }
    draft_clear(&inner);
    if (!text)
        r->failed = true;
    return text;
}

/* Collects the parts of an assert that need a name, from left to right. */
static size_t named_parts(const Repairer *r, const Tree *tree, int n,
                          int parts[], size_t count, size_t capacity)
{
    n = inside(tree, n);
    const Node *const node = &tree->nodes[n];
    if (node->kind == BINARY && node->rank <= RANK_ORDER) {
        count = named_parts(r, tree, node->left, parts, count, capacity);
        return named_parts(r, tree, node->right, parts, count, capacity);
    }
    if (!simple_term(r, node) && count < capacity)
        parts[count++] = n;
    return count;
}

static bool name_parts(Repairer *r, const Tree *tree, int root,
                       size_t assertion)
{
    enum {
        MAX_PARTS = 8
    };
    int parts[MAX_PARTS];
    const size_t count = named_parts(r, tree, root, parts, 0, MAX_PARTS);
    char names[MAX_PARTS][32];
    char *lets = NULL;
    size_t length = 0;
    if (!count || statement_start(r, assertion) != assertion ||
        r->tokens[assertion + 1].match == NONE)
        return false;
    FILE *const stream = open_memstream(&lets, &length);
    if (!stream)
        return false;
    char name[32] = "";
    fresh_name(r, name);
    const unsigned first = (unsigned)strtoul(name + 4, NULL, 10);
    for (size_t i = 0; i < count; ++i) {
        (void)snprintf(names[i], sizeof(names[i]), "part%zu", first + i);
        char *const text = rewritten(r, tree, parts[i]);
        if (text)
            (void)fprintf(stream, "let %s = %s; ", names[i], text);
        free(text);
    }
    if (fclose(stream) != 0)
        r->failed = true;
    if (lets)
        edit(r, r->tokens[assertion].start, r->tokens[assertion].start, "%s",
             lets);
    free(lets);
    for (size_t i = 0; i < count; ++i) {
        /* With the ( ) around it. */
        size_t a = tree->nodes[parts[i]].first, b = tree->nodes[parts[i]].last;
        while (a > assertion + 2 && is(r, a - 1, "(") &&
               r->tokens[a - 1].match == b + 1) {
            --a;
            ++b;
        }
        edit(r, r->tokens[a].start, r->tokens[b].end, "%s", names[i]);
    }
    r->out->whole =
        (NLSourceSpan){r->tokens[assertion].start,
                       r->tokens[r->tokens[assertion + 1].match].end};
    return done(r, NL_FIX_LIKELY, "name-assert-part");
}

/* Only one operator stands in an expression, ( ) do not group, there is no !,
 * and == does not compare bool. */
static bool operators(Repairer *r, size_t token)
{
    static const char *const before[] = {"(", ",", "{",      ";",     "=", ":",
                                         "|", "}", "return", "break", NULL};
    const size_t function = function_start(r, token);
    if (function == NONE)
        return false;
    Tree *const tree = malloc(sizeof(*tree));
    if (!tree)
        return false;
    bool ok = false;
    for (size_t i = function + 1; !ok && i <= token; ++i) {
        if (!any(r, i - 1, before))
            continue;
        tree->count = 0;
        const int root = read_expression(r, tree, i, RANK_OR);
        if (root < 0 || tree->nodes[root].last < token ||
            !tree_has(tree, root, token))
            continue;
        if (i >= 2 && is(r, i - 2, "assert") && is(r, i - 1, "(") &&
            name_parts(r, tree, root, i - 2)) {
            ok = true;
            break;
        }
        if (r->failed)
            break;
        const size_t start = r->tokens[i].start;
        const size_t end = r->tokens[tree->nodes[root].last].end;
        Writer w = {.r = r, .tree = tree, .at = start, .hoist = NONE};
        write_node(&w, root, false);
        take_over(&w, end, end);
        r->out->whole = (NLSourceSpan){start, end};
        /* The ranks of C are what the author most likely had in mind. */
        ok = done(r, NL_FIX_LIKELY, "one-operator");
        break;
    }
    free(tree);
    return ok;
}

/* ------------------------------------------------------------------------- */
/* Names. */

static size_t spelling_distance(const char *a, size_t n, const char *b,
                                size_t m)
{
    enum {
        MAX = 40
    };
    size_t rows[3][MAX + 1];
    if (n > MAX || m > MAX)
        return MAX;
    for (size_t j = 0; j <= m; ++j)
        rows[0][j] = j;
    for (size_t i = 1; i <= n; ++i) {
        size_t *const row = rows[i % 3], *const up = rows[(i + 2) % 3],
                      *const upper_row = rows[(i + 1) % 3];
        row[0] = i;
        for (size_t j = 1; j <= m; ++j) {
            const char c = a[i - 1], d = b[j - 1];
            size_t best = up[j - 1] + (c != d);
            if (up[j] + 1 < best)
                best = up[j] + 1;
            if (row[j - 1] + 1 < best)
                best = row[j - 1] + 1;
            /* Two letters in the wrong order are one slip. */
            if (i > 1 && j > 1 && c == b[j - 2] && d == a[i - 2] &&
                upper_row[j - 2] + 1 < best)
                best = upper_row[j - 2] + 1;
            row[j] = best;
        }
    }
    return rows[n % 3][m];
}

static size_t distance(const Repairer *r, size_t a, size_t b)
{
    const Token x = r->tokens[a], y = r->tokens[b];
    return spelling_distance(r->text + x.start, x.end - x.start,
                             r->text + y.start, y.end - y.start);
}

typedef enum {
    A_VALUE,
    A_FUNCTION,
    A_TYPE,
    A_FIELD,
    A_VARIANT
} NameKind;

/* Whether the word at i declares such a name. */
static bool declares(const Repairer *r, size_t i, NameKind kind)
{
    if (!word(r, i) || !i)
        return false;
    switch (kind) {
    case A_VALUE:
        return is(r, i - 1, "let") ||
               (is(r, i + 1, ":") && !is(r, i + 2, ":") &&
                (is(r, i - 1, "(") || is(r, i - 1, ",") ||
                 is(r, i - 1, "nonnull"))) ||
               (is(r, i + 1, "=") && !pair(r, i + 1, "==") &&
                (is(r, i - 1, "(") || is(r, i - 1, ","))) ||
               (is(r, i - 1, "|") && is(r, i + 1, "|")) ||
               (is(r, i - 1, "(") && is(r, i + 1, ")") && pair(r, i + 2, "=>"));
    case A_FUNCTION:
        return is(r, i - 1, "fn");
    case A_TYPE:
        return is(r, i - 1, "struct") || is(r, i - 1, "sum");
    case A_FIELD:
        return is(r, i + 1, ":") && !is(r, i + 2, ":") &&
               (is(r, i - 1, "{") || is(r, i - 1, ","));
    default:
        return upper(r, i) && (is(r, i - 1, "{") || is(r, i - 1, ","));
    }
}

static const char *const operations[] = {"read",         "store",
                                         "replace",      "swap",
                                         "take",         "len",
                                         "element",      "subspan",
                                         "array_span",   "loan_read",
                                         "loan_write",   "copy_elements",
                                         "release_heap", "try_heap_array",
                                         "assert",       NULL};

/* The only declared name that is a slip away; NONE if there is none, or if two
 * are equally near. */
static size_t near_name(const Repairer *r, size_t token, NameKind kind)
{
    const size_t length = r->tokens[token].end - r->tokens[token].start;
    size_t limit = length < 3 ? 0 : length < 8 ? 1 : 2, found = NONE;
    size_t first = 0, last = r->count;
    if (kind == A_VALUE) {
        first = function_start(r, token);
        last = token;
        if (first == NONE)
            return NONE;
    }
    for (size_t i = first; i < last; ++i) {
        if (i == token || !declares(r, i, kind) ||
            (found != NONE && same(r, i, found)))
            continue;
        const size_t d = distance(r, token, i);
        if (d == 0 || d > limit)
            continue;
        if (found != NONE && distance(r, token, found) == d)
            return NONE;
        found = i;
        limit = d;
    }
    return found;
}

static bool rename_to_near(Repairer *r, size_t token, NameKind kind)
{
    const size_t found = near_name(r, token, kind);
    if (found == NONE) {
        const Token t = r->tokens[token];
        for (size_t i = 0; kind == A_FUNCTION && operations[i]; ++i)
            if (t.end - t.start > 3 &&
                spelling_distance(r->text + t.start, t.end - t.start,
                                  operations[i], strlen(operations[i])) == 1) {
                edit(r, t.start, t.end, "%s", operations[i]);
                return done(r, NL_FIX_LIKELY, "near-name");
            }
        return false;
    }
    edit(r, r->tokens[token].start, r->tokens[token].end, "%.*s",
         TEXT(r, found, found));
    return done(r, NL_FIX_LIKELY, "near-name");
}

static bool type_name(Repairer *r, size_t token)
{
    static const char *const names[][2] = {
        {"int", "i32"},      {"int8_t", "i8"},    {"int16_t", "i16"},
        {"int32_t", "i32"},  {"int64_t", "i64"},  {"uint8_t", "u8"},
        {"uint16_t", "u16"}, {"uint32_t", "u32"}, {"uint64_t", "u64"},
        {"size_t", "usize"}, {"char", "u8"},      {"void", "unit"},
        {"unsigned", "u32"}, {"long", "i64"},     {"short", "i16"},
        {"boolean", "bool"}, {"Unit", "unit"},    {"uint", "u32"}};
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i)
        if (is(r, token, names[i][0])) {
            edit(r, r->tokens[token].start, r->tokens[token].end, "%s",
                 names[i][1]);
            return done(r, NL_FIX_LIKELY, "type-name");
        }
    static const char *const core[] = {"bool", "byte", "u8",   "u16",
                                       "u32",  "u64",  "i8",   "i16",
                                       "i32",  "i64",  "unit", "usize"};
    const Token t = r->tokens[token];
    for (size_t i = 0; i < sizeof(core) / sizeof(*core); ++i) {
        size_t k = 0;
        while (core[i][k] && t.start + k < t.end &&
               (r->text[t.start + k] | ' ') == core[i][k])
            ++k;
        if (!core[i][k] && t.start + k == t.end) {
            edit(r, t.start, t.end, "%s", core[i]);
            return done(r, NL_FIX_LIKELY, "type-name");
        }
    }
    return rename_to_near(r, token, A_TYPE);
}

/* None, Some, Ok and Err need their type; the result of the function often
 * has it. */
static bool constructor(Repairer *r, size_t token)
{
    const bool option = is(r, token, "None") || is(r, token, "Some");
    const bool outcome = is(r, token, "Ok") || is(r, token, "Err");
    size_t first, last;
    if ((!option && !outcome) || !result_type(r, token, &first, &last) ||
        !is(r, first, option ? "Option" : "Result"))
        return false;
    edit(r, r->tokens[token].start, r->tokens[token].start,
         "%.*s::", TEXT(r, first, last));
    return done(r, NL_FIX_LIKELY, "constructor-type");
}

/* ------------------------------------------------------------------------- */
/* Numbers. */

/* The word fn before the declaration of a function with the name at i. */
static size_t declared_function(const Repairer *r, size_t name)
{
    for (size_t i = 0; i + 2 < r->count; ++i)
        if (is(r, i, "fn") && same(r, i + 1, name) && is(r, i + 2, "(") &&
            r->tokens[i + 2].match != NONE)
            return i;
    return NONE;
}

/* The number type of the parameter that takes the argument at the token. */
static size_t argument_type(const Repairer *r, size_t token)
{
    size_t commas = 0, i = token;
    while (i-- && !is(r, i, "(")) {
        commas += is(r, i, ",");
        if (is(r, i, ";") || is(r, i, "{"))
            return NONE;
        if (r->tokens[i].match != NONE && r->tokens[i].match < i)
            i = r->tokens[i].match;
    }
    if (i == NONE || !i || !word(r, i - 1) || !is(r, i, "("))
        return NONE;
    const size_t function = declared_function(r, i - 1);
    if (function == NONE)
        return NONE;
    size_t angles = 0;
    for (i = function + 3; i < r->tokens[function + 2].match; ++i) {
        if (!angles && !commas && is(r, i, ":"))
            return any(r, i + 1, numbers) ? i + 1 : NONE;
        angles += is(r, i, "<");
        angles -= angles && is(r, i, ">");
        commas -= !angles && commas && is(r, i, ",");
    }
    return NONE;
}

/* The type of a name, from its declaration above. */
static size_t number_type(const Repairer *r, size_t name)
{
    const size_t function = function_start(r, name);
    size_t first, last;
    if (any(r, name, numbers))
        return name;
    if (is(r, name + 1, "(")) {
        const size_t callee = declared_function(r, name);
        return callee != NONE && result_type(r, callee, &first, &last) &&
                       any(r, first, numbers)
                   ? first
                   : NONE;
    }
    if (function == NONE)
        return NONE;
    const bool field = name && is(r, name - 1, "@");
    for (size_t i = field ? r->count : name; i-- > (field ? 0 : function);) {
        if (!same(r, i, name) || !declares(r, i, field ? A_FIELD : A_VALUE))
            continue;
        const size_t next = i + 2;
        if (any(r, next, numbers))
            return next;
        if (is(r, i + 1, "=") && word(r, next) && !same(r, next, name))
            return number_type(r, next);
        return NONE;
    }
    return NONE;
}

static const char *guessed_type(const Repairer *r, size_t token, char name[16])
{
    static const char *const marks[] = {"<", ">", "=", "!", "+",
                                        "-", "*", "/", "%", NULL};
    size_t type = NONE;
    size_t i = token;
    while (i && any(r, i - 1, marks))
        --i;
    if (i != token && i) {
        const size_t last = i - 1, start = receiver_start(r, last);
        type = word(r, last)                     ? number_type(r, last)
               : start != NONE && word(r, start) ? number_type(r, start)
                                                 : NONE;
    }
    if (type == NONE) {
        i = token + 1;
        while (any(r, i, marks))
            ++i;
        if (i != token + 1 && word(r, i)) {
            const size_t last = operand_end(r, i);
            type = number_type(r, last != NONE && word(r, last) ? last : i);
        }
    }
    if (type == NONE)
        type = argument_type(r, token);
    /* let n = 1; with a use of n as an argument */
    if (type == NONE && token > 2 && is(r, token - 1, "=") &&
        is(r, token - 3, "let"))
        for (i = token + 1; i < r->count && !is(r, i, "fn") && type == NONE;
             ++i)
            if (same(r, i, token - 2))
                type = argument_type(r, i);
    if (type == NONE)
        return "usize";
    (void)snprintf(name, 16, "%.*s", TEXT(r, type, type));
    return name;
}

/* 0x1F, 1_000 and 10u8 in the only form that there is. */
static bool plain_number(const Repairer *r, size_t token, uint64_t *value,
                         size_t *suffix)
{
    const Token t = r->tokens[token];
    size_t i = t.start;
    unsigned base = 10;
    if (r->text[i] == '0' && i + 2 < t.end &&
        (r->text[i + 1] == 'x' || r->text[i + 1] == 'X' ||
         r->text[i + 1] == 'b' || r->text[i + 1] == 'B')) {
        base = r->text[i + 1] == 'x' || r->text[i + 1] == 'X' ? 16 : 2;
        i += 2;
    }
    *value = 0;
    for (; i < t.end; ++i) {
        const char c = r->text[i];
        if (c == '_')
            continue;
        const unsigned d = digit(c)               ? (unsigned)(c - '0')
                           : c >= 'a' && c <= 'f' ? (unsigned)(c - 'a') + 10
                           : c >= 'A' && c <= 'F' ? (unsigned)(c - 'A') + 10
                                                  : 99;
        if (d >= base)
            break;
        if (*value > (UINT64_MAX - d) / base)
            return false;
        *value = *value * base + d;
    }
    *suffix = i;
    return true;
}

static bool number(Repairer *r, size_t token)
{
    const Token t = r->tokens[token];
    uint64_t value;
    size_t suffix;
    char name[16];
    if (!plain_number(r, token, &value, &suffix))
        return false;
    const bool typed =
        token >= 2 && is(r, token - 1, "(") && any(r, token - 2, numbers);
    for (size_t i = 0; suffix < t.end && numbers[i]; ++i)
        if (strlen(numbers[i]) == t.end - suffix &&
            memcmp(numbers[i], r->text + suffix, t.end - suffix) == 0 &&
            !typed) {
            edit(r, t.start, t.end, "%s(%llu)", numbers[i],
                 (unsigned long long)value);
            return done(r, NL_FIX_SAFE, "number");
        }
    if (suffix < t.end && r->text[suffix] != 'u' && r->text[suffix] != 'U' &&
        r->text[suffix] != 'l' && r->text[suffix] != 'L')
        return false;
    if (typed) {
        edit(r, t.start, t.end, "%llu", (unsigned long long)value);
        return done(r, NL_FIX_SAFE, "number");
    }
    edit(r, t.start, t.end, "%s(%llu)", guessed_type(r, token, name),
         (unsigned long long)value);
    return done(r, NL_FIX_LIKELY, "number");
}

static bool character(Repairer *r, size_t token)
{
    static const char escapes[] = "n\nt\tr\r0\0\\\\''\"\"";
    const Token t = r->tokens[token];
    const char *const s = r->text + t.start;
    unsigned value = 256;
    if (t.end - t.start == 3 && s[1] != '\\' && (unsigned char)s[1] < 128)
        value = (unsigned char)s[1];
    else if (t.end - t.start == 4 && s[1] == '\\')
        for (size_t i = 0; i + 1 < sizeof(escapes); i += 2)
            if (escapes[i] == s[2])
                value = (unsigned char)escapes[i + 1];
    if (value == 256)
        return false;
    /* b'x' */
    const bool prefix =
        token && is(r, token - 1, "b") && r->tokens[token - 1].end == t.start;
    if (token > 1 && is(r, token - 1, "(") && is(r, token - 2, "u8"))
        edit(r, t.start, t.end, "%u", value);
    else
        edit(r, prefix ? t.start - 1 : t.start, t.end, "u8(%u)", value);
    return done(r, NL_FIX_SAFE, "character");
}

/* ------------------------------------------------------------------------- */
/* Statements and declarations. */

static bool insert(Repairer *r, size_t at, const char *text, NLFixTrust trust,
                   const char *kind)
{
    edit(r, at, at, "%s", text);
    return done(r, trust, kind);
}

static const char assignment_hint[] =
    "a let is not assigned again; give the new value a new name, or make it a "
    "variable of a loop and pass the next value in continue(...)";
static const char loop_hint[] =
    "the only loop is loop (i = usize(0)) { if (i >= n) { break unit; } else { "
    "unit }; ... continue(i + usize(1)); }";

/* s[i], also on the left of = */
static bool element(Repairer *r, size_t open)
{
    const size_t start = open ? receiver_start(r, open - 1) : NONE;
    const size_t close = r->tokens[open].match;
    if (start == NONE || close == NONE || close == open + 1)
        return false;
    const bool store = is(r, close + 1, "=") && !pair(r, close + 1, "==");
    const size_t end = store ? statement_end(r, close + 2) : NONE;
    edit(r, r->tokens[start].start, r->tokens[start].start,
         store ? "store(element(" : "read(element(");
    const bool bare = close == open + 2 && r->tokens[open + 1].kind == NUMBER;
    edit(r, r->tokens[open].start, r->tokens[open].end,
         bare ? ", usize(" : ", ");
    if (bare)
        edit(r, r->tokens[close].start, r->tokens[close].start, ")");
    if (store) {
        edit(r, r->tokens[close].start, r->tokens[close + 1].end, "),");
        edit(r, r->tokens[end - 1].end, r->tokens[end - 1].end, ")");
        r->out->whole =
            (NLSourceSpan){r->tokens[start].start, r->tokens[end - 1].end};
    } else {
        edit(r, r->tokens[close].start, r->tokens[close].end, "))");
    }
    return done(r, NL_FIX_LIKELY, "element");
}

static bool member(Repairer *r, size_t dot)
{
    if (!dot || !word(r, dot + 1))
        return false;
    if (!is(r, dot + 2, "(")) {
        const size_t from = receiver_start(r, dot - 1);
        edit(r, r->tokens[dot].start, r->tokens[dot].end, "@");
        r->out->whole = (NLSourceSpan){
            r->tokens[from == NONE ? dot : from].start, r->tokens[dot + 1].end};
        return done(r, NL_FIX_SAFE, "field");
    }
    /* s.len() */
    const size_t start = receiver_start(r, dot - 1);
    const size_t close = r->tokens[dot + 2].match;
    if (start == NONE || close == NONE)
        return false;
    edit(r, r->tokens[start].start, r->tokens[start].start, "%.*s(",
         TEXT(r, dot + 1, dot + 1));
    edit(r, r->tokens[dot].start, r->tokens[dot + 2].end, "%s",
         close == dot + 3 ? "" : ", ");
    return done(r, NL_FIX_LIKELY, "call");
}

static bool conversion(Repairer *r, size_t as)
{
    const size_t start = as ? receiver_start(r, as - 1) : NONE;
    if (start == NONE || !any(r, as + 1, numbers))
        return false;
    edit(r, r->tokens[start].start, r->tokens[start].start, "%.*s(",
         TEXT(r, as + 1, as + 1));
    edit(r, r->tokens[as - 1].end, r->tokens[as + 1].end, ")");
    return done(r, NL_FIX_SAFE, "conversion");
}

/* The statement cannot be written at all. Without it the rest can be read. */
static bool foreign_statement(Repairer *r, size_t token)
{
    const size_t start = statement_start(r, token);
    const bool loop = is(r, start, "while") || is(r, start, "for");
    if (loop) {
        size_t i = start;
        while (i < r->count && !is(r, i, "{"))
            ++i;
        if (i == r->count || r->tokens[i].match == NONE)
            return false;
        const size_t end = r->tokens[i].match;
        return leave_out(r, start, is(r, end + 1, ";") ? end + 1 : end, "loop",
                         loop_hint);
    }
    /* x = e; x += e; */
    size_t i = start;
    static const char *const marks[] = {"+", "-", "*", "/", "%",
                                        "&", "|", "^", NULL};
    while (word(r, i) && is(r, i + 1, "@"))
        i += 2;
    if (!word(r, i) || any(r, i, keywords))
        return false;
    const size_t mark = i + 1;
    const size_t equal = any(r, mark, marks) ? mark + 1 : mark;
    if (!is(r, equal, "=") || pair(r, equal, "=="))
        return false;
    const size_t end = statement_end(r, equal + 1);
    if (!is(r, end, ";"))
        return false;
    if (i != start && equal == mark) {
        /* p@x = e; */
        edit(r, r->tokens[start].start, r->tokens[start].start, "store(");
        edit(r, r->tokens[i].end, r->tokens[equal].end, ",");
        edit(r, r->tokens[end].start, r->tokens[end].start, ")");
        r->out->whole =
            (NLSourceSpan){r->tokens[start].start, r->tokens[end].end};
        return done(r, NL_FIX_LIKELY, "store");
    }
    return leave_out(r, start, end, "assignment", assignment_hint);
}

static bool item_end(Repairer *r, size_t token)
{
    if (!token)
        return false;
    if (is(r, token, "as"))
        return conversion(r, token);
    if (foreign_statement(r, token))
        return true;
    if (r->failed || r->out->count)
        return false;
    if (is(r, token, "fn") || is(r, token, "struct") || is(r, token, "sum"))
        return insert(r, r->tokens[token - 1].end, " }", NL_FIX_LIKELY,
                      "block-end");
    /* A word right after a word is some other statement of C or Rust. */
    const size_t start = statement_start(r, token);
    if (start + 1 == token && word(r, start) && word(r, token) &&
        any(r, start, keywords))
        return false;
    return insert(r, r->tokens[token - 1].end, ";", NL_FIX_SAFE, "semicolon");
}

static bool else_if(Repairer *r, size_t token)
{
    const size_t end = if_end(r, token);
    if (end == NONE)
        return false;
    edit(r, r->tokens[token].start, r->tokens[token].start, "{ ");
    edit(r, r->tokens[end].end, r->tokens[end].end, " }");
    r->out->whole = (NLSourceSpan){r->tokens[token].start, r->tokens[end].end};
    return done(r, NL_FIX_SAFE, "else-if");
}

static bool missing_else(Repairer *r, size_t token)
{
    const bool ends = is(r, token, ";") || is(r, token, "}") ||
                      is(r, token, ")") || is(r, token, ",");
    return token && insert(r, r->tokens[token - 1].end,
                           ends ? " else { unit }" : " else { unit };",
                           NL_FIX_SAFE, "else");
}

static bool condition_brackets(Repairer *r, size_t token)
{
    size_t i = token;
    while (i < r->count && !is(r, i, "{") && !is(r, i, ";"))
        i = r->tokens[i].match != NONE && r->tokens[i].match > i
                ? r->tokens[i].match + 1
                : i + 1;
    if (!is(r, i, "{") || i == token)
        return false;
    edit(r, r->tokens[token].start, r->tokens[token].start, "(");
    edit(r, r->tokens[i - 1].end, r->tokens[i - 1].end, ")");
    return done(r, NL_FIX_SAFE, "condition");
}

/* if (c) return x; */
static bool arm_block(Repairer *r, size_t token)
{
    const size_t end = statement_end(r, token);
    if (!is(r, end, ";"))
        return false;
    edit(r, r->tokens[token].start, r->tokens[token].start, "{ ");
    edit(r, r->tokens[end].end, r->tokens[end].end,
         is(r, end + 1, "else") ? " }" : " } else { unit };");
    return done(r, NL_FIX_SAFE, "block");
}

static bool match_arm(Repairer *r, size_t token)
{
    size_t i = token;
    while (i < r->count && !is(r, i, ",") && !is(r, i, "}"))
        i = r->tokens[i].match != NONE && r->tokens[i].match > i
                ? r->tokens[i].match + 1
                : i + 1;
    if (i == r->count || i == token)
        return false;
    edit(r, r->tokens[token].start, r->tokens[token].start, "{ ");
    edit(r, r->tokens[i - 1].end, r->tokens[i - 1].end, " }");
    r->out->whole =
        (NLSourceSpan){r->tokens[token].start, r->tokens[i - 1].end};
    return done(r, NL_FIX_SAFE, "block");
}

static bool annotation(Repairer *r, size_t colon)
{
    const size_t last = type_end(r, colon + 1);
    if (!colon || last == NONE || !is(r, last + 1, "="))
        return false;
    edit(r, r->tokens[colon - 1].end, r->tokens[last].end, "%s", "");
    const size_t value = last + 2;
    if (value < r->count && r->tokens[value].kind == NUMBER &&
        is(r, value + 1, ";") && any(r, colon + 1, numbers))
        edit(r, r->tokens[value].start, r->tokens[value].end, "%.*s(%.*s)",
             TEXT(r, colon + 1, colon + 1), TEXT(r, value, value));
    const size_t end = statement_end(r, value);
    r->out->whole = (NLSourceSpan){r->tokens[statement_start(r, colon)].start,
                                   r->tokens[end < r->count ? end : value].end};
    return done(r, NL_FIX_SAFE, "annotation");
}

/* const N: T = e; is a function without parameters. */
static bool constant(Repairer *r, size_t token)
{
    const size_t name = token + 1, type = token + 3;
    const size_t last = is(r, token + 2, ":") ? type_end(r, type) : NONE;
    if (!word(r, name) || last == NONE || !is(r, last + 1, "="))
        return false;
    const size_t value = last + 2, end = statement_end(r, value);
    if (!is(r, end, ";") || end == value)
        return false;
    const bool bare = end == value + 1 && r->tokens[value].kind == NUMBER;
    /* The uses can stand on both sides of the declaration. */
    for (size_t i = 0; i < r->count; ++i) {
        if (i == token) {
            edit(r, r->tokens[token].start, r->tokens[value].start,
                 bare ? "fn %.*s() -> %.*s { %.*s("
                      : "fn %.*s() -> %.*s { %.0s",
                 TEXT(r, name, name), TEXT(r, type, last), TEXT(r, type, type));
            edit(r, r->tokens[end].start, r->tokens[end].end,
                 bare ? ") }" : " }");
            i = end;
        } else if (same(r, i, name) && word(r, i) && !is(r, i + 1, "(")) {
            edit(r, r->tokens[i].end, r->tokens[i].end, "()");
        }
    }
    r->out->whole = (NLSourceSpan){r->tokens[token].start, r->tokens[end].end};
    return done(r, NL_FIX_LIKELY, "constant");
}

static bool declaration(Repairer *r, size_t token)
{
    static const char *const extra[] = {"pub", "static", "inline", "public",
                                        NULL};
    if (is(r, token, "const") ||
        (is(r, token, "static") && is(r, token + 2, ":")))
        return constant(r, token);
    if (is(r, token, "enum")) {
        edit(r, r->tokens[token].start, r->tokens[token].end, "sum");
        return done(r, NL_FIX_LIKELY, "sum");
    }
    if (is(r, token, "func") || is(r, token, "function") ||
        is(r, token, "def")) {
        edit(r, r->tokens[token].start, r->tokens[token].end, "fn");
        return done(r, NL_FIX_SAFE, "fn");
    }
    if (any(r, token, extra) && word(r, token + 1)) {
        edit(r, r->tokens[token].start, r->tokens[token + 1].start, "%s", "");
        return done(r, NL_FIX_SAFE, "extra-word");
    }
    if (is(r, token, "}") || is(r, token, ";")) {
        edit(r, r->tokens[token].start, r->tokens[token].end, "%s", "");
        return done(r, NL_FIX_LIKELY, "extra-mark");
    }
    return false;
}

/* The text of the comment stays where it is, one line at a time. */
static bool comment(Repairer *r, size_t token)
{
    const Token t = r->tokens[token];
    size_t end = t.end;
    if (end - t.start < 4 || r->text[end - 1] != '/' || r->text[end - 2] != '*')
        return false;
    const bool alone =
        end == r->length || r->text[end] == '\n' || r->text[end] == '\r';
    if (!alone) {
        edit(r, t.start, t.end, "%s", "");
        return done(r, NL_FIX_SAFE, "comment");
    }
    edit(r, t.start, t.start + 2, "//");
    for (size_t i = t.start + 2; i + 2 < end; ++i)
        if (r->text[i] == '\n')
            edit(r, i + 1, i + 1, "//");
    edit(r, end - 2, end, "%s", "");
    r->out->whole = (NLSourceSpan){t.start, t.end};
    return done(r, NL_FIX_SAFE, "comment");
}

/* The value of the last statement was meant as the result. */
static bool body_result(Repairer *r, size_t token)
{
    size_t first, last;
    const size_t function = function_start(r, token);
    if (function == NONE || !result_type(r, token, &first, &last) ||
        is(r, first, "unit") || !is(r, last + 1, "{"))
        return false;
    const size_t close = r->tokens[last + 1].match;
    if (close == NONE || !is(r, close - 1, ";"))
        return false;
    const size_t start = statement_start(r, close - 2);
    if (any(r, start, keywords) || start <= last)
        return false;
    edit(r, r->tokens[close - 1].start, r->tokens[close - 1].end, "%s", "");
    return done(r, NL_FIX_LIKELY, "result");
}

static bool repair(Repairer *r, size_t i, NLSourceSpan at, const char *code)
{
    const Token t = r->tokens[i];
#define CODE(text) (strcmp(code, text) == 0)
    if (t.kind == COMMENT)
        return comment(r, i);
    if (t.kind == CHARACTER)
        return character(r, i);
    if (CODE("P5-EXPECTED-ITEM-END"))
        return item_end(r, i);
    if (CODE("P13-IF-ELSE-BLOCK"))
        return else_if(r, i);
    if (CODE("P13-IF-ELSE"))
        return missing_else(r, i);
    if (CODE("P13-IF-OPEN"))
        return condition_brackets(r, i);
    if (CODE("P13-IF-THEN"))
        return arm_block(r, i);
    if (CODE("P6-ARM-BLOCK"))
        return match_arm(r, i);
    if (CODE("P5-ANNOTATION-UNSUPPORTED"))
        return annotation(r, i);
    if (CODE("P5-EXPECTED-BINDING-EQUAL") && i && word(r, i) &&
        is(r, i - 1, "mut")) {
        edit(r, r->tokens[i - 1].start, t.start, "%s", "");
        r->out->whole =
            (NLSourceSpan){r->tokens[i > 1 ? i - 2 : i - 1].start, t.end};
        return done(r, NL_FIX_LIKELY, "mut");
    }
    if ((CODE("P9-BARE-RETURN") || CODE("P14-BARE-BREAK")) && i)
        return insert(r, r->tokens[i - 1].end, " unit", NL_FIX_SAFE, "unit");
    if ((CODE("P9-RETURN-SEMICOLON") || CODE("P14-CONTROL-SEMICOLON")) && i)
        return is(r, i, "as") ? conversion(r, i)
                              : insert(r, r->tokens[i - 1].end, ";",
                                       NL_FIX_SAFE, "semicolon");
    if (CODE("P11-PARAMETER-COLON") && i && is(r, i - 1, "nonnull")) {
        /* Only a function that C calls has it. */
        edit(r, r->tokens[i - 1].start, t.start, "%s", "");
        r->out->whole = (NLSourceSpan){r->tokens[i - 1].start, t.end};
        return done(r, NL_FIX_SAFE, "nonnull");
    }
    if (CODE("P11-RESULT-ARROW") && is(r, i, "{"))
        return insert(r, t.start, "-> unit ", NL_FIX_LIKELY, "result-type");
    if ((CODE("P2-TRAILING-COMMA") || CODE("P14-TRAILING-COMMA")) && i &&
        (is(r, i, ",") || is(r, i - 1, ","))) {
        const Token comma = r->tokens[is(r, i, ",") ? i : i - 1];
        edit(r, comma.start, comma.end, "%s", "");
        return done(r, NL_FIX_SAFE, "comma");
    }
    if (CODE("P5-EXPECTED-BLOCK-END") && t.kind == END)
        return insert(r, r->length, "}\n", NL_FIX_LIKELY, "block-end");
    if (CODE("P11-DECLARATION"))
        return declaration(r, i);
    if (CODE("P3-UNKNOWN-TYPE"))
        return type_name(r, i);
    if (CODE("P3-UNKNOWN-BINDING"))
        return constructor(r, i) || rename_to_near(r, i, A_VALUE);
    if (CODE("P3-UNKNOWN-CALLEE"))
        return constructor(r, i) || rename_to_near(r, i, A_FUNCTION);
    if (CODE("FIELD-UNKNOWN-FIELD")) {
        while (i + 1 < r->count && r->tokens[i + 1].start < at.end_byte)
            ++i;
        return rename_to_near(r, i, A_FIELD);
    }
    if (CODE("P6-UNKNOWN-VARIANT"))
        return rename_to_near(r, i, A_VARIANT);
    if (CODE("P8-BODY-RESULT"))
        return body_result(r, i);
    if (CODE("ASSERT-CONDITION-PROFILE")) {
        const size_t end = operand_end(r, i);
        const size_t start = statement_start(r, i);
        if (end == NONE || r->tokens[end].end < at.end_byte ||
            !is(r, start, "assert"))
            return false;
        char name[32] = "";
        fresh_name(r, name);
        edit(r, r->tokens[start].start, r->tokens[start].start,
             "let %s = %.*s; ", name, TEXT(r, i, end));
        edit(r, t.start, r->tokens[end].end, "%s", name);
        r->out->whole = (NLSourceSpan){
            r->tokens[start].start, r->tokens[r->tokens[start + 1].match == NONE
                                                  ? end
                                                  : r->tokens[start + 1].match]
                                        .end};
        return done(r, NL_FIX_LIKELY, "name-assert-part");
    }
    /* The rest is told by what stands there. */
    if (t.kind == NUMBER)
        return number(r, i);
    if (is(r, i, "as"))
        return conversion(r, i);
    if (is(r, i, "."))
        return member(r, i);
    if (is(r, i, "["))
        return element(r, i);
    if (operators(r, i))
        return true;
    if (r->failed || r->out->count)
        return false;
    return foreign_statement(r, i);
#undef CODE
}

/* ------------------------------------------------------------------------- */
/* Words for a change, with the text to write in them. */

enum {
    MAX_SHOWN = 160
};

static bool blank(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

/* The changed text of a span, without blanks around it. */
static char *changed_text(const Repairer *r, NLSourceSpan at, bool after)
{
    char *text = NULL;
    size_t length = 0;
    FILE *const stream = open_memstream(&text, &length);
    if (!stream)
        return NULL;
    size_t read = at.start_byte;
    for (size_t i = 0; after && i < r->out->count; ++i) {
        const NLEdit *const e = &r->out->edits[i];
        if (e->at.start_byte < read || e->at.end_byte > at.end_byte)
            continue;
        (void)fwrite(r->text + read, 1, e->at.start_byte - read, stream);
        (void)fputs(e->text, stream);
        read = e->at.end_byte;
    }
    (void)fwrite(r->text + read, 1, at.end_byte - read, stream);
    const bool ok = !ferror(stream);
    if (fclose(stream) != 0 || !ok) {
        free(text);
        return NULL;
    }
    size_t start = 0;
    while (length && blank(text[length - 1]))
        text[--length] = '\0';
    while (blank(text[start]))
        ++start;
    memmove(text, text + start, length - start + 1);
    return text;
}

/* What stands before a place, back to the start of its line, but not much. */
static int before_place(const Repairer *r, size_t at, const char **start)
{
    enum {
        MAX_BEFORE = 40
    };
    while (at && blank(r->text[at - 1]))
        --at;
    size_t first = at;
    while (first && at - first < MAX_BEFORE && r->text[first - 1] != '\n')
        --first;
    while (first < at && blank(r->text[first]))
        ++first;
    *start = r->text + first;
    return (int)(at - first);
}

static void tell(Repairer *r, NLRepair *repair)
{
    const Draft *const out = r->out;
    if (out->hint) {
        (void)nl_repair_fix(repair, NL_FIX_SPELLING, out->trust, "%s",
                            out->hint);
    } else {
        char *const old = changed_text(r, out->whole, false);
        char *const new = changed_text(r, out->whole, true);
        const char *before = NULL;
        const int length = before_place(r, out->whole.start_byte, &before);
        if (!old || !new) {
            repair->failed = true;
        } else if (!*old && length) {
            (void)nl_repair_fix(repair, NL_FIX_SPELLING, out->trust,
                                "insert `%s` after `%.*s`", new, length,
                                before);
        } else if (!*new) {
            (void)nl_repair_fix(repair, NL_FIX_SPELLING, out->trust,
                                "leave out `%.*s`", MAX_SHOWN, old);
        } else if (strlen(new) <= MAX_SHOWN && !strchr(new, '\n')) {
            (void)nl_repair_fix(repair, NL_FIX_SPELLING, out->trust,
                                "write `%s`", new);
        } else {
            /* Too long to repeat: only the first and the last change. */
            const NLEdit *const a = &out->edits[0];
            const NLEdit *const b = &out->edits[out->count - 1];
            const int end = before_place(r, b->at.end_byte, &before);
            if (out->count == 1)
                (void)nl_repair_fix(repair, NL_FIX_SPELLING, out->trust,
                                    "write `%.*s` here", MAX_SHOWN, a->text);
            else
                (void)nl_repair_fix(repair, NL_FIX_SPELLING, out->trust,
                                    "write `%s` here, and `%s` after `%.*s`",
                                    a->text, b->text, end, before);
        }
        free(old);
        free(new);
    }
    for (size_t i = 0; i < out->count; ++i)
        nl_fix_edit(repair, out->edits[i].at, "%s", out->edits[i].text);
}

/* The line of a declaration, up to its body or its end. */
static bool tell_declaration(Repairer *r, NLRepair *repair, const char *keyword,
                             size_t name, const char *words)
{
    for (size_t i = 0; i + 1 < r->count; ++i) {
        if (!is(r, i, keyword) || !same(r, i + 1, name))
            continue;
        size_t last = i + 1;
        if (is(r, i, "fn")) {
            while (last + 1 < r->count && !is(r, last + 1, "{") &&
                   !is(r, last + 1, ";"))
                ++last;
        } else {
            while (last < r->count && !is(r, last, "{"))
                ++last;
            last = last < r->count ? r->tokens[last].match : NONE;
        }
        if (last == NONE)
            return false;
        const NLSourceSpan at = {r->tokens[i].start, r->tokens[last].end};
        char *const text = changed_text(r, at, false);
        for (char *c = text; c && *c; ++c)
            if (*c == '\n')
                *c = ' ';
        if (text)
            (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON,
                                "%s `%s`", words, text);
        free(text);
        return text != NULL;
    }
    return false;
}

/* The arms that a match does not have. */
static bool tell_arms(Repairer *r, NLRepair *repair, size_t match)
{
    size_t open = match;
    while (open < r->count && !is(r, open, "{"))
        ++open;
    const size_t close = open < r->count ? r->tokens[open].match : NONE;
    if (close == NONE || !word(r, open + 1))
        return false;
    /* The sum that has the first arm. */
    size_t sum = NONE;
    for (size_t i = 0; i < r->count && sum == NONE; ++i)
        if (declares(r, i, A_VARIANT) && same(r, i, open + 1) && i != open + 1)
            for (sum = i; sum && !is(r, sum, "{"); --sum)
                ;
    if (sum == NONE || sum < 2 || !is(r, sum - 2, "sum") ||
        r->tokens[sum].match == NONE)
        return false;
    char *text = NULL;
    size_t length = 0;
    FILE *const stream = open_memstream(&text, &length);
    if (!stream)
        return false;
    bool any_missing = false;
    for (size_t i = sum + 1; i < r->tokens[sum].match; ++i) {
        if (!word(r, i))
            continue;
        bool has = false;
        for (size_t k = open + 1; k < close; ++k) {
            has |= same(r, k, i) && (pair(r, k + 1, "=>") || is(r, k + 1, "("));
            if (r->tokens[k].match != NONE && r->tokens[k].match > k)
                k = r->tokens[k].match;
        }
        const bool payload = is(r, i + 1, "(");
        if (!has) {
            (void)fprintf(stream, "%s%.*s%s => { ... }",
                          any_missing ? ", " : "", TEXT(r, i, i),
                          payload ? "(value)" : "");
            any_missing = true;
        }
        if (payload && r->tokens[i + 1].match != NONE)
            i = r->tokens[i + 1].match;
    }
    if (fclose(stream) == 0 && any_missing)
        (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON,
                            "add the missing `%s`", text);
    free(text);
    return any_missing;
}

/* The function whose arguments are around the token. */
static size_t called(const Repairer *r, size_t i)
{
    while (i--) {
        if (is(r, i, "(") && r->tokens[i].match != NONE && i && word(r, i - 1))
            return i - 1;
        if (is(r, i, ";") || is(r, i, "{"))
            return NONE;
        if (r->tokens[i].match != NONE && r->tokens[i].match < i)
            i = r->tokens[i].match;
    }
    return NONE;
}

/* Words for a refusal that has no text to try. */
static void advise(Repairer *r, NLRepair *repair, size_t i, const char *code)
{
    static const struct {
        const char *code, *words;
    } advice[] = {
        {"P14-LOOP-NESTED",
         "move the inner loop into a function of its own, and call it here"},
        {"P13-IF-RESULT",
         "end both arms with a value of the same type, or both with unit"},
        {"P5-DUPLICATE-BINDING", "give this let a name that is not used yet"},
        {"P2-LEXICAL-UNSUPPORTED",
         "there is no such mark; text is a list of numbers, such as "
         "Array<u8, 2>{u8(104), u8(105)}"}};
    size_t first, last;
    for (size_t k = 0; k < sizeof(advice) / sizeof(*advice); ++k)
        if (strcmp(code, advice[k].code) == 0) {
            (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON, "%s",
                                advice[k].words);
            return;
        }
    if (strcmp(code, "P3-ARITY") == 0 ||
        strcmp(code, "P3-TYPE-MISMATCH") == 0) {
        const size_t callee = word(r, i) && is(r, i + 1, "(") && code[3] == 'A'
                                  ? i
                                  : called(r, i);
        if (callee != NONE)
            (void)tell_declaration(r, repair, "fn", callee,
                                   "it is declared as");
    } else if (strcmp(code, "P5-AGGREGATE-FIELD-COUNT") == 0) {
        (void)tell_declaration(r, repair, "struct", i, "give all fields of");
    } else if (strcmp(code, "FIELD-UNKNOWN-FIELD") == 0) {
        /* The type is known without a checker if a parameter declares it. */
        for (size_t k = function_start(r, i); k < i; ++k)
            if (same(r, k, i) && declares(r, k, A_VALUE) && is(r, k + 1, ":")) {
                const size_t type = is(r, k + 3, "<") ? k + 6 : k + 2;
                (void)tell_declaration(r, repair, "struct", type,
                                       "the fields are those of");
                break;
            }
    } else if (strcmp(code, "P6-UNKNOWN-VARIANT") == 0) {
        while (i && !pair(r, i, "::"))
            --i;
        if (i)
            (void)tell_declaration(r, repair, "sum", i - 1,
                                   "the variants are those of");
    } else if (strcmp(code, "P6-EXHAUSTIVENESS") == 0) {
        (void)tell_arms(r, repair, i);
    } else if (strcmp(code, "P8-BODY-RESULT") == 0 &&
               result_type(r, i, &first, &last)) {
        (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON,
                            "end the body with a value of type `%.*s`, and no "
                            "; after it",
                            TEXT(r, first, last));
    } else if ((is(r, i, "&") || is(r, i, "|") || is(r, i, "^")) &&
               !pair(r, i, "&&") && !pair(r, i, "||")) {
        (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON, "%s",
                            "integers have no & | ^; the low bits are "
                            "x % u8(16), the high bits x / u8(16)");
    } else {
        const size_t length = strlen(code);
        if (length > 5 && strcmp(code + length - 5, "-TYPE") == 0 &&
            (strncmp(code, "USIZE-", 6) == 0 ||
             strncmp(code, "INTEGER-", 8) == 0))
            (void)nl_repair_fix(
                repair, NL_FIX_SPELLING, NL_FIX_PERSON, "%s",
                "both sides need the same integer type; convert "
                "one of them, as in usize(x)");
    }
}

/* ------------------------------------------------------------------------- */

/* Whether a value of a type in this text can have to be released. */
static bool owns(const Repairer *r, size_t first, size_t last, unsigned depth)
{
    static const char *const plain[] = {"bool",   "unit",  "byte",    "Option",
                                        "Result", "Array", "nonnull", NULL};
    for (size_t i = first; i <= last && i < r->count; ++i) {
        if (is(r, i, "span") || is(r, i, "ref") || is(r, i, "ptr")) {
            const size_t end = type_end(r, i);
            if (end == NONE)
                return true;
            i = end;
            continue;
        }
        if (!word(r, i) || any(r, i, plain) || any(r, i, numbers) ||
            pair(r, i + 1, "::") || (is(r, i + 1, ":") && !is(r, i + 2, ":")))
            continue;
        size_t k = 1;
        while (k < r->count && !(same(r, k, i) && (is(r, k - 1, "struct") ||
                                                   is(r, k - 1, "sum"))))
            ++k;
        while (k < r->count && !is(r, k, "{"))
            ++k;
        if (!depth || k == r->count || r->tokens[k].match == NONE)
            return true;
        const bool sum = is(r, k - 2, "sum");
        const size_t close = r->tokens[k].match;
        for (++k; k < close; ++k) {
            if (sum && !is(r, k, "("))
                continue;
            const size_t end = sum ? r->tokens[k].match : close - 1;
            if (end == NONE || owns(r, k, end, depth - 1))
                return true;
            k = end;
        }
    }
    return false;
}

/* A text that cannot be read has no tree, so the body of the function is found
 * by its words. A function of C with the same result stands for it. A value
 * that has to be released would stay behind there; a body that never ends does
 * not leave one. */
static bool without_body(Repairer *r, NLRepair *repair, size_t token)
{
    size_t first, last, end;
    char name[32] = "";
    const size_t function = function_start(r, token);
    if (function == NONE || !result_type(r, token, &first, &last))
        return false;
    const size_t open = last + 1;
    if (!is(r, open, "{") || token < open)
        return false;
    for (end = open + 1; end < r->count; ++end) {
        static const char *const heads[] = {"fn",     "struct",    "sum",
                                            "export", "unchecked", "enum",
                                            "const",  NULL};
        /* unchecked also stands in a body. */
        if (any(r, end, heads) &&
            (!is(r, end, "unchecked") || is(r, end + 1, "extern")))
            break;
    }
    const NLSourceSpan body = {r->tokens[open].start, r->tokens[end - 1].end};
    const NLSourceSpan rest = {r->length, r->length};
    const bool plain =
        first == last && (any(r, first, numbers) || is(r, first, "bool") ||
                          is(r, first, "unit"));
    if (!plain ||
        (r->tokens[function + 2].match > function + 3 &&
         owns(r, function + 3, r->tokens[function + 2].match - 1, 4))) {
        nl_repair_edit(repair, body, "%s",
                       "{ loop (left = usize(0)) { continue(left); } }");
    } else {
        fresh_name(r, name);
        nl_repair_edit(repair, body, "{ %s() }", name);
        nl_repair_edit(repair, rest, "\nunchecked extern(c) fn %s() -> %.*s;\n",
                       name, TEXT(r, first, last));
    }
    return true;
}

bool nl_diagnose_syntax(const NLRefusal *refusal, unsigned attempt,
                        NLRepair *out)
{
    const NLSourceSpan at = refusal->diagnostic.span;
    const char *const code = refusal->diagnostic.diagnostic.code;
    Draft draft = {0};
    Repairer r = {
        .text = refusal->text, .length = refusal->length, .out = &draft};
    if (attempt > 1 || (attempt && refusal->parsed) || at.start_byte > r.length)
        return false;
    if (!read_tokens(&r)) {
        out->failed = true;
        return true;
    }
    size_t i = 0;
    while (i < r.count && r.tokens[i].end <= at.start_byte)
        ++i;
    bool found = true;
    if (attempt) {
        found = without_body(&r, out, i);
    } else if (repair(&r, i, at, code) && !r.failed) {
        tell(&r, out);
        for (size_t k = 0; k < draft.count; ++k)
            nl_repair_edit(out, draft.edits[k].at, "%s", draft.edits[k].text);
        /* A likely spelling still has to be proved, and says so in the same
         * run; only what is left out can take a fact away. */
        out->guess = draft.removes;
    } else {
        advise(&r, out, i, code);
        /* Without words, a readable text goes to the next repairer. */
        found = !refusal->parsed || out->fix_count;
    }
    draft_clear(&draft);
    free(r.tokens);
    return found;
}
