#ifndef NEWLANG_SYNTAX_H
#define NEWLANG_SYNTAX_H

#include "newlang/source.h"

typedef struct NLSyntaxTree NLSyntaxTree;
typedef struct NLSyntaxNode NLSyntaxNode;

typedef enum {
    NL_SYNTAX_TYPE_NAME,
    NL_SYNTAX_TYPE_PTR,
    NL_SYNTAX_TYPE_REF,
    NL_SYNTAX_TYPE_SPAN, /* the data of a ref type */
    NL_SYNTAX_EXPR_NAME,
    NL_SYNTAX_EXPR_CALL,
    NL_SYNTAX_BINDING,
    NL_SYNTAX_LOAN,
    NL_SYNTAX_BLOCK,
    NL_SYNTAX_STATEMENT,
    NL_SYNTAX_RECEIVER,
    NL_SYNTAX_FIELD,
    NL_SYNTAX_MULTI_BINDING,
    NL_SYNTAX_AGGREGATE_BINDING,
    NL_SYNTAX_AGGREGATE,
    NL_SYNTAX_FIELD_DESIGNATOR, /* exact local@field; field_designator union */
    NL_SYNTAX_SUM_CONSTRUCTOR,
    NL_SYNTAX_MATCH,
    NL_SYNTAX_IF,
    NL_SYNTAX_MATCH_ARM,
    NL_SYNTAX_FUNCTION_UNIT,
    NL_SYNTAX_FUNCTION,
    NL_SYNTAX_PARAMETER,
    NL_SYNTAX_RETURN, /* dedicated block item; data.statement.expression */
    NL_SYNTAX_LOOP,
    NL_SYNTAX_LOOP_PARAMETER,
    NL_SYNTAX_CONTINUE,
    NL_SYNTAX_BREAK,
    NL_SYNTAX_U8_LITERAL, /* V1 positive decimal profile only */
    NL_SYNTAX_AVS_STRUCT, /* ordinary nominal product declaration */
    NL_SYNTAX_LOCAL_READ_LOAN,
    NL_SYNTAX_LOCAL_WRITE_LOAN, /* Draft 17.19 bounded direct-local u8 write */
    NL_SYNTAX_RECURSIVE_STRUCT, /* avs_struct union; exact Option<ptr<H>>,u8 */
    NL_SYNTAX_ALLOCATED_TRY,
    NL_SYNTAX_ALLOCATED_INTO_SLOT,
    NL_SYNTAX_ALLOCATED_ERASE_SLOT,
    NL_SYNTAX_ALLOCATED_REF,
    NL_SYNTAX_OPTION_BACKING,
    NL_SYNTAX_OPTION_PTR, /* ptr_type union; target is a nominal name only */
    NL_SYNTAX_OPTION_LIVE_TAIL, /* exact Draft 17.29 custody type only */
    NL_SYNTAX_USIZE_LITERAL,    /* native target positive decimal §6 subset */
    NL_SYNTAX_USIZE_EQUALITY,   /* one flat §5.2 ==; no infix family */
    NL_SYNTAX_OPTION_U8,        /* SPECULATIVE PR533 builtin only */
    NL_SYNTAX_ARRAY4_TYPE,
    NL_SYNTAX_ARRAY4_CONSTRUCTOR,
    NL_SYNTAX_USIZE_ADDITION,       /* C587: one flat + */
    NL_SYNTAX_USIZE_SUBTRACTION,    /* C593: one flat -, data.equality atoms */
    NL_SYNTAX_USIZE_LESS_THAN,      /* C603: one flat <, same ordered atoms */
    NL_SYNTAX_USIZE_DIVISION,       /* C1247: one flat name / usize literal */
    NL_SYNTAX_USIZE_REMAINDER,      /* C1274: one flat name % usize literal */
    NL_SYNTAX_USIZE_MULTIPLICATION, /* one flat * of quantity atoms */
    NL_SYNTAX_ADDR_INEQUALITY,    /* flat !=; operand types select comparison */
    NL_SYNTAX_USIZE_ORDERING,     /* flat <=, >, >=; data.equality atoms */
    NL_SYNTAX_NOMINAL_FAMILY,     /* avs_struct union with scoped formals */
    NL_SYNTAX_TYPE_APPLICATION,   /* aggregate union, explicit type arguments */
    NL_SYNTAX_U16_LITERAL,        /* §6 checked decimal payload */
    NL_SYNTAX_INTEGER_LITERAL,    /* §6 typed decimal payload */
    NL_SYNTAX_LOGICAL_IF,         /* §7.4 short circuit, conditional union */
    NL_SYNTAX_SHORT_CIRCUIT_BOOL, /* synthetic decisive value, operator span */
    NL_SYNTAX_SUM_DECLARATION,
    NL_SYNTAX_FIXED_ARRAY_TYPE,
    NL_SYNTAX_FIXED_ARRAY_CONSTRUCTOR,
    NL_SYNTAX_BOOL_LITERAL, /* §6.2, exact spelling in span */
    NL_SYNTAX_SHIFT,        /* §5.5 flat << or >>; data.equality atoms */
    NL_SYNTAX_NEGATION,     /* §5.3 unary -; data.equality without a left */
    NL_SYNTAX_FOREIGN_CALL  /* call union; no source spells this body */
} NLSyntaxKind;

/* Requested source spelling only: not checked access permission/authority. */
typedef enum {
    NL_ACCESS_READ,
    NL_ACCESS_WRITE
} NLAccessSyntax;

