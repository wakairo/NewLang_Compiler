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
bool nl_custody_owner_type(const NLSemanticContext *, NLTypeId);
/* Positions of the pointer, Allocation, and LifetimeDomain, in that order. */
bool nl_custody_owner_fields(const NLSemanticContext *, NLTypeId, size_t[3]);
/* A package like that without a LifetimeDomain: one from outside governs it. */
bool nl_shared_owner_fields(const NLSemanticContext *, NLTypeId,
                            size_t fields[3]);
/* A completed product whose Copy fields can be selected where it lies. */
bool nl_selectable_product_type(const NLSemanticContext *, NLTypeId);
/* The package that a place of such a type holds. */
bool nl_selectable_package(const NLSemanticContext *, NLTypeId, NLValueId,
                           NLPlaceId);
bool nl_ordinary_copy_package(const NLSemanticContext *, NLTypeId, NLValueId,
                              NLPlaceId, NLValueId);
bool nl_ordinary_copy_loose_product(const NLSemanticContext *, NLTypeId,
                                    NLValueId);

#endif
