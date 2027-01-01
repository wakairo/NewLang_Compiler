"""A body may use a ref itself, or pass it to an ordinary helper that does."""

from pathlib import Path
import resource
import runpy
import sys
from concurrent.futures import ThreadPoolExecutor
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402


HERE = Path(__file__).resolve().parent
JOIN = runpy.run_path(str(HERE / "join.py"))
SUPPORT = JOIN["SUPPORT"]

TYPES = """struct Pair { left: u8, right: u8 }
sum Level { Empty, Full(u8) }
sum Side { Idle, Used }
"""
# type: value 1, value 5, a check that {0} is value {1}
VALUES = {
    "u8": ("u8(1)", "u8(5)", "assert({0} == u8({1}));"),
    "u16": ("u16(1)", "u16(5)", "assert({0} == u16({1}));"),
    "Pair": ("Pair { left: u8(2), right: u8(1) }", "Pair { left: u8(6), right: u8(5) }",
             "assert({0}@right == u8({1}));"),
    "Level": ("Level::Full(u8(1))", "Level::Full(u8(5))",
              "let in_{0} = match {0} {{ Empty => {{ u8(0) }}, Full(v) => {{ v }} }}; assert(in_{0} == u8({1}));"),
}
# name: access, use of the ref @ with the new value #, answer and root afterwards.
USES = {
    "read": ("read", "read(@)", 1, 1),
    "read-through-write": ("write", "read(@)", 1, 1),
    "replace": ("write", "replace(@, #)", 1, 5),
    "store": ("write", "store(@, #); read(@)", 5, 5),
    "one-arm": ("write", "if (chosen) { store(@, #) } else { unit }; read(@)", 5, 5),
    "other-arm": ("write", "if (chosen) { unit } else { store(@, #) }; read(@)", 1, 1),
    "match-arm": ("write", "match side { Idle => { unit }, Used => { store(@, #) }, }; read(@)", 5, 5),
    # Its Return ends only the helper, so there is no direct form.
    "return-in-one-arm": ("write",
        "if (chosen) { store(@, #); return read(@); } else { unit }; read(@)", 5, 5),
}
FORMS = ("direct", "helper", "two-helpers", "read-helper")


def places(kind, access):
    first = VALUES[kind][0]
    yield "local", f"let place = {first}; let got = loan_{access}(place) {{ |r| ~r }}; let after = place; %"
    if kind != "Level":
        whole = f"let place = Outer {{ inner: {first}, other: u8(3) }}; "
        after = "; assert(place@other == u8(3)); let after = place@inner; %"
        yield "field", whole + f"let got = loan_{access}(place@inner) {{ |r| ~r }}" + after
        yield "field-of-ref", whole + f"let got = loan_{access}(place) {{ |whole| ~whole@inner }}" + after
        yield "payload", (
            f"let place = Held::Some({first}); let got = loan_{access}(place) {{ |held| "
            f"match held {{ None => {{ {first} }}, Some(r) => {{ ~r }}, }} }}; "
            f"let after = match place {{ None => {{ {first} }}, Some(v) => {{ v }}, }}; %")
        # A sum has no allocated layout yet, whoever uses its ref.
        yield "heap", (
            f"match try_allocate_one<{kind}>() {{ None => {{ unit }}, Some(grant) => {{ "
            f"let OneBacking {{ allocation, raw }} = grant; let slot = into_slot<{kind}>(raw); "
            f"let life = lifetime_domain(); let cell = loan_read(life) {{ |s| initialize(slot, {first}, s) }}; "
            f"let got = loan_read(life) {{ |s| let r = ref_from_ptr({access}, cell, s); ~r }}; "
            f"let after = loan_read(life) {{ |s| read(ref_from_ptr(read, cell, s)) }}; "
            f"let taken = loan_exclusive_read(life) {{ |z| destroy(cell, z) }}; let back = erase_slot<{kind}>(taken); "
            f"finalize_domain(life); deallocate(allocation, back); % }}, }}")


def program(kind, use, form, body):
    access, text, got, after = USES[use]
    _, second, check = VALUES[kind]
    text = text.replace("#", second)
    target = "read" if form == "read-helper" else access
    source = TYPES
    if kind != "Level":
        source += f"struct Outer {{ inner: {kind}, other: u8 }}\nsum Held {{ None, Some({kind}) }}\n"
    parameters = f"(r: ref<{target},{kind}>, chosen: bool, side: Side) -> {kind}"
    if form != "direct":
        source += f"fn use{parameters} {{ {text.replace('@', 'r')} }}\n"
    if form == "two-helpers":
        source += f"fn pass{parameters} {{ use(r, chosen, side) }}\n"
    called = "pass" if form == "two-helpers" else "use"
    at = body.index("~")
    ref = body[at + 1:body.index(" }", at)]
    direct = text.replace("@", ref)
    body = body.replace("~" + ref, direct if form == "direct" else f"{called}({ref}, chosen, side)", 1)
    checks = f"{check.format('got', got)} {check.format('after', after)} unit"
    return source + f"fn run(chosen: bool, side: Side) -> unit {{\n    {body.replace('%', checks)}\n}}\n" \
        "fn main() -> unit { run(true, Side::Used) }\n"


