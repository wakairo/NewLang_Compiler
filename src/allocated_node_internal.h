#ifndef NEWLANG_ALLOCATED_NODE_INTERNAL_H
#define NEWLANG_ALLOCATED_NODE_INTERNAL_H

#include "newlang/semantic.h"

/* These type/layout queries are private to the exact grant path. They confer
 * no storage, placement or lifetime authority. */
bool nl_allocated_copy_type(const NLSemanticContext *, NLTypeId);
NLCheckStatus nl_allocated_prepare_layout(NLSemanticContext *, NLTypeId);
bool nl_allocated_copy_body(const NLCheckedFragment *,
                            const NLSemanticContext *);

#endif
