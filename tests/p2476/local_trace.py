"""Check the local nodes and links of a program, whatever the generated C looks like.

The trace has one line for each value that a `let` or a pattern binds and one for the end of main: the value, then
every node. Nodes are numbered from 0 in source order; a link is the number of its target or -, and "0=1,22" is
node 0 with a link to node 1 and the payload 22."""

from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

HELPERS = """#include <stdio.h>
static const void *trace_nodes[32];
static int trace_count;
static void trace_to(const void *p)
{
    for (int i = 0; i < trace_count; ++i)
        if (trace_nodes[i] == p) { printf("%d", i); return; }
    printf("?");
}
static void trace_all(void)
{
    for (int i = 0; i < trace_count; ++i) {
        const NODE *const n = trace_nodes[i];
        printf(" %d=", i);
FIELDS
    }
    puts("");
}
static void trace_node(const void *p) { trace_nodes[trace_count] = p; printf("node%d:", trace_count++); trace_all(); }
static void trace_link(const LINK *p) { if (p->tag == SOME) trace_to((const void *)p->PTR); else printf("-"); }
"""


def traced(c, fields=("next", "payload"), links=("next",)):
    """The emitted C with a line of output after each binding. Nothing else is changed."""
    product = re.search(r"^ *(?:const )?(nl_type_\d+) nl_local_\d+ = nl_product_\d+;$", c, re.M)
    if product:
        kind, start = product[1], c.index("\nstatic void nl_fn_")
        body = re.search(r"typedef struct \{([^{}]*)\} " + kind + ";", c)[1]
        link = re.search(rf"(nl_type_\d+) f{list(fields).index(links[0])};", body)[1]
        some, pointer, name = 2, "some", r"nl_local_\d+"
        kinds = {kind: "node", link: "link", "uintptr_t": "pointer"}
        declared = rf"^ *(?:const )?({'|'.join(kinds)}) ({name}) = .*;$"
    else:  # the older path, until it is removed
        kind, link, start = "nl_node", "nl_node_option", c.index("\nint main(void)")
        some, pointer = 1, "ptr"
        kinds = {kind: "node", link: "link", "const nl_node *": "pointer"}
        declared = r"^(?:const (?=nl_node_option))?(const nl_node \*|nl_node_option|nl_node) ?(?:const )?(nl_b_\w+) = .*;$"
    values = []
    for i, field in enumerate(fields):
        comma = "" if i == 0 else 'printf(",");'
        value = f"trace_link(&n->f{i});" if field in links else f'printf("%ju", (uintmax_t)n->f{i});'
        values.append(f"        {comma} {value}")
    link_first = HELPERS.split("static void trace_all")
    helpers = link_first[0] + "static void trace_link(const LINK *);\nstatic void trace_all" + link_first[1]
    for word, text in (("FIELDS", "\n".join(values)), ("NODE", kind), ("LINK", link), ("SOME", str(some)),
                       ("PTR", pointer)):
        helpers = re.sub(rf"\b{word}\b", lambda m: text, helpers)

    def bind(m):
        call = {"node": f"trace_node(&{m[2]});", "link": f'trace_link(&{m[2]}); printf(":"); trace_all();',
                "pointer": f'trace_to((const void *){m[2]}); printf(":"); trace_all();'}[kinds[m[1]]]
        return m[0] + "\n" + call

    main = re.sub(declared, bind, c[start:], flags=re.M)
    end = re.search(r"^ *return(?: 0)?;\n\}", main, re.M).start()
    return "#include <stdint.h>\n" + c[:start] + "\n" + helpers + main[:end] + \
        'printf("end:"); trace_all();\n' + main[end:]


def run_c17(cc, sanitizer, c, want):
    """Build and run at -O0 and -O2. `want` is the output, or a test of it."""
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    with TemporaryDirectory(prefix="p2476-") as directory:
        source, exe = Path(directory) / "a.c", Path(directory) / "a"
        source.write_text(c)
        for level in ("-O0", "-O2"):
            for command in ([cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", level, *flags,
                             str(source), "-o", str(exe)], [str(exe)]):
                p = subprocess.run(command, capture_output=True, text=True, timeout=60)
                assert p.returncode == 0 and not p.stderr, (command, p, c)
            assert want(p.stdout) if callable(want) else p.stdout == want, (level, p.stdout, want, c)


def follows(emitted, cc, sanitizer, want):
    """The program gives exactly these lines, and runs clean without the trace too."""
    assert emitted.returncode == 0 and not emitted.stderr, emitted
    run_c17(cc, sanitizer, emitted.stdout, "")
    run_c17(cc, sanitizer, traced(emitted.stdout), "\n".join([*want, ""]))


def ends_with(emitted, cc, sanitizer, want, **layout):
    """The program ends with these nodes."""
    assert emitted.returncode == 0 and not emitted.stderr, emitted
    run_c17(cc, sanitizer, traced(emitted.stdout, **layout), lambda out: out.splitlines()[-1] == "end: " + want)
