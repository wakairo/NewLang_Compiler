#include "newlang/parser.h"
#include "array4_source_internal.h"
#include "newlang/lexer.h"
#include "ordinary_integer_internal.h"
#include "ordinary_name.h"
#include "syntax_internal.h"

#include <stdlib.h>
#include <string.h>

#ifndef NEWLANG_EXPERIMENTAL_OPTION_ARRAY4_SOURCE
#define NEWLANG_EXPERIMENTAL_OPTION_ARRAY4_SOURCE 0
#endif

struct NLParser {
    const NLSource *source;
    NLLexer lexer;
    NLToken token;
    bool have_token;
    size_t depth;
    size_t deepest; /* the deepest level that the current operand has used */
    bool match_scrutinee;
    NLSyntaxTree *tree; /* Owned only while a fragment call is active. */
    NLParseStatus status;
    NLParseDiagnostic failure;
};

static void fail(NLParser *parser, NLParseStatus status, NLSourceSpan span,
                 const char *code, const char *message)
{
    if (parser->status != NL_PARSE_OK) {
        return;
    }
    const char *category = "syntax";
    if (status == NL_PARSE_LEXICALLY_UNSUPPORTED ||
        status == NL_PARSE_SYNTAX_UNSUPPORTED) {
        category = "unsupported";
    } else if (status == NL_PARSE_OUT_OF_MEMORY ||
               status == NL_PARSE_RESOURCE_LIMIT) {
        category = "host";
    } else if (status == NL_PARSE_INTERNAL_ERROR) {
        category = "internal";
    }
    parser->status = status;
    parser->failure = (NLParseDiagnostic){
        {NL_DIAG_ERROR, category, code, message, NULL, NULL, 0}, span};
}

static bool peek(NLParser *parser)
{
    if (parser->status != NL_PARSE_OK) {
        return false;
    }
    if (!parser->have_token) {
        const NLLexResult result =
            nl_lexer_next(&parser->lexer, &parser->token);
        if (result == NL_LEX_INTERNAL_ERROR) {
            fail(parser, NL_PARSE_INTERNAL_ERROR, (NLSourceSpan){0, 0},
                 "P2-INTERNAL", "invalid lexer state");
            return false;
        }
        parser->have_token = true;
        if (result == NL_LEX_UNSUPPORTED) {
            fail(parser, NL_PARSE_LEXICALLY_UNSUPPORTED, parser->token.span,
                 "P2-LEXICAL-UNSUPPORTED",
                 "source spelling unsupported by P1 lexer");
            return false;
        }
    }
    return true;
}

static bool word(NLParser *parser, const char *spelling)
{
    if (!peek(parser) || parser->token.kind != NL_TOKEN_WORD) {
        return false;
    }
    NLSourceView view;
    if (!nl_source_view(parser->source, parser->token.span, &view)) {
        fail(parser, NL_PARSE_INTERNAL_ERROR, parser->token.span, "P2-INTERNAL",
             "invalid token span");
        return false;
    }
    const size_t length =
        strlen(spelling); /* Static grammar word, not lexeme. */
    return view.length == length && memcmp(view.bytes, spelling, length) == 0;
}

static bool punct(NLParser *parser, unsigned char spelling)
{
    if (!peek(parser) || parser->token.kind != NL_TOKEN_PUNCTUATION) {
        return false;
    }
    NLSourceView view;
    if (!nl_source_view(parser->source, parser->token.span, &view) ||
        view.length != 1) {
        fail(parser, NL_PARSE_INTERNAL_ERROR, parser->token.span, "P2-INTERNAL",
             "invalid punctuation span");
        return false;
    }
    return view.bytes[0] == spelling;
}

static bool flat_operator(NLParser *parser)
{
    return punct(parser, '=') || punct(parser, '!') || punct(parser, '<') ||
           punct(parser, '>') || punct(parser, '+') || punct(parser, '-') ||
           punct(parser, '*') || punct(parser, '/') || punct(parser, '%');
}

static unsigned char logical_operator(NLParser *parser)
{
    const unsigned char op = punct(parser, '&')   ? '&'
                             : punct(parser, '|') ? '|'
                                                  : 0;
    if (!op || parser->token.span.end_byte >= nl_source_length(parser->source))
        return 0;
    const size_t end = parser->token.span.end_byte;
    NLSourceView next;
    return nl_source_view(parser->source, (NLSourceSpan){end, end + 1},
                          &next) &&
                   next.bytes[0] == op
               ? op
               : 0;
}

static void consume(NLParser *parser)
{
    parser->have_token = false;
}

static bool expect_punct(NLParser *parser, unsigned char spelling,
                         const char *code, const char *message)
{
    if (punct(parser, spelling)) {
        consume(parser);
        return true;
    }
    if (peek(parser)) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, code, message);
    }
    return false;
}

static bool expect_word(NLParser *parser, const char *spelling,
                        const char *code, const char *message)
{
    if (word(parser, spelling)) {
        consume(parser);
        return true;
    }
    if (peek(parser)) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, code, message);
    }
    return false;
}

#define NUMBER_TEXT(number) #number
#define NODE_TEXT(number) NUMBER_TEXT(number)

static NLSyntaxNode *node(NLParser *parser, NLSyntaxKind kind,
                          NLSourceSpan span)
{
    if (parser->tree->node_count >= NL_PARSER_MAX_NODES) {
        fail(parser, NL_PARSE_RESOURCE_LIMIT, span, "P2-NODE-LIMIT",
             "the source has more than " NODE_TEXT(
                 NL_PARSER_MAX_NODES) " syntax nodes");
        return NULL;
    }
    NLSyntaxNode *const result =
        nl_syntax_node_create(parser->tree, kind, span);
    if (result == NULL) {
        fail(parser, NL_PARSE_OUT_OF_MEMORY, span, "P2-OUT-OF-MEMORY",
             "host allocation failed while constructing syntax");
    }
    return result;
}

static bool enter(NLParser *parser)
{
    if (!peek(parser)) {
        return false;
    }
    if (parser->depth >= NL_PARSER_MAX_DEPTH) {
        fail(parser, NL_PARSE_RESOURCE_LIMIT, parser->token.span,
             "P2-DEPTH-LIMIT",
             "P2 implementation recursive syntax depth exceeded");
        return false;
    }
    if (++parser->depth > parser->deepest)
        parser->deepest = parser->depth;
    return true;
}

static bool mode(NLParser *parser, NLAccessSyntax *out_mode)
{
    if (word(parser, "read")) {
        *out_mode = NL_ACCESS_READ;
    } else if (word(parser, "write")) {
        *out_mode = NL_ACCESS_WRITE;
    } else {
        if (peek(parser)) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P2-EXPECTED-MODE", "expected read or write access spelling");
        }
        return false;
    }
    consume(parser);
    return true;
}

static NLSyntaxNode *type_application(NLParser *, NLSourceSpan,
                                      const NLSyntaxNode *);
static NLSyntaxNode *type_in_context(NLParser *, bool);

/* Closed Option spellings; current token is < after Option. */
static NLSyntaxNode *option_type(NLParser *parser, NLSourceSpan start)
{
    if (!expect_punct(parser, '<', "REC-TYPE-PROFILE",
                      "expected Option argument"))
        goto profile;
    if (word(parser, "OneBacking")) {
        consume(parser);
        size_t end = parser->token.span.end_byte;
        if (!expect_punct(parser, '>', "ALLOCATED-TYPE-PROFILE",
                          "expected Option close"))
            return NULL;
        return node(parser, NL_SYNTAX_OPTION_BACKING,
                    (NLSourceSpan){start.start_byte, end});
    }
    if (!word(parser, "ptr")) {
        NLSyntaxNode *payload = type_in_context(parser, true);
        if (!payload || !peek(parser))
            return NULL;
        const size_t end = parser->token.span.end_byte;
        if (!expect_punct(parser, '>', "ARRAY4-OPTION-TYPE",
                          "expected Option close"))
            return NULL;
        NLSyntaxNode *apply = type_application(parser, start, payload);
        if (apply)
            apply->view.span.end_byte = end;
        return apply;
    }
    consume(parser);
    if (!expect_punct(parser, '<', "REC-TYPE-PROFILE", "expected ptr<H>") ||
        !peek(parser) || parser->token.kind != NL_TOKEN_WORD)
        goto profile;
    NLSyntaxNode *target =
        node(parser, NL_SYNTAX_TYPE_NAME, parser->token.span);
    if (target == NULL)
        return NULL;
    target->view.data.name = parser->token.span;
    consume(parser);
    if (!expect_punct(parser, '>', "REC-TYPE-PROFILE", "expected ptr close") ||
        !peek(parser))
        goto profile;
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, '>', "REC-TYPE-PROFILE", "expected Option close"))
        goto profile;
    NLSyntaxNode *result = node(parser, NL_SYNTAX_OPTION_PTR,
                                (NLSourceSpan){start.start_byte, end});
    if (result != NULL)
        result->view.data.ptr_type.target = target;
    return result;
profile:
    fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
         "REC-TYPE-PROFILE",
         "only exact Option<ptr<nominal>> is in this slice");
    return NULL;
}

static bool legacy_array_type(const NLSyntaxView *type, const NLSource *source)
{
    const NLSyntaxView *element = nl_syntax_node_view(type->data.array4.type);
    const NLSyntaxView *payload =
        element && element->kind == NL_SYNTAX_TYPE_APPLICATION
            ? nl_syntax_node_view(element->data.aggregate.type_arguments)
            : NULL;
    return type->data.array4.count == 4 && payload &&
           payload->kind == NL_SYNTAX_TYPE_NAME &&
           nl_array4_word(source, element->data.aggregate.type_name,
                          "Option") &&
           nl_array4_word(source, payload->data.name, "u8");
}

static NLSyntaxNode *fixed_array_type(NLParser *parser, NLSourceSpan start)
{
    if (!expect_punct(parser, '<', "ARRAY-TYPE", "expected Array argument"))
        return NULL;
    NLSyntaxNode *element = type_in_context(parser, true);
    if (!element ||
        !expect_punct(parser, ',', "ARRAY-TYPE", "expected static count"))
        return NULL;
    NLSourceView digits;
    if (!peek(parser) || parser->token.kind != NL_TOKEN_DIGITS ||
        !nl_source_view(parser->source, parser->token.span, &digits)) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, "ARRAY-COUNT",
             "expected a decimal Array extent");
        return NULL;
    }
    size_t count = 0;
    for (size_t i = 0; i < digits.length; ++i) {
        const unsigned digit = digits.bytes[i] - '0';
        if (count > (SIZE_MAX - digit) / 10) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "ARRAY-COUNT-RANGE", "Array extent exceeds native usize");
            return NULL;
        }
        count = count * 10 + digit;
    }
    consume(parser);
    if (!peek(parser))
        return NULL;
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, '>', "ARRAY-TYPE", "expected Array close"))
        return NULL;
    NLSyntaxNode *r = node(parser, NL_SYNTAX_FIXED_ARRAY_TYPE,
                           (NLSourceSpan){start.start_byte, end});
    if (!r)
        return NULL;
    r->view.data.array4.type = element;
    r->view.data.array4.count = count;
    if (NEWLANG_EXPERIMENTAL_OPTION_ARRAY4_SOURCE &&
        legacy_array_type(&r->view, parser->source))
        r->view.kind = NL_SYNTAX_ARRAY4_TYPE;
    return r;
}

static NLSyntaxNode *nominal_type_list(NLParser *parser, bool formals);

static NLSyntaxNode *type_application(NLParser *parser, NLSourceSpan name,
                                      const NLSyntaxNode *arguments)
{
    if (!arguments)
        return NULL;
    NLSyntaxNode *result = node(parser, NL_SYNTAX_TYPE_APPLICATION, name);
    if (result) {
        result->view.data.aggregate.type_name = name;
        result->view.data.aggregate.type_arguments = arguments;
    }
    return result;
}

