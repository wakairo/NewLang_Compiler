"""A link chosen at run time can be written, wherever the choice is made."""

import os
from pathlib import Path
import runpy
import subprocess
import sys
from tempfile import TemporaryDirectory


HERE = Path(__file__).resolve().parent
SUPPORT = runpy.run_path(str(HERE.parent / "p2331" / "run.py"))
TRACE = HERE.parent / "p2429" / "trace.c"
FAILURES = [(0, 0)] + [(at, later) for at in range(1, 5) for later in (0, 1)]

CHOICE = """if (pick) {
                                loan_read(shared) { |stable| insert_after(node, head, stable) }
                            } else {
                                unit
                            };"""
REMOVE = "let removed = loan_read(shared) { |stable| remove(node, stable) };"
OPTION = "let some = if (pick) { Option<u8>::Some(u8(1)) } else { Option<u8>::None };"
CALL = "loan_read(shared) { |stable| insert_if(pick, node, head, stable) };"
HELPER = ("fn insert_if(on: bool, node: ptr<Node>, place: ptr<Node>, "
          "stable: ref<read,LifetimeDomain>) -> unit {{ {} }}\n")
INSERT = "insert_after(node, place, stable)"
LATER = "let own = lifetime_domain(); finalize_domain(own); unit"
PLACES = {
    "loan": ("loan_read(shared) { |stable| if (pick) "
             "{ insert_after(node, head, stable) } else { unit } };", ""),
    "match": (OPTION + " match some { None => { unit }, Some(one) => { "
              "loan_read(shared) { |stable| insert_after(node, head, stable) } }, };", ""),
    "function": (CALL, HELPER.format(f"if (on) {{ {INSERT} }} else {{ unit }}")),
    "return": (CALL, HELPER.format(
        f"if (on) {{ {INSERT}; return unit; }} else {{ unit }}; unit")),
    "skip": (CALL, HELPER.format(
        f"if (on) {{ unit }} else {{ return unit; }}; {INSERT}")),
    # The early exit has never made the Domain that follows it.
    "domain": (CALL, HELPER.format(
        f"if (on) {{ {INSERT}; return unit; }} else {{ unit }}; {LATER}")),
    "same": ("later(pick); " + CALL,
             HELPER.format(f"if (on) {{ {INSERT}; return unit; }} else {{ unit }}; unit")
             + f"fn later(on: bool) -> unit {{ if (on) {{ return unit; }} else {{ unit }}; {LATER} }}\n"),
    "nested": (CALL, HELPER.format("insert_inner(node, on, place, stable)")
               + "fn insert_inner(node: ptr<Node>, on: bool, place: ptr<Node>, "
               "stable: ref<read,LifetimeDomain>) -> unit "
               f"{{ if (on) {{ {INSERT} }} else {{ unit }} }}\n"),
}

BODY = "    if (pick) { left } else { right }\n"
CHOICES = {
    "return": "    if (pick) { return left; } else { unit };\n    right\n",
    "returns": "    if (pick) { return left; } else { return right; }\n",
    "match": "    " + OPTION + "\n    match some { None => { right }, Some(one) => { left }, }\n",
}


def replace(source, target, replacement):
    assert source.count(target) == 1, (source.count(target), target)
    return source.replace(target, replacement)


def of_struct(source, declaration, value):
    """The same program with a struct as the target of its pointers."""
    source = source.replace("fn chance() -> bool {\n    match try_allocate_one<u8>",
                            "fn chance() -> bool {\n    match try_allocate_one<bool>")
    for old, new in (("ptr<u8>", "ptr<Item>"), ("one<u8>", "one<Item>"),
                     ("slot<u8>", "slot<Item>"), ("replace(place,", "replace(place@value,"),
                     ("read(place)", "read(place@value)")):
        source = source.replace(old, new)
    for number in ("3", "5"):
        source = replace(source, f"slot, u8({number})", f"slot, {value % number}")
    return declaration + source


def native(work, compiler, host, sanitizer, name, text):
    success = SUPPORT["success"]
    source = work / f"{name}.nl"
    source.write_text(text)
    assert not success(compiler, "--check", source)
    generated = work / f"{name}.c"
    assert not success(compiler, "--emit-c17-to", generated, source)
    flags = []
    if sanitizer != "none":
        flags = [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]
    exe = work / name
    success(host, *SUPPORT["STRICT"], *flags, "-O2", "-fno-builtin-malloc",
            "-fno-builtin-free", generated, TRACE,
            "-Wl,--wrap=malloc,--wrap=free", "-o", exe)
    for at, later in FAILURES:
        env = dict(os.environ, P2429_FAIL=str(at), P2429_LATER=str(later))
        result = subprocess.run([exe], env=env, capture_output=True, text=True, timeout=30)
        assert result.returncode == 0 and not result.stderr, (name, at, later, result)
        events = result.stdout.split()
        taken = sorted(event[1:] for event in events if event[0] == "A")
        freed = sorted(event[1:] for event in events if event[0] == "F")
        assert taken == freed, (name, at, later, events)
    print(f"{name}: native", flush=True)


