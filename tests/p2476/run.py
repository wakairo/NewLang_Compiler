"""A reference to a struct can become a pointer, whether the struct is a local or an allocated root (#2476).
The final links and values of generated programs match an independent interpreter, for any fields, order and names."""

from pathlib import Path
import random
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2429"))
from links import nodes, store  # noqa: E402

LINK = "Option<ptr<Node>>"
SCALARS = {"u8": 200, "u16": 60000, "usize": 10 ** 12, "bool": 1}


class Local:
    """Random steps on local nodes, run by this interpreter while they are written."""

    def __init__(self, seed):
        self.r = r = random.Random(seed)
        fields = [f"l{k}" for k in range(r.randint(1, 3))]
        self.links = list(fields)
        self.others = {f"v{k}": r.choice(list(SCALARS)) for k in range(r.randint(1, 3))}
        fields += self.others
        r.shuffle(fields)
        self.names = {name: r.choice("abcxyz") + str(k) for k, name in enumerate(fields)}
        self.fields = fields
        self.state, self.pointers, self.values, self.lines, self.count = [], [], [], [], 0

    def fresh(self, prefix):
        self.count += 1
        return f"{prefix}{self.count}"

    def field(self, node, name):
        return f"n{node}@{self.names[name]}"

    def link(self, scope):
        """A link expression and what it means: None or a node."""
        kind = self.r.randrange(5)
        if kind == 0 or not self.pointers + scope:
            return f"{LINK}::None", None
        if kind == 1 and self.values:
            return self.r.choice(self.values)
        name, target = self.r.choice(self.pointers + scope)
        return f"{LINK}::Some({name})", target

    def write(self, scope=(), run=True, depth=1):
        node, name = self.r.randrange(len(self.state)), self.r.choice(self.links)
        text, meaning = self.link(list(scope))
        old, w = self.fresh("o"), self.fresh("w")
        if self.r.random() < 0.7:
            self.put(f"let {old} = loan_write({self.field(node, name)}) {{ |{w}| replace({w}, {text}) }};", depth)
            if depth == 1:
                self.values.append((old, self.state[node][name]))
        else:
            self.put(f"loan_write({self.field(node, name)}) {{ |{w}| store({w}, {text}) }};", depth)
        if run:
            self.state[node][name] = meaning

    def put(self, text, depth=1):
        self.lines.append("    " * depth + text)

    def node(self):
        k, value = len(self.state), {}
        parts = []
        for name in self.fields:
            if name in self.links:
                text, value[name] = self.link([])
            else:
                kind = self.others[name]
                value[name] = self.r.randint(0, SCALARS[kind])
                text = ("true" if value[name] else "false") if kind == "bool" else f"{kind}({value[name]})"
            parts.append(f"{self.names[name]}: {text}")
        self.put(f"let n{k} = Node {{ {', '.join(parts)} }};")
        self.state.append(value)
        self.pointer(k)

    def pointer(self, k):
        p, s = self.fresh("p"), self.fresh("s")
        self.put(f"let {p} = loan_{self.r.choice(['read', 'write'])}(n{k}) {{ |{s}| ptr_from_ref({s}) }};")
        self.pointers.append((p, k))

    def step(self):
        kind = self.r.randrange(5)
        if kind == 0:
            self.pointer(self.r.randrange(len(self.state)))
        elif kind == 1:
            node, name, v = self.r.randrange(len(self.state)), self.r.choice(self.links), self.fresh("v")
            self.put(f"let {v} = {self.field(node, name)};")
            self.values.append((v, self.state[node][name]))
        elif kind == 2 and self.values:
            value, target = self.r.choice(self.values)
            q = self.fresh("q")
            self.put(f"match {value} {{")
            for some in self.r.sample([False, True], 2):
                self.put(f"{'Some(' + q + ')' if some else 'None'} => {{", 2)
                if self.r.random() < 0.8:
                    self.write([(q, target)] if some else [], some == (target is not None), 3)
                self.put("unit", 3)
                self.put("},", 2)
            self.put("};")
        else:
            self.write()

    def program(self):
        for _ in range(self.r.randint(2, 4)):
            self.node()
        for _ in range(self.r.randint(2, 7)):
            self.step()
        kinds = {**{name: LINK for name in self.links}, **self.others}
        shape = ", ".join(f"{self.names[name]}: {kinds[name]}" for name in self.fields)
        return f"struct Node {{ {shape} }}\nfn main() -> unit {{\n" + "\n".join(self.lines) + "\n    unit\n}\n"

    def expected(self):
        def show(name, value):
            return (-1 if value is None else value) if name in self.links else value
        return "".join(f"{k}:" + "".join(f" {show(name, node[name])}" for name in self.fields) + "\n"
                       for k, node in enumerate(self.state))


