"""A choice that ends inside a call does not count against the rest of the program."""

from pathlib import Path
import runpy
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import turns  # noqa: E402

HERE = Path(__file__).resolve().parent
RUN = runpy.run_path(str(HERE.parent / "p2475" / "run.py"))
LIMITS = runpy.run_path(str(HERE.parent / "p2475" / "limits.py"))
SUPPORT, replace, native = RUN["SUPPORT"], RUN["replace"], RUN["native"]
program, FOLLOW = LIMITS["program"], LIMITS["FOLLOW"]

SIGNATURE = "on: bool, p: ptr<Node>, q: ptr<Node>, stable: ref<read,LifetimeDomain>"
LINK = "link(p, Option<ptr<Node>>::Some(q), stable); link(q, Option<ptr<Node>>::Some(p), stable)"
CUT = "link(p, Option<ptr<Node>>::None, stable)"
# Only the link back from q tells whether p has to be cut.
UNDO = "match next(q, stable) { None => { unit }, Some(found) => { link(found, Option<ptr<Node>>::None, stable) }, }; " \
    "link(q, Option<ptr<Node>>::None, stable)"
FUNCTIONS = f"""fn whole({SIGNATURE}) -> unit {{ if (on) {{ {LINK} }} else {{ unit }}; {UNDO} }}
fn half({SIGNATURE}) -> unit {{ if (on) {{ {LINK} }} else {{ {CUT} }} }}
fn undo({SIGNATURE}) -> unit {{ {UNDO} }}
fn told({SIGNATURE}) -> bool {{ if (on) {{ {LINK}; true }} else {{ {CUT}; false }} }}
fn cut_not({SIGNATURE}) -> unit {{ if (on) {{ unit }} else {{ {CUT} }} }}
fn target({SIGNATURE}) -> Option<ptr<Node>> {{
    if (on) {{ Option<ptr<Node>>::Some(q) }} else {{ Option<ptr<Node>>::None }}
}}
fn below(on: bool, index: usize) -> usize {{ if (on) {{ assert(index < usize(4)); index }} else {{ index }} }}
"""
VISIT = """fn clear(node: ptr<Node>, stable: ref<read,LifetimeDomain>) -> unit {
    let target = ref_from_ptr(write, node, stable);
    let next = replace(target@next, Option<ptr<Node>>::None);
    let prev = replace(target@prev, Option<ptr<Node>>::None);
    unit
}
fn visit(on: bool, node: ptr<Node>, place: ptr<Node>, stable: ref<read,LifetimeDomain>) -> unit {
    if (on) { insert_after(node, place, stable) } else { unit };
    remove(node, stable); clear(node, stable)
}
"""


def deep(depth):
    """Every function undoes a choice of its own around the call of the next one."""
    functions = f"fn deep0({SIGNATURE}) -> unit {{ whole(on, p, q, stable) }}\n"
    for level in range(1, depth + 1):
        call = f"deep{level - 1}(on, p, q, stable)"
        functions += f"fn deep{level}({SIGNATURE}) -> unit {{ whole(on, p, q, stable); {call}; whole(on, p, q, stable) }}\n"
    return functions


def called(name, count=1):
    return f"let {name}s = loan_read(life) {{ |stable| " + f"{name}(pick, p0, p1, stable); " * count + "unit };\n"


def scalars(count):
    calls = "".join(f"let v{k} = same(u8({k}));\n" for k in range(count))
    return "fn same(value: u8) -> u8 { value }\nfn main() -> unit {\n" \
        f"{calls}assert(v{count - 1} == u8({count - 1}));\nunit }}\n"


def repeated(work, compiler, positive, reject):
    def linked(change, functions=FUNCTIONS):
        return program(2, functions, change, FOLLOW, 1)

    def often(text, count):
        return replace(text, "fn main()", "fn work()") + \
            "fn main() -> unit {\n" + "work();\n" * count + "unit }\n"

    # The callee makes, links and ends all of its nodes.
    insert = (HERE.parent / "p2475" / "conditional_insert.nl").read_text()
    positive("ended-insert", often(insert, 3))
    reject("ended-insert-kept", often(replace(insert, RUN["REMOVE"], ""), 3), "P3-STALE-POINTER")
    for count in (1, 4):
        positive(f"ended-{count}", often(linked(called("whole")), count))
        reject(f"ended-{count}-kept", often(linked(called("half")), count), "P3-STALE-POINTER")

    # Nodes of the caller are left as every path of the callee leaves them.
    many = work / "undone-40.nl"
    many.write_text(linked(called("whole", 40)))
    assert not SUPPORT["success"](compiler, "--check", many)
    print("undone-40: CHECK", flush=True)
    for count in (1, 5):
        positive(f"undone-{count}-after", linked(called("half") + called("whole", count)))
        reject(f"undone-{count}-before", linked(called("whole", count) + called("half")), "P3-STALE-POINTER")
    positive("undone-deep", linked(called("deep8"), functions=FUNCTIONS + deep(8)))

    # The number that every path returns is one result. Another number of one path stays with that path.
    for name, number in (("one", 2), ("two", 3)):
        counted = f"fn counted({SIGNATURE}) -> usize {{ let place = if (on) {{ {LINK}; usize(2) }} " \
            f"else {{ usize({number}) }}; {UNDO}; place }}\n"
        calls = "".join(f"let k{k} = loan_read(life) {{ |stable| counted(pick, p0, p1, stable) }};\n" for k in range(5))
        text = linked(calls + "let items = Array<u8,3>{u8(1), u8(2), u8(3)};\n"
                      "let item = loan_read(items) { |view| read(element(array_span(view), k4)) };\n",
                      functions=FUNCTIONS + counted)
        if name == "one":
            positive("number-one", text)
        else:
            reject("number-two", text, "SPAN-ELEMENT-BOUNDS")

    # A list of the caller is the same list after one path took the node in and out again.
    for count in (1, 5):
        visits = "loan_read(shared) { |stable| " + "visit(pick, node, head, stable); " * count + "unit };"
        text = VISIT + replace(insert, RUN["CHOICE"], visits)
        text = replace(replace(text, "if (pick) { u8(2) } else { u8(3) }", "u8(3)"), RUN["REMOVE"], "")
        positive(f"visit-{count}", text)
        reject(f"visit-{count}-kept", replace(text, "remove(node, stable); clear", "clear"), "P3-STALE-POINTER")
        reject(f"visit-{count}-other", replace(text, "remove(node, stable); clear", "remove(place, stable); clear"),
               "P3-STALE-POINTER")