/* Immutable public inspection contract, not the owning/private node layout.
 * Read only the union member selected by kind. All child/view pointers borrow
 * the tree until destroy. Names are source spans; no strings or semantic IDs.
 * Optional loan stability is NULL. Calls retain arguments in source order. */
typedef struct {
    NLSyntaxKind kind;
    NLSourceSpan span;
    union {
        struct {
            NLSourceSpan name;
            const NLSyntaxNode
                *fields; /* PARAMETER nodes; labels, not bindings */
            size_t count;
            const NLSyntaxNode *formals; /* scoped type names */
            bool foreign; /* section 31.2: C defines it, with no fields */
            NLSourceSpan c_name; /* its name in C; empty when it is `name` */
            const char *c_tag;   /* "struct ", "union " or "" */
        } avs_struct;
        struct {
            NLSourceSpan name;
            /* PARAMETER nodes with a null type for payloadless variants. */
            const NLSyntaxNode *variants;
            size_t count;
        } sum_declaration;
        struct {
            const NLSyntaxNode *declarations;
            size_t count;
        } function_unit;
        struct {
            NLSourceSpan name;
            const NLSyntaxNode *parameters, *result, *body;
            size_t count;
            bool exported;       /* section 31.1: C can call it */
            bool foreign;        /* section 31.2: C defines it, with no body */
            NLSourceSpan c_name; /* its name in C; empty when it is `name` */
        } function;
        struct {
            NLSourceSpan name;
            const NLSyntaxNode *type;
            bool nonnull, cstr; /* marks of an exported parameter */
        } parameter;
        NLSourceSpan u8_digits;  /* U8_LITERAL: unchecked decimal payload. */
        NLSourceSpan u16_digits; /* U16_LITERAL: unchecked decimal payload. */
        struct {
            NLSourceSpan type, digits;
            bool negative;
        } integer_literal;
        NLSourceSpan
            usize_digits;  /* USIZE_LITERAL: decimal mathematical integer. */
        NLSourceSpan name; /* TYPE_NAME / EXPR_NAME. */
        struct {
            NLSourceSpan name;  /* the local being introduced */
            NLSourceSpan field; /* aggregate pattern label; equals name in the
                                   short form and outside such a pattern */
        } receiver;
        struct {
            const NLSyntaxNode *type, *elements;
            size_t count; /* declared extent for a type, initializer count for a
                             value */
        } array4;
        struct {
            const NLSyntaxNode *left, *right;
            NLSourceSpan operator_span;
        } equality;
        struct {
            const NLSyntaxNode *target;
        } ptr_type;
        struct {
            NLAccessSyntax access;
            bool is_exclusive;
            const NLSyntaxNode *target;
        } ref_type;
        struct {
            NLSourceSpan callee;
            const NLSyntaxNode *type; /* closed allocated-H builtin only */
            NLAccessSyntax access;    /* ALLOCATED_REF requested mode only */
            const NLSyntaxNode *arguments;
            size_t argument_count;
        } call;
        struct {
            NLSourceSpan name;
            const NLSyntaxNode *initializer;
        } binding;
        struct {
            const NLSyntaxNode *items, *tail;
            size_t item_count;
        } block;
        struct {
            const NLSyntaxNode *expression;
        } statement;
        struct {
            const NLSyntaxNode *receivers, *initializer;
            size_t count;
        } multi_binding;
        struct {
            NLSourceSpan type_name;
            const NLSyntaxNode *fields, *initializer;
            size_t count;
            const NLSyntaxNode *type_arguments; /* explicit application */
        } aggregate;
        struct {
            NLSourceSpan base, field;
        } field_designator;
        struct {
            NLSourceSpan qualifier, variant;
            const NLSyntaxNode *type; /* optional exact Option<ptr<H>> */
            const NLSyntaxNode *arguments;
            size_t argument_count;
            bool parentheses;
        } constructor;
        struct {
            const NLSyntaxNode *parameters, *body;
            size_t count;
        } loop;
        struct {
            const NLSyntaxNode *condition, *then_block, *else_block;
            NLSourceSpan logical_operator;
        } conditional;
        struct {
            const NLSyntaxNode *scrutinee, *arms;
            size_t arm_count;
        } match;
        struct {
            NLSourceSpan variant, binding;
            bool payload, wildcard;
            const NLSyntaxNode *body;
        } arm;
        struct {
            bool from_ptr; /* bounded local-root profiles; write is never ptr */
            const NLSyntaxNode *body;
            NLAccessSyntax access;
            bool is_exclusive;
            const NLSyntaxNode *source;
            const NLSyntaxNode *stability;
            NLSourceSpan binding;
            NLSourceSpan body_open;
            NLSourceSpan body_interior;
            NLSourceSpan body_close;
        } loan;
    } data;
} NLSyntaxView;

/* Trees own every node, borrow their source, and have one root. The source must
 * outlive tree use/text access. Parser reuse/destruction does not invalidate a
 * returned tree. Destroy consumes tree/nodes once, never source; NULL allowed.
 * Cleanup is iterative even for nested syntax. */
void nl_syntax_tree_destroy(NLSyntaxTree *tree);
const NLSource *nl_syntax_tree_source(const NLSyntaxTree *tree);
const NLSyntaxNode *nl_syntax_tree_root(const NLSyntaxTree *tree);
const NLSyntaxView *nl_syntax_node_view(const NLSyntaxNode *node);

/* Walk call arguments, block items, receivers, aggregate fields, function
 * declarations or parameters in source
 * order; NULL terminates. Non-argument nodes have no next argument. All getters
 * return NULL for a NULL input. */
const NLSyntaxNode *nl_syntax_next_argument(const NLSyntaxNode *node);

#endif