static NLSyntaxNode *type_in_context(NLParser *parser, bool nominal_position)
{
    if (!enter(parser)) {
        return NULL;
    }
    NLSyntaxNode *result = NULL;
    if (parser->token.kind != NL_TOKEN_WORD) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P2-EXPECTED-TYPE",
             "expected a type in the closed P2 type grammar");
        goto done;
    }
    const NLSourceSpan first = parser->token.span;
    const bool is_exclusive = word(parser, "exclusive");
    if (is_exclusive) {
        consume(parser);
        if (!word(parser, "ref")) {
            /* A delimited bare name in nominal syntax can denote a formal. */
            if (nominal_position && (punct(parser, ',') || punct(parser, '}') ||
                                     punct(parser, '>'))) {
                result = node(parser, NL_SYNTAX_TYPE_NAME, first);
                if (result != NULL)
                    result->view.data.name = first;
            } else if (peek(parser)) {
                fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                     "P2-EXPECTED-REF", "expected ref after exclusive");
            }
            goto done;
        }
    }
    const NLSourceSpan name_span = parser->token.span;
    const bool is_array = word(parser, "Array");
    const bool is_option = word(parser, "Option");
    const bool is_result = word(parser, "Result");
    const bool is_ptr = word(parser, "ptr");
    const bool is_ref = word(parser, "ref");
    const bool is_span = !is_exclusive && word(parser, "span");
    consume(parser);
    if (!peek(parser)) {
        goto done;
    }
    if (!is_exclusive && is_array && punct(parser, '<')) {
        result = fixed_array_type(parser, name_span);
        goto done;
    }
    if (!is_exclusive && is_option && punct(parser, '<')) {
        result = option_type(parser, name_span);
        goto done;
    }
    if ((nominal_position || is_result) && !is_exclusive && !is_ptr &&
        !is_ref && !is_span && punct(parser, '<')) {
        const NLSyntaxNode *arguments = nominal_type_list(parser, false);
        result = type_application(parser, name_span, arguments);
        goto done;
    }
    if (!is_ptr && !is_ref && !is_span && punct(parser, '<')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P2-SYNTAX-UNSUPPORTED",
             "general generic type syntax is outside P2");
        goto done;
    }
    if (!is_exclusive &&
        (!(is_ptr || is_ref || is_span) || !punct(parser, '<'))) {
        result = node(parser, NL_SYNTAX_TYPE_NAME, name_span);
        if (result != NULL) {
            result->view.data.name = name_span;
        }
        goto done;
    }
    if (!expect_punct(parser, '<', "P2-EXPECTED-OPEN-TYPE",
                      "expected < after capability type name")) {
        goto done;
    }
    NLAccessSyntax access = NL_ACCESS_READ;
    if (!is_ptr && (!mode(parser, &access) ||
                    !expect_punct(parser, ',', "P2-EXPECTED-TYPE-COMMA",
                                  "expected comma after the access mode"))) {
        goto done;
    }
    NLSyntaxNode *const target = type_in_context(parser, false);
    if (target == NULL || !peek(parser)) {
        goto done;
    }
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, '>', "P2-EXPECTED-CLOSE-TYPE",
                      "expected > to close capability type")) {
        goto done;
    }
    result = node(parser,
                  is_ptr    ? NL_SYNTAX_TYPE_PTR
                  : is_span ? NL_SYNTAX_TYPE_SPAN
                            : NL_SYNTAX_TYPE_REF,
                  (NLSourceSpan){first.start_byte, end});
    if (result != NULL) {
        if (is_ptr) {
            result->view.data.ptr_type.target = target;
        } else {
            result->view.data.ref_type.access = access;
            result->view.data.ref_type.is_exclusive = is_exclusive;
            result->view.data.ref_type.target = target;
        }
    }
done:
    --parser->depth;
    return result;
}

static NLSyntaxNode *type(NLParser *parser)
{
    return type_in_context(parser, false);
}

static bool expression_extension(NLParser *parser)
{
    return parser->token.kind == NL_TOKEN_DIGITS || punct(parser, '.') ||
           punct(parser, '@') || punct(parser, '<') || punct(parser, '+') ||
           punct(parser, '-') || punct(parser, '*') || punct(parser, '/') ||
           punct(parser, '%') || punct(parser, '=') || punct(parser, '!') ||
           punct(parser, '&') || punct(parser, '|') || punct(parser, '?') ||
           punct(parser, '[') || punct(parser, '{') || punct(parser, '(') ||
           punct(parser, '>') || punct(parser, ':') || punct(parser, ';');
}

static NLSyntaxNode *expression(NLParser *parser)
{
    if (!enter(parser)) {
        return NULL;
    }
    NLSyntaxNode *result = NULL;
    if (parser->token.kind != NL_TOKEN_WORD) {
        const bool unsupported = expression_extension(parser);
        fail(parser,
             unsupported ? NL_PARSE_SYNTAX_UNSUPPORTED : NL_PARSE_SYNTAX_ERROR,
             parser->token.span,
             unsupported ? "P2-SYNTAX-UNSUPPORTED" : "P2-EXPECTED-EXPRESSION",
             unsupported ? "expression spelling outside the P2 subset"
                         : "expected name or free-function call");
        goto done;
    }
    const NLSourceSpan name_span = parser->token.span;
    consume(parser);
    if (!peek(parser)) {
        goto done;
    }
    if (!punct(parser, '(')) {
        result = node(parser, NL_SYNTAX_EXPR_NAME, name_span);
        if (result != NULL) {
            result->view.data.name = name_span;
        }
        goto done;
    }
    consume(parser);
    result = node(parser, NL_SYNTAX_EXPR_CALL, name_span);
    if (result == NULL || !peek(parser)) {
        goto done;
    }
    result->view.data.call.callee = name_span;
    NLSyntaxNode *tail = NULL;
    if (!punct(parser, ')')) {
        for (;;) {
            NLSyntaxNode *const argument = expression(parser);
            if (argument == NULL || !peek(parser)) {
                goto done;
            }
            if (tail == NULL) {
                result->view.data.call.arguments = argument;
            } else {
                tail->argument_next = argument;
            }
            tail = argument;
            ++result->view.data.call.argument_count;
            if (!punct(parser, ',')) {
                break;
            }
            consume(parser);
            if (punct(parser, ')')) {
                fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                     "P2-TRAILING-COMMA",
                     "trailing call comma is outside the P2 subset");
                goto done;
            }
        }
    }
    if (!peek(parser)) {
        goto done;
    }
    if (expression_extension(parser) || punct(parser, '(')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P2-SYNTAX-UNSUPPORTED",
             "call argument extension outside the P2 subset");
        goto done;
    }
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, ')', "P2-EXPECTED-CLOSE-CALL",
                      "expected comma or ) after call argument")) {
        goto done;
    }
    result->view.span.end_byte = end;
done:
    --parser->depth;
    return parser->status == NL_PARSE_OK ? result : NULL;
}

static NLSyntaxNode *name_expression(NLParser *parser, const char *message)
{
    if (!peek(parser)) {
        return NULL;
    }
    if (parser->token.kind != NL_TOKEN_WORD) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P2-EXPECTED-LOAN-NAME", message);
        return NULL;
    }
    const NLSourceSpan span = parser->token.span;
    consume(parser);
    NLSyntaxNode *const result = node(parser, NL_SYNTAX_EXPR_NAME, span);
    if (result != NULL) {
        result->view.data.name = span;
    }
    return result;
}

static NLSyntaxNode *binding(NLParser *parser)
{
    if (!peek(parser)) {
        return NULL;
    }
    const size_t start = parser->token.span.start_byte;
    if (!expect_word(parser, "let", "P2-EXPECTED-LET",
                     "expected let at binding fragment start") ||
        !peek(parser)) {
        return NULL;
    }
    if (parser->token.kind != NL_TOKEN_WORD) {
        const bool pattern =
            punct(parser, '(') || punct(parser, '[') || punct(parser, '{');
        fail(parser,
             pattern ? NL_PARSE_SYNTAX_UNSUPPORTED : NL_PARSE_SYNTAX_ERROR,
             parser->token.span, "P2-EXPECTED-BINDING-NAME",
             "P2 bindings require a single name; patterns unsupported");
        return NULL;
    }
    const NLSourceSpan name = parser->token.span;
    consume(parser);
    if (punct(parser, ':')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P2-SYNTAX-UNSUPPORTED",
             "binding type annotations are outside P2");
        return NULL;
    }
    if (!expect_punct(parser, '=', "P2-EXPECTED-BINDING-EQUAL",
                      "expected = after binding name")) {
        return NULL;
    }
    NLSyntaxNode *const initializer = expression(parser);
    if (initializer == NULL) {
        return NULL;
    }
    NLSyntaxNode *const result =
        node(parser, NL_SYNTAX_BINDING,
             (NLSourceSpan){start, initializer->view.span.end_byte});
    if (result != NULL) {
        result->view.data.binding.name = name;
        result->view.data.binding.initializer = initializer;
    }
    return result;
}

static bool loan_operand_extension(NLParser *parser)
{
    return punct(parser, '(') || punct(parser, '.') || punct(parser, '[') ||
           punct(parser, '<') || punct(parser, '>') || punct(parser, '+') ||
           punct(parser, '-') || punct(parser, '*') || punct(parser, '/') ||
           punct(parser, '%') || punct(parser, '&') || punct(parser, '|');
}

static NLSyntaxNode *loan(NLParser *parser)
{
    if (!peek(parser)) {
        return NULL;
    }
    const size_t start = parser->token.span.start_byte;
    if (!expect_word(parser, "loan", "P2-EXPECTED-LOAN",
                     "expected loan at loan fragment start")) {
        return NULL;
    }
    const bool is_exclusive = word(parser, "exclusive");
    if (is_exclusive) {
        consume(parser);
    }
    NLAccessSyntax access;
    if (!mode(parser, &access)) {
        return NULL;
    }
    NLSyntaxNode *const source =
        name_expression(parser, "expected loan source name");
    if (source == NULL) {
        return NULL;
    }
    NLSyntaxNode *stability = NULL;
    if (word(parser, "using")) {
        consume(parser);
        stability =
            name_expression(parser, "expected stability name after using");
        if (stability == NULL) {
            return NULL;
        }
    }
    if (loan_operand_extension(parser)) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P2-SYNTAX-UNSUPPORTED", "complex loan operands are outside P2");
        return NULL;
    }
    if (!expect_word(parser, "as", "P2-EXPECTED-AS",
                     "expected as after loan source/using clause") ||
        !peek(parser)) {
        return NULL;
    }
    if (parser->token.kind != NL_TOKEN_WORD) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P2-EXPECTED-LOAN-BINDING", "expected loan bound name");
        return NULL;
    }
    const NLSourceSpan bound_name = parser->token.span;
    consume(parser);
    if (!peek(parser)) {
        return NULL;
    }
    const NLSourceSpan open = parser->token.span;
    if (!expect_punct(parser, '{', "P2-EXPECTED-BODY",
                      "expected { to open loan body")) {
        return NULL;
    }
    size_t depth = 1;
    NLSourceSpan close = {0, 0};
    while (depth != 0) {
        if (!peek(parser)) {
            return NULL;
        }
        if (parser->token.kind == NL_TOKEN_EOF) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P2-UNCLOSED-BODY", "expected } to close loan body");
            return NULL;
        }
        if (punct(parser, '{')) {
            if (depth >= NL_PARSER_MAX_DEPTH) {
                fail(parser, NL_PARSE_RESOURCE_LIMIT, parser->token.span,
                     "P2-BODY-DEPTH-LIMIT",
                     "P2 implementation body brace depth exceeded");
                return NULL;
            }
            ++depth;
        } else if (punct(parser, '}')) {
            --depth;
            if (depth == 0) {
                close = parser->token.span;
            }
        }
        consume(parser);
    }
    NLSyntaxNode *const result =
        node(parser, NL_SYNTAX_LOAN, (NLSourceSpan){start, close.end_byte});
    if (result != NULL) {
        result->view.data.loan.access = access;
        result->view.data.loan.is_exclusive = is_exclusive;
        result->view.data.loan.source = source;
        result->view.data.loan.stability = stability;
        result->view.data.loan.binding = bound_name;
        result->view.data.loan.body_open = open;
        result->view.data.loan.body_interior =
            (NLSourceSpan){open.end_byte, close.start_byte};
        result->view.data.loan.body_close = close;
    }
    return result;
}

/* P5 uses a separate closed entry so P2's unsupported classifications remain
 * stable. Lists use the existing intrusive, tree-owned source-order link. */
static NLSyntaxNode *source_expression(NLParser *parser);
static NLSyntaxNode *source_primary(NLParser *parser);

/* The block that an arm, a loop or a function ends with. An operator after it
 * takes the whole construct, not the block. */
static NLSyntaxNode *source_lexical_block(NLParser *parser)
{
    return source_primary(parser);
}
static NLSyntaxNode *source_binding(NLParser *parser);

static void link_node(NLSyntaxNode **head, NLSyntaxNode **tail,
                      NLSyntaxNode *item)
{
    if (*tail == NULL) {
        *head = item;
    } else {
        (*tail)->argument_next = item;
    }
    *tail = item;
}

static NLSyntaxNode *source_name(NLParser *parser, NLSyntaxKind kind,
                                 bool reject_wildcard)
{
    if (!peek(parser))
        return NULL;
    if (punct(parser, '(') || punct(parser, '[') || punct(parser, '{') ||
        punct(parser, '.') || (reject_wildcard && word(parser, "_"))) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P5-PATTERN-UNSUPPORTED",
             "nested/rest/wildcard pattern outside P5");
        return NULL;
    }
    if (parser->token.kind != NL_TOKEN_WORD) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P5-EXPECTED-NAME", "expected receiver or field name");
        return NULL;
    }
    const NLSourceSpan span = parser->token.span;
    consume(parser);
    NLSyntaxNode *result = node(parser, kind, span);
    if (result != NULL && kind == NL_SYNTAX_RECEIVER) {
        result->view.data.receiver.name = span;
        result->view.data.receiver.field = span;
    } else if (result != NULL) {
        result->view.data.name = span;
    }
    return result;
}

