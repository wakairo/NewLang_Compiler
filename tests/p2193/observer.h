/* Read-only observer of the actual original allocations and their operations.
 * The platform wrapper delegates success to malloc/free and injects only NULL.
 */
#include <stdio.h>

size_t test_malloc_calls(void);
size_t test_free_calls(void);
uintptr_t test_allocated_address(size_t);

#define VERIFY(condition)                                                      \
    do {                                                                       \
        if (!(condition)) {                                                    \
            fprintf(stderr, "transport observation failed at %d\n", __LINE__); \
            abort();                                                           \
        }                                                                      \
    } while (0)

static const nl_node *nodes[2];
static unsigned stages[2];
static const unsigned payloads[2] = {P2193_HEAD_PAYLOAD, P2193_TAIL_PAYLOAD};
static size_t domains[2], changes, produced, terminals, recipients, policy;

static size_t original(const void *p)
{
    VERIFY(p != NULL);
    for (size_t i = 0; i < 2; ++i)
        if ((uintptr_t)p == test_allocated_address(i))
            return i;
    abort();
}

static void take_step(const void *p, unsigned before)
{
    const size_t i = original(p);
    VERIFY(stages[i] == before);
    ++stages[i];
}

static void observe_initialize(const nl_node *p, size_t d)
{
    const size_t i = original(p);
    take_step(p, 1);
    VERIFY(p->f0.tag == 0 && p->f0.ptr == NULL && p->f1 == payloads[i] &&
           d != 0);
    nodes[i] = p;
    domains[i] = d;
    if (i)
        VERIFY(domains[0] != d);
}

static void observe_change(const nl_node_option *place,
                           const nl_node_option *old)
{
    VERIFY(stages[0] == 2 && stages[1] == 2 && nodes[0]->f1 == payloads[0] &&
           nodes[1]->f1 == payloads[1] && place == &nodes[0]->f0);
    VERIFY(nodes[1]->f0.tag == 0 && nodes[1]->f0.ptr == NULL);
    if (changes++ == 0)
        VERIFY(old->tag == 0 && old->ptr == NULL && place->tag == 1 &&
               place->ptr == nodes[1]);
    else
        VERIFY(changes == 2 && old->tag == 1 && old->ptr == nodes[1] &&
               place->tag == 0 && place->ptr == NULL);
}

static void observe_packet(const nl_node *p, const void *a, size_t d)
{
    VERIFY(stages[0] == 2 && stages[1] == 2 && p == nodes[1] && a == nodes[1] &&
           d == domains[1]);
    VERIFY(nodes[0]->f1 == payloads[0] && nodes[1]->f1 == payloads[1]);
}

static void observe_return(nl_live_tail packet)
{
    observe_packet(packet.ptr, packet.allocation.handle, packet.domain.token);
    VERIFY(produced++ == 0 && changes == 2 && nodes[0]->f0.tag == 0);
}

#if P2193_POLICY
static void observe_arm(size_t variant)
{
    if (changes == 2) {
        VERIFY(policy == 0);
        policy = variant;
    }
}
#endif

static void observe_end(const nl_node *p, size_t d)
{
    const size_t i = original(p);
    take_step(p, 2);
    VERIFY(p == nodes[i] && d == domains[i] && p->f1 == payloads[i]);
    if (i == 0 && test_allocated_address(1))
        VERIFY(stages[1] == 7 && terminals == 1);
}

static void observe_finalize(size_t d)
{
    for (size_t i = 0; i < 2; ++i)
        if (domains[i] && domains[i] == d) {
            VERIFY(stages[i] == 4);
            stages[i] = 5;
            return;
        }
    abort();
}

static void observe_release(const void *a, const void *raw, size_t n)
{
    VERIFY(a == raw && n == 24);
    take_step(a, 5);
}

void test_observe_free(uintptr_t p)
{
    take_step((const void *)p, 6);
}

