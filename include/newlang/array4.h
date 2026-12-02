#ifndef NEWLANG_ARRAY4_H
#define NEWLANG_ARRAY4_H
#include "newlang/checked.h"
/* SPECULATIVE PR533 diagnostic/proof observation of a SOURCE-ISSUED placement
 * checkpoint. Borrowed IDs/pointers; never ownership, a live ref or authority.
 * The final lexical world may already be ended. Projection identity is the
 * qualified (original parent incarnation, index, child-place incarnation).
 * No element read/write/projection source API is introduced. */
typedef struct {
    size_t index;
    NLCheckedNodeId initializer;
    NLPlaceId place;
    NLIncarnationId incarnation;
    NLValueFactId fact;
    NLValueId value;
} NLArray4Element;
typedef struct NLArray4Construction {
    const NLCheckedFragment *origin;
    NLCheckedNodeId binding, constructor, receiver;
    NLSymbolId symbol;
    NLTypeId array_type, element_type;
    NLPlaceId root;
    NLIncarnationId incarnation;
    NLValueFactId fact;
    NLValueId value;
    NLArray4Element elements[4];
} NLArray4Construction;
/* Source-order construction collection, bounded by existing checked-node
 * resources. This index selects an EVIDENCE RECORD, not an Array element or
 * a new source projection. Every world/record borrows fragment ownership.
 * count/view_at/world_at may expose provisional construction observations in
 * an unregistered source fragment. Such views are provisional evidence.
 * valid_at and legacy valid require the checked BODY of a registered source
 * function, borrowed from a genuine checked invocation via
 * nl_checked_call_body. Standalone parse/check_source_fragment does not satisfy
 * that precondition. Validation fails closed even for an unmodified
 * provisional view.
 * Historical issued evidence never grants currently live access authority. */
size_t nl_checked_array4_count(const NLCheckedFragment *);
bool nl_checked_array4_view_at(const NLCheckedFragment *, size_t,
                               NLArray4Construction *out);
const NLSemanticContext *nl_checked_array4_world_at(const NLCheckedFragment *,
                                                    size_t);
bool nl_checked_array4_valid_at(const NLCheckedFragment *, size_t,
                                const NLArray4Construction *);
/* Legacy SINGLETON observations fail closed on a multi-construction fragment.
 * Observation never creates a checkpoint. Success only for an owned captured
 * source constructor; failure leaves out unchanged. Source/AST input may have
 * been destroyed. All pointers borrow fragment ownership. */
bool nl_checked_array4_view(const NLCheckedFragment *,
                            NLArray4Construction *out);
/* Borrow the immutable actual captured world for public views; no mutation or
 * authority. */
const NLSemanticContext *nl_checked_array4_world(const NLCheckedFragment *);
/* Independently recheck source nodes, structural types, actual retained
 * placement world, current values and complete child relation. A caller may
 * supply a separate test copy; no mutation/commit or allocation is performed.
 * Validity describes the captured event, NOT current lifetime/owner rights. */
bool nl_checked_array4_valid(const NLCheckedFragment *,
                             const NLArray4Construction *);
/* Emit C17 for the selected direct-constructor/normal-unit body. Pass the
 * genuine checked registered invocation ENTRY. The emitter derives its BODY
 * and validates every original before staging distinct source-symbol Array
 * carriers. Use the borrowed BODY for construction observation and validation.
 * A selected same-scope element read may be discarded or used as the scrutinee
 * of an exhaustive match. Success writes an allocated C17 buffer and its
 * length. Failure leaves both output slots untouched. No guest observation or
 * general Array ABI.
 */
NLCheckStatus nl_checked_array4_c17(const NLCheckedFragment *, char **out,
                                    size_t *length);
#endif
