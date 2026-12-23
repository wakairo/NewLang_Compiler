#ifndef NEWLANG_SYNTAX_INTERNAL_H
#define NEWLANG_SYNTAX_INTERNAL_H

#include "newlang/parser.h"

/* Private construction state shared only by parser/syntax implementations. */
struct NLSyntaxNode {
    NLSyntaxView view;
    /* Exact contextual read modifier, reconstructed on retained-body parse.
     * Not an ambient permission and not a public syntax/value ABI field. */
    bool unchecked_read;
    struct NLSyntaxNode *owned_next;
    struct NLSyntaxNode *argument_next;
};

struct NLSyntaxTree {
    const NLSource *source;
    NLSyntaxNode *root;
    NLSyntaxNode *nodes;
    size_t node_count;
    bool array4_promoted;
};

NLSyntaxTree *nl_syntax_tree_create(const NLSource *source);
NLSyntaxNode *nl_syntax_node_create(NLSyntaxTree *tree, NLSyntaxKind kind,
                                    NLSourceSpan span);
void nl_syntax_use_fixed_arrays(NLSyntaxTree *tree);
/* Read every recursive declaration of the unit as an ordinary product. */
void nl_syntax_ordinary_links(NLSyntaxTree *tree);

#endif
