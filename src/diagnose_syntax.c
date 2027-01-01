#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif
#include "diagnose.h"
#include "ordinary_integer_internal.h"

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
    QUOTED, /* text, a character, or a comment inside a line */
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
    const char *hint; /* words of its own, or NULL */
    bool removes;     /* it leaves something out, so facts may miss later */
    bool apply_if_checked;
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
            t.kind = QUOTED;
            i = quoted(s, n, i);
        } else if (s[i] == '/' && i + 1 < n && s[i + 1] == '*') {
            t.kind = QUOTED;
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

static bool done(Repairer *r, NLFixTrust trust)
{
    Draft *const out = r->out;
    if (r->failed || !out->count)
        return false;
    out->trust = trust;
    if (!out->whole.end_byte)
        out->whole = (NLSourceSpan){out->edits[0].at.start_byte,
                                    out->edits[out->count - 1].at.end_byte};
    return true;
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
    } else if (r->tokens[i].kind == PUNCTUATION) {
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
/* Expressions. */

enum {
    RANK_NONE,
    RANK_OR,
    RANK_AND,
    RANK_ORDER,
    RANK_ADD,
    RANK_MULTIPLY,
    RANK_SHIFT, /* no order with other arithmetic */
    RANK_ONE    /* a sign, or a single operand */
};

static unsigned operator_rank(const Repairer *r, size_t i, size_t *length)
{
    static const struct {
        const char *spelling;
        unsigned rank;
    } operators[] = {
        {"||", RANK_OR},      {"&&", RANK_AND},     {"==", RANK_ORDER},
        {"!=", RANK_ORDER},   {"<=", RANK_ORDER},   {">=", RANK_ORDER},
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

/* The rank of the operator that ends before the token at i. */
static unsigned rank_before(const Repairer *r, size_t i)
{
    static const char *const ends[] = {")", "]", "}", NULL};
    size_t length;
    if (i > 1 && operator_rank(r, i - 2, &length) && length == 2)
        return operator_rank(r, i - 2, &length);
    if (!i || (!is(r, i - 1, "!") && !operator_rank(r, i - 1, &length)))
        return RANK_NONE;
    return is(r, i - 1, "!") ||
                   (is(r, i - 1, "-") && i > 1 && !any(r, i - 2, ends) &&
                    (any(r, i - 2, keywords) ||
                     r->tokens[i - 2].kind == PUNCTUATION))
               ? RANK_ONE
               : operator_rank(r, i - 1, &length);
}

/* The weakest operator that stands between the brackets, not deeper. */
static unsigned weakest(const Repairer *r, size_t open)
{
    unsigned rank = RANK_ONE;
    for (size_t i = open + 1; i < r->tokens[open].match;) {
        const size_t end = operand_end(r, i);
        size_t length = 1;
        const unsigned found =
            end == NONE && i > open + 1 ? operator_rank(r, i, &length) : 0;
        if (found && found < rank)
            rank = found;
        i = end == NONE ? i + length : end + 1;
    }
    return rank;
}

/* ( ) that only group. They can go if the order stays the same. */
static bool grouping(const Repairer *r, size_t open, bool *needed)
{
    static const char *const before[] = {"return", "break", "match", NULL};
    if (!is(r, open, "(") || r->tokens[open].match == NONE ||
        r->tokens[open].match == open + 1 ||
        (open && !any(r, open - 1, before) &&
         (word(r, open - 1) || is(r, open - 1, ")") || is(r, open - 1, ">")) &&
         !rank_before(r, open)))
        return false;
    const size_t close = r->tokens[open].match;
    for (size_t i = open + 1; i < close; ++i) {
        if (is(r, i, ",")) /* a tuple */
            return false;
        if (r->tokens[i].match != NONE && r->tokens[i].match > i)
            i = r->tokens[i].match;
    }
    size_t length;
    const unsigned left = rank_before(r, open);
    const unsigned right = operator_rank(r, close + 1, &length);
    const unsigned inner = weakest(r, open);
    const bool shifts =
        inner == RANK_SHIFT && (left > RANK_ORDER || right > RANK_ORDER);
    *needed = inner <= left || inner <= right || shifts;
    if (inner == RANK_ONE)
        *needed = false;
    return true;
}

/* All of the ( ) from here to the end of the statement. */
static bool groups(Repairer *r, size_t token)
{
    bool needed;
    if (!grouping(r, token, &needed))
        return false;
    size_t end = r->tokens[token].match;
    for (size_t i = token; i <= end; ++i) {
        const bool closes = is(r, i, ")");
        if (grouping(r, closes ? r->tokens[i].match : i, &needed))
            edit(r, r->tokens[i].start, r->tokens[i].end, "%s",
                 !needed  ? ""
                 : closes ? " }"
                          : "{ ");
        if (i == end && rank_before(r, i + 2) && operand_end(r, i + 2) != NONE)
            end = operand_end(r, i + 2);
        else if (i == end && rank_before(r, i + 3) &&
                 operand_end(r, i + 3) != NONE)
            end = operand_end(r, i + 3);
    }
    r->out->whole = (NLSourceSpan){r->tokens[token].start, r->tokens[end].end};
    return done(r, NL_FIX_SAFE);
}

/* a == true and a != false, and the like */
static bool compared_bool(Repairer *r, size_t op)
{
    const bool block = op > 1 && is(r, op - 1, "}") &&
                       r->tokens[op - 1].match != NONE &&
                       !word(r, r->tokens[op - 1].match - 1);
    const size_t left = block ? r->tokens[op - 1].match
                        : op  ? receiver_start(r, op - 1)
                              : NONE;
    const size_t right = op + 2;
    const bool yes = is(r, right, "true");
    if (left == NONE || (!yes && !is(r, right, "false")))
        return false;
    if (yes != pair(r, op, "=="))
        edit(r, r->tokens[left].start, r->tokens[left].start, "!");
    edit(r, r->tokens[op - 1].end, r->tokens[right].end, "%s", "");
    r->out->whole = (NLSourceSpan){r->tokens[left].start, r->tokens[right].end};
    return done(r, NL_FIX_SAFE);
}

/* ------------------------------------------------------------------------- */
/* Names. */

typedef enum {
    A_VALUE,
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
    case A_FIELD:
        return is(r, i + 1, ":") && !is(r, i + 2, ":") &&
               (is(r, i - 1, "{") || is(r, i - 1, ","));
    default:
        return upper(r, i) && (is(r, i - 1, "{") || is(r, i - 1, ","));
    }
}

/* Bool and U8 */
static bool type_name(Repairer *r, size_t token)
{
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
            return done(r, NL_FIX_LIKELY);
        }
    }
    return false;
}

/* ------------------------------------------------------------------------- */
/* Numbers. */

/* The type of a name, from its declaration above. */
static size_t number_type(const Repairer *r, size_t name)
{
    const size_t function = function_start(r, name);
    if (any(r, name, numbers))
        return name;
    if (function == NONE)
        return NONE;
    const bool field = name && is(r, name - 1, "@");
    for (size_t i = field ? r->count : name; i-- > (field ? 0 : function);) {
        if (!same(r, i, name) || !declares(r, i, field ? A_FIELD : A_VALUE))
            continue;
        return any(r, i + 2, numbers) ? i + 2 : NONE;
    }
    return NONE;
}

/* The type of the other side of the operator. */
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
        return "usize";
    (void)snprintf(name, 16, "%.*s", TEXT(r, type, type));
    return name;
}

