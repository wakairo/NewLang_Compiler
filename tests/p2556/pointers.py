"""Pointers to a field, one, two and three levels down.

A pointer is an address value: it can outlive its owner, and nothing reads
through it then.
"""

DECLARATIONS = """struct R { m: u8, n: u16 }
struct Q { x: u8, r: R, z: u8 }
struct P { a: u8, q: Q, b: bool }
fn made() -> P { P { a: u8(1), q: Q { x: u8(2), r: R { m: u8(4), n: u16(600) }, z: u8(3) }, b: true } }
fn to(r: ref<read,u8>) -> ptr<u8> { ptr_from_ref(r) }
fn inner(r: ref<read,P>) -> ptr<u8> { let q = r@q; ptr_from_ref(q@x) }
fn keep(p: ptr<u8>) -> ptr<u8> { let k = p; k }
fn seen(p: ptr<u8>, d: ref<read,LifetimeDomain>) -> u8 { let r = ref_from_ptr(read, p, d); read(r) }
"""
FIELDS = {
    "one": "ptr_from_ref(w@a)",
    "bool": "ptr_from_ref(w@b)",
    "named": "let f = w@a; ptr_from_ref(f)",
    "two": "let q = w@q; ptr_from_ref(q@x)",
    "three": "let q = w@q; let r = q@r; ptr_from_ref(r@n)",
    "product": "let q = w@q; ptr_from_ref(q@r)",
    "call": "let q = w@q; to(q@x)",
    "call-whole": "inner(w)",
    "arm": "if (read(w@a) == u8(1)) { ptr_from_ref(w@a) } else { let q = w@q; ptr_from_ref(q@x) }",
}
LOCAL = "let v = made(); "
AFTER = {
    "": "let y = z; unit",
    "-changed": "loan_write(v) { |w| store(w, made()); store(w@a, u8(9)) }; let y = z; let u = v@a; assert(u == u8(9))",
}


def heap(body, end=""):
    """One product in a domain. `head` points to it."""
    return ("match try_allocate_one<P>() { None => { unit }, Some(b) => { let OneBacking { allocation, raw } = b; "
            "let vacant = into_slot<P>(raw); let life = lifetime_domain(); "
            f"let head = loan_read(life) {{ |s| initialize(vacant, made(), s) }}; {body} "
            f"let empty = loan_exclusive_read(life) {{ |e| destroy(head, e) }}; {end} "
            "let full = erase_slot<P>(empty); finalize_domain(life); deallocate(allocation, full); unit }, }")


def take(field):
    return f"let z = loan_read(life) {{ |s| let w = ref_from_ptr(read, head, s); {field} }}; "


def program(body):
    return DECLARATIONS + f"fn main() -> unit {{ {body} }}\n"


def right():
    for name, field in FIELDS.items():
        for loan in ("loan_read", "loan_write"):
            for after, then in AFTER.items():
                yield f"{name}-{loan}{after}", program(f"{LOCAL}let z = {loan}(v) {{ |w| {field} }}; {then}")
        yield f"{name}-ended", program(f"let z = {{ {LOCAL}loan_read(v) {{ |w| {field} }} }}; let y = z; unit")
        yield f"{name}-heap", program(heap(take(field), "let y = z;"))
    for name, value in (("one", 1), ("two", 2), ("call", 2), ("call-whole", 2)):
        yield f"{name}-seen", program(heap(
            take(FIELDS[name]) + f"let k = keep(z); let o = loan_read(life) {{ |s| seen(k, s) }}; assert(o == u8({value}));"))
    yield "scalar-ended", program("let z = { let x = u8(7); loan_read(x) { |r| ptr_from_ref(r) } }; let y = keep(z); unit")


ELEMENT = ("let t = Array<P,2>{made(), made()}; loan_read(t) { |w| let s = array_span(w); "
           "let e = element(s, usize(1)); %s; unit }")
STALE = "let o = loan_read_ptr(z) { |r| read(r) }; unit"
# name: program, diagnostic
REFUSED = {
    "element": (program(ELEMENT % "let z = ptr_from_ref(e@a)"), "SPAN-POINTER-DEFERRED"),
    "element-field": (program(ELEMENT % "let q = e@q; let z = ptr_from_ref(q@x)"), "SPAN-POINTER-DEFERRED"),
    "element-call": (program(ELEMENT % "let z = inner(e)"), "SPAN-POINTER-DEFERRED"),
    "element-call-field": (program(ELEMENT % "let q = e@q; let z = to(q@x)"), "SPAN-POINTER-DEFERRED"),
    "ended": (program(f"let z = {{ {LOCAL}loan_read(v) {{ |w| ptr_from_ref(w@a) }} }}; {STALE}"), "P3-STALE-POINTER"),
    "ended-two": (program(f"let z = {{ {LOCAL}loan_read(v) {{ |w| {FIELDS['two']} }} }}; {STALE}"), "P3-STALE-POINTER"),
    "ended-call": (program(f"let z = {{ {LOCAL}loan_read(v) {{ |w| inner(w) }} }}; {STALE}"), "P3-STALE-POINTER"),
    "destroyed": (program(heap(take(FIELDS["two"]), "let o = loan_read(life) { |s| seen(z, s) };")), "P3-STALE-POINTER"),
}