def main(compiler, host, sanitizer):
    insert = (HERE / "conditional_insert.nl").read_text()
    choose = (HERE / "choose_pointer.nl").read_text()
    with TemporaryDirectory(prefix="p2475-") as root:
        work = Path(root)

        def positive(name, text):
            native(work, compiler, host, sanitizer, name, text)

        def reject(name, text, code, category):
            path = work / f"{name}.nl"
            path.write_text(text)
            directory = work / f"{name}-outputs"
            directory.mkdir()
            SUPPORT["reject"](compiler, path, directory, code,
                              f"error({category})".encode())

        positive("insert", insert)
        for place, (use, helper) in PLACES.items():
            moved = helper + replace(insert, CHOICE, use)
            positive(f"insert-{place}", moved)
            reject(f"insert-{place}-kept", replace(moved, REMOVE, ""),
                   "P3-STALE-POINTER", "semantic")
        reject("insert-other-removed",
               replace(insert, "remove(node, stable) }", "remove(tail, stable) }"),
               "P3-STALE-POINTER", "semantic")
        cut = ("let cut = loan_read(shared) { |stable| let place = ref_from_ptr(write, node, stable); "
               "replace(place@prev, Option<ptr<Node>>::None) };\n")
        reject("insert-cut", replace(insert, REMOVE, cut + REMOVE),
               "P3-STALE-POINTER", "semantic")
        half = ("if (pick) { let gone = loan_exclusive_read(shared) { |ending| destroy(node, ending) }; "
                "deallocate(allocation, erase_slot<Node>(gone)); } else { unit };")
        reject("insert-half-ended", replace(insert, REMOVE, REMOVE + half),
               "P6-AVAILABILITY-JOIN", "semantic")
        again = "".join(f"{CHOICE} {REMOVE.replace('removed', f'removed{i}')}\n" for i in range(5))
        positive("insert-repeated", replace(insert, REMOVE, REMOVE + again[:len(again) // 5]))
        reject("insert-many", replace(insert, REMOVE, REMOVE + again),
               "CONTROL-PATH-LIMIT", "precision")
        # Whether the two choices agree is not decided here.
        reject("remove-if", replace(insert, REMOVE, "if (pick) { loan_read(shared) "
               "{ |stable| remove(node, stable) } } else { unit };"),
               "P3-STALE-POINTER", "precision")

        counter = choose.replace("u8", "usize")
        pair = of_struct(choose, "struct Item { value: u8, rest: u8 }\n",
                         "Item { value: u8(%s), rest: u8(0) }")
        node = of_struct(choose, "struct Item { next: Option<ptr<Item>>, value: u8 }\n",
                         "Item { next: Option<ptr<Item>>::None, value: u8(%s) }")
        for target, text in {"u8": choose, "usize": counter, "pair": pair,
                             "node": node}.items():
            positive(f"choose-{target}", text)
            for form, body in CHOICES.items():
                positive(f"choose-{target}-{form}", replace(text, BODY, body))

        chosen = "let chosen = choose(pick, left, right);"
        for target, text in {"u8": choose, "node": node}.items():
            item = "u8" if target == "u8" else "Item"
            ended = ("let right_empty = loan_exclusive_read(shared) { |ending| destroy(right, ending) };\n"
                     f"                    deallocate(allocation, erase_slot<{item}>(right_empty));\n")
            stale = replace(text, ended, "")
            stale = replace(stale, chosen, chosen + " " + ended)
            reject(f"choose-{target}-ended", stale, "P3-STALE-POINTER", "semantic")
            other = replace(text, "let right = loan_read(shared)",
                            "let separate = lifetime_domain(); let right = loan_read(separate)")
            other = replace(other, "loan_exclusive_read(shared) { |ending| destroy(right",
                            "loan_exclusive_read(separate) { |ending| destroy(right")
            other = replace(other, "let right_seen = loan_read(shared)",
                            "let right_seen = loan_read(separate)")
            other = replace(other, f"erase_slot<{item}>(right_empty));",
                            f"erase_slot<{item}>(right_empty)); finalize_domain(separate);")
            reject(f"choose-{target}-domain", other, "ALLOCATED-DOMAIN-MISMATCH", "semantic")
            field = "" if target == "u8" else "@value"
            put = "put(chosen, u8(9), stable)"
            for use, body in {
                "read-call": "get(chosen, stable)",
                "read": f"let at = ref_from_ptr(read, chosen, stable); read(at{field})",
                "write": "let at = ref_from_ptr(write, chosen, stable); "
                         f"replace(at{field}, u8(9))",
            }.items():
                reject(f"choose-{target}-domain-{use}", replace(other, put, body),
                       "ALLOCATED-DOMAIN-MISMATCH", "semantic")
            early = replace(other, "choose(pick, left, right)", "choose(pick, right, left)")
            early = replace(early, "loan_read(shared) { |stable| put(chosen, u8(9), stable) }",
                            "loan_exclusive_read(shared) { |ending| destroy(chosen, ending) }")
            reject(f"choose-{target}-domain-end", early, "P3-DOMAIN-MISMATCH", "semantic")
            ends = replace(text, "destroy(right, ending)", "destroy(chosen, ending)")
            reject(f"choose-{target}-wrong-end", ends, "P4-ALLOCATION-MISMATCH", "semantic")


if __name__ == "__main__":
    main(*sys.argv[1:])
