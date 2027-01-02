#ifndef NEWLANG_PREMISE_DOOR_INTERNAL_H
#define NEWLANG_PREMISE_DOOR_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>

/* A build can leave one out, to see that a test notices (F breaks each). */
typedef enum {
    DOOR_NONE,
    DOOR_GOVERNOR,   /* a Domain governs the live root */
    DOOR_WRITE,      /* the root is written */
    DOOR_END,        /* the root is ended */
    DOOR_LINK,       /* a link leads to a live root */
    DOOR_BACKING,    /* an Allocation is the one of a backing */
    DOOR_STORAGE,    /* a Storage covers a whole backing */
    DOOR_FINALIZE,   /* a Domain governs no other root */
    DOOR_LOOP_OWNER, /* the same, for an owner that a loop replaces */
    DOOR_EXCLUSIVE,  /* no ref to what the Domain governs is in use */
    DOOR_UNCHECKED,  /* an author vouches for a target */
    DOOR_C,          /* an author vouches for what C does */
    DOOR_ASSERT,     /* an author vouches for a condition */
    DOOR_TYPE,       /* a parameter of a type that has no names */
    DOOR_ROUTE,      /* a rule for one shape of function */
    DOOR_APART,      /* other names lead to other roots */
    DOOR_DOMAINS,    /* other names are other Domains */
    DOOR_LENT,       /* what is lent is apart from the roots */
    DOOR_PART,       /* what is lent is no part of something */
    DOOR_USED,       /* the caller uses nothing that is changed or ended */
    DOOR_RIGHT,      /* the pointer may write */
    DOOR_WHOLE,      /* the root and its backing are whole */
    DOOR_DEPENDENCY, /* an argument depends on nothing */
    DOOR_ENDED,      /* which roots are ended when a Domain is */
    DOOR_LOOSE,      /* a rule that is weaker for a definition */
    DOOR_CARRY,      /* a premise of the callee, by its kind */
    DOOR_CARRY_MEET = DOOR_CARRY + 5, /* two names of the callee are one */
    DOOR_CARRY_TWICE, /* a pointer that the caller has followed as well */
    DOOR_CARRY_ENDED, /* which roots of the caller are ended */
    DOOR_CARRY_LEFT,  /* what the callee does not change stays */
    DOOR_BELOW,       /* what a callee of the callee rests on */
    DOOR_COUNT
} Door;
#ifdef NL_PREMISE_BREAKABLE
#include <stdlib.h>
/* Only for a test build: leaves out the one that the environment tells. */
static inline bool door(size_t d)
{
    const char *const out = getenv("NEWLANG_PREMISE_WITHOUT");
    return !out || strtoul(out, NULL, 10) != d;
}
#else
static inline bool door(size_t d)
{
    return d < DOOR_COUNT;
}
#endif

#endif