static bool number(Repairer *r, size_t token)
{
    const Token t = r->tokens[token];
    char name[16];
    for (size_t i = t.start; i < t.end; ++i)
        if (!digit(r->text[i]))
            return false;
    if (token >= 2 && is(r, token - 1, "(") && any(r, token - 2, numbers))
        return false;
    edit(r, t.start, t.end, "%s(%.*s)", guessed_type(r, token, name),
         TEXT(r, token, token));
    r->out->apply_if_checked = true;
    return done(r, NL_FIX_LIKELY);
}

/* ------------------------------------------------------------------------- */
/* Statements and declarations. */

static bool insert(Repairer *r, size_t at, const char *text)
{
    edit(r, at, at, "%s", text);
    return done(r, NL_FIX_SAFE);
}

/* p.x */
static bool member(Repairer *r, size_t dot)
{
    if (!dot || !word(r, dot + 1) || is(r, dot + 2, "("))
        return false;
    const size_t from = receiver_start(r, dot - 1);
    edit(r, r->tokens[dot].start, r->tokens[dot].end, "@");
    r->out->whole = (NLSourceSpan){r->tokens[from == NONE ? dot : from].start,
                                   r->tokens[dot + 1].end};
    return done(r, NL_FIX_SAFE);
}

/* x = e; and x += e; cannot be written at all. Without the statement the rest
 * can be read. */
