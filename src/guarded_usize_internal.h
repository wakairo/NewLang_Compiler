#ifndef NEWLANG_GUARDED_USIZE_INTERNAL_H
#define NEWLANG_GUARDED_USIZE_INTERNAL_H
#include "semantic_internal.h"

/* Routing information only. A consumer must validate the retained guard. */
bool nl_usize_guarded_arithmetic(const NLCheckedFragment *, NLCheckedNodeId);
bool nl_guarded_usize_same_current(const NLSemanticContext *,
                                   const NLSemanticContext *, NLSymbolId);
/* The u8 consumers separately validate the exact normal true-arm use. */
bool nl_guarded_u8_operand(const NLCheckedFragment *, const NLSemanticContext *,
                           NLSymbolId, NLCheckedNodeId);
bool nl_guarded_byte_descriptor_source(const NLSemanticContext *, size_t,
                                       size_t *, NLSourceSpan *);
bool nl_guarded_usize_permitted(const NLCheckedFragment *,
                                const NLSemanticContext *,
                                const NLSemanticContext *, size_t, NLSymbolId,
                                const NLSyntaxNode *, NLCheckedNodeId,
                                NLCheckedNodeId);
NLCheckStatus nl_guarded_usize_capture(NLCheckedFragment *, NLCheckedNodeId,
                                       const NLSyntaxNode *,
                                       const NLSemanticContext *,
                                       const NLSemanticContext *, size_t,
                                       NLSymbolId);
#endif
