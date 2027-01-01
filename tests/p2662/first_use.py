#!/usr/bin/env python3
"""The C of a type does not depend on where a body names it first (#2662).

    python3 first_use.py NEWLANGC CC

Each type of the table of #2662 that is allowed, in each carrier, is used once
in a body, and nowhere else. The body stands by itself, in an arm of the match
of an allocation or of a heap array, in a loop, in an if, or in a match inside
a loop. Each pair of a type and a carrier takes the next of these places in
turn. The pairs that failed take them all: a pointer in an Option, and an
owner in a named sum. Every place has the answer of the body by itself, and
its C builds and runs."""

import concurrent.futures
import pathlib
import subprocess
import sys
import tempfile


def let(value):
    return lambda body: f"let v0 = {value}; {body}"


def allocated(body):
    return ("match try_allocate_one<u16>() { None => { unit }, Some(g) => { "
            "let OneBacking { allocation, raw } = g; " + body + " unit }, };")


def owner(body):
    return allocated(
        "let slot = into_slot<u16>(raw); let life = lifetime_domain(); "
        "let at = loan_read(life) { |s| initialize(slot, u16(7), s) }; "
        "let v0 = Owner { at: at, alloc: allocation, life: life }; " + body)


def heap(make):
    return lambda body: (
        "match try_heap_array<u8>(usize(2)) { None => { unit }, Some(h) => { "
        f"let v0 = {make}; {body} unit }}, }};")


# name: type, declaration, how v0 is made, how @ ends.
TYPES = {
    "u8": ("u8", "", let("u8(3)"), "let u = @;"),
    "u16": ("u16", "", let("u16(3)"), "let u = @;"),
    "m8": ("m8", "", let("m8(3)"), "let u = @;"),
    "usize": ("usize", "", let("usize(3)"), "let u = @;"),
    "bool": ("bool", "", let("true"), "let u = @;"),
    "byte": ("byte", "", let("byte(u8(3))"), "let u = @;"),
    "unit": ("unit", "", let("unit"), "let u = @;"),
    "struct": ("S", "struct S { a: u8, b: u16 }\n",
               let("S { a: u8(1), b: u16(2) }"), "let u = @@a;"),
    "sum": ("E", "sum E { Off, On(u8), }\n", let("E::On(u8(1))"),
            "let u = match @ { Off => { u8(0) }, On(k) => { k }, };"),
    "array": ("Array<u8, 2>", "", let("Array<u8, 2>{u8(1), u8(2)}"),
              "let u = @;"),
    "ptr": ("ptr<u16>", "", lambda body:
            "let base = u16(7); "
            "let v0 = loan_read(base) { |r| ptr_from_ref(r) }; " + body,
            "let u = @;"),
    "ptr-struct": ("ptr<S>", "struct S { a: u8, b: u16 }\n", lambda body:
                   "let base = S { a: u8(1), b: u16(7) }; "
                   "let v0 = loan_read(base) { |r| ptr_from_ref(r) }; " + body,
                   "let u = @;"),
    "link": ("L", "struct L { next: Option<ptr<L>>, k: u8 }\n",
             let("L { next: Option<ptr<L>>::None, k: u8(1) }"), "let u = @@k;"),
    "heap-array": ("HeapArray<u8>", "", heap("h"), "release_heap(@);"),
    "heap-struct": ("H", "struct H { data: HeapArray<u8>, n: u8 }\n",
                    heap("H { data: h, n: u8(1) }"),
                    "let H { data, n } = @; release_heap(data);"),
    "domain": ("LifetimeDomain", "", let("lifetime_domain()"),
               "finalize_domain(@);"),
    "owner": ("Owner", "struct Owner { at: ptr<u16>, alloc: Allocation, "
              "life: LifetimeDomain }\n", owner,
              "let Owner { at: p, alloc, life: l } = @; "
              "let ended = loan_exclusive_read(l) { |z| destroy(p, z) }; "
              "let bytes = erase_slot<u16>(ended); finalize_domain(l); "
              "deallocate(alloc, bytes);"),
    "domain-struct": ("K", "struct K { life: LifetimeDomain, n: u8 }\n",
                      let("K { life: lifetime_domain(), n: u8(1) }"),
                      "let K { life, n } = @; finalize_domain(life);"),
    "grant": ("G", "struct G { alloc: Allocation, raw: Storage }\n",
              lambda body: allocated(
                  "let v0 = G { alloc: allocation, raw: raw }; " + body),
              "let G { alloc, raw } = @; deallocate(alloc, raw);"),
    "span": ("span<read, u8>", "", lambda body:
             "let bytes = Array<u8, 2>{u8(1), u8(2)}; loan_read(bytes) "
             "{ |r| let v0 = array_span(r); " + body + " unit };",
             "let u = len(@);"),
}
# name: declaration, a value, an empty value, the match that ends it.
CARRIERS = {
    "itself": None,
    "struct": ("struct W {{ f: {t}, g: u8 }}\n", "W {{ f: v0, g: u8(9) }}",
               None, "let W {{ f, g }} = v1; {use}"),
    "sum": ("sum U {{ Nil, Full({t}), }}\n", "U::Full(v0)", "U::Nil",
            "match v1 {{ Nil => {{ unit }}, Full(q) => {{ {use} unit }}, }};"),
    "option": ("", "Option<{t}>::Some(v0)", "Option<{t}>::None",
               "match v1 {{ None => {{ unit }}, Some(q) => {{ {use} unit }}, }};"),
    "result": ("", "Result<{t}, u8>::Ok(v0)", "Result<{t}, u8>::Err(u8(0))",
               "match v1 {{ Err(z) => {{ unit }}, Ok(q) => {{ {use} unit }}, }};"),
    "error": ("", "Result<u8, {t}>::Err(v0)", "Result<u8, {t}>::Ok(u8(0))",
              "match v1 {{ Ok(z) => {{ unit }}, Err(q) => {{ {use} unit }}, }};"),
}
LOOP = ("loop (i = u8(0)) {{ if (i >= u8(2)) {{ break unit; }} else {{ unit }}; "
        "{} continue(i + u8(1)); }};")