static bool assignment(Repairer *r, size_t token)
{
    static const char *const marks[] = {"+", "-", "*", "/", "%",
                                        "&", "|", "^", NULL};
    const size_t start = statement_start(r, token);
    if (!word(r, start) || any(r, start, keywords))
        return false;
    const size_t equal = any(r, start + 1, marks) ? start + 2 : start + 1;
    const size_t end = statement_end(r, equal + 1);
    if (!is(r, equal, "=") || pair(r, equal, "==") || !is(r, end, ";"))
        return false;
    edit(r, r->tokens[start].start, r->tokens[end].end, "%s", "");
    r->out->hint =
        "a let is not assigned again; give the new value a new name, "
        "or make it a variable of a loop and pass the next value in "
        "continue(...)";
    r->out->removes = true;
    return done(r, NL_FIX_PERSON);
}

static bool item_end(Repairer *r, size_t token)
{
    if (!token)
        return false;
    if (assignment(r, token))
        return true;
    static const char *const others[] = {"as", "fn", "struct", "sum", NULL};
    if (r->failed || any(r, token, others))
        return false;
    /* A word right after a word is some other statement of C or Rust. */
    const size_t start = statement_start(r, token);
    if (start + 1 == token && word(r, start) && word(r, token) &&
        any(r, start, keywords))
        return false;
    return insert(r, r->tokens[token - 1].end, ";");
}

static bool else_if(Repairer *r, size_t token)
{
    const size_t end = if_end(r, token);
    if (end == NONE)
        return false;
    edit(r, r->tokens[token].start, r->tokens[token].start, "{ ");
    edit(r, r->tokens[end].end, r->tokens[end].end, " }");
    r->out->whole = (NLSourceSpan){r->tokens[token].start, r->tokens[end].end};
    return done(r, NL_FIX_SAFE);
}

static bool missing_else(Repairer *r, size_t token)
{
    const bool ends = is(r, token, ";") || is(r, token, "}") ||
                      is(r, token, ")") || is(r, token, ",");
    return token && insert(r, r->tokens[token - 1].end,
                           ends ? " else { unit }" : " else { unit };");
}