/* field_name [':' binding_name] of a whole-value pattern. */
static NLSyntaxNode *pattern_field(NLParser *parser)
{
    NLSyntaxNode *field = source_name(parser, NL_SYNTAX_RECEIVER, false);
    if (field == NULL)
        return NULL;
    if (punct(parser, ':')) {
        consume(parser);
        const NLSyntaxNode *name =
            source_name(parser, NL_SYNTAX_RECEIVER, true);
        if (name == NULL)
            return NULL;
        field->view.data.receiver.name = name->view.data.receiver.name;
        field->view.span.end_byte = name->view.span.end_byte;
    }
    if (punct(parser, '{') || punct(parser, '(') || punct(parser, '.')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P5-PATTERN-UNSUPPORTED", "nested pattern outside P5");
        return NULL;
    }
    return field;
}

static NLSyntaxNode *source_continue(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    if (!expect_punct(parser, '(', "P14-CONTINUE-OPEN", "continue requires ("))
        return NULL;
    NLSyntaxNode *result = node(parser, NL_SYNTAX_CONTINUE, start),
                 *head = NULL, *tail = NULL;
    if (result == NULL)
        return NULL;
    const bool fence = parser->match_scrutinee;
    parser->match_scrutinee = false;
    while (peek(parser) && !punct(parser, ')')) {
        NLSyntaxNode *arg = source_expression(parser);
        if (arg == NULL)
            goto failed;
        link_node(&head, &tail, arg);
        ++result->view.data.call.argument_count;
        if (!punct(parser, ','))
            break;
        consume(parser);
        if (punct(parser, ')')) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P14-TRAILING-COMMA",
                 "control lists do not allow trailing comma");
            goto failed;
        }
    }
    result->view.data.call.arguments = head;
    if (!expect_punct(parser, ')', "P14-CONTINUE-CLOSE", "continue requires )"))
        goto failed;
    parser->match_scrutinee = fence;
    return result;
failed:
    parser->match_scrutinee = fence;
    return NULL;
}

static NLSyntaxNode *source_loop(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    if (!expect_punct(parser, '(', "P14-LOOP-OPEN",
                      "loop requires parameter parentheses"))
        return NULL;
    NLSyntaxNode *result = node(parser, NL_SYNTAX_LOOP, start), *head = NULL,
                 *tail = NULL;
    if (result == NULL)
        return NULL;
    const bool fence = parser->match_scrutinee;
    parser->match_scrutinee = false;
    while (peek(parser) && !punct(parser, ')')) {
        NLSyntaxNode *param =
            source_name(parser, NL_SYNTAX_LOOP_PARAMETER, true);
        if (param == NULL)
            goto failed;
        param->view.data.binding.name = param->view.data.name;
        if (!expect_punct(parser, '=', "P14-LOOP-INITIALIZER",
                          "loop parameter requires ="))
            goto failed;
        param->view.data.binding.initializer = source_expression(parser);
        if (param->view.data.binding.initializer == NULL)
            goto failed;
        link_node(&head, &tail, param);
        ++result->view.data.loop.count;
        if (!punct(parser, ','))
            break;
        consume(parser);
        if (punct(parser, ')')) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P14-TRAILING-COMMA",
                 "loop list does not allow trailing comma");
            goto failed;
        }
    }
    result->view.data.loop.parameters = head;
    if (!expect_punct(parser, ')', "P14-LOOP-CLOSE", "loop requires )"))
        goto failed;
    if (!punct(parser, '{')) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P14-LOOP-BLOCK", "loop requires lexical block");
        goto failed;
    }
    result->view.data.loop.body = source_lexical_block(parser);
    if (result->view.data.loop.body == NULL)
        goto failed;
    result->view.span.end_byte =
        nl_syntax_node_view(result->view.data.loop.body)->span.end_byte;
    parser->match_scrutinee = fence;
    return result;
failed:
    parser->match_scrutinee = fence;
    return NULL;
}

static NLSyntaxNode *source_block_contents(NLParser *parser, NLSourceSpan start)
{
    NLSyntaxNode *result = node(parser, NL_SYNTAX_BLOCK, start);
    NLSyntaxNode *head = NULL, *tail = NULL;
    if (result == NULL)
        return NULL;
    while (peek(parser) && !punct(parser, '}')) {
        const bool is_binding = word(parser, "let");
        const bool is_return = word(parser, "return");
        const bool is_break = word(parser, "break");
        const bool is_continue = word(parser, "continue");
        const NLSourceSpan return_start = parser->token.span;
        if (is_return || is_break)
            consume(parser);
        if ((is_return || is_break) && punct(parser, ';')) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 is_break ? "P14-BARE-BREAK" : "P9-BARE-RETURN",
                 "terminator requires an expression");
            return NULL;
        }
        NLSyntaxNode *item = is_continue  ? source_continue(parser)
                             : is_binding ? source_binding(parser)
                                          : source_expression(parser);
        if (item == NULL)
            return NULL;
        if (!punct(parser, ';')) {
            if (!is_binding && !is_return && !is_break && !is_continue &&
                punct(parser, '}')) {
                result->view.data.block.tail = item;
                break;
            }
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 is_return                   ? "P9-RETURN-SEMICOLON"
                 : (is_break || is_continue) ? "P14-CONTROL-SEMICOLON"
                                             : "P5-EXPECTED-ITEM-END",
                 "non-tail block item requires ;");
            return NULL;
        }
        const size_t end = parser->token.span.end_byte;
        consume(parser);
        if (is_continue) {
            item->view.span.end_byte = end;
        } else if (!is_binding) {
            NLSyntaxNode *statement =
                node(parser,
                     is_return  ? NL_SYNTAX_RETURN
                     : is_break ? NL_SYNTAX_BREAK
                                : NL_SYNTAX_STATEMENT,
                     (NLSourceSpan){(is_return || is_break)
                                        ? return_start.start_byte
                                        : item->view.span.start_byte,
                                    end});
            if (statement == NULL)
                return NULL;
            statement->view.data.statement.expression = item;
            item = statement;
        }
        link_node(&head, &tail, item);
        ++result->view.data.block.item_count;
    }
    result->view.data.block.items = head;
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, '}', "P5-EXPECTED-BLOCK-END", "expected }"))
        return NULL;
    result->view.span.end_byte = end;
    return result;
}

static NLSyntaxNode *source_block(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    return source_block_contents(parser, start);
}

/* §13.8 local loans name a lexical root or one fixed field. */
static NLSyntaxNode *source_local_loan(NLParser *parser, NLSourceSpan start,
                                       bool from_ptr, NLAccessSyntax access)
{
    consume(parser); /* ( */
    if (!peek(parser) || parser->token.kind != NL_TOKEN_WORD) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "LOCAL-LOAN-PROFILE",
             "only the simple-name loan profile is implemented");
        return NULL;
    }
    NLSyntaxNode *operand = source_name(parser, NL_SYNTAX_EXPR_NAME, false);
    if (operand == NULL)
        return NULL;
    if (!from_ptr && punct(parser, '@')) {
        consume(parser);
        NLSyntaxNode *field = source_name(parser, NL_SYNTAX_RECEIVER, false);
        if (field == NULL)
            return NULL;
        NLSyntaxNode *selection =
            node(parser, NL_SYNTAX_FIELD_DESIGNATOR, operand->view.span);
        if (selection == NULL)
            return NULL;
        selection->view.data.field_designator.base = operand->view.data.name;
        selection->view.data.field_designator.field = field->view.data.name;
        selection->view.span.end_byte = field->view.span.end_byte;
        operand = selection;
    }
    if (!punct(parser, ')')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "LOCAL-LOAN-PROFILE",
             "loan operand must be a simple local or bounded local@field");
        return NULL;
    }
    consume(parser);
    const NLSourceSpan open = parser->token.span;
    if (!punct(parser, '{')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "LOCAL-LOAN-PROFILE",
             "same-spelling general call policy is outside this profile");
        return NULL;
    }
    if (!expect_punct(parser, '{', "LOCAL-LOAN-BODY", "expected loan body") ||
        !expect_punct(parser, '|', "LOCAL-LOAN-BINDER", "expected |ref_name|"))
        return NULL;
    NLSyntaxNode *binder = source_name(parser, NL_SYNTAX_RECEIVER, true);
    if (binder == NULL ||
        !expect_punct(parser, '|', "LOCAL-LOAN-BINDER", "expected closing |"))
        return NULL;
    NLSyntaxNode *body = source_block_contents(parser, open);
    if (body == NULL)
        return NULL;
    NLSyntaxNode *result =
        node(parser,
             access == NL_ACCESS_WRITE ? NL_SYNTAX_LOCAL_WRITE_LOAN
                                       : NL_SYNTAX_LOCAL_READ_LOAN,
             (NLSourceSpan){start.start_byte, body->view.span.end_byte});
    if (result != NULL) {
        result->view.data.loan.source = operand;
        result->view.data.loan.binding = binder->view.data.name;
        result->view.data.loan.body = body;
        result->view.data.loan.from_ptr = from_ptr;
        result->view.data.loan.access = access;
    }
    return result;
}

static NLSyntaxNode *source_match(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    const bool previous = parser->match_scrutinee;
    parser->match_scrutinee = true;
    NLSyntaxNode *scrutinee = source_expression(parser);
    parser->match_scrutinee = previous;
    if (scrutinee == NULL ||
        !expect_punct(parser, '{', "P6-MATCH-OPEN", "expected match {"))
        return NULL;
    NLSyntaxNode *result = node(parser, NL_SYNTAX_MATCH, start);
    if (result == NULL)
        return NULL;
    result->view.data.match.scrutinee = scrutinee;
    NLSyntaxNode *head = NULL, *tail = NULL;
    while (peek(parser) && !punct(parser, '}')) {
        if (word(parser, "_") || parser->token.kind == NL_TOKEN_DIGITS) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 "P6-PATTERN-UNSUPPORTED",
                 "wildcard/literal arms are outside the closed pattern forms");
            return NULL;
        }
        NLSyntaxNode *pattern = source_name(parser, NL_SYNTAX_MATCH_ARM, true);
        if (pattern == NULL)
            return NULL;
        pattern->view.data.arm.variant = pattern->view.data.name;
        if (punct(parser, '(')) {
            consume(parser);
            pattern->view.data.arm.payload = true;
            pattern->view.data.arm.wildcard = word(parser, "_");
            if (peek(parser) && parser->token.kind != NL_TOKEN_WORD &&
                !punct(parser, ')')) {
                fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                     "P6-PATTERN-UNSUPPORTED",
                     "general payload patterns are outside P6");
                return NULL;
            }
            NLSyntaxNode *binding =
                source_name(parser, NL_SYNTAX_RECEIVER, false);
            if (binding == NULL)
                return NULL;
            pattern->view.data.arm.binding = binding->view.data.name;
            if (punct(parser, '(') || punct(parser, '{') ||
                punct(parser, '.') || punct(parser, ':')) {
                fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                     "P6-PATTERN-UNSUPPORTED",
                     "nested/qualified patterns are outside P6");
                return NULL;
            }
            if (!expect_punct(parser, ')', "P6-PATTERN-END",
                              "expected single binding or _"))
                return NULL;
        }
        if (!punct(parser, '=')) {
            bool general = punct(parser, '.') || punct(parser, ':') ||
                           punct(parser, '|') || word(parser, "if");
            fail(parser,
                 general ? NL_PARSE_SYNTAX_UNSUPPORTED : NL_PARSE_SYNTAX_ERROR,
                 parser->token.span,
                 general ? "P6-PATTERN-UNSUPPORTED" : "P6-ARROW",
                 general
                     ? "only unqualified closed variant patterns are supported"
                     : "match requires =>");
            return NULL;
        }
        size_t arrow_end = parser->token.span.end_byte;
        consume(parser);
        if (!punct(parser, '>') || parser->token.span.start_byte != arrow_end) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, "P6-ARROW",
                 "match requires adjacent =>");
            return NULL;
        }
        consume(parser);
        if (!punct(parser, '{')) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P6-ARM-BLOCK", "match arm requires lexical block");
            return NULL;
        }
        NLSyntaxNode *body = source_lexical_block(parser);
        if (body == NULL)
            return NULL;
        pattern->view.data.arm.body = body;
        pattern->view.span.end_byte = body->view.span.end_byte;
        link_node(&head, &tail, pattern);
        ++result->view.data.match.arm_count;
        if (!punct(parser, ','))
            break;
        consume(parser);
    }
    result->view.data.match.arms = head;
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, '}', "P6-ARM-SEPARATOR",
                      "expected comma or match }"))
        return NULL;
    result->view.span.end_byte = end;
    return result;
}