ARM = ("match try_allocate_one<u32>() {{ None => {{ unit }}, Some(o) => {{ "
       "let OneBacking {{ allocation: oa, raw: ow }} = o; deallocate(oa, ow); "
       "{} unit }}, }};")
HEAP_ARM = ("match try_heap_array<u8>(usize(1)) {{ None => {{ unit }}, "
            "Some(o) => {{ release_heap(o); {} unit }}, }};")
PLACES = {
    "itself": "{}",
    "arm": ARM,
    "heap-arm": HEAP_ARM,
    "loop": LOOP,
    "if": "if (c) {{ {} unit }} else {{ unit }};",
    "loop-arm": LOOP.format(ARM),
    "arm-loop": ARM.format(LOOP),
}
OWNERS = ("heap-array", "heap-struct", "domain", "owner", "domain-struct",
          "grant")
# The loop variable is the first use, so the type comes from its start.
CARRY = ("let last = loop (kept = EMPTY, i = u8(0)) { if (i >= u8(2)) "
         "{ break kept; } else { unit }; continue(FULL, i + u8(1)); };")


def program(kind, carrier, place, carried):
    name, declare, make, use = TYPES[kind]
    if carrier == "itself":
        body = make(use.replace("@", "v0", 1))
    else:
        wrap, value, empty, end = (part and part.replace("{t}", name)
                                   for part in CARRIERS[carrier])
        value = value.replace("{{", "{").replace("}}", "}")
        declare += wrap.replace("{{", "{").replace("}}", "}")
        inner = use.replace("@", "f" if carrier == "struct" else "q", 1)
        body = make(f"let v1 = {value}; " + end.format(use=inner))
        if carried:
            if not empty:
                return None
            body = make(CARRY.replace("EMPTY", empty).replace("FULL", value))
    where = PLACES[place].replace("{{", "{").replace("}}", "}")
    while "{{" in where:
        where = where.replace("{{", "{").replace("}}", "}")
    return (declare + "fn work(c: bool) -> unit { " +
            where.replace("{}", body) +
            " unit }\nfn main() -> unit { work(true); work(false); unit }\n")


def answer(job):
    compiler, cc, folder, kind, carrier, place, carried = job
    text = program(kind, carrier, place, carried)
    if text is None:
        return job[3:], None, ""
    path = folder / ("-".join(map(str, job[3:])) + ".nl")
    path.write_text(text)
    check = subprocess.run([compiler, "--check", str(path)],
                           capture_output=True, text=True)
    if place == "itself" and not check.returncode:
        return job[3:], "right", ""
    made = subprocess.run([compiler, str(path)], capture_output=True, text=True)
    if (check.returncode == 0) != (made.returncode == 0):
        return job[3:], "differs", made.stderr
    if check.returncode:
        code = check.stderr.split("[")[1].split("]")[0]
        return job[3:], code, check.stderr
    c17, out = path.with_suffix(".c"), path.with_suffix(".out")
    c17.write_text(made.stdout)
    for command in ([cc, "-std=c17", "-Wall", "-Wextra", "-Werror",
                     "-fsanitize=address,undefined",
                     "-fno-sanitize-recover=all", str(c17), "-o", str(out)],
                    [str(out)]):
        ran = subprocess.run(command, capture_output=True, text=True)
        if ran.returncode:
            return job[3:], "does not run", ran.stderr
    return job[3:], "right", ""


def uses():
    places = [place for place in PLACES if place != "itself"]
    turn = 0
    for kind in TYPES:
        for carrier in CARRIERS:
            for carried in (False, True) if carrier != "itself" else (False,):
                yield kind, carrier, "itself", carried
                if (kind.startswith("ptr") and carrier == "option") or \
                        (kind in OWNERS and carrier == "sum"):
                    for place in places:
                        yield kind, carrier, place, carried
                else:
                    yield kind, carrier, places[turn % len(places)], carried
                    turn += 1


def main():
    compiler, cc = sys.argv[1:3]
    with tempfile.TemporaryDirectory() as folder:
        jobs = [(compiler, cc, pathlib.Path(folder), *use) for use in uses()]
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            found = {row[0]: row[1:] for row in pool.map(answer, jobs)}
    faults = right = 0
    for (kind, carrier, place, loop), (now, words) in found.items():
        alone = found[kind, carrier, "itself", loop][0]
        right += now == "right"
        if now in ("differs", "does not run") or \
                (now == "right") != (alone == "right"):
            faults += 1
            print(f"{kind} in {carrier}, {place}, carried {loop}: {now}, "
                  f"by itself {alone}: {words[:400]}", file=sys.stderr)
    print(f"{right} right of {len(found)}, {faults} faults")
    return bool(faults)


if __name__ == "__main__":
    sys.exit(main())