static bool repair(Repairer *r, size_t i, NLSourceSpan at, const char *code)
{
    const Token t = r->tokens[i];
#define CODE(text) (strcmp(code, text) == 0)
    if (t.kind == QUOTED)
        return false;
    if (CODE("P5-EXPECTED-ITEM-END"))
        return item_end(r, i);
    if (CODE("P13-IF-ELSE-BLOCK"))
        return else_if(r, i);
    if (CODE("P13-IF-ELSE"))
        return missing_else(r, i);
    if (CODE("P5-EXPECTED-BINDING-EQUAL") && i && word(r, i) &&
        is(r, i - 1, "mut")) {
        edit(r, r->tokens[i - 1].start, t.start, "%s", "");
        r->out->whole =
            (NLSourceSpan){r->tokens[i > 1 ? i - 2 : i - 1].start, t.end};
        r->out->apply_if_checked = true;
        return done(r, NL_FIX_LIKELY);
    }
    if ((CODE("P9-RETURN-SEMICOLON") || CODE("P14-CONTROL-SEMICOLON")) && i &&
        !is(r, i, "as"))
        return insert(r, r->tokens[i - 1].end, ";");
    if (CODE("P11-PARAMETER-COLON") && i && is(r, i - 1, "nonnull")) {
        /* Only a function that C calls has it. */
        edit(r, r->tokens[i - 1].start, t.start, "%s", "");
        r->out->whole = (NLSourceSpan){r->tokens[i - 1].start, t.end};
        return done(r, NL_FIX_SAFE);
    }
    if (CODE("P3-UNKNOWN-TYPE"))
        return type_name(r, i);
    if (CODE("BOOL-COMPARISON-UNSUPPORTED"))
        return compared_bool(r, i);
    if (CODE("ASSERT-CONDITION-PROFILE")) {
        size_t end = i;
        while (end + 1 < r->count && r->tokens[end + 1].end <= at.end_byte)
            ++end;
        const size_t start = statement_start(r, i);
        if (end == i || start == NONE || !is(r, start, "assert"))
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
        return done(r, NL_FIX_LIKELY);
    }
    /* The rest is told by what stands there. */
    if (t.kind == NUMBER)
        return number(r, i);
    if (is(r, i, ".")) {
        /* The diagnostic describes both meanings of .len. */
        if (CODE("SOURCE-DOT-RESERVED") && is(r, i + 1, "len"))
            return false;
        return member(r, i);
    }
    if (groups(r, i))
        return true;
    return assignment(r, i);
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
    if (repair->fix_count)
        repair->fixes[repair->fix_count - 1].apply_if_checked =
            out->apply_if_checked;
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

static const char *foreign_spelling(Repairer *r, size_t i, const char *code)
{
    if (is(r, i, "=") && (!strcmp(code, "P13-IF-CLOSE") ||
                          (!strcmp(code, "P5-EXPRESSION-UNSUPPORTED") &&
                           is(r, called(r, i), "if"))))
        return "write `==` to compare values; `=` introduces a binding";
    if (is(r, i, "&") && !pair(r, i, "&&") && !(i && pair(r, i - 1, "&&")))
        return "use `loan_read(value) { |r| ... }` or "
               "`loan_write(value) { |w| ... }` for a scoped reference";
    const size_t start = statement_start(r, i);
    if (is(r, i, "const") || (is(r, start, "const") && word(r, start + 1)))
        return "use `let name = value` for a local binding or "
               "`ref<read,T>` for a read reference";
    return NULL;
}

/* Words for an operator that does not take the types of its sides. */
static void advise_operator(const NLRefusal *refusal, NLRepair *repair)
{
    const NLCheckDiagnostic *const found = &refusal->diagnostic;
    const char *const name = refusal->text + found->span.start_byte;
    const int length = (int)(found->span.end_byte - found->span.start_byte);
    const NLIntegerType *const type =
        found->same_operands ? nl_integer_kind(found->operand_type) : NULL;
    if (strcmp(found->diagnostic.code, "INTEGER-SHIFT-TYPE") == 0)
        (void)nl_repair_fix(
            repair, NL_FIX_SPELLING, NL_FIX_PERSON,
            "the left side is a u8, u16, u32 or u64 and the count is a usize, "
            "as in x %.*s usize(n)",
            length, name);
    else if (!found->same_operands)
        (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON, "%s",
                            "both sides need the same integer type; convert "
                            "one of them, as in usize(x)");
    else if (type && type->family == NL_INTEGER_MODULAR)
        (void)nl_repair_fix(
            repair, NL_FIX_SPELLING, NL_FIX_PERSON,
            "%s has no `%.*s`, only %s; to use it, convert both sides, as in "
            "usize(x) %.*s usize(y)",
            type->name, length, name,
            *name == '/' || *name == '%' ? "`+`, `-`, `*`, `==` and `!=`"
                                         : "the comparisons `==` and `!=`",
            length, name);
    else if (found->operand_type == NL_TYPE_BYTE)
        (void)nl_repair_fix(
            repair, NL_FIX_SPELLING, NL_FIX_PERSON,
            "byte has no `%.*s`; convert both sides, as in u8(x) %.*s u8(y)",
            length, name, length, name);
    else if (!type)
        (void)nl_repair_fix(
            repair, NL_FIX_SPELLING, NL_FIX_PERSON,
            "this type has no `%.*s`; it is not an integer type", length, name);
}

/* Words for a refusal that has no text to try. */
static void advise(Repairer *r, NLRepair *repair, size_t i,
                   const NLRefusal *refusal)
{
    const char *const code = refusal->diagnostic.diagnostic.code;
    static const struct {
        const char *code, *words;
    } advice[] = {
        {"P13-IF-RESULT",
         "end both arms with a value of the same type, or both with unit"},
        {"P5-DUPLICATE-BINDING", "give this let a name that is not used yet"},
        {"P2-LEXICAL-UNSUPPORTED",
         "there is no such mark; a comment starts with //, and text is a list "
         "of numbers, such as "
         "Array<u8, 2>{u8(104), u8(105)}"}};
    for (size_t k = 0; k < sizeof(advice) / sizeof(*advice); ++k)
        if (strcmp(code, advice[k].code) == 0) {
            (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON, "%s",
                                advice[k].words);
            return;
        }
    const size_t start = statement_start(r, i);
    const char *const other =
        is(r, start, "while") || is(r, start, "for")
            ? "the only loop is loop (i = usize(0)) { if (i >= n) { break "
              "unit; } else { unit }; ... continue(i + usize(1)); }"
        : is(r, i, "[") ? "an element is read(element(s, i)), and written with "
                          "store(element(s, i), value)"
                        : NULL;
    if (other) {
        (void)nl_repair_fix(repair, NL_FIX_SPELLING, NL_FIX_PERSON, "%s",
                            other);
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
    } else if (strcmp(code, "P6-EXHAUSTIVENESS") == 0) {
        (void)tell_arms(r, repair, i);
    } else {
        const size_t length = strlen(code);
        if (length > 5 && strcmp(code + length - 5, "-TYPE") == 0 &&
            (strncmp(code, "USIZE-", 6) == 0 ||
             strncmp(code, "INTEGER-", 8) == 0))
            advise_operator(refusal, repair);
    }
}

/* ------------------------------------------------------------------------- */

/* Whether a value of these types can have to be released, as far as their words
 * tell. */
static bool owns(const Repairer *r, size_t first, size_t last)
{
    static const char *const plain[] = {"bool",   "unit",  "byte",    "Option",
                                        "Result", "Array", "nonnull", NULL};
    for (size_t i = first; i <= last && i < r->count; ++i) {
        const bool view =
            is(r, i, "span") || is(r, i, "ref") || is(r, i, "ptr");
        const size_t end = view ? type_end(r, i) : i;
        if (end == NONE)
            return true;
        if (!view && word(r, i) && !any(r, i, plain) && !any(r, i, numbers) &&
            !(is(r, i + 1, ":") && !is(r, i + 2, ":")))
            return true;
        i = end;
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
    if (!plain || (r->tokens[function + 2].match > function + 3 &&
                   owns(r, function + 3, r->tokens[function + 2].match - 1))) {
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
    const char *const foreign =
        refusal->parsed ? NULL : foreign_spelling(&r, i, code);
    if (attempt) {
        found = without_body(&r, out, i);
        out->leaves = found;
    } else if (foreign) {
        (void)nl_repair_fix(out, NL_FIX_SPELLING, NL_FIX_PERSON, "%s", foreign);
    } else if (repair(&r, i, at, code) && !r.failed) {
        tell(&r, out);
        for (size_t k = 0; k < draft.count; ++k)
            nl_repair_edit(out, draft.edits[k].at, "%s", draft.edits[k].text);
        /* A likely spelling still has to be proved, and says so in the same
         * run; only what is left out can take a fact away. */
        out->guess = draft.removes;
    } else {
        advise(&r, out, i, refusal);
        /* Without words, a readable text goes to the next repairer. */
        found = !refusal->parsed || out->fix_count;
    }
    draft_clear(&draft);
    free(r.tokens);
    return found;
}
