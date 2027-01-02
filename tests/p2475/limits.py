"""A program that passes a limit of the path check is refused, never accepted."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402

HERE = Path(__file__).resolve().parent
RUN = runpy.run_path(str(HERE / "run.py"))
SUPPORT, replace = RUN["SUPPORT"], RUN["replace"]

HEAD = """struct Node { next: Option<ptr<Node>>, key: u8 }
fn chance() -> bool {
    match try_allocate_one<u8>() {
        None => { false },
        Some(bundle) => {
            let OneBacking { allocation, raw } = bundle;
            deallocate(allocation, raw);
            true
        },
    }
}
fn key(node: ptr<Node>, stable: ref<read,LifetimeDomain>) -> u8 {
    let place = ref_from_ptr(read, node, stable);
    read(place@key)
}
fn link(node: ptr<Node>, to: Option<ptr<Node>>, stable: ref<read,LifetimeDomain>) -> unit {
    let place = ref_from_ptr(write, node, stable);
    let old = replace(place@next, to);
    unit
}
fn next(node: ptr<Node>, stable: ref<read,LifetimeDomain>) -> Option<ptr<Node>> {
    let place = ref_from_ptr(read, node, stable);
    read(place@next)
}
"""
STABLE = "stable: ref<read,LifetimeDomain>"
FOLLOW = """let target = loan_read(life) { |stable| next(p0, stable) };
match target { None => { unit }, Some(node) => { let seen = loan_read(life) { |stable| key(node, stable) }; unit }, };
"""
# The Return in the excluded arm of `odd` is the one before the early Return of `insert`.
RETURNS = """fn nop() -> unit { return unit; }
fn ten() -> unit { nop(); nop(); nop(); nop(); nop(); nop(); nop(); nop(); nop(); nop() }
fn odd(level: Option<u8>) -> unit { match level { None => { return unit; }, Some(full) => { nop() }, }; nop() }
fn insert(on: bool, node: ptr<Node>, to: ptr<Node>, %s) -> unit {
    if (on) { link(node, Option<ptr<Node>>::Some(to), stable); return unit; } else { unit };
    unit
}
""" % STABLE
SET = """fn set(on: bool, node: ptr<Node>, to: ptr<Node>, %s) -> unit {
    if (on) { link(node, Option<ptr<Node>>::Some(to), stable) } else { link(node, Option<ptr<Node>>::None, stable) }
}
""" % STABLE


def end(node):
    return f"let e{node} = loan_exclusive_read(life) {{ |ending| destroy(p{node}, ending) }}; " \
        f"deallocate(allocation{node}, erase_slot<Node>(e{node}));\n"


def program(count, functions, change, use, stale=None):
    """`count` nodes live through `change` and `use`, but `stale` ends between the two."""
    owners, body = "", "let pick = chance();\n"
    for node in range(count):
        owners += f"struct Owner{node} {{ allocation{node}: Allocation, raw{node}: Storage }}\n" \
            f"fn own{node}(bundle: OneBacking) -> Owner{node} {{ let OneBacking {{ allocation, raw }} = bundle; " \
            f"Owner{node} {{ allocation{node}: allocation, raw{node}: raw }} }}\n"
        back = "".join(f"{{ let OneBacking {{ allocation, raw }} = b{k}; deallocate(allocation, raw); }}; "
                       for k in range(node))
        body += f"let b{node} = match try_allocate_one<Node>() {{ None => {{ {back}return unit; }}, " \
            "Some(bundle) => { bundle }, };\n"
    for node in range(count):
        body += f"let Owner{node} {{ allocation{node}, raw{node} }} = own{node}(b{node}); " \
            f"let s{node} = into_slot<Node>(raw{node});\n"
    body += "let life = lifetime_domain();\n"
    for node in range(count):
        body += f"let p{node} = loan_read(life) {{ |stable| initialize(s{node}, " \
            f"Node {{ next: Option<ptr<Node>>::None, key: u8({node}) }}, stable) }};\n"
    body += change + ("" if stale is None else end(stale)) + use
    body += "".join(end(node) for node in range(count) if node != stale)
    return HEAD + owners + functions + "fn main() -> unit {\n" + body + "finalize_domain(life)\n}\n"


def calls(text, count):
    return "\n".join("let done%d = loan_read(life) { |stable| %s };" % (k, text) for k in range(count)) + "\n"


def choice(count):
    chosen = f"p{count - 1}"
    for node in reversed(range(count - 1)):
        chosen = f"if (level == u8({node})) {{ p{node} }} else {{ {chosen} }}"
    return f"let level = if (pick) {{ u8(1) }} else {{ u8(0) }};\nlet chosen = {chosen};\n"


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2475-limits-") as root:
        work, mine = Path(root), turns()

        def positive(name, text):
            if not mine():
                return
            RUN["native"](work, compiler, host, sanitizer, name, text)

        def reject(name, text, code, category="precision"):
            if not mine():
                return
            path = work / f"{name}.nl"
            path.write_text(text)
            directory = work / f"{name}-outputs"
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, code, f"error({category})".encode())

        # What a Return says of its own state does not depend on how many came before it.
        early = "let gone = loan_read(life) { |stable| insert(pick, p0, p1, stable) };\n"
        for count in (0, 57, 58, 59, 60, 200):
            before = "ten();\n" * (count // 10) + "nop();\n" * (count % 10) + "odd(Option<u8>::None);\n"
            reject(f"returns-{count}", program(2, RETURNS, before + early, FOLLOW, 1),
                   "P3-STALE-POINTER", "semantic")
        positive("returns", program(2, RETURNS, "ten();\n" * 6 + "odd(Option<u8>::None);\n" + early, FOLLOW))

        # Each more choice doubles the paths of a program that needs them told apart.
        insert = (HERE / "conditional_insert.nl").read_text()
        again = [f"{RUN['CHOICE']} {RUN['REMOVE'].replace('removed', f'removed{k}')}\n" for k in range(3)]
        positive("paths-within", replace(insert, RUN["REMOVE"], RUN["REMOVE"] + "".join(again[:2])))
        reject("paths-beyond", replace(insert, RUN["REMOVE"], RUN["REMOVE"] + "".join(again)), "CONTROL-PATH-LIMIT")

        # A path of 16 choices is refused at once. No path ends before it.
        setting = "set(pick, p0, p1, stable)"
        for count, code in ((15, "P3-STALE-POINTER"), (16, "CONTROL-PATH-LIMIT"), (17, "CONTROL-PATH-LIMIT")):
            reject(f"choices-{count}", program(2, SET, calls(setting, count), FOLLOW, 1), code)
        positive("choices-joined", program(2, SET, calls(setting, 17), FOLLOW))

        # One pointer keeps up to 16 originals.
        use = "let seen = loan_read(life) { |stable| key(chosen, stable) };\n"
        positive("originals-16", program(16, "", choice(16), use))
        reject("originals-17", program(17, "", choice(17), use), "P3-RESOURCE-LIMIT", "host")
        for count, code, category in ((15, "CONTROL-PATH-LIMIT", "precision"), (16, "CONTROL-PATH-LIMIT", "precision"),
                                      (17, "P3-RESOURCE-LIMIT", "host")):
            reject(f"originals-{count}-stale", program(count, "", choice(count), use, count - 1), code, category)

        # Sixteen paths are all checked, and a seventeenth is refused. More exits than that change nothing.
        for count, code, category in ((15, "P3-STALE-POINTER", "semantic"), (16, "CONTROL-PATH-LIMIT", "precision"),
                                      (65, "CONTROL-PATH-LIMIT", "precision")):
            leave = "".join("if (level == u8(%d)) { %sreturn unit; } else { unit };\n" % (
                k, "link(node, Option<ptr<Node>>::Some(to), stable); " if k == count - 1 else "") for k in range(count))
            many = f"fn many(level: u8, node: ptr<Node>, to: ptr<Node>, {STABLE}) -> unit {{\n{leave}unit }}\n"
            change = "let level = if (pick) { u8(1) } else { u8(0) };\n" + calls("many(level, p0, p1, stable)", 1)
            reject(f"exits-{count}", program(2, many, change, FOLLOW, 1), code, category)


if __name__ == "__main__":
    main(*sys.argv[1:])
