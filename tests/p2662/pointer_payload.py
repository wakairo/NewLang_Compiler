#!/usr/bin/env python3
"""A `ptr` as the payload of a sum, `Option` or `Result` (#2662).

    python3 pointer_payload.py NEWLANGC CC

Every form runs with each of the carriers below and two targets. What is right
becomes C, and runs under the sanitizers. What is wrong is refused by the rule
that it breaks: the payload keeps its root, its generation and its Domain."""

import concurrent.futures
import pathlib
import re
import subprocess
import sys
import tempfile

# name: declaration, type, the empty case, the full case, match with both arms.
CARRIERS = {
    "sum": ("sum X { Nil, Only(ptr<T>), }\n", "X", "X::Nil", "X::Only(%s)",
            "match %s { Nil => { %s }, Only(%s) => { %s }, }"),
    "payloads": ("sum X { Nil, Num(u8), Only(ptr<T>), }\n", "X", "X::Num(u8(0))",
                 "X::Only(%s)",
                 "match %s { Nil => { %s }, Num(z) => { {1} }, "
                 "Only(%s) => { %s }, }"),
    "nested": ("sum Y { Flat, Only(ptr<T>), }\nsum X { Nil, Deep(Y), }\n", "X",
               "X::Nil", "X::Deep(Y::Only(%s))",
               "match %s { Nil => { %s }, Deep(y) => { match y { "
               "Flat => { {1} }, Only(%s) => { %s }, } }, }"),
    "option": ("", "Option<ptr<T>>", "Option<ptr<T>>::None",
               "Option<ptr<T>>::Some(%s)",
               "match %s { None => { %s }, Some(%s) => { %s }, }"),
    "result": ("", "Result<ptr<T>, u8>", "Result<ptr<T>, u8>::Err(u8(0))",
               "Result<ptr<T>, u8>::Ok(%s)",
               "match %s { Err(z) => { %s }, Ok(%s) => { %s }, }"),
}
# name: declaration, type, value of a number, how to read it.
TARGETS = {
    "scalar": ("", "u16", "u16(%d)", "read(r)"),
    "struct": ("struct T { k: u8, j: u16 }\n", "T",
               "T { k: u8(9), j: u16(%d) }", "read(r@j)"),
}