static void observe_finish(void)
{
    const size_t head = test_allocated_address(0) != 0;
    const size_t tail = test_allocated_address(1) != 0;
    VERIFY(stages[0] == (head ? 7u : 0u) && stages[1] == (tail ? 7u : 0u));
    VERIFY(test_malloc_calls() == 1 + head && test_free_calls() == head + tail);
    VERIFY(changes == 2 * tail && produced == tail && terminals == tail);
    VERIFY(recipients == tail * P2193_RECIPIENT &&
           policy == tail * P2193_POLICY);
    printf("trials=%zu free=%zu head=%zu tail=%zu change=%zu policy=%zu "
           "recipient=%zu\n",
           test_malloc_calls(), test_free_calls(), head, tail, changes, policy,
           recipients);
}

#define NL_HEAP_TRIAL(...) ((void)0)
#define NL_HEAP_ARM(...) ((void)0)
#define NL_HEAP_DOMAIN(...) ((void)0)
#define NL_HEAP_SLOT(p, n)                                                     \
    do {                                                                       \
        VERIFY((n) == 24);                                                     \
        take_step((p), 0);                                                     \
    } while (0)
#define NL_HEAP_INITIALIZE(p, d) observe_initialize(p, d)
#define NL_HEAP_RELOAN(...) ((void)0)
#define NL_HEAP_ROOT(...) ((void)0)
#define NL_HEAP_FIELD(...) ((void)0)
#define NL_HEAP_COPY(...) ((void)0)
#define NL_HEAP_CHANGE(p, old, n) observe_change(p, old)
#define NL_HEAP_SCOPE_END(...) ((void)0)
#define NL_HEAP_END(p, d) observe_end(p, d)
#define NL_HEAP_RAW(p, n)                                                      \
    do {                                                                       \
        VERIFY((n) == 24);                                                     \
        take_step((p), 3);                                                     \
    } while (0)
#define NL_HEAP_FINALIZE(d) observe_finalize(d)
#define NL_HEAP_RELEASE(a, raw, n) observe_release(a, raw, n)
#define NL_HEAP_FINISH() observe_finish()
#define NL_HEAP_HANDOFF(p, a, d, da, dd) observe_packet(p, a, d)
#define NL_HEAP_RECEIVER_ENTER(p, a, d, f, pp, pa, pd, ca, cd)                 \
    do {                                                                       \
        observe_packet(p, a, d);                                               \
        VERIFY(terminals++ == 0);                                              \
    } while (0)
#define NL_HEAP_RECEIVER_EXIT() VERIFY(stages[1] == 7)
#define NL_HEAP_RETURNED(...) ((void)0)
#define NL_LIVE_SEND(p, a, d, da, dd) observe_packet(p, a, d)
#define NL_LIVE_ENTER(h, p, a, d) observe_packet(p, a, d)
#define NL_LIVE_RETURN(packet) observe_return(packet)
#define NL_LIVE_RECEIVE(packet, a, d)                                          \
    observe_packet((packet).ptr, (packet).allocation.handle,                   \
                   (packet).domain.token)
#define NL_CUSTODY_ENTER(c, packet)                                            \
    do {                                                                       \
        VERIFY((c)->tag == 0 && recipients++ == 0);                            \
        observe_packet((packet).ptr, (packet).allocation.handle,               \
                       (packet).domain.token);                                 \
    } while (0)
#define NL_CUSTODY_STORED(...) ((void)0)
#define NL_CUSTODY_RETURNED(...) ((void)0)
#define NL_CUSTODY_EXTRACT(c, v)                                               \
    do {                                                                       \
        VERIFY((c)->tag == 0 && (v).tag == P2193_RECIPIENT);                   \
    } while (0)
#define NL_CUSTODY_NONE(...) ((void)0)
#define NL_CUSTODY_POLICY(...) ((void)0)
#define NL_CUSTODY_LOAN(...) ((void)0)
#undef NL_NODE_ARM
#if P2193_POLICY
#define NL_NODE_ARM(v, p) observe_arm(v)
#else
#define NL_NODE_ARM(...) ((void)0)
#endif
