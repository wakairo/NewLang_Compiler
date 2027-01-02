#ifndef NEWLANG_COPY_BODY_INTERNAL_H
#define NEWLANG_COPY_BODY_INTERNAL_H
#include "control.h"
#include "newlang/checked.h"
#include "semantic_internal.h"

bool nl_copy_same_types(const NLSemanticContext *, const NLSemanticContext *);
/* The outer Copy places of the entry that an edge leaves with other contents.
 * False when it changes anything else, or a root without an allowed change. */
bool nl_copy_edge_changes(const NLSemanticContext *entry,
                          const NLSemanticContext *edge, const bool *allowed,
                          const NLOwnerMove *moves, size_t move_count,
                          bool *updates);
bool nl_copy_same_arm_types(const NLSemanticContext *,
                            const NLSemanticContext *);
#endif