# Two roots n0 (5) and n1 (7) in the Domain d, and one more Domain e.
# A fault names its code. Names in capitals are filled in by `text`.
GET = """fn get(c: X, l: ref<read, LifetimeDomain>) -> u16 { MATCH[c|u16(0)|p|
    let r = ref_from_ptr(read, p, l); READ] }
"""
PUT = "fn put(w: ref<write, X>, p: ptr<T>) -> unit { store(w, FULL[p]); }\n"
PICK = "fn pick(k: bool, a: X, b: X) -> X { if (k) { a } else { b } }\n"
WRAP = "fn wrap(k: bool, p: ptr<T>) -> X { if (k) { FULL[p] } else { NIL } }\n"
CASES = (
    ("use", "", "let c = FULL[n0]; USE[c|d|5]", None),
    ("empty", "", "let c = NIL; USE[c|d|0]", None),
    ("copies", "", "let c = FULL[n0]; let b = c; USE[c|d|5] USE[b|d|5]", None),
    ("choice", "", "let c = if (some) { FULL[n0] } else { FULL[n1] }; "
     "let b = if (some) { NIL } else { c }; USE[c|d|5] USE[b|d|0]", None),
    ("through-match", "", "let c = FULL[n1]; let b = MATCH[c|NIL|p|FULL[p]]; "
     "USE[b|d|7]", None),
    ("store", "", "let c = NIL; loan_write(c) { |w| store(w, FULL[n1]); }; "
     "USE[c|d|7]", None),
    ("calls", GET + PUT + PICK + WRAP,
     "let c = wrap(some, n0); loan_write(c) { |w| put(w, n1); }; "
     "let b = pick(some, c, FULL[n0]); let v = loan_read(d) { |s| get(b, s) }; "
     "assert(v == u16(7));", None),
    ("loop", "", "let c = loop (a = NIL, i = u8(0)) { if (i >= u8(2)) "
     "{ break a; } else { unit }; continue(FULL[n0], i + u8(1)); };", None),
    ("other-domain", "", "let c = FULL[n0]; USE[c|e|5]",
     "ALLOCATED-DOMAIN-MISMATCH"),
    ("ended", "", "let c = FULL[n0]; END USE[c|d|5] AGAIN", "P3-STALE-POINTER"),
    ("ended-copy", "", "let c = FULL[n0]; let b = c; END USE[b|d|5] AGAIN",
     "P3-STALE-POINTER"),
    ("ended-choice", "", "let c = if (some) { FULL[n0] } else { FULL[n1] }; "
     "END USE[c|d|5] AGAIN", "P3-STALE-POINTER"),
    ("ended-stored", "", "let c = NIL; loan_write(c) { |w| store(w, FULL[n0]); "
     "}; END USE[c|d|5] AGAIN", "P3-STALE-POINTER"),
    ("ended-put", PUT, "let c = NIL; loan_write(c) { |w| put(w, n0); }; "
     "END USE[c|d|5] AGAIN", "P3-STALE-POINTER"),
    ("get-other-domain", GET, "let c = FULL[n0]; "
     "let v = loan_read(e) { |s| get(c, s) };", "ALLOCATED-DOMAIN-MISMATCH"),
    ("get-ended", GET, "let c = FULL[n0]; END "
     "let v = loan_read(d) { |s| get(c, s) }; AGAIN", "P3-STALE-POINTER"),
    ("next-generation", "", "let c = FULL[n0]; END let n2 = loan_read(d) "
     "{ |s| initialize(x0, VALUE[5], s) }; USE[c|d|5] let n0 = n2;",
     "P3-STALE-POINTER"),
    # A write through the choice can reach each of its roots. An index of 200
    # read from either root is out of range, and an index of 1 is in range.
    ("write-first", "", "let c = if (some) { FULL[n0] } else { FULL[n1] }; "
     "WRITE[c, 200] INDEX[n0]", "P7-SINGULAR-REF-PRECISION"),
    ("write-second", "", "let c = if (some) { FULL[n0] } else { FULL[n1] }; "
     "WRITE[c, 200] INDEX[n1]", "P7-SINGULAR-REF-PRECISION"),
    ("write-first-small", "", "let c = if (some) { FULL[n0] } else "
     "{ FULL[n1] }; WRITE[c, 1] INDEX[n0]", None),
    ("write-second-small", "", "let c = if (some) { FULL[n0] } else "
     "{ FULL[n1] }; WRITE[c, 1] INDEX[n1]", None),
    ("write-other", "", "let c = FULL[n0]; WRITE[c, 200] INDEX[n1]", None),
    # Section 16.4 keeps a field of a Copy product without a ptr. The link of
    # a node, an Option of a pointer to a struct, is the one exception.
    ("field", "struct F { a: X, b: u8 }\n", "", "PRODUCT-MEMBER-TYPE"),
)
MAIN = """DECLARE fn main() -> unit {
  let d = lifetime_domain(); let e = lifetime_domain();
  match try_allocate_one<T>() {
    None => { finalize_domain(d); finalize_domain(e); },
    Some(g0) => { let OneBacking { allocation: h0, raw: y0 } = g0;
      match try_allocate_one<T>() {
        None => { finalize_domain(d); finalize_domain(e); deallocate(h0, y0); },
        Some(g1) => { let OneBacking { allocation: h1, raw: y1 } = g1;
          let t0 = into_slot<T>(y0); let t1 = into_slot<T>(y1);
          let n0 = loan_read(d) { |s| initialize(t0, VALUE[5], s) };
          let n1 = loan_read(d) { |s| initialize(t1, VALUE[7], s) };
          let some = match try_allocate_one<u8>() { None => { false },
            Some(g) => { let OneBacking { allocation, raw } = g;
              deallocate(allocation, raw); true }, };
          BODY
          let z0 = loan_exclusive_read(d) { |z| destroy(n0, z) };
          let z1 = loan_exclusive_read(d) { |z| destroy(n1, z) };
          let f0 = erase_slot<T>(z0); let f1 = erase_slot<T>(z1);
          finalize_domain(d); finalize_domain(e);
          deallocate(h0, f0); deallocate(h1, f1); }, } }, }
}
"""

# A target that a payload cannot have. What a pointer refers to is not
# contained by value, so a sum that names itself this way is not a cycle.
DECLARATIONS = {
    "sum X { Nil, Only(ptr<X>), }": "SUM-PAYLOAD-PROFILE",
    "sum X { Nil, Only(ptr<Y>), }\nsum Y { A, B(ptr<X>), }":
        "SUM-PAYLOAD-PROFILE",
    "sum X { Nil, Only(ptr<O>), }\nstruct O { a: Allocation, r: Storage }":
        "SUM-PAYLOAD-PROFILE",
    "struct O { a: Allocation, r: Storage }\n"
    "fn f(a: Option<ptr<O>>) -> unit { unit }": "REC-SELF-TARGET",
    "fn f(a: Option<ptr<O>>) -> unit { unit }\n"
    "struct O { a: Allocation, r: Storage }": "REC-SELF-TARGET",
    "sum X { Nil, Only(ref<read, u8>), }": "SUM-PAYLOAD-PROFILE",
    # The declarations can come in any order.
    "sum X { Nil, Only(ptr<T>), }\nstruct T { k: u8 }": None,
    "sum X { Nil, Only(ptr<N>), }\n"
    "struct N { next: Option<ptr<N>>, v: u8 }": None,
    "struct N { next: Option<ptr<O>>, v: u8 }\n"
    "struct O { a: HeapArray<u8>, b: u8 }": None,
}


