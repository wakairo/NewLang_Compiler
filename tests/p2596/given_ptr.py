"""loan_read_ptr(p) where p came from outside of the function is refused, and the refusal tells how to write it (#2596).

Each refused program is followed by what the refusal tells to write, which passes and gives the same value. One more
program is correct and refused: its refusal says that the compiler cannot show it, not that the program is wrong."""
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2331"))
from run import native, reject

LOAN = b"loan_read_ptr borrows a variable of this function, and this ptr came from outside"
HEAP = b"this ptr is to allocated storage: use ref_from_ptr(read, p, domain)"
TYPES = """struct Node { next: Option<ptr<Node>>, payload: u8 }
struct Pair { a: u32, b: u32 }
"""
VARIABLE = """fn main() -> unit {
    let x = %s;
    let p = loan_read(x) { |r| ptr_from_ref(r) };
    let v = %s;
    assert(v == u32(7));
}
"""
ALLOCATED = """fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            let shared = lifetime_domain();
            let OneBacking { allocation, raw } = first;
            let slot = into_slot<Node>(raw);
            let p = loan_read(shared) { |d|
                initialize(slot, Node { next: Option<ptr<Node>>::None, payload: u8(7) }, d)
            };
            let v = %s;
            assert(v == u8(7));
            let empty = loan_exclusive_read(shared) { |ending| destroy(p, ending) };
            deallocate(allocation, erase_slot<Node>(empty));
            finalize_domain(shared);
        },
    };
}
"""
NUMBER, PAIR = "u32(7)", "Pair { a: u32(7), b: u32(8) }"
BORROWED = "loan_read_ptr(p) { |r| f(r) }"
# name: the function, the rest, what the refusal says or None
CASES = {
    "number": ("fn f(p: ptr<u32>) -> u32 { loan_read_ptr(p) { |r| read(r) } }", VARIABLE % (NUMBER, "f(p)"), LOAN),
    "number-guided": ("fn f(r: ref<read,u32>) -> u32 { read(r) }", VARIABLE % (NUMBER, BORROWED), None),
    "pair": ("fn f(p: ptr<Pair>) -> u32 { loan_read_ptr(p) { |r| read(r@a) } }", VARIABLE % (PAIR, "f(p)"), LOAN),
    "pair-guided": ("fn f(r: ref<read,Pair>) -> u32 { read(r@a) }", VARIABLE % (PAIR, BORROWED), None),
    "copied": ("fn f(p: ptr<Pair>) -> u32 { let q = p; loan_read_ptr(q) { |r| read(r@a) } }",
               VARIABLE % (PAIR, "f(p)"), LOAN),
    "passed-on": ("fn g(p: ptr<u32>) -> u32 { loan_read_ptr(p) { |r| read(r) } }\nfn f(p: ptr<u32>) -> u32 { g(p) }",
                  VARIABLE % (NUMBER, "f(p)"), LOAN),
    "passed-on-guided": ("fn g(r: ref<read,u32>) -> u32 { read(r) }\nfn f(r: ref<read,u32>) -> u32 { g(r) }",
                         VARIABLE % (NUMBER, BORROWED), None),
    "optional": ("fn f(p: Option<ptr<u32>>) -> u32 {\n"
                 "    match p { None => { u32(0) }, Some(q) => { loan_read_ptr(q) { |r| read(r) } }, }\n}",
                 VARIABLE % (NUMBER, "f(Option<ptr<u32>>::Some(p))"), LOAN),
    "optional-guided": ("fn f(r: ref<read,u32>) -> u32 { read(r) }",
                        VARIABLE % (NUMBER, "{ let o = Option<ptr<u32>>::Some(p); match o { None => { u32(0) }, "
                                            "Some(q) => { loan_read_ptr(q) { |r| f(r) } }, } }"), None),
    "allocated": ("fn f(p: ptr<Node>) -> u8 { loan_read_ptr(p) { |r| read(r@payload) } }", ALLOCATED % "f(p)", LOAN),
    "allocated-here": ("", ALLOCATED % "loan_read_ptr(p) { |r| read(r@payload) }", HEAP),
    "allocated-guided": ("fn f(p: ptr<Node>, d: ref<read,LifetimeDomain>) -> u8 {\n"
                         "    let r = ref_from_ptr(read, p, d);\n    read(r@payload)\n}",
                         ALLOCATED % "loan_read(shared) { |d| f(p, d) }", None),
    "allocated-ref": ("fn f(r: ref<read,Node>) -> u8 { read(r@payload) }",
                      ALLOCATED % "loan_read(shared) { |d| f(ref_from_ptr(read, p, d)) }", None),
}
# Both arms give the owner back with a ptr that was made anew to read only.
OWNER = """struct Own { r: ptr<Node>, a: Allocation, d: LifetimeDomain }
fn f(x: Own, c: bool) -> Own {
    let Own { r, a, d } = x;
    let other = Node { next: Option<ptr<Node>>::None, payload: u8(1) };
    let p = %s;
    %s
}
fn main() -> unit { unit }
"""
AGAIN = "loan_read(d) { |s| let q = ref_from_ptr(read, r, s); ptr_from_ref(q) }"
WRONG = "{ let w = Node { next: Option<ptr<Node>>::None, payload: u8(1) }; loan_read(w) { |q| ptr_from_ref(q) } }"
ARMS = "if (c) { Own { r: p, a: a, d: d } } else { Own { r: p, a: a, d: d } }"
OWNERS = {
    "owner-arms": (AGAIN, ARMS, "P13-JOIN-PRECISION"),
    "owner-once": (AGAIN, "Own { r: p, a: a, d: d }", None),
    "owner-arms-same": ("r", ARMS, None),
    "owner-of-an-ended-variable": (WRONG, ARMS, "P193-CALL-ROOT"),
    "owner-of-a-variable": ("loan_read(other) { |q| ptr_from_ref(q) }", ARMS, "P193-CALL-ROOT"),
}


def main(compiler, host, sanitizer):
    with TemporaryDirectory(prefix="p2596-given-ptr-") as temporary:
        root = Path(temporary)

        def one(name, text, code, says=None):
            path, folder = root / f"{name}.nl", root / name
            path.write_text(TYPES + text)
            folder.mkdir()
            if code:
                reject(compiler, path, folder, code, says)
            else:
                native(compiler, host, sanitizer, path, folder)

        for name, (function, rest, says) in CASES.items():
            one(name, function + "\n" + rest, says and "LOCAL-LOAN-PROFILE", says)
        for name, (again, arms, code) in OWNERS.items():
            one(name, OWNER % (again, arms), code, b"error(precision)" if code == "P13-JOIN-PRECISION" else b"error(semantic)")


if __name__ == "__main__":
    main(*sys.argv[1:])