# A loop that writes an Array through its loan. {0} is the ref of the Array.
FILL = "loop (i = usize(0)) {{ if (i < {1}) {{ {2}; continue(i + usize(1)); }} else {{ break {3}; }} }}"
STORE = "store(element(array_span({0}), i), u8(9))"
LOOPS = {
    "store": (FILL.format("{0}", "usize(4)", STORE, "u8(3)"), [9, 9]),
    "replace": (FILL.format("{0}", "usize(4)", "let old = replace(element(array_span({0}), i), u8(9))", "u8(3)"),
                [9, 9]),
    "length": ("let all = array_span({0}); " + FILL.format("{0}", "len(all)", "store(element(all, i), u8(9))", "u8(3)"),
               [9, 9]),
    "one-arm": (FILL.format("{0}", "usize(4)", "if (i == usize(1)) { " + STORE + " } else { unit }", "u8(3)"),
                [9, 3]),
}
SPAN_BOUNDS, FORGOTTEN = "SPAN-ELEMENT-BOUNDS", "INTEGER-ARITHMETIC-PRECISION"


def filling(body, helper, seen=(9, 9), broken="3"):
    """The same loop inside the loan, in a helper, or behind two helpers."""
    own = "" if helper == "direct" else f"fn fill(a: ref<write,Array<u8,4>>) -> u8 {{ {body.replace('{0}', 'a')} }}\n"
    if helper == "two-helpers":
        own += "fn pass(a: ref<write,Array<u8,4>>) -> u8 { fill(a) }\n"
    call = {"direct": body.replace("{0}", "w"), "helper": "fill(w)", "two-helpers": "pass(w)"}[helper]
    text = own + "fn main() -> unit {\n    let bytes = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)};\n" \
        f"    let got = loan_write(bytes) {{ |w| {call} }};\n    assert(got == u8({broken}));\n"
    for at, value in zip((1, 2), seen):
        text += f"    let byte{at} = loan_read(bytes) {{ |r| read(element(array_span(r), usize({at}))) }};\n" \
                f"    assert(byte{at} == u8({value}));\n"
    return text + "    unit\n}\n"


READ = "fn get(r: ref<read,u8>) -> u8 { read(r) }\n"
CHANGE = "fn put(r: ref<write,u8>, chosen: bool) -> unit { if (chosen) { store(r, u8(250)) } else { unit } }\n"
SWAP = "fn renew(r: ref<write,u8>) -> u8 { replace(r, u8(250)) }\n"
HEAP = JOIN["typed"]
# What a helper may do is what its caller could do with the same ref.
REJECTED = {
    "write-through-a-read-ref": (CHANGE +
        "fn main() -> unit { let place = u8(1); loan_read(place) { |r| put(r, true) } }", "P3-TYPE-MISMATCH"),
    "changed-by-the-helper": (CHANGE + "fn run(chosen: bool) -> u8 { let place = u8(5); "
        "loan_write(place) { |r| put(r, chosen) }; place + u8(10) }\nfn main() -> unit { let seen = run(false); unit }",
        FORGOTTEN),
    "changed-heap": (SWAP + "fn run() -> u8 { " + HEAP(
        "let old = loan_read(life) { |s| renew(ref_from_ptr(write, cell, s)) }; "
        "let seen = loan_read(life) { |s| read(ref_from_ptr(read, cell, s)) }; let more = seen + u8(10); " +
        JOIN["CLOSE"] + "more") + " }\nfn main() -> unit { let seen = run(); unit }", "INTEGER-ARITHMETIC-RANGE"),
    "used-after-its-end": (READ + "fn run() -> u8 { " + HEAP(JOIN["CLOSE"].replace(
        "let back", "let seen = loan_read(life) { |s| get(ref_from_ptr(read, cell, s)) }; let back") + "seen") +
        " }\nfn main() -> unit { let seen = run(); unit }", "P3-STALE-POINTER"),
    "kept-after-the-helper": (READ + "fn run() -> u8 { " + HEAP(
        "loan_read(life) { |s| get(ref_from_ptr(read, cell, s)) }") +
        " }\nfn main() -> unit { let seen = run(); unit }", "P5-SCOPE-OBLIGATION"),
}


def main(compiler, host, sanitizer):
    resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
    with TemporaryDirectory(prefix="p2422-helper-") as tmp:
        def case(name, text):
            directory = Path(tmp) / name
            directory.mkdir()
            source = directory.with_suffix(".nl")
            source.write_text(text)
            return source, directory

        def accepted(item):
            name, text = item
            source, directory = case(name, text)
            SUPPORT["native"](compiler, host, sanitizer, source, directory)
            if "try_allocate_one" in text:
                for failed in range(2):
                    result = JOIN["traced"](compiler, host, source, directory, failed)
                    assert result[0] == 0, (name, failed, result)
            return name

        def rejected(item):
            name, (text, code) = item
            source, directory = case(name, text)
            SUPPORT["reject"](compiler, source, directory, code)

        cases = {}
        for kind in VALUES:
            for use, (access, *_) in USES.items():
                for place, body in places(kind, access):
                    for form in FORMS:
                        if (form == "direct" and use == "return-in-one-arm" or
                                form == "read-helper" and use != "read-through-write"):
                            continue
                        cases[f"{use}-{kind}-{place}-{form}"] = program(kind, use, form, body)
        for name, (body, seen) in LOOPS.items():
            for form in FORMS[:3]:
                cases[f"loop-{name}-{form}"] = filling(body, form, seen)
        refused = dict(REJECTED)
        for form in FORMS[:3]:
            refused[f"loop-past-the-end-{form}"] = (filling(
                FILL.format("{0}", "usize(5)", STORE, "u8(3)"), form), SPAN_BOUNDS)
            refused[f"loop-forgets-{form}"] = (filling(LOOPS["store"][0], form).replace(
                "    unit\n}", "    let more = byte1 + u8(247);\n    unit\n}"), FORGOTTEN)
        with ThreadPoolExecutor(4) as pool:
            done = list(pool.map(accepted, part(cases.items())))
            list(pool.map(rejected, part(refused.items())))
        print(f"{len(done)} programs reach native, {len(refused)} are rejected")


if __name__ == "__main__":
    main(*sys.argv[1:])
