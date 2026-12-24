#ifndef NEWLANG_FIXED_FIELD_INTERNAL_H
#define NEWLANG_FIXED_FIELD_INTERNAL_H

#include "newlang/semantic.h"

NLCheckStatus nl_sem_register_copy_product(NLSemanticContext *, const char *,
                                           const NLAggregateField *, size_t,
                                           NLTypeId *);
bool nl_ordinary_copy_member_type(const NLSemanticContext *, NLTypeId);
bool nl_ordinary_copy_product_type(const NLSemanticContext *, NLTypeId);
bool nl_product_owner_member(const NLSemanticContext *, NLTypeId);
bool nl_product_member_type(const NLSemanticContext *, NLTypeId, bool owning);
bool nl_owner_product_type(const NLSemanticContext *, NLTypeId);
bool nl_ordinary_copy_package(const NLSemanticContext *, NLTypeId, NLValueId,
                              NLPlaceId, NLValueId);
bool nl_ordinary_copy_loose_product(const NLSemanticContext *, NLTypeId,
                                    NLValueId);

#endif