static NLSyntaxNode *source_if(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    if (!expect_punct(parser, '(', "P13-IF-OPEN", "if requires (condition)"))
        return NULL;
    const bool previous = parser->match_scrutinee;
    parser->match_scrutinee = false;
    NLSyntaxNode *condition = source_expression(parser);
    parser->match_scrutinee = previous;
    if (condition == NULL ||
        !expect_punct(parser, ')', "P13-IF-CLOSE", "if condition requires )"))
        return NULL;
    if (!punct(parser, '{')) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, "P13-IF-THEN",
             "if requires a then lexical block");
        return NULL;
    }
    parser->match_scrutinee = false;
    NLSyntaxNode *then_block = source_lexical_block(parser);
    parser->match_scrutinee = previous;
    if (then_block == NULL)
        return NULL;
    if (!word(parser, "else")) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, "P13-IF-ELSE",
             "if requires else and a lexical block");
        return NULL;
    }
    consume(parser);
    if (!punct(parser, '{')) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P13-IF-ELSE-BLOCK", "else requires a lexical block; no else if");
        return NULL;
    }
    parser->match_scrutinee = false;
    NLSyntaxNode *else_block = source_lexical_block(parser);
    parser->match_scrutinee = previous;
    if (else_block == NULL)
        return NULL;
    NLSyntaxNode *result = node(parser, NL_SYNTAX_IF, start);
    if (result != NULL) {
        result->view.span.end_byte = else_block->view.span.end_byte;
        result->view.data.conditional.condition = condition;
        result->view.data.conditional.then_block = then_block;
        result->view.data.conditional.else_block = else_block;
    }
    return result;
}

/* Draft17.24 closed builtin routes; no general generic-call grammar. */
static NLSyntaxNode *allocated_call(NLParser *parser, NLSourceSpan name,
                                    NLSyntaxKind kind)
{
    NLSyntaxNode *target = NULL;
    NLAccessSyntax access = NL_ACCESS_READ;
    const size_t count = kind == NL_SYNTAX_ALLOCATED_TRY   ? 0
                         : kind == NL_SYNTAX_ALLOCATED_REF ? 2
                                                           : 1;
    if (kind != NL_SYNTAX_ALLOCATED_REF) {
        if (!expect_punct(parser, '<', "ALLOCATED-CALL-TYPE",
                          "expected exact <H>"))
            return NULL;
        target = peek(parser) ? type_in_context(parser, true) : NULL;
        if (target == NULL ||
            !expect_punct(parser, '>', "ALLOCATED-CALL-TYPE", "expected >"))
            return NULL;
    }
    if (!expect_punct(parser, '(', "ALLOCATED-CALL-ARITY", "expected ("))
        return NULL;
    if (kind == NL_SYNTAX_ALLOCATED_REF) {
        if (!word(parser, "read") && !word(parser, "write")) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 "ALLOCATED-REF-ACCESS",
                 "explicit reloan requires read or write mode");
            return NULL;
        }
        access = word(parser, "write") ? NL_ACCESS_WRITE : NL_ACCESS_READ;
        consume(parser);
        if (!expect_punct(parser, ',', "ALLOCATED-CALL-ARITY",
                          "expected comma after access mode"))
            return NULL;
    }
    NLSyntaxNode *result = node(parser, kind, name), *last = NULL;
    if (result == NULL)
        return NULL;
    result->view.data.call.callee = name;
    result->view.data.call.type = target;
    result->view.data.call.access = access;
    for (size_t i = 0; i < count; ++i) {
        NLSyntaxNode *arg = source_name(parser, NL_SYNTAX_EXPR_NAME, false);
        if (arg == NULL)
            return NULL;
        if (last == NULL)
            result->view.data.call.arguments = arg;
        else
            last->argument_next = arg;
        last = arg;
        ++result->view.data.call.argument_count;
        if (i + 1 < count && !expect_punct(parser, ',', "ALLOCATED-CALL-ARITY",
                                           "expected comma"))
            return NULL;
    }
    size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, ')', "ALLOCATED-CALL-ARITY",
                      "expected exact builtin operands"))
        return NULL;
    result->view.span.end_byte = end;
    return result;
}

/* After a name, look for a type argument list followed by { or Result's ::. A
 * comparison keeps the existing expression path, including comparisons in
 * an IF condition. Retained-body parsing uses the same token lookahead. */
static bool applied_constructor(NLParser *parser, bool result_type)
{
    if (!punct(parser, '<') || (parser->match_scrutinee && !result_type))
        return false;
    NLLexer look = parser->lexer;
    NLToken token;
    size_t depth = 1;
    while (nl_lexer_next(&look, &token) == NL_LEX_TOKEN) {
        if (token.kind == NL_TOKEN_WORD)
            continue;
        NLSourceView spelling;
        if (token.kind != NL_TOKEN_PUNCTUATION ||
            !nl_source_view(parser->source, token.span, &spelling))
            return false;
        switch (spelling.bytes[0]) {
        case '<':
            if (++depth > NL_PARSER_MAX_DEPTH)
                return false;
            break;
        case '>':
            if (--depth == 0) {
                if (nl_lexer_next(&look, &token) != NL_LEX_TOKEN ||
                    token.kind != NL_TOKEN_PUNCTUATION ||
                    !nl_source_view(parser->source, token.span, &spelling))
                    return false;
                return (spelling.bytes[0] == '{' && !parser->match_scrutinee) ||
                       (result_type && spelling.bytes[0] == ':');
            }
            break;
        case ',':
            break;
        default:
            return false;
        }
    }
    return false;
}

/* Parse a well-formed nonempty list. The checker owns the arity of a given
 * declaration, even for the initial single-formal source profile. */
static NLSyntaxNode *nominal_type_list(NLParser *parser, bool formals)
{
    consume(parser); /* < */
    NLSyntaxNode *head = NULL, *tail = NULL;
    for (;;) {
        NLSyntaxNode *argument =
            formals ? source_name(parser, NL_SYNTAX_TYPE_NAME, true)
                    : type_in_context(parser, true);
        if (argument == NULL)
            return NULL;
        link_node(&head, &tail, argument);
        if (!punct(parser, ','))
            break;
        consume(parser);
    }
    if (!expect_punct(parser, '>', "NOMINAL-TYPE-LIST-CLOSE",
                      "expected > after nominal type list"))
        return NULL;
    return head;
}

/* Whether the sign at the token negates an expression, not a literal. */
static bool negated_operand(NLParser *parser)
{
    NLParser ahead = *parser;
    consume(&ahead);
    return peek(&ahead) && (ahead.token.kind == NL_TOKEN_WORD ||
                            punct(&ahead, '{') || punct(&ahead, '-'));
}

static NLSyntaxNode *source_primary(NLParser *parser)
{
    if (!enter(parser))
        return NULL;
    NLSyntaxNode *result = NULL;
    bool ordinary_unchecked = false;
    NLSourceSpan unchecked_name = {0};
    if (word(parser, "unchecked")) {
        unchecked_name = parser->token.span;
        consume(parser);
        if (word(parser, "ref_from_ptr")) {
            consume(parser);
            result =
                allocated_call(parser, unchecked_name, NL_SYNTAX_ALLOCATED_REF);
            if (result && result->view.data.call.access != NL_ACCESS_READ) {
                fail(parser, NL_PARSE_SYNTAX_ERROR, result->view.span,
                     "UNCHECKED-READ-MODE",
                     "contextual unchecked permits only explicit read mode");
                result = NULL;
            }
            if (result)
                result->unchecked_read = true;
            goto done;
        }
        ordinary_unchecked = true;
    }
    if (ordinary_unchecked)
        goto ordinary_name;
    if (word(parser, "loop")) {
        result = source_loop(parser);
        goto done;
    }
    if (word(parser, "continue") || word(parser, "break")) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P14-CONTROL-ITEM",
             "continue/break are dedicated terminating block items");
        goto done;
    }
    if (word(parser, "if")) {
        result = source_if(parser);
        goto done;
    }
    if (word(parser, "else")) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P13-ELSE-CONTEXT", "else is only valid after an if then block");
        goto done;
    }
    if (word(parser, "fn")) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P11-LOCAL-DECLARATION", "fn declaration is top-level only");
        goto done;
    }
    if (word(parser, "return")) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P9-RETURN-ITEM",
             "return is a terminating block item, not an expression");
        goto done;
    }
    if (word(parser, "match")) {
        result = source_match(parser);
        goto done;
    }
    if (punct(parser, '{')) {
        result = source_block(parser);
        goto done;
    }