def text(carrier, target, form):
    declare, name, nil, full, match = CARRIERS[carrier]
    struct, pointed, value, read = TARGETS[target]
    _, functions, body, _ = form
    out = MAIN.replace("BODY", body).replace("DECLARE", functions)
    out = out.replace("END", "let x0 = loan_exclusive_read(d) "
                             "{ |z| destroy(n0, z) };")
    out = out.replace("AGAIN", "let n0 = loan_read(d) "
                               "{ |s| initialize(x0, VALUE[5], s) };")
    out = re.sub(r"USE\[(\w+)\|(\w)\|(\d)\]",
                 r"let v\1 = MATCH[\1|u16(0)|p|loan_read(\2) { |s| "
                 r"let r = ref_from_ptr(read, p, s); READ }]; "
                 r"assert(v\1 == u16(\3));", out)

    out = re.sub(r"WRITE\[(\w+), (\d+)\]",
                 lambda m: f"let w{m[1]} = MATCH[{m[1]}|u8(0)|p|loan_read(d) "
                 "{ |s| let t = ref_from_ptr(write, p, s); "
                 f"store(t, {value % int(m[2])}) }}; u8(1)];", out)
    out = re.sub(r"INDEX\[(\w+)\]",
                 r"let i = loan_read(d) { |s| "
                 r"let r = ref_from_ptr(read, \1, s); READ }; "
                 r"let bytes = Array<u8, 8>{ZEROS}; let b = loan_read(bytes) "
                 r"{ |q| read(element(array_span(q), usize(i))) };", out)
    out = out.replace("ZEROS", ", ".join(["u8(0)"] * 8))

    def arms(found):
        subject, none, binder, some = found.groups()
        none, some = none.strip(), some.strip()
        parts = match.replace("{1}", none).split("%s")
        return "".join(a + b for a, b in
                       zip(parts, (subject, none, binder, some, "")))
    out = re.sub(r"FULL\[(\w+)\]", lambda m: full % m[1], out)
    out = re.sub(r"MATCH\[(\w+)\|([^|]*)\|(\w+)\|((?:[^\]\[])*)\]", arms, out)
    out = re.sub(r"VALUE\[(\d+)\]", lambda m: value % int(m[1]), out)
    out = out.replace("READ", read).replace("NIL", nil)
    out = struct + declare + re.sub(r"\bX\b", lambda _: name, out) \
        if name != "X" else struct + declare + out
    return re.sub(r"\bT\b", pointed, out)


def run(job):
    compiler, cc, folder, carrier, target, form = job
    label = f"{carrier}-{target}-{form[0]}"
    source = folder / f"{label}.nl"
    source.write_text(text(carrier, target, form))
    check = subprocess.run([compiler, "--check", str(source)],
                           capture_output=True, text=True)
    made = subprocess.run([compiler, str(source)], capture_output=True,
                          text=True)
    if form[3]:
        want = f"[{form[3]}]"
        if check.returncode == 3 == made.returncode and \
                want in check.stderr and want in made.stderr:
            return None
        return f"{label}: wanted {want}: {check.stderr}{made.stderr}"
    if check.returncode or made.returncode:
        return f"{label}: refused: {check.stderr}{made.stderr}"
    c17 = folder / f"{label}.c"
    c17.write_text(made.stdout)
    program = folder / f"{label}.out"
    build = subprocess.run(
        [cc, "-std=c17", "-O1", "-Wall", "-Wextra", "-Werror",
         "-fsanitize=address,undefined", "-fno-sanitize-recover=all", str(c17),
         "-o", str(program)], capture_output=True, text=True)
    if build.returncode:
        return f"{label}: {build.stderr}"
    ran = subprocess.run([str(program)], capture_output=True, text=True)
    return f"{label}: ran {ran.returncode}: {ran.stderr}" \
        if ran.returncode else None


def declaration(compiler, folder, number, source, code):
    path = folder / f"declaration-{number}.nl"
    path.write_text(source + "\nfn main() -> unit { unit }\n")
    check = subprocess.run([compiler, "--check", str(path)],
                           capture_output=True, text=True)
    if (check.returncode == 0) if code is None else \
            (check.returncode == 3 and f"[{code}]" in check.stderr):
        return None
    return f"{source}: wanted {code}: {check.stderr}"


def main():
    compiler, cc = sys.argv[1:3]
    with tempfile.TemporaryDirectory() as folder:
        jobs = [(compiler, cc, pathlib.Path(folder), carrier, target, form)
                for carrier in CARRIERS for target in TARGETS for form in CASES
                if (carrier, target, form[0]) != ("option", "struct", "field")]
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            faults = [fault for fault in pool.map(run, jobs) if fault]
        faults += filter(None, (
            declaration(compiler, pathlib.Path(folder), number, *fault)
            for number, fault in enumerate(DECLARATIONS.items())))
    total = len(jobs) + len(DECLARATIONS)
    for fault in faults:
        print(fault, file=sys.stderr)
    print(f"{total - len(faults)} of {total} as written")
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())
