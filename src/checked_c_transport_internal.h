#ifndef NEWLANG_CHECKED_C_TRANSPORT_INTERNAL_H
#define NEWLANG_CHECKED_C_TRANSPORT_INTERNAL_H

#include "newlang/checked.h"

/* Selection only. The checked-node consumer authenticates the owned entry
 * and all actual edges before it publishes a C buffer. */
NLTypeId nl_checked_transport_entry(const NLCheckedFragment *);

#endif