ordinary_name:
    if (!ordinary_unchecked && parser->token.kind != NL_TOKEN_WORD) {
        fail(parser,
             expression_extension(parser) ? NL_PARSE_SYNTAX_UNSUPPORTED
                                          : NL_PARSE_SYNTAX_ERROR,
             parser->token.span, "P5-EXPECTED-EXPRESSION",
             !punct(parser, '(')
                 ? "expected name, call, registered aggregate or lexical block"
                 : "parentheses do not group; write { a + b }");
        goto done;
    }
    const bool exact_array = !ordinary_unchecked && word(parser, "Array");
    const bool exact_option = !ordinary_unchecked && word(parser, "Option");
    const bool exact_result = !ordinary_unchecked && word(parser, "Result");
    const bool bool_literal =
        !ordinary_unchecked && (word(parser, "true") || word(parser, "false"));
    const NLIntegerType *integer =
        ordinary_unchecked
            ? NULL
            : nl_integer_type_name(parser->source, parser->token.span);
    const bool read_loan = !ordinary_unchecked && word(parser, "loan_read");
    const bool ending_loan =
        !ordinary_unchecked && word(parser, "loan_exclusive_read");
    const bool allocate =
        !ordinary_unchecked && word(parser, "try_allocate_one");
    const bool heap = !ordinary_unchecked && word(parser, "try_heap_array");
    const bool into = !ordinary_unchecked && word(parser, "into_slot");
    const bool erase = !ordinary_unchecked && word(parser, "erase_slot");
    const bool reloan = !ordinary_unchecked && word(parser, "ref_from_ptr");
    const bool ptr_loan = !ordinary_unchecked && word(parser, "loan_read_ptr");
    const bool write_loan = !ordinary_unchecked && word(parser, "loan_write");
    const NLSourceSpan name =
        ordinary_unchecked ? unchecked_name : parser->token.span;
    if (!ordinary_unchecked)
        consume(parser);
    const bool applied = applied_constructor(parser, exact_result);
    if (exact_array && !applied && punct(parser, '<')) {
        NLSyntaxNode *t = fixed_array_type(parser, name);
        if (t == NULL || !expect_punct(parser, '{', "ARRAY4-OPEN",
                                       "expected Array initializer"))
            goto done;
        NLSyntaxNode *head = NULL, *tail = NULL;
        size_t count = 0;
        while (!punct(parser, '}')) {
            NLSyntaxNode *element = source_expression(parser);
            if (element == NULL)
                goto done;
            if (tail != NULL)
                tail->argument_next = element;
            else
                head = element;
            tail = element;
            ++count;
            if (!punct(parser, ','))
                break;
            consume(parser);
        }
        const size_t end = parser->token.span.end_byte;
        if (!expect_punct(parser, '}', "ARRAY4-CLOSE",
                          "expected Array initializer close"))
            goto done;
        const NLSyntaxKind kind = t->view.kind == NL_SYNTAX_ARRAY4_TYPE
                                      ? NL_SYNTAX_ARRAY4_CONSTRUCTOR
                                      : NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR;
        result = node(parser, kind, (NLSourceSpan){name.start_byte, end});
        if (result != NULL) {
            result->view.data.array4.type = t;
            result->view.data.array4.elements = head;
            result->view.data.array4.count = count;
        }
        goto done;
    }
    /* A bare spelling in a value position uses ordinary name resolution. */
    if (!applied && (allocate || into || erase || reloan) &&
        (punct(parser, '<') || punct(parser, '('))) {
        result = allocated_call(parser, name,
                                allocate ? NL_SYNTAX_ALLOCATED_TRY
                                : into   ? NL_SYNTAX_ALLOCATED_INTO_SLOT
                                : erase  ? NL_SYNTAX_ALLOCATED_ERASE_SLOT
                                         : NL_SYNTAX_ALLOCATED_REF);
        goto done;
    }
    if ((read_loan || ptr_loan || write_loan || ending_loan) &&
        punct(parser, '(')) {
        const NLAccessSyntax access =
            write_loan ? NL_ACCESS_WRITE : NL_ACCESS_READ;
        result = source_local_loan(parser, name, ptr_loan, access);
        if (result != NULL)
            result->view.data.loan.is_exclusive = ending_loan;
        goto done;
    }
    NLSyntaxNode *element = NULL;
    if (!applied && heap && punct(parser, '<')) {
        consume(parser);
        element = type_in_context(parser, true);
        if (element == NULL ||
            !expect_punct(parser, '>', "HEAP-ARRAY-CALL-TYPE", "expected >"))
            goto done;
        if (!punct(parser, '(')) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "HEAP-ARRAY-CALL-ARITY", "expected (");
            goto done;
        }
    }
    NLSyntaxNode *type_arguments =
        applied ? nominal_type_list(parser, false) : NULL;
    if (applied && type_arguments == NULL)
        goto done;
    NLSyntaxNode *qualified_type = NULL;
    if (!applied && exact_option && punct(parser, '<')) {
        qualified_type = option_type(parser, name);
        if (qualified_type == NULL)
            goto done;
        if (!punct(parser, ':') && !punct(parser, '.')) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 "REC-CONSTRUCTOR-PROFILE",
                 "exact Option type requires a constructor");
            goto done;
        }
    }
    if (punct(parser, '.')) {
        NLParser ahead = *parser;
        consume(&ahead);
        fail(
            parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
            "SOURCE-DOT-RESERVED",
            word(&ahead, "len")
                ? ".len is reserved. Use `value@len` for a field named "
                  "`len`, or `len(span)` for the length of a borrowed span"
                : ". is reserved; use bounded local@field or SumType::Variant");
        goto done;
    }
    if (qualified_type == NULL && punct(parser, '@')) {
        consume(parser);
        NLSyntaxNode *field = source_name(parser, NL_SYNTAX_RECEIVER, false);
        if (field == NULL)
            goto done;
        result =
            node(parser, NL_SYNTAX_FIELD_DESIGNATOR,
                 (NLSourceSpan){name.start_byte, field->view.span.end_byte});
        if (result == NULL)
            goto done;
        result->view.data.field_designator.base = name;
        result->view.data.field_designator.field = field->view.data.name;
    } else if (punct(parser, ':')) {
        if (type_arguments) {
            const NLSyntaxNode *second =
                nl_syntax_next_argument(type_arguments);
            if (!second || nl_syntax_next_argument(second)) {
                fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, name,
                     "RESULT-CONSTRUCTOR-TYPE-PROFILE",
                     "Result constructor requires two payload types");
                goto done;
            }
            qualified_type = type_application(parser, name, type_arguments);
            if (!qualified_type)
                goto done;
        }
        const size_t first_end = parser->token.span.end_byte;
        consume(parser);
        if (!punct(parser, ':') || parser->token.span.start_byte != first_end) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "SUM-CONSTRUCTOR-SEPARATOR",
                 "sum constructor requires adjacent ::");
            goto done;
        }
        consume(parser);
        NLSyntaxNode *variant = source_name(parser, NL_SYNTAX_RECEIVER, false);
        if (variant == NULL)
            goto done;
        result = node(parser, NL_SYNTAX_SUM_CONSTRUCTOR, name);
        if (result == NULL)
            goto done;
        result->view.data.constructor.type = qualified_type;
        result->view.data.constructor.qualifier = name;
        result->view.data.constructor.variant = variant->view.data.name;
        result->view.span.end_byte = variant->view.span.end_byte;
        if (punct(parser, '(')) {
            result->view.data.constructor.parentheses = true;
            consume(parser);
            const bool previous = parser->match_scrutinee;
            parser->match_scrutinee = false;
            NLSyntaxNode *head = NULL, *tail = NULL;
            if (!punct(parser, ')')) {
                for (;;) {
                    NLSyntaxNode *arg = source_expression(parser);
                    if (arg == NULL)
                        break;
                    link_node(&head, &tail, arg);
                    ++result->view.data.constructor.argument_count;
                    if (!punct(parser, ','))
                        break;
                    consume(parser);
                    if (punct(parser, ')')) {
                        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                             "P6-CONSTRUCTOR-COMMA",
                             "constructor has no trailing comma");
                        break;
                    }
                }
            }
            parser->match_scrutinee = previous;
            result->view.data.constructor.arguments = head;
            size_t end = parser->token.span.end_byte;
            if (!expect_punct(parser, ')', "P6-CONSTRUCTOR-END",
                              "expected constructor )"))
                goto done;
            result->view.span.end_byte = end;
        }
    } else if (punct(parser, '{') && !parser->match_scrutinee) {
        consume(parser);
        result = node(parser, NL_SYNTAX_AGGREGATE, name);
        if (result == NULL)
            goto done;
        result->view.data.aggregate.type_name = name;
        result->view.data.aggregate.type_arguments = type_arguments;
        NLSyntaxNode *head = NULL, *tail = NULL;
        if (punct(parser, '}')) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P5-EMPTY-AGGREGATE", "aggregate requires at least one field");
            goto done;
        }
        for (;;) {
            NLSyntaxNode *field = source_name(parser, NL_SYNTAX_FIELD, false);
            if (field == NULL)
                goto done;
            const NLSourceSpan field_name = field->view.data.name;
            if (punct(parser, ',') || punct(parser, '}')) {
                fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                     "P5-FIELD-SHORTHAND-UNSUPPORTED",
                     "field shorthand construction outside P5");
                goto done;
            }
            if (!expect_punct(parser, ':', "P5-EXPECTED-FIELD-COLON",
                              "field initializer requires :"))
                goto done;
            NLSyntaxNode *value = source_expression(parser);
            if (value == NULL)
                goto done;
            field->view.data.binding.name = field_name;
            field->view.data.binding.initializer = value;
            field->view.span.end_byte = value->view.span.end_byte;
            link_node(&head, &tail, field);
            ++result->view.data.aggregate.count;
            if (!punct(parser, ','))
                break;
            consume(parser);
            if (punct(parser, '}'))
                break;
        }
        result->view.data.aggregate.fields = head;
        const size_t end = parser->token.span.end_byte;
        if (!expect_punct(parser, '}', "P5-EXPECTED-AGGREGATE-END",
                          "expected , or }"))
            goto done;
        result->view.span.end_byte = end;
    } else if (punct(parser, '(')) {
        consume(parser);
        /* A typed decimal is one literal, including a signed payload.
         * Ordinary argument expressions still use the call/conversion path. */
        if (integer && peek(parser) &&
            (parser->token.kind == NL_TOKEN_DIGITS ||
             (punct(parser, '-') && !negated_operand(parser)))) {
            const bool negative = punct(parser, '-');
            if (negative)
                consume(parser);
            if (!peek(parser) || parser->token.kind != NL_TOKEN_DIGITS) {
                fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                     "INTEGER-LITERAL-PAYLOAD", "expected decimal digits");
                goto done;
            }
            const NLSyntaxKind kind =
                negative                         ? NL_SYNTAX_INTEGER_LITERAL
                : integer->kind == NL_TYPE_U8    ? NL_SYNTAX_U8_LITERAL
                : integer->kind == NL_TYPE_U16   ? NL_SYNTAX_U16_LITERAL
                : integer->kind == NL_TYPE_USIZE ? NL_SYNTAX_USIZE_LITERAL
                                                 : NL_SYNTAX_INTEGER_LITERAL;
            result = node(parser, kind, name);
            if (!result)
                goto done;
            const NLSourceSpan digits = parser->token.span;
            if (kind == NL_SYNTAX_INTEGER_LITERAL) {
                result->view.data.integer_literal.type = name;
                result->view.data.integer_literal.digits = digits;
                result->view.data.integer_literal.negative = negative;
            } else if (kind == NL_SYNTAX_U8_LITERAL) {
                result->view.data.u8_digits = digits;
            } else if (kind == NL_SYNTAX_U16_LITERAL) {
                result->view.data.u16_digits = digits;
            } else {
                result->view.data.usize_digits = digits;
            }
            consume(parser);
            if (!peek(parser))
                goto done;
            const size_t end = parser->token.span.end_byte;
            if (!expect_punct(
                    parser, ')',
                    kind == NL_SYNTAX_U8_LITERAL      ? "V1-U8-LITERAL-END"
                    : kind == NL_SYNTAX_U16_LITERAL   ? "U16-LITERAL-END"
                    : kind == NL_SYNTAX_USIZE_LITERAL ? "USIZE-LITERAL-END"
                                                      : "INTEGER-LITERAL-END",
                    "expected ) after typed decimal payload"))
                goto done;
            result->view.span.end_byte = end;
            goto done;
        }
        result = node(parser, NL_SYNTAX_EXPR_CALL, name);
        if (result == NULL)
            goto done;
        result->view.data.call.callee = name;
        result->view.data.call.type = element;
        NLSyntaxNode *head = NULL, *tail = NULL;
        if (!punct(parser, ')')) {
            for (;;) {
                const bool previous = parser->match_scrutinee;
                parser->match_scrutinee = false;
                NLSyntaxNode *arg = source_expression(parser);
                parser->match_scrutinee = previous;
                if (arg == NULL)
                    goto done;
                link_node(&head, &tail, arg);
                ++result->view.data.call.argument_count;
                if (!punct(parser, ','))
                    break;
                consume(parser);
                if (punct(parser, ')')) {
                    fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED,
                         parser->token.span, "P2-TRAILING-COMMA",
                         "trailing call comma outside selected subset");
                    goto done;
                }
            }
        }
        result->view.data.call.arguments = head;
        if (expression_extension(parser) && !punct(parser, ')')) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 "P5-EXPRESSION-UNSUPPORTED",
                 "call argument extension outside P5");
            goto done;
        }
        const size_t end = parser->token.span.end_byte;
        if (!expect_punct(parser, ')', "P5-EXPECTED-CALL-END",
                          "expected , or )"))
            goto done;
        result->view.span.end_byte = end;
    } else {
        result = node(
            parser, bool_literal ? NL_SYNTAX_BOOL_LITERAL : NL_SYNTAX_EXPR_NAME,
            name);
        if (result != NULL && !bool_literal)
            result->view.data.name = name;
    }
    if (peek(parser) && expression_extension(parser) && !punct(parser, ';') &&
        !punct(parser, '=') && !flat_operator(parser) &&
        !logical_operator(parser) &&
        !(parser->match_scrutinee && punct(parser, '{'))) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P5-EXPRESSION-UNSUPPORTED", "expression extension outside P5");
    }
done:
    --parser->depth;
    return parser->status == NL_PARSE_OK ? result : NULL;
}

/* A minus sign or ! before a primary. The operand can start with another. */
static NLSyntaxNode *source_term(NLParser *parser)
{
    const bool inverts = punct(parser, '!');
    if (!inverts && !punct(parser, '-'))
        return source_primary(parser);
    const NLSourceSpan sign = parser->token.span;
    consume(parser);
    if (!enter(parser))
        return NULL;
    NLSyntaxNode *const operand = source_term(parser);
    --parser->depth;
    NLSyntaxNode *const result =
        operand
            ? node(parser, inverts ? NL_SYNTAX_NOT : NL_SYNTAX_NEGATION,
                   (NLSourceSpan){sign.start_byte, operand->view.span.end_byte})
            : NULL;
    if (result != NULL) {
        result->view.data.equality.right = operand;
        result->view.data.equality.operator_span = sign;
    }
    return result;
}

typedef enum InfixRank {
    INFIX_NONE,
    INFIX_COMPARISON,
    INFIX_SUM,
    INFIX_PRODUCT,
    INFIX_SHIFT,
} InfixRank;

typedef struct Infix {
    InfixRank rank;
    NLSyntaxKind kind;
    NLSourceSpan span;
} Infix;

/* The operator at the current token, which stays unread. Two characters make
 * one operator only when nothing stands between them. */
static Infix infix_at(NLParser *parser)
{
    if (!flat_operator(parser))
        return (Infix){0};
    NLSourceSpan span = parser->token.span;
    NLSourceView spelling;
    if (!nl_source_view(parser->source, span, &spelling))
        return (Infix){0};
    const unsigned char first = spelling.bytes[0];
    unsigned char second = 0;
    if (span.end_byte < nl_source_length(parser->source) &&
        nl_source_view(parser->source,
                       (NLSourceSpan){span.end_byte, span.end_byte + 1},
                       &spelling))
        second = spelling.bytes[0];
    switch (first) {
    case '+':
        return (Infix){INFIX_SUM, NL_SYNTAX_USIZE_ADDITION, span};
    case '-':
        return (Infix){INFIX_SUM, NL_SYNTAX_USIZE_SUBTRACTION, span};
    case '*':
        return (Infix){INFIX_PRODUCT, NL_SYNTAX_USIZE_MULTIPLICATION, span};
    case '/':
        return (Infix){INFIX_PRODUCT, NL_SYNTAX_USIZE_DIVISION, span};
    case '%':
        return (Infix){INFIX_PRODUCT, NL_SYNTAX_USIZE_REMAINDER, span};
    default:
        break;
    }
    const bool angle = first == '<' || first == '>';
    if (second == '=' || (angle && second == first))
        ++span.end_byte;
    else if (!angle) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, span,
             "P5-EXPRESSION-UNSUPPORTED",
             first == '!' ? "expected one contiguous != operator"
                          : "expected one contiguous == operator");
        return (Infix){0};
    }
    if (angle && second == first)
        return (Infix){INFIX_SHIFT, NL_SYNTAX_SHIFT, span};
    return (Infix){INFIX_COMPARISON,
                   first == '='                    ? NL_SYNTAX_USIZE_EQUALITY
                   : first == '!'                  ? NL_SYNTAX_ADDR_INEQUALITY
                   : first == '<' && second != '=' ? NL_SYNTAX_USIZE_LESS_THAN
                                                   : NL_SYNTAX_USIZE_ORDERING,
                   span};
}