def left(work, compiler, positive, reject):
    # What the paths of a call leave different stays apart, however many calls end between.
    ending = called("whole", 6).replace("p0, p1", "p2, p3")
    cut = "loan_read(life) { |stable| link(p0, Option<ptr<Node>>::None, stable) }"
    told = "let was = loan_read(life) { |stable| told(pick, p0, p1, stable) };\n"
    met = "let met = loan_read(life) { |stable| target(pick, p0, p1, stable) };\n"
    meet = FOLLOW[FOLLOW.index("match"):].replace("target", "met")
    index = "let far = if (pick) { usize(9) } else { usize(3) };\nlet near = below(pick, far);\n" \
        "let items = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};\n" \
        "let item = loan_read(items) { |view| read(element(array_span(view), near)) };\n"

    def split(change, use=FOLLOW, stale=1):
        return program(4, FUNCTIONS, change, use, stale)

    positive("left", split(called("half") + ending + called("undo")))
    reject("left-kept", split(called("half") + ending), "P3-STALE-POINTER")
    reject("left-same-choice", split(called("half") + ending + called("cut_not")), "P3-STALE-POINTER")
    reject("left-result", split(told + ending + f"if (was) {{ unit }} else {{ {cut} }};\n"), "P3-STALE-POINTER")
    positive("left-pointer", split(met + ending, meet, 0))
    reject("left-pointer-ended", split(met + ending, meet, 1), "P3-STALE-POINTER")
    # Every path leaves a link. Which node it names is part of what is left.
    either = f"""fn either(on: bool, p: ptr<Node>, q: ptr<Node>, r: ptr<Node>, stable: ref<read,LifetimeDomain>) -> unit {{
    if (on) {{ link(p, Option<ptr<Node>>::Some(q), stable) }} else {{ link(p, Option<ptr<Node>>::Some(r), stable) }}
}}
"""
    chosen = "let chosen = loan_read(life) { |stable| either(pick, p0, p1, p2, stable) };\n" + ending
    again = "loan_read(life) { |stable| either(pick, p0, p1, p1, stable) };\n"
    for name, last, stale in (("first", "", 1), ("second", "", 2), ("same", again, 1)):
        reject(f"left-{name}-node", program(4, FUNCTIONS + either, chosen + last, FOLLOW, stale), "P3-STALE-POINTER")
    positive("left-again", program(4, FUNCTIONS + either, chosen + again, FOLLOW, 2))
    # Only one arm of the callee confirms what the caller would need.
    reject("left-confirmed", split(ending + index), "SPAN-ELEMENT-BOUNDS")

    # The caller goes on along one path of a call that returns two numbers. What it knew of that one says nothing
    # about the result.
    numbers = f"""fn early({SIGNATURE}, first: usize, second: usize) -> usize {{
    if (on) {{ link(p, Option<ptr<Node>>::Some(q), stable); return first; }} else {{ unit }};
    second
}}
fn number({SIGNATURE}, first: usize, second: usize) -> usize {{
    let result = early(on, p, q, stable, first, second); {CUT}; result
}}
"""
    sizes = "".join(f"let {name} = if (chance()) {{ usize(3) }} else {{ usize(99) }};\n"
                    for name in ("first", "second", "most"))
    for name in ("first", "second"):
        text = program(4, FUNCTIONS + numbers, sizes + f"assert({name} <= most);\n"
                       "let result = loan_read(life) { |stable| number(pick, p0, p1, stable, first, second) };\n"
                       f"let rest = most - {name};\n" + ending, FOLLOW, 1)
        positive(f"left-{name}", text)
        reject(f"left-{name}-result", replace(text, f"most - {name}", "most - result"), "USIZE-SUBTRACTION-PRECISION")

    # Once a function had up to 128 calls (#2567).
    for count in (128, 129):
        positive(f"calls-{count}", scalars(count))


def main(part, compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2493-") as root:
        work, mine = Path(root), turns()

        def positive(name, text):
            if not mine():
                return
            native(work, compiler, host, sanitizer, name, text)

        def reject(name, text, code, category=None):
            if not mine():
                return
            path = work / f"{name}.nl"
            path.write_text(text)
            directory = work / f"{name}-outputs"
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, code, category and f"error({category})".encode())

        PARTS[part](work, compiler, positive, reject)


PARTS = {"repeated": repeated, "left": left}

if __name__ == "__main__":
    main(*sys.argv[1:])
