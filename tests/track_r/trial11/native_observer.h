#ifndef TRIAL11_NATIVE_OBSERVER_H
#define TRIAL11_NATIVE_OBSERVER_H

#include "native_wrap.h"
#include <stdio.h>

static inline void r11_node(const char *event, const nl_node *node, size_t token)
{
    unsigned site = r11_site(node);
    if (site == 0 || r11_extent(site) != sizeof(*node)) {
        fprintf(stderr, "R11 invalid-node %s %u\n", event, site);
        return;
    }
    if (node->f0.tag == 1) {
        fprintf(stderr, "R11 %s %u %zu %u %u %u\n", event, site, token,
                (unsigned)node->f1, node->f0.tag, r11_site(node->f0.ptr));
    } else {
        fprintf(stderr, "R11 %s %u %zu %u %u 0\n", event, site, token,
                (unsigned)node->f1, node->f0.tag);
    }
}

static inline void r11_link(const nl_node_option *link, const nl_node_option *old)
{
    unsigned site = r11_site_at(link, offsetof(nl_node, f0));
    if (r11_extent(site) != sizeof(nl_node)) {
        fprintf(stderr, "R11 invalid-node change %u\n", site);
        return;
    }
    fprintf(stderr, "R11 change %u %u %u %u %u\n", site, old->tag,
            old->tag == 1 ? r11_site(old->ptr) : 0, link->tag,
            link->tag == 1 ? r11_site(link->ptr) : 0);
}

static inline void r11_packet(const char *event, nl_live_tail packet)
{
    fprintf(stderr, "R11 %s %u %u %zu\n", event, r11_site(packet.ptr),
            r11_site(packet.allocation.handle), packet.domain.token);
}

static inline void r11_custody(const char *event, const nl_custody *sink)
{
    fprintf(stderr, "R11 %s %u\n", event, sink->tag);
    if (sink->tag == 1) {
        r11_packet("custody-packet", sink->packet);
    }
}

#define NL_HEAP_TRIAL(...) ((void)0)
#define NL_HEAP_ARM(...) ((void)0)
#define NL_HEAP_DOMAIN(...) ((void)0)
#define NL_HEAP_SLOT(...) ((void)0)
#define NL_HEAP_RELOAN(...) ((void)0)
#define NL_HEAP_ROOT(...) ((void)0)
#define NL_HEAP_FIELD(...) ((void)0)
#define NL_HEAP_COPY(...) ((void)0)
#define NL_HEAP_SCOPE_END(...) ((void)0)
#define NL_HEAP_FINISH() ((void)0)
#define NL_HEAP_HANDOFF(...) ((void)0)
#define NL_HEAP_RETURNED(...) ((void)0)

#define NL_HEAP_INITIALIZE(p, d) r11_node("init", (p), (d))
#define NL_HEAP_CHANGE(location, old, marker) r11_link((location), (old))
#define NL_HEAP_RECEIVER_ENTER(p, a, d, ...) \
    fprintf(stderr, "R11 terminal-enter %u %u %zu\n", r11_site(p), r11_site(a), (d))
#define NL_HEAP_RECEIVER_EXIT() fputs("R11 terminal-exit\n", stderr)
#define NL_HEAP_END(p, d) r11_node("end", (p), (d))
#define NL_HEAP_RAW(p, n) fprintf(stderr, "R11 raw %u %zu\n", r11_site(p), (n))
#define NL_HEAP_FINALIZE(d) fprintf(stderr, "R11 finalize %zu\n", (d))
#define NL_HEAP_RELEASE(a, p, n) \
    fprintf(stderr, "R11 release %u %u %zu\n", r11_site(a), r11_site(p), (n))
#define NL_LIVE_SEND(p, a, d, ...) ((void)0)
#define NL_LIVE_ENTER(link, p, a, d) \
    fprintf(stderr, "R11 producer-enter %u %u %u %zu\n", \
            r11_site_at((link), offsetof(nl_node, f0)), \
            r11_site(p), r11_site(a), (d))
#define NL_LIVE_RETURN(packet) r11_packet("producer-return", (packet))
#define NL_LIVE_RECEIVE(packet, ...) r11_packet("producer-receive", (packet))

#define NL_CUSTODY_ENTER(sink, packet) do { \
    r11_custody("recipient-enter", (sink)); \
    r11_packet("recipient-packet", (packet)); \
} while (0)
#define NL_CUSTODY_STORED(sink, donor) r11_custody("recipient-stored", (sink))
#define NL_CUSTODY_RETURNED(sink, donor) r11_custody("recipient-returned", (sink))
#define NL_CUSTODY_EXTRACT(sink, old) do { \
    const nl_custody r11_old = (old); \
    r11_custody("extract-new", (sink)); \
    r11_custody("extract-old", &r11_old); \
} while (0)
#define NL_CUSTODY_NONE(marker, value) \
    fprintf(stderr, "R11 custody-none %u\n", (value).tag)
#define NL_CUSTODY_POLICY(arm) fprintf(stderr, "R11 custody-policy %d\n", (arm))
#define NL_CUSTODY_LOAN(...) ((void)0)

#endif