/* Whether `next` can follow an operator of rank `done` without braces.
 * Languages agree on the other orders, but not on these. */
static bool infix_order_known(NLParser *parser, InfixRank done, Infix next)
{
    if (done == INFIX_COMPARISON && next.rank == INFIX_COMPARISON) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, next.span, "COMPARISON-CHAIN",
             "comparisons do not chain; join two of them with &&");
        return false;
    }
    if (done > INFIX_COMPARISON && next.rank > INFIX_COMPARISON &&
        (done == INFIX_SHIFT || next.rank == INFIX_SHIFT)) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, next.span,
             "SHIFT-ORDER-BRACES",
             "a shift has no order with other arithmetic or shifts; "
             "write { a << b } + c or a << { b + c }");
        return false;
    }
    return true;
}

/* Everything that binds more tightly than `before`, the operator in front.
 * Equal ranks group from the left, so each operator puts the finished part a
 * level deeper in the tree. */
static NLSyntaxNode *source_infix(NLParser *parser, InfixRank before)
{
    const size_t outer = parser->deepest;
    parser->deepest = parser->depth;
    NLSyntaxNode *left = source_term(parser);
    InfixRank done = before;
    while (left != NULL) {
        const Infix next = infix_at(parser);
        if (parser->status != NL_PARSE_OK ||
            !infix_order_known(parser, done, next))
            return NULL;
        if (next.rank <= before)
            break;
        if (left->view.kind == NL_SYNTAX_NOT) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, left->view.span,
                 "NOT-OPERAND-BRACES",
                 "! takes only the item after it; write !{ a == b } to invert "
                 "a comparison");
            return NULL;
        }
        if (parser->deepest >= NL_PARSER_MAX_DEPTH) {
            fail(parser, NL_PARSE_RESOURCE_LIMIT, next.span, "P2-DEPTH-LIMIT",
                 "P2 implementation recursive syntax depth exceeded");
            return NULL;
        }
        ++parser->deepest;
        consume(parser);
        if (next.span.end_byte - next.span.start_byte == 2) {
            (void)peek(parser);
            consume(parser);
        }
        if (!enter(parser))
            return NULL;
        NLSyntaxNode *const right = source_infix(parser, next.rank);
        --parser->depth;
        if (right == NULL)
            return NULL;
        NLSyntaxNode *const result =
            node(parser, next.kind,
                 (NLSourceSpan){left->view.span.start_byte,
                                right->view.span.end_byte});
        if (result == NULL)
            return NULL;
        result->view.data.equality.left = left;
        result->view.data.equality.right = right;
        result->view.data.equality.operator_span = next.span;
        left = result;
        done = next.rank;
    }
    if (outer > parser->deepest)
        parser->deepest = outer;
    return left;
}

static bool logical_term(NLParser *parser, const NLSyntaxNode *term)
{
    switch (term->view.kind) {
    case NL_SYNTAX_USIZE_ADDITION:
    case NL_SYNTAX_USIZE_SUBTRACTION:
    case NL_SYNTAX_USIZE_MULTIPLICATION:
    case NL_SYNTAX_USIZE_DIVISION:
    case NL_SYNTAX_USIZE_REMAINDER:
    case NL_SYNTAX_SHIFT:
    case NL_SYNTAX_NEGATION:
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, term->view.span,
             "LOGICAL-OPERAND-SYNTAX",
             "a logical item must be a single comparison or a Bool primary");
        return false;
    default:
        return true; /* CHECK authenticates the exact Bool type. */
    }
}

/* The items that `op` joins: && binds before ||. */
static NLSyntaxNode *source_logical(NLParser *parser, unsigned char op)
{
    NLSyntaxNode *const left = op == '|' ? source_logical(parser, '&')
                                         : source_infix(parser, INFIX_NONE);
    if (left == NULL || logical_operator(parser) != op)
        return left;
    const NLSourceSpan first = parser->token.span;
    if (!logical_term(parser, left) || !enter(parser))
        return NULL;
    consume(parser);
    if (!expect_punct(parser, op, "LOGICAL-OPERATOR",
                      "expected a logical operator")) {
        --parser->depth;
        return NULL;
    }
    NLSyntaxNode *const right = source_logical(parser, op);
    --parser->depth;
    if (right == NULL || !logical_term(parser, right))
        return NULL;

    const NLSourceSpan operator_span = {first.start_byte, first.end_byte + 1};
    const NLSourceSpan span = {left->view.span.start_byte,
                               right->view.span.end_byte};
    NLSyntaxNode *choice = node(parser, NL_SYNTAX_LOGICAL_IF, span);
    NLSyntaxNode *evaluated = node(parser, NL_SYNTAX_BLOCK, right->view.span);
    NLSyntaxNode *shorted = node(parser, NL_SYNTAX_BLOCK, operator_span);
    NLSyntaxNode *decisive =
        node(parser, NL_SYNTAX_SHORT_CIRCUIT_BOOL, operator_span);
    if (!choice || !evaluated || !shorted || !decisive)
        return NULL;
    evaluated->view.data.block.tail = right;
    shorted->view.data.block.tail = decisive;
    choice->view.data.conditional.condition = left;
    choice->view.data.conditional.then_block = op == '&' ? evaluated : shorted;
    choice->view.data.conditional.else_block = op == '&' ? shorted : evaluated;
    choice->view.data.conditional.logical_operator = operator_span;
    return choice;
}

static NLSyntaxNode *source_expression(NLParser *parser)
{
    return source_logical(parser, '|');
}

static NLSyntaxNode *source_binding(NLParser *parser)
{
    const size_t start = parser->token.span.start_byte;
    consume(parser); /* contextual let */
    NLSyntaxNode *result = NULL, *head = NULL, *tail = NULL;
    size_t count = 0;
    if (punct(parser, '(')) {
        consume(parser);
        result =
            node(parser, NL_SYNTAX_MULTI_BINDING, (NLSourceSpan){start, start});
        if (result == NULL)
            return NULL;
        for (;;) {
            NLSyntaxNode *name = source_name(parser, NL_SYNTAX_RECEIVER, true);
            if (name == NULL)
                return NULL;
            link_node(&head, &tail, name);
            ++count;
            if (!punct(parser, ','))
                break;
            consume(parser);
        }
        if (count < 2) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P5-RECEIVER-COUNT",
                 "receiver list requires at least two names");
            return NULL;
        }
        if (!expect_punct(parser, ')', "P5-EXPECTED-RECEIVER-END",
                          "expected , or )"))
            return NULL;
        result->view.data.multi_binding.receivers = head;
        result->view.data.multi_binding.count = count;
    } else {
        NLSyntaxNode *first = source_name(parser, NL_SYNTAX_RECEIVER, false);
        if (first == NULL)
            return NULL;
        const NLSourceSpan name = first->view.data.receiver.name;
        NLSyntaxNode *type_arguments = NULL;
        if (punct(parser, '<')) {
            type_arguments = nominal_type_list(parser, false);
            if (type_arguments == NULL)
                return NULL;
            if (!punct(parser, '{')) {
                fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                     "NOMINAL-PATTERN-OPEN", "expected { after pattern type");
                return NULL;
            }
        }
        if (punct(parser, '{')) {
            consume(parser);
            result = node(parser, NL_SYNTAX_AGGREGATE_BINDING,
                          (NLSourceSpan){start, start});
            if (result == NULL)
                return NULL;
            for (;;) {
                NLSyntaxNode *field = pattern_field(parser);
                if (field == NULL)
                    return NULL;
                link_node(&head, &tail, field);
                ++count;
                if (!punct(parser, ','))
                    break;
                consume(parser);
                if (punct(parser, '}'))
                    break;
            }
            if (!expect_punct(parser, '}', "P5-EXPECTED-PATTERN-END",
                              "expected , or }"))
                return NULL;
            result->view.data.aggregate.type_name = name;
            result->view.data.aggregate.type_arguments = type_arguments;
            result->view.data.aggregate.fields = head;
            result->view.data.aggregate.count = count;
        } else {
            result =
                node(parser, NL_SYNTAX_BINDING, (NLSourceSpan){start, start});
            if (result == NULL)
                return NULL;
            result->view.data.binding.name = name;
        }
    }
    if (punct(parser, ':')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P5-ANNOTATION-UNSUPPORTED", "binding annotation outside P5");
        return NULL;
    }
    if (!expect_punct(parser, '=', "P5-EXPECTED-BINDING-EQUAL", "expected ="))
        return NULL;
    NLSyntaxNode *initializer = source_expression(parser);
    if (initializer == NULL)
        return NULL;
    result->view.span.end_byte = initializer->view.span.end_byte;
    if (result->view.kind == NL_SYNTAX_BINDING)
        result->view.data.binding.initializer = initializer;
    else if (result->view.kind == NL_SYNTAX_MULTI_BINDING)
        result->view.data.multi_binding.initializer = initializer;
    else
        result->view.data.aggregate.initializer = initializer;
    return result;
}

static NLSyntaxNode *source_fragment(NLParser *parser)
{
    if (!peek(parser))
        return NULL;
    const bool is_binding = word(parser, "let");
    NLSyntaxNode *result =
        is_binding ? source_binding(parser) : source_expression(parser);
    if (result != NULL && punct(parser, ';')) {
        const size_t end = parser->token.span.end_byte;
        consume(parser);
        if (!is_binding) {
            NLSyntaxNode *statement =
                node(parser, NL_SYNTAX_STATEMENT,
                     (NLSourceSpan){result->view.span.start_byte, end});
            if (statement == NULL)
                return NULL;
            statement->view.data.statement.expression = result;
            result = statement;
        }
    }
    return result;
}

/* Header admission precedes body parsing: R6-01 must fail at its first
 * declaration name, before a later malformed same-spelling call is parsed.
 * Core unit keeps its existing P10 semantic admission path. */
static bool structural_name(NLParser *parser, NLSourceSpan span)
{
    NLSourceView bytes;
    if (!nl_source_view(parser->source, span, &bytes)) {
        fail(parser, NL_PARSE_INTERNAL_ERROR, span, "P2-INTERNAL",
             "invalid name span");
        return false;
    }
    const NLOrdinaryNameClass kind =
        nl_ordinary_name_class(bytes.bytes, bytes.length);
    if (kind != NL_NAME_RESERVED_STRUCTURAL)
        return true;
    fail(parser, NL_PARSE_SYNTAX_ERROR, span, nl_ordinary_name_code(kind),
         nl_ordinary_name_message(kind));
    return false;
}

/* A mark stands before the name. Before a colon the same word is the name. */
static bool parameter_mark(NLParser *parser, const char *spelling,
                           NLSyntaxNode **parameter)
{
    if (!*parameter ||
        !nl_array4_word(parser->source, (*parameter)->view.data.name,
                        spelling) ||
        !peek(parser) || punct(parser, ':'))
        return false;
    *parameter = source_name(parser, NL_SYNTAX_PARAMETER, false);
    return true;
}

/* The word export or extern, the language after it, and after extern(c, the
 * name in C, which can differ from that in the source. `tag` is NULL where C
 * has no struct or union name. */
static bool c_language(NLParser *parser, bool exported, NLSourceSpan *name,
                       const char **tag)
{
    const char *const code =
        exported ? "EXPORT-DECLARATION" : "EXTERN-DECLARATION";
    const char *const message = exported
                                    ? "expected export(c) fn"
                                    : "expected extern(c) type or unchecked "
                                      "extern(c) fn";
    consume(parser);
    if (!expect_punct(parser, '(', code, message))
        return false;
    if (!word(parser, "c")) {
        if (peek(parser))
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 exported ? "EXPORT-LANGUAGE" : "EXTERN-LANGUAGE",
                 exported ? "only export(c) is selected"
                          : "only extern(c) is selected");
        return false;
    }
    consume(parser);
    if (!exported && punct(parser, ',')) {
        consume(parser);
        if (tag && (word(parser, "struct") || word(parser, "union"))) {
            *tag = word(parser, "struct") ? "struct " : "union ";
            consume(parser);
        }
        if (!peek(parser))
            return false;
        if (parser->token.kind != NL_TOKEN_WORD) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "EXTERN-NAME",
                 "extern(c, name) has one name, after struct or union only for "
                 "a type");
            return false;
        }
        *name = parser->token.span;
        consume(parser);
    }
    return expect_punct(parser, ')', code, message);
}