def observed(c, fields, links, count):
    """Print every node at the end of main. The program is otherwise the emitted one."""
    found = re.findall(r"^    (?:const )?(nl_type_\d+) (nl_local_\d+) = nl_product_\d+;$", c, re.M)
    assert len(found) == count and len({kind for kind, _ in found}) == 1, c
    where = "".join(f" : l.some == (uintptr_t)&{name} ? {k}" for k, (_, name) in enumerate(found))
    text = ""
    for k, (_, name) in enumerate(found):
        text += f'    printf("{k}:");\n'
        for i, field in enumerate(fields):
            at = f"{name}.f{i}"
            if field in links:
                known = where.replace("l.some", f"{at}.some")
                text += f'    printf(" %d", {at}.tag == 1 ? -1{known} : -2);\n'
            else:
                text += f'    printf(" %ju", (uintmax_t){at});\n'
        text += '    puts("");\n'
    end = c.rindex("    return;\n}")
    return "#include <stdio.h>\n" + c[:end] + text + c[end:]


def again(node, access):
    return f"let c{node} = loan_read(d) {{ |s| let r = ref_from_ptr({access}, p{node}, s); ptr_from_ref(r) }};\n"


def follow(link, want):
    return f"let l = loan_read(d) {{ |s| let r = ref_from_ptr(read, {link}, s); read(r@next) }}; match l {{ " \
        "None => { assert(false); unit }, Some(q) => { let v = loan_read(d) { |s| let r = ref_from_ptr(read, q, s); " \
        f"read(r@v) }}; assert(v == u16({want})); unit }}, }};\n"


def allocated():
    """The pointer that comes back from a reference names the original root."""
    for access in ("read", "write"):
        yield f"link-{access}", nodes(2, again(1, access) + store(0, "Some(c1)") + follow("p0", 200)), 0
        yield f"both-{access}", nodes(2, again(0, access) + again(1, access) + store(0, "Some(c1)") +
                                      follow("c0", 200)), 0
        # CHECK joins two pointers only when both can become a write reference.
        for right in (1, 2) if access == "write" else ():
            yield f"choice-{access}-{right}", nodes(
                2, again(1, access) + f"let e = if (usize(1) == usize({right})) {{ p1 }} else {{ c1 }};\n" +
                store(0, "Some(e)") + follow("p0", 200)), 0
        yield f"direct-{access}", nodes(2, f"let c1 = loan_read(d) {{ |s| ptr_from_ref(ref_from_ptr({access}, p1, s)) "
                                        "};\n" + store(0, "Some(c1)") + follow("p0", 200)), 0
        # Going through a reference does not extend the lifetime of the root.
        yield f"ended-{access}", nodes(2, again(1, access) + store(0, "Some(c1)") + "END" + follow("p0", 200), [0]), 3


def run(args, code=0):
    p = subprocess.run(args, capture_output=True, text=True, timeout=60)
    assert p.returncode == code and (code or not p.stderr), (args, p.returncode, p.stderr[:3000])
    return p


def main():
    compiler, cc, sanitizer, count = *sys.argv[1:4], int(sys.argv[4]) if len(sys.argv) > 4 else 60
    flags = [] if sanitizer == "none" else [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all", "-fno-pie", "-no-pie"]
    seen = {"native": 0, "check": 0}
    with TemporaryDirectory() as directory:
        source, c, exe = (Path(directory) / name for name in ("a.nl", "a.c", "a"))

        def native(text, want):
            c.write_text(text)
            for level in ("-O0", "-O2"):
                run([cc, "-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror", level, *flags, str(c), "-o", str(exe)])
                out = run([str(exe)]).stdout
                assert out == want, (source.read_text(), level, out, want)

        for name, text, code in allocated():
            source.write_text(text)
            got = run([compiler, str(source)], code)
            assert not code or "[P3-STALE-POINTER]" in got.stderr, (name, got.stderr)
            if not code:
                native(got.stdout, "")
        for seed in range(count):
            program = Local(seed)
            source.write_text(program.program())
            if subprocess.run([compiler, "--check", str(source)], capture_output=True, timeout=60).returncode:
                seen["check"] += 1
                continue
            c17 = run([compiler, str(source)]).stdout
            native(observed(c17, program.fields, program.links, len(program.state)), program.expected())
            seen["native"] += 1
    assert seen["native"] * 2 > count, seen
    print("P2476 pointers from references PASS", seen)


if __name__ == "__main__":
    main()