/* extern(c) type T; (section 31.2) */
static NLSyntaxNode *foreign_type(NLParser *parser, NLSourceSpan start,
                                  NLSourceSpan c_name, const char *c_tag)
{
    consume(parser);
    const NLSyntaxNode *const name =
        source_name(parser, NL_SYNTAX_RECEIVER, true);
    if (!name || !peek(parser))
        return NULL;
    const size_t end = parser->token.span.end_byte;
    if (!expect_punct(parser, ';', "EXTERN-TYPE",
                      "a type of C has only a name, and ends with ;"))
        return NULL;
    NLSyntaxNode *const declaration = node(parser, NL_SYNTAX_AVS_STRUCT, start);
    if (!declaration)
        return NULL;
    declaration->view.data.avs_struct.name = name->view.data.name;
    declaration->view.data.avs_struct.foreign = true;
    declaration->view.data.avs_struct.c_name = c_name;
    declaration->view.data.avs_struct.c_tag = c_tag;
    declaration->view.span.end_byte = end;
    return declaration;
}

static NLSyntaxNode *function_declaration(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    const bool exported = word(parser, "export");
    const bool unchecked = !exported && word(parser, "unchecked");
    if (unchecked)
        consume(parser);
    const bool foreign = !exported && word(parser, "extern");
    if (unchecked && !foreign) {
        if (peek(parser))
            fail(parser, NL_PARSE_SYNTAX_ERROR, start, "P11-DECLARATION",
                 "expected top-level fn");
        return NULL;
    }
    NLSourceSpan c_name = {0};
    const char *c_tag = "";
    if ((exported || foreign) &&
        !c_language(parser, exported, &c_name, unchecked ? NULL : &c_tag))
        return NULL;
    if (foreign && !unchecked) {
        if (word(parser, "type"))
            return foreign_type(parser, start, c_name, c_tag);
        if (peek(parser))
            fail(parser, NL_PARSE_SYNTAX_ERROR, start, "EXTERN-UNCHECKED",
                 "a function of C needs the word unchecked, which accepts "
                 "the promises of section 31.2");
        return NULL;
    }
    if (!expect_word(parser, "fn", "P11-DECLARATION", "expected top-level fn"))
        return NULL;
    NLSyntaxNode *name = source_name(parser, NL_SYNTAX_FUNCTION, false);
    if (name == NULL || !structural_name(parser, name->view.data.name))
        return NULL;
    name->view.data.function.name = name->view.data.name;
    name->view.data.function.exported = exported;
    name->view.data.function.foreign = foreign;
    name->view.data.function.c_name = c_name;
    if (punct(parser, '<')) {
        fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
             "P11-GENERIC-DECLARATION",
             "generic fn declaration outside profile");
        return NULL;
    }
    if (!expect_punct(parser, '(', "P11-PARAMETERS",
                      "expected fn parameters ("))
        return NULL;
    NLSyntaxNode *head = NULL, *tail = NULL;
    if (!punct(parser, ')')) {
        do {
            NLSyntaxNode *parameter =
                source_name(parser, NL_SYNTAX_PARAMETER, false);
            const bool nonnull =
                exported && parameter_mark(parser, "nonnull", &parameter);
            const bool cstr =
                exported && parameter_mark(parser, "cstr", &parameter);
            if (parameter == NULL ||
                !structural_name(parser, parameter->view.data.name))
                return NULL;
            const NLSourceSpan label = parameter->view.data.name;
            parameter->view.data.parameter.name = label;
            parameter->view.data.parameter.nonnull = nonnull;
            parameter->view.data.parameter.cstr = cstr;
            if (!expect_punct(parser, ':', "P11-PARAMETER-COLON",
                              "expected parameter :"))
                return NULL;
            NLSyntaxNode *t = type_in_context(parser, true);
            if (t == NULL)
                return NULL;
            parameter->view.data.parameter.type = t;
            parameter->view.span.end_byte = t->view.span.end_byte;
            link_node(&head, &tail, parameter);
            ++name->view.data.function.count;
            if (!punct(parser, ','))
                break;
            consume(parser);
            if (punct(parser, ')')) {
                fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                     "P11-TRAILING-COMMA",
                     "fn parameters forbid trailing comma");
                return NULL;
            }
        } while (peek(parser));
    }
    name->view.data.function.parameters = head;
    if (!expect_punct(parser, ')', "P11-PARAMETERS",
                      "expected parameter comma or )"))
        return NULL;
    if (!punct(parser, '-')) {
        if (peek(parser))
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P11-RESULT-ARROW", "explicit result arrow -> required");
        return NULL;
    }
    const size_t arrow_end = parser->token.span.end_byte;
    consume(parser);
    if (!punct(parser, '>') || parser->token.span.start_byte != arrow_end) {
        if (peek(parser))
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "P11-RESULT-ARROW", "result arrow must be adjacent ->");
        return NULL;
    }
    consume(parser);
    name->view.data.function.result = type_in_context(parser, true);
    if (name->view.data.function.result == NULL)
        return NULL;
    if (foreign) {
        if (!peek(parser))
            return NULL;
        name->view.span =
            (NLSourceSpan){start.start_byte, parser->token.span.end_byte};
        return expect_punct(parser, ';', "EXTERN-BODY",
                            "a function of C has no body, and ends with ;")
                   ? name
                   : NULL;
    }
    if (!punct(parser, '{')) {
        if (peek(parser))
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span, "P11-BODY",
                 "fn requires lexical block body");
        return NULL;
    }
    name->view.data.function.body = source_lexical_block(parser);
    if (name->view.data.function.body == NULL)
        return NULL;
    name->view.span = (NLSourceSpan){
        start.start_byte,
        nl_syntax_node_view(name->view.data.function.body)->span.end_byte};
    if (punct(parser, ';')) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P11-DECLARATION-SEMICOLON", "no semicolon after fn body");
        return NULL;
    }
    return name;
}

static NLSyntaxNode *nominal_family(NLParser *parser, NLSourceSpan start,
                                    NLSourceSpan name)
{
    NLSyntaxNode *formals = nominal_type_list(parser, true);
    if (formals == NULL ||
        !expect_punct(parser, '{', "NOMINAL-DECL-OPEN",
                      "expected { after nominal family declaration"))
        return NULL;
    NLSyntaxNode *decl = node(parser, NL_SYNTAX_NOMINAL_FAMILY, start);
    if (decl == NULL)
        return NULL;
    decl->view.data.avs_struct.name = name;
    decl->view.data.avs_struct.formals = formals;
    NLSyntaxNode *head = NULL, *tail = NULL;
    for (;;) {
        NLSyntaxNode *field = source_name(parser, NL_SYNTAX_PARAMETER, false);
        if (field == NULL || !expect_punct(parser, ':', "AVS-DECL-COLON",
                                           "expected : after field label"))
            return NULL;
        NLSourceSpan label = field->view.data.name;
        NLSyntaxNode *field_type = type_in_context(parser, true);
        if (field_type == NULL)
            return NULL;
        field->view.data.parameter.name = label;
        field->view.data.parameter.type = field_type;
        field->view.span.end_byte = field_type->view.span.end_byte;
        link_node(&head, &tail, field);
        ++decl->view.data.avs_struct.count;
        if (!punct(parser, ','))
            break;
        consume(parser);
        if (punct(parser, '}'))
            break;
    }
    if (!peek(parser))
        return NULL;
    decl->view.span.end_byte = parser->token.span.end_byte;
    if (!expect_punct(parser, '}', "NOMINAL-DECL-CLOSE",
                      "expected , or } after family field"))
        return NULL;
    decl->view.data.avs_struct.fields = head;
    return decl;
}

/* The two shapes that the retained recursive route was written for: one or
 * three leading links and a final u8. Every other product with links is an
 * ordinary product. */
static bool retained_recursive_shape(const NLParser *parser,
                                     const NLSyntaxView *decl)
{
    const size_t count = decl->data.avs_struct.count;
    const NLSyntaxNode *field = decl->data.avs_struct.fields;
    if (count != 2 && count != 4)
        return false;
    for (size_t i = 0; i < count; ++i, field = field->argument_next) {
        const NLSyntaxView *type =
            nl_syntax_node_view(field->view.data.parameter.type);
        if (i + 1 < count
                ? type->kind != NL_SYNTAX_OPTION_PTR
                : (type->kind != NL_SYNTAX_TYPE_NAME ||
                   !nl_array4_word(parser->source, type->data.name, "u8")))
            return false;
    }
    return true;
}

/* The declarations stay as written. Only their category changes. */
void nl_syntax_ordinary_links(NLSyntaxTree *tree)
{
    for (NLSyntaxNode *n = tree->nodes; n; n = n->owned_next)
        if (n->view.kind == NL_SYNTAX_RECURSIVE_STRUCT)
            n->view.kind = NL_SYNTAX_AVS_STRUCT;
}

static NLSyntaxNode *avs_struct(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    NLSyntaxNode *name = source_name(parser, NL_SYNTAX_RECEIVER, true);
    if (name == NULL)
        return NULL;
    if (punct(parser, '<'))
        return nominal_family(parser, start, name->view.data.name);
    if (!expect_punct(parser, '{', "AVS-DECL-OPEN",
                      "expected { after AVS nominal name"))
        return NULL;
    NLSyntaxNode *decl = node(parser, NL_SYNTAX_AVS_STRUCT, start);
    if (decl == NULL)
        return NULL;
    decl->view.data.avs_struct.name = name->view.data.name;
    NLSyntaxNode *head = NULL, *tail = NULL;
    for (;;) {
        NLSyntaxNode *label = source_name(parser, NL_SYNTAX_RECEIVER, false);
        if (label == NULL || !expect_punct(parser, ':', "AVS-DECL-COLON",
                                           "expected : after field label"))
            return NULL;
        NLSyntaxNode *type = type_in_context(parser, true);
        if (type == NULL)
            return NULL;
        NLSyntaxNode *field =
            node(parser, NL_SYNTAX_PARAMETER, label->view.span);
        if (field == NULL)
            return NULL;
        field->view.data.parameter.name = label->view.data.name;
        field->view.data.parameter.type = type;
        field->view.span.end_byte = type->view.span.end_byte;
        link_node(&head, &tail, field);
        ++decl->view.data.avs_struct.count;
        if (punct(parser, ','))
            consume(parser);
        else if (!punct(parser, '}')) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 "AVS-DECL-COMMA", "expected , between fields");
            return NULL;
        }
        if (punct(parser, '}'))
            break;
    }
    decl->view.span.end_byte = parser->token.span.end_byte;
    consume(parser);
    decl->view.data.avs_struct.fields = head;
    if (retained_recursive_shape(parser, &decl->view))
        decl->view.kind = NL_SYNTAX_RECURSIVE_STRUCT;
    return decl;
}

static NLSyntaxNode *sum_declaration(NLParser *parser)
{
    const NLSourceSpan start = parser->token.span;
    consume(parser);
    const NLSyntaxNode *name = source_name(parser, NL_SYNTAX_RECEIVER, true);
    if (!name || !expect_punct(parser, '{', "SUM-DECL-OPEN",
                               "expected { after nominal sum name"))
        return NULL;
    NLSyntaxNode *decl = node(parser, NL_SYNTAX_SUM_DECLARATION, start);
    if (!decl)
        return NULL;
    decl->view.data.sum_declaration.name = name->view.data.name;
    NLSyntaxNode *head = NULL, *tail = NULL;
    if (punct(parser, '}')) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "SUM-DECL-EMPTY", "a closed sum needs at least one variant");
        return NULL;
    }
    do {
        if (word(parser, "_")) {
            fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
                 "SUM-VARIANT-LABEL", "_ is reserved for patterns");
            return NULL;
        }
        NLSyntaxNode *variant = source_name(parser, NL_SYNTAX_PARAMETER, false);
        if (!variant)
            return NULL;
        const NLSourceSpan label = variant->view.data.name;
        const NLSyntaxNode *type = NULL;
        if (punct(parser, '(')) {
            consume(parser);
            type = type_in_context(parser, true);
            if (!type || !peek(parser))
                return NULL;
            variant->view.span.end_byte = parser->token.span.end_byte;
            if (!expect_punct(parser, ')', "SUM-DECL-PAYLOAD",
                              "a variant takes exactly one payload type"))
                return NULL;
        }
        variant->view.data.parameter.name = label;
        variant->view.data.parameter.type = type;
        link_node(&head, &tail, variant);
        ++decl->view.data.sum_declaration.count;
        if (!punct(parser, ','))
            break;
        consume(parser);
    } while (!punct(parser, '}'));
    if (!peek(parser))
        return NULL;
    decl->view.span.end_byte = parser->token.span.end_byte;
    if (!expect_punct(parser, '}', "SUM-DECL-CLOSE",
                      "expected , or } after variant"))
        return NULL;
    decl->view.data.sum_declaration.variants = head;
    return decl;
}

static NLSyntaxNode *function_unit(NLParser *parser)
{
    NLSyntaxNode *root =
        node(parser, NL_SYNTAX_FUNCTION_UNIT,
             (NLSourceSpan){0, nl_source_length(parser->source)});
    if (root == NULL)
        return NULL;
    NLSyntaxNode *head = NULL, *tail = NULL;
    size_t functions = 0, recursive = 0;
    size_t products = 0, families = 0, sums = 0;
    bool one_link = true;
    const NLSyntaxView *product = NULL;
    while (peek(parser) && parser->token.kind != NL_TOKEN_EOF) {
        const bool structure = word(parser, "struct");
        const bool sum = word(parser, "sum");
        NLSyntaxNode *declaration = structure ? avs_struct(parser)
                                    : sum     ? sum_declaration(parser)
                                              : function_declaration(parser);
        if (declaration == NULL)
            return NULL;
        if (structure || declaration->view.kind == NL_SYNTAX_AVS_STRUCT) {
            if (declaration->view.kind == NL_SYNTAX_RECURSIVE_STRUCT) {
                ++recursive;
                one_link =
                    one_link && declaration->view.data.avs_struct.count == 2;
            } else if (declaration->view.kind == NL_SYNTAX_AVS_STRUCT) {
                ++products;
                product = &declaration->view;
            } else {
                ++families;
            }
        } else if (sum) {
            ++sums;
        } else {
            ++functions;
        }
        link_node(&head, &tail, declaration);
        ++root->view.data.function_unit.count;
    }
    if (parser->status != NL_PARSE_OK)
        return NULL;
    /* Keep the old exact H+T composition outside the ordinary category. */
    if (recursive > 1) {
        nl_syntax_ordinary_links(parser->tree);
    } else if (products && recursive) {
        bool exact = products == 1 && recursive == 1 && one_link && functions &&
                     product->data.avs_struct.count == 2 && !families && !sums;
        for (const NLSyntaxNode *n = product->data.avs_struct.fields;
             exact && n; n = n->argument_next) {
            const NLSyntaxView *t =
                nl_syntax_node_view(n->view.data.parameter.type);
            NLSourceView spelling;
            exact = t->kind == NL_SYNTAX_TYPE_NAME &&
                    nl_source_view(parser->source, t->data.name, &spelling) &&
                    spelling.length == 2 &&
                    memcmp(spelling.bytes, "u8", 2) == 0;
        }
        if (!exact)
            nl_syntax_ordinary_links(parser->tree);
    }
    if (!families)
        for (const NLSyntaxNode *n = parser->tree->nodes; n; n = n->owned_next)
            if (n->view.kind == NL_SYNTAX_TYPE_APPLICATION) {
                const NLSourceSpan name = n->view.data.aggregate.type_name;
                if (nl_array4_word(parser->source, name, "Result") ||
                    nl_array4_word(parser->source, name, "Option") ||
                    nl_array4_word(parser->source, name, "HeapArray"))
                    continue;
                fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, n->view.span,
                     "P2-SYNTAX-UNSUPPORTED",
                     "explicit application needs a declared nominal family");
                return NULL;
            }
    if (!root->view.data.function_unit.count) {
        fail(parser, NL_PARSE_SYNTAX_ERROR, parser->token.span,
             "P11-DECLARATION", "expected a declaration");
        return NULL;
    }
    root->view.data.function_unit.declarations = head;
    return root;
}

/* Preserve the historical Array4 shapes in unit and retained-body parsing.
 * Other syntax keeps its ordinary Array types and calls for CHECK to resolve.
 */
static void array4_support(NLParser *parser)
{
    if (NEWLANG_EXPERIMENTAL_OPTION_ARRAY4_SOURCE)
        return;
    size_t constructors = 0;
    bool legacy_initializers = true;
    for (const NLSyntaxNode *n = parser->tree->nodes; n; n = n->owned_next) {
        if (n->view.kind == NL_SYNTAX_FIXED_ARRAY_TYPE &&
            !legacy_array_type(&n->view, parser->source))
            return;
        if (n->view.kind != NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR)
            continue;
        ++constructors;
        size_t some = 0;
        for (const NLSyntaxNode *e = n->view.data.array4.elements; e;
             e = e->argument_next) {
            const NLSyntaxView *value = &e->view;
            if (value->kind != NL_SYNTAX_SUM_CONSTRUCTOR ||
                !value->data.constructor.type) {
                legacy_initializers = false;
                continue;
            }
            if (!nl_array4_word(parser->source, value->data.constructor.variant,
                                "Some"))
                continue;
            const NLSyntaxView *payload =
                nl_syntax_node_view(value->data.constructor.arguments);
            if (++some > 1 ||
                (payload && payload->kind != NL_SYNTAX_U8_LITERAL))
                legacy_initializers = false;
        }
    }
    if (!constructors)
        return;
    /* The legacy shape recognizers require legacy constructors. Restore the
     * ordinary syntax if they do not recognize the complete shape. */
    parser->tree->array4_promoted = true;
    for (NLSyntaxNode *n = parser->tree->nodes; n; n = n->owned_next) {
        if (n->view.kind == NL_SYNTAX_FIXED_ARRAY_TYPE)
            n->view.kind = NL_SYNTAX_ARRAY4_TYPE;
        if (n->view.kind == NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR)
            n->view.kind = NL_SYNTAX_ARRAY4_CONSTRUCTOR;
    }
    const NLSyntaxView *root = &parser->tree->root->view;
    if (constructors == 1 &&
        (nl_array4_update_unit(parser->source, root) ||
         nl_array4_update_body(parser->source, root,
                               NL_ARRAY4_UPDATE_DEFER_COVERAGE, NULL)))
        return;
    const NLSyntaxNode *body = parser->tree->root;
    if (root->kind == NL_SYNTAX_FUNCTION_UNIT) {
        const NLSyntaxNode *fn = root->data.function_unit.declarations;
        if (root->data.function_unit.count != 1 || !fn ||
            fn->view.kind != NL_SYNTAX_FUNCTION ||
            fn->view.data.function.count ||
            !nl_array4_word(parser->source, fn->view.data.function.name,
                            "main"))
            goto ordinary;
        body = fn->view.data.function.body;
    }
    if (!body || body->view.kind != NL_SYNTAX_BLOCK || constructors > 2)
        goto ordinary;
    const NLSyntaxNode *item = body->view.data.block.items;
    for (size_t i = 0; i < constructors; ++i) {
        if (!item || item->view.kind != NL_SYNTAX_BINDING ||
            !item->view.data.binding.initializer ||
            item->view.data.binding.initializer->view.kind !=
                NL_SYNTAX_ARRAY4_CONSTRUCTOR)
            goto ordinary;
        item = item->argument_next;
    }
    const NLSyntaxNode *tail = body->view.data.block.tail;
    if (!tail || tail->view.kind != NL_SYNTAX_EXPR_NAME ||
        !nl_array4_word(parser->source, tail->view.data.name, "unit"))
        goto ordinary;
    if (item
            ? !item->argument_next && item->view.kind == NL_SYNTAX_STATEMENT &&
                  nl_array4_read_source(
                      parser->source,
                      nl_syntax_node_view(item->view.data.statement.expression),
                      NULL)
            : legacy_initializers)
        return;
ordinary:
    nl_syntax_use_fixed_arrays(parser->tree);
}

typedef NLSyntaxNode *(*Fragment)(NLParser *parser);

static NLParseStatus fragment(NLParser *parser, NLSyntaxTree **out_tree,
                              NLParseDiagnostic *out_diagnostic, Fragment parse)
{
    if (parser == NULL || out_tree == NULL || *out_tree != NULL) {
        return NL_PARSE_INTERNAL_ERROR;
    }
    if (parse == function_unit || parse == source_fragment)
        (void)nl_lexer_init_source(&parser->lexer, parser->source);
    else
        (void)nl_lexer_init(&parser->lexer, parser->source);
    parser->have_token = false;
    parser->depth = 0;
    parser->status = NL_PARSE_OK;
    parser->tree = nl_syntax_tree_create(parser->source);
    if (parser->tree == NULL) {
        fail(parser, NL_PARSE_OUT_OF_MEMORY, (NLSourceSpan){0, 0},
             "P2-OUT-OF-MEMORY",
             "host allocation failed while creating syntax owner");
    } else {
        parser->tree->root = parse(parser);
        if (parser->status == NL_PARSE_OK && parser->tree->root)
            array4_support(parser);
        if (parser->status == NL_PARSE_OK && peek(parser) &&
            parser->token.kind != NL_TOKEN_EOF) {
            fail(parser, NL_PARSE_SYNTAX_UNSUPPORTED, parser->token.span,
                 "P2-TRAILING-SYNTAX",
                 "additional syntax outside one P2 fragment");
        }
        if (parser->status == NL_PARSE_OK && parser->tree->root == NULL) {
            fail(parser, NL_PARSE_INTERNAL_ERROR, (NLSourceSpan){0, 0},
                 "P2-INTERNAL", "parser did not produce a root");
        }
    }
    if (parser->status == NL_PARSE_OK) {
        *out_tree = parser->tree; /* Transfer owner on success only. */
    } else {
        nl_syntax_tree_destroy(parser->tree);
        if (out_diagnostic != NULL) {
            *out_diagnostic = parser->failure;
        }
    }
    parser->tree = NULL;
    return parser->status;
}

NLParseStatus nl_parser_create(const NLSource *source, NLParser **out_parser)
{
    if (source == NULL || out_parser == NULL || *out_parser != NULL) {
        return NL_PARSE_INTERNAL_ERROR;
    }
    NLParser *const parser = malloc(sizeof(*parser));
    if (parser == NULL) {
        return NL_PARSE_OUT_OF_MEMORY;
    }
    *parser = (NLParser){.source = source};
    *out_parser = parser;
    return NL_PARSE_OK;
}

void nl_parser_destroy(NLParser *parser)
{
    free(parser);
}

NLParseStatus nl_parser_parse_type_fragment(NLParser *parser,
                                            NLSyntaxTree **out_tree,
                                            NLParseDiagnostic *out_diagnostic)
{
    return fragment(parser, out_tree, out_diagnostic, type);
}

NLParseStatus
nl_parser_parse_expression_fragment(NLParser *parser, NLSyntaxTree **out_tree,
                                    NLParseDiagnostic *out_diagnostic)
{
    return fragment(parser, out_tree, out_diagnostic, expression);
}

NLParseStatus
nl_parser_parse_binding_fragment(NLParser *parser, NLSyntaxTree **out_tree,
                                 NLParseDiagnostic *out_diagnostic)
{
    return fragment(parser, out_tree, out_diagnostic, binding);
}

NLParseStatus nl_parser_parse_loan_fragment(NLParser *parser,
                                            NLSyntaxTree **out_tree,
                                            NLParseDiagnostic *out_diagnostic)
{
    return fragment(parser, out_tree, out_diagnostic, loan);
}

NLParseStatus nl_parser_parse_source_fragment(NLParser *parser,
                                              NLSyntaxTree **out,
                                              NLParseDiagnostic *diagnostic)
{
    return fragment(parser, out, diagnostic, source_fragment);
}

bool nl_parse_diagnostic_render(FILE *stream, const NLSource *source,
                                const NLParseDiagnostic *diagnostic)
{
    if (diagnostic == NULL || !nl_source_span_valid(source, diagnostic->span)) {
        return false;
    }
    NLSourceView view;
    if (!nl_source_view(source, (NLSourceSpan){0, diagnostic->span.end_byte},
                        &view)) {
        return false;
    }
    NLSourceRange range = {nl_source_name(source), 1, 1, 1, 1};
    size_t line = 1;
    size_t column = 1;
    for (size_t offset = 0; offset <= view.length; ++offset) {
        if (offset == diagnostic->span.start_byte) {
            range.start_line = line;
            range.start_column = column;
        }
        if (offset == diagnostic->span.end_byte) {
            range.end_line = line;
            range.end_column = column;
            break;
        }
        if (view.bytes[offset] == '\n') {
            ++line;
            column = 1;
        } else {
            ++column;
        }
    }
    NLDiagnostic rendered = diagnostic->diagnostic;
    rendered.range = &range;
    return nl_diagnostic_render(stream, &rendered);
}

NLParseStatus nl_parser_parse_function_unit(NLParser *parser,
                                            NLSyntaxTree **out,
                                            NLParseDiagnostic *diagnostic)
{
    return fragment(parser, out, diagnostic, function_unit);
}
