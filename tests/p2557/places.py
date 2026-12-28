"""A local, a parameter and a field are lent and changed where they lie (#2557).

usage: places.py NEWLANGC CC SANITIZER

The fields of a struct inside a matched sum, scalars of every kind, the Copy fields of a struct that owns something, a
LifetimeDomain that governs nothing yet, a loop that carries unit, and a loop that ends its owners and returns. The
refused twins use a fact that a write has ended, or an owner that a loan, a move or a call has taken."""
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

newlangc, cc, sanitizer = sys.argv[1:4]
FLAGS = ["-std=c17", "-Wall", "-Wextra", "-Werror"]
if sanitizer != "none":
    FLAGS += [f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all"]

# These programs become C and run to their end.
RIGHT = {
    "payload_r_deep": """struct P { x: u8, y: u8 }
struct Q { p: P, z: u32 }
sum S { Empty, One(P), Two(Q), Num(u8) }
fn main() -> unit { let o = S::Two(Q { p: P { x: u8(1), y: u8(2) }, z: u32(7) }); let v = loan_read(o) { |r| match r { Empty => { u8(0) }, One(p) => { read(p@y) }, Two(q) => { let a = q@p; read(a@x) }, Num(n) => { read(n) }, } }; assert(v == u8(1)); unit }
""",
    "payload_r_formal": """struct P { x: u8, y: u8 }
struct Q { p: P, z: u32 }
sum S { Empty, One(P), Two(Q), Num(u8) }
fn f(r: ref<read,S>) -> u8 { match r { Empty => { u8(0) }, One(p) => { read(p@y) }, Two(q) => { let a = q@p; read(a@x) }, Num(n) => { read(n) }, } }
fn main() -> unit { let o = S::Two(Q { p: P { x: u8(1), y: u8(2) }, z: u32(7) }); let v = loan_read(o) { |r| f(r) }; assert(v == u8(1)); let o2 = S::One(P { x: u8(1), y: u8(2) }); let v2 = loan_read(o2) { |r| f(r) }; assert(v2 == u8(2)); let o3 = S::Empty; let v3 = loan_read(o3) { |r| f(r) }; assert(v3 == u8(0)); unit }
""",
    "payload_w_formal": """struct P { x: u8, y: u8 }
struct Q { p: P, z: u32 }
sum S { Empty, One(P), Two(Q), Num(u8) }
fn f(r: ref<read,S>) -> u8 { match r { Empty => { u8(0) }, One(p) => { read(p@y) }, Two(q) => { let a = q@p; read(a@x) }, Num(n) => { read(n) }, } }
fn g(r: ref<write,S>, k: u8) -> unit { match r { Empty => { unit }, One(p) => { store(p@y, k) }, Two(q) => { let a = q@p; store(a@x, k) }, Num(n) => { store(n, k) }, } }
fn main() -> unit { let o = S::Two(Q { p: P { x: u8(1), y: u8(2) }, z: u32(7) }); loan_write(o) { |r| g(r, u8(5)) }; let v = loan_read(o) { |r| f(r) }; assert(v == u8(5)); let o2 = S::One(P { x: u8(1), y: u8(2) }); loan_write(o2) { |r| g(r, u8(6)) }; let v2 = loan_read(o2) { |r| f(r) }; assert(v2 == u8(6)); unit }
""",
    "payload_w_replace": """struct P { x: u8, y: u8 }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); let k = loan_write(o) { |r| match r { None => { u8(0) }, Some(p) => { replace(p@y, u8(9)) }, } }; assert(k == u8(2)); unit }
""",
    "payload_w_two": """struct P { x: u8, y: u8 }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(o) { |r| match r { None => { unit }, Some(p) => { let t = read(p@x); store(p@x, read(p@y)); store(p@y, t) }, } }; let v = loan_read(o) { |r| match r { None => { u8(0) }, Some(p) => { read(p@x) }, } }; assert(v == u8(2)); unit }
""",
    "payload_call_field": """struct P { x: u8, y: u8 }
fn inc(r: ref<write,u8>) -> unit { let v = read(r); if (v < u8(200)) { store(r, v + u8(1)) } else { unit } }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(o) { |r| match r { None => { unit }, Some(p) => { inc(p@y) }, } }; let v = loan_read(o) { |r| match r { None => { u8(0) }, Some(p) => { read(p@y) }, } }; assert(v == u8(3)); unit }
""",
    "payload_call_whole_w": """struct P { x: u8, y: u8 }
fn h(r: ref<write,P>) -> unit { store(r@y, u8(8)) }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(o) { |r| match r { None => { unit }, Some(p) => { h(p) }, } }; let v = loan_read(o) { |r| match r { None => { u8(0) }, Some(p) => { read(p@y) }, } }; assert(v == u8(8)); unit }
""",
    "payload_elem": """struct P { x: u8, y: u8 }
fn main() -> unit { let a = Array<Option<P>,3>{Option<P>::None, Option<P>::Some(P { x: u8(1), y: u8(2) }), Option<P>::None}; let v = loan_read(a) { |r| let s = array_span(r); let e = element(s, usize(1)); match e { None => { u8(0) }, Some(p) => { read(p@y) }, } }; assert(v == u8(2)); unit }
""",
    "payload_loop": """struct P { x: u8, y: u8 }
struct Q { p: P, z: u32 }
sum S { Empty, One(P), Two(Q), Num(u8) }
fn f(r: ref<read,S>) -> u8 { match r { Empty => { u8(0) }, One(p) => { read(p@y) }, Two(q) => { let a = q@p; read(a@x) }, Num(n) => { read(n) }, } }
fn main() -> unit { let o = S::One(P { x: u8(0), y: u8(2) }); let n = loop (i = u8(0)) { if (i < u8(5)) { loan_write(o) { |r| match r { Empty => { unit }, One(p) => { store(p@x, i) }, Two(q) => { unit }, Num(n) => { unit }, } }; continue(i + u8(1)); } else { break i; } }; let v = loan_read(o) { |r| f(r) }; assert(v == u8(2)); unit }
""",
    "payload_deep_sum": """struct P { x: u8, y: u8 }
sum T { Z, K(Option<P>) }
fn main() -> unit { let s = T::K(Option<P>::Some(P { x: u8(1), y: u8(2) })); loan_write(s) { |r| match r { Z => { unit }, K(o) => { match o { None => { unit }, Some(p) => { store(p@x, u8(5)) }, } }, } }; let v = loan_read(s) { |r| match r { Z => { u8(0) }, K(o) => { match o { None => { u8(0) }, Some(p) => { read(p@x) }, } }, } }; assert(v == u8(5)); unit }
""",
    "payload_field_held": """struct P { x: u8, y: u8 }
fn main() -> unit { let s = Option<P>::Some(P { x: u8(1), y: u8(2) }); let v = loan_write(s) { |r| match r { None => { u8(0) }, Some(p) => { let q = p@y; store(p@x, u8(9)); store(q, u8(8)); read(q) }, } }; assert(v == u8(8)); unit }
""",
    "payload_loop_in": """struct P { x: u8, y: u8 }
struct R { o: P, k: u8 }
struct B { v: usize, n: usize }
sum S { Empty, W(R), A(B) }
fn put(r: ref<write,S>) -> usize { match r { Empty => { usize(0) }, W(p) => { usize(0) }, A(b) => { loop (i = usize(0)) { if (i < usize(5)) { store(b@n, i); store(b@v, read(b@n)); continue(i + usize(1)); } else { break i; } } }, } }
fn main() -> unit { let s = S::A(B { v: usize(3), n: usize(2) }); let n = loan_write(s) { |r| put(r) }; assert(n == usize(5)); unit }
""",
    "payload_whole_store": """struct P { x: u8, y: u8 }
fn main() -> unit { let s = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(s) { |r| match r { None => { unit }, Some(p) => { store(p, P { x: u8(3), y: u8(4) }); store(p@x, read(p@y)) }, } }; let v = loan_read(s) { |r| match r { None => { u8(0) }, Some(p) => { read(p@x) }, } }; assert(v == u8(4)); unit }
""",
    "payload_two_ref_f": """struct P { x: u8, y: u8 }
fn sw(a: ref<write,u8>, b: ref<write,u8>) -> unit { let t = read(a); store(a, read(b)); store(b, t) }
fn main() -> unit { let s = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(s) { |r| match r { None => { unit }, Some(p) => { sw(p@x, p@y) }, } }; let v = loan_read(s) { |r| match r { None => { u8(0) }, Some(p) => { read(p@x) }, } }; assert(v == u8(2)); unit }
""",
    "owner_return_field": """struct B { d: LifetimeDomain, n: usize }
fn go() -> usize { let b = B { d: lifetime_domain(), n: usize(1) }; loop (i = usize(0)) { if (i < usize(3)) { loan_write(b@n) { |r| store(r, i) }; continue(i + usize(1)); } else { let B { d: d, n: n } = b; finalize_domain(d); return n; } } }
fn main() -> unit { let v = go(); assert(v == usize(2)); unit }
""",
    "owner_return_whole": """struct B { d: LifetimeDomain, n: usize }
fn go() -> usize { let b = B { d: lifetime_domain(), n: usize(1) }; loop (i = usize(0)) { if (i < usize(3)) { loan_write(b) { |r| store(r@n, i) }; continue(i + usize(1)); } else { let B { d: d, n: n } = b; finalize_domain(d); return n; } } }
fn main() -> unit { let v = go(); assert(v == usize(2)); unit }
""",
    "scalar_b_plain": """fn main() -> unit { let a = false; loan_write(a) { |r| store(r, true) }; assert(a); unit }
""",
    "scalar_b_repl": """fn main() -> unit { let a = false; let o = loan_write(a) { |r| replace(r, true) }; assert(!o); assert(a); unit }
""",
    "scalar_b_fn": """fn f(r: ref<write,bool>, x: u8) -> u8 { if (x > u8(3)) { store(r, true) } else { unit }; x }
fn main() -> unit { let a = false; let n = loan_write(a) { |r| f(r, u8(9)) }; assert(a); assert(n == u8(9)); unit }
""",
    "scalar_b_cmp": """fn main() -> unit { let i = u8(3); let a = i < u8(5); loan_write(a) { |r| store(r, false) }; assert(!a); unit }
""",
    "scalar_b_loop": """fn main() -> unit { let a = false; let n = loop (i = u8(0)) { if (i < u8(5)) { if (i == u8(3)) { loan_write(a) { |r| store(r, true) } } else { unit }; continue(i + u8(1)); } else { break i; } }; assert(a); unit }
""",
    "scalar_b_swap": """fn main() -> unit { let a = false; let b = true; loan_write(a) { |r| loan_write(b) { |q| swap(r, q) } }; assert(a); assert(!b); unit }
""",
    "scalar_b_carry": """fn main() -> unit { let n = loop (i = u8(0), a = false) { if (i < u8(5)) { loan_write(a) { |r| store(r, !read(r)) }; continue(i + u8(1), a); } else { break a; } }; assert(n); unit }
""",
    "scalar_b_arm": """fn main() -> unit { let o = Option<bool>::Some(false); let z = match o { None => { true }, Some(q) => { loan_write(q) { |r| store(r, true) }; q }, }; assert(z); unit }
""",
    "scalar_b_guard": """fn h(s: span<read,u8>, i: usize) -> u8 { let a = i < len(s); let t = loan_read(a) { |r| read(r) }; if (a) { read(element(s, i)) } else { u8(0) } }
fn main() -> unit { let v = Array<u8,4>{u8(1), u8(2), u8(3), u8(4)}; let k = loan_read(v) { |r| h(array_span(r), usize(2)) }; assert(k == u8(3)); unit }
""",
    "scalar_b_deadarm": """fn main() -> unit { let a = false; let i = u8(3); loan_write(a) { |r| store(r, i < u8(100)) }; if (a) { let z = i + u8(100); unit } else { let y = u8(1); unit }; unit }
""",
    "scalar_y_plain": """fn main() -> unit { let a = byte(u8(3)); loan_write(a) { |r| store(r, byte(u8(7))) }; let k = u8(a); assert(k == u8(7)); unit }
""",
    "scalar_p_acc": """fn add(r: ref<write,u8>, k: u8) -> unit { let v = read(r); if (v < u8(100)) { if (k < u8(50)) { store(r, v + k) } else { unit } } else { unit } }
fn g(a: u8) -> u8 { loan_write(a) { |r| add(r, a) }; a }
fn main() -> unit { let v = g(u8(3)); assert(v == u8(6)); unit }
""",
    "scalar_p_loop": """fn dec(r: ref<write,usize>) -> bool { let v = read(r); if (v > usize(0)) { store(r, v - usize(1)); true } else { false } }
fn g(n: usize) -> usize { let k = loop (i = usize(0)) { if (i < usize(10)) { let m = loan_write(n) { |r| dec(r) }; if (m) { continue(i + usize(1)); } else { break i; } } else { break i; } }; n }
fn main() -> unit { let v = g(usize(5)); assert(v == usize(0)); unit }
""",
    "scalar_p_bool": """fn g(a: bool, k: u8) -> bool { loan_write(a) { |r| if (k > u8(1)) { store(r, true) } else { unit } }; a }
fn main() -> unit { let v = g(false, u8(2)); assert(v); unit }
""",
    "scalar_p_twice": """fn sw(a: ref<write,u8>, b: ref<write,u8>) -> unit { let t = read(a); store(a, read(b)); store(b, t) }
fn g(a: u8, b: u8) -> u8 { loan_write(a) { |r| loan_write(b) { |q| sw(r, q) } }; b }
fn main() -> unit { let v = g(u8(1), u8(2)); assert(v == u8(1)); let w = g(u8(5), u8(5)); assert(w == u8(5)); unit }
""",
    "scalar_p_rec": """fn g(n: u8) -> u8 { if (n == u8(0)) { u8(0) } else { let k = n - u8(1); let r = g(k); loan_write(n) { |q| store(q, r) }; if (n < u8(200)) { n + u8(1) } else { n } } }
fn main() -> unit { let v = g(u8(4)); assert(v == u8(4)); unit }
""",
    "scalar_p_armloop": """fn main() -> unit { let o = Option<u8>::Some(u8(3)); let z = match o { None => { u8(0) }, Some(q) => { let n = loop (i = u8(0)) { if (i < u8(3)) { loan_write(q) { |r| store(r, i) }; continue(i + u8(1)); } else { break i; } }; q }, }; assert(z == u8(2)); unit }
""",
    "scalar_p_dec2": """struct P { a: u8, b: bool }
fn main() -> unit { let p = P { a: u8(3), b: true }; let P { a: a, b: b } = p; loan_write(a) { |r| loan_write(b) { |q| store(q, false); store(r, u8(1)) } }; assert(!b); assert(a == u8(1)); let c = p@a; assert(c == u8(3)); unit }
""",
    "scalar_p_ptr": """fn g(a: u8) -> u8 { let p = loan_read(a) { |r| ptr_from_ref(r) }; loan_read_ptr(p) { |r| read(r) } }
fn main() -> unit { let v = g(u8(1)); assert(v == u8(1)); unit }
""",
    "owner_r_local": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = t@n; assert(k == u8(4)); let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
""",
    "owner_r_whole": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = loan_read(t) { |r| read(r@n) }; assert(k == u8(4)); let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
""",
    "owner_w_loan": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; loan_write(t@n) { |r| store(r, u8(9)) }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(9)); assert(m == usize(3)); unit }
""",
    "owner_w_whole": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; loan_write(t) { |r| store(r@m, usize(7)); store(r@n, u8(1)) }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(1)); assert(m == usize(7)); unit }
""",
    "owner_w_repl": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = loan_write(t@n) { |r| replace(r, u8(9)) }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(9)); assert(k == u8(4)); unit }
""",
    "owner_f_field": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn bump(r: ref<write,u8>) -> unit { let v = read(r); if (v < u8(100)) { store(r, v + u8(1)) } else { unit } }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; loan_write(t@n) { |r| bump(r) }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(5)); unit }
""",
    "owner_f_val2": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn use1(t: T) -> u8 { loan_write(t@n) { |r| store(r, u8(8)) }; let k = t@n; let T { d: d, n: n, m: m } = t; finalize_domain(d); k }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = use1(t); assert(k == u8(8)); unit }
""",
    "owner_nested": """struct I { a: u8, b: bool }
struct U { d: LifetimeDomain, i: I }
fn main() -> unit { let t = U { d: lifetime_domain(), i: I { a: u8(1), b: false } }; let i = t@i; let q = i@a; loan_write(t@i) { |r| store(r@b, true) }; let j = t@i; let b = j@b; assert(b); let U { d: d, i: z } = t; finalize_domain(d); unit }
""",
    "owner_move": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; loan_write(t@n) { |r| store(r, u8(9)) }; let u = t; let k = u@n; assert(k == u8(9)); let T { d: d, n: n, m: m } = u; finalize_domain(d); unit }
""",
    "owner_move_f": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn id(t: T) -> T { t }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let u = id(t); let k = u@n; assert(k == u8(4)); let T { d: d, n: n, m: m } = u; finalize_domain(d); unit }
""",
    "owner_in_loop": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let q = loop (i = u8(0)) { if (i < u8(5)) { loan_write(t@n) { |r| store(r, i) }; let z = t@n; continue(i + u8(1)); } else { break i; } }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(4)); unit }
""",
    "owner_if_w": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let c = t@n; if (c > u8(2)) { loan_write(t@n) { |r| store(r, u8(1)) } } else { unit }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(1)); unit }
""",
    "owner_match_w": """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let o = Option<u8>::Some(u8(6)); match o { None => { unit }, Some(x) => { loan_write(t@n) { |r| store(r, x) } }, }; let T { d: d, n: n, m: m } = t; finalize_domain(d); assert(n == u8(6)); unit }
""",
    "owner_alloc": """struct G { a: Allocation, s: Storage, n: usize }
fn main() -> unit { match try_allocate_one<u32>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let h = G { a: allocation, s: raw, n: usize(0) }; loan_write(h@n) { |r| store(r, usize(5)) }; let k = h@n; assert(k == usize(5)); let G { a: a, s: s, n: n } = h; deallocate(a, s); unit }, }; unit }
""",
    "domain_plain": """fn main() -> unit { let d = lifetime_domain(); let x = loan_read(d) { |s| u8(1) }; assert(x == u8(1)); finalize_domain(d) }
""",
    "domain_twice": """fn main() -> unit { let d = lifetime_domain(); loan_read(d) { |s| unit }; loan_read(d) { |s| unit }; finalize_domain(d) }
""",
    "domain_two": """fn main() -> unit { let d = lifetime_domain(); let e = lifetime_domain(); loan_read(d) { |s| loan_read(e) { |t| unit } }; finalize_domain(d); finalize_domain(e) }
""",
    "domain_param": """fn f(d: LifetimeDomain) -> unit { loan_read(d) { |s| unit }; finalize_domain(d) }
fn main() -> unit { f(lifetime_domain()) }
""",
    "domain_loop": """fn main() -> unit { let d = lifetime_domain(); let r = loop (i = u8(0)) { if (i < u8(3)) { loan_read(d) { |s| unit }; continue(i + u8(1)); } else { break i; } }; finalize_domain(d) }
""",
    "domain_pass": """fn g(s: ref<read,LifetimeDomain>) -> u8 { u8(2) }
fn main() -> unit { let d = lifetime_domain(); let x = loan_read(d) { |s| g(s) }; assert(x == u8(2)); finalize_domain(d) }
""",
    "unit_name_1": """fn g() -> unit { unit }
fn f(e: Option<u8>) -> u8 { let w = u8(0); let h = unit; let r = loop (n = u8(1), o = g(), p = u8(4)) { if (n < u8(5)) { continue(n + u8(1), o, p); } else { let u = o; break n; } }; r }
fn main() -> unit { let r = f(Option<u8>::None); assert(r == u8(5)); let q = f(Option<u8>::Some(u8(3))); assert(q == u8(5)); unit }
""",
    "unit_call_2": """fn g() -> unit { unit }
fn f(e: Option<u8>) -> u8 { let w = u8(0); let h = unit; let r = loop (n = u8(1), o = { unit }, p = u8(4)) { if (n < u8(5)) { continue(n + u8(1), g(), p); } else { let u = o; break n; } }; r }
fn main() -> unit { let r = f(Option<u8>::None); assert(r == u8(5)); let q = f(Option<u8>::Some(u8(3))); assert(q == u8(5)); unit }
""",
    "unit_if_1": """fn g() -> unit { unit }
fn f(e: Option<u8>) -> u8 { let w = u8(0); let h = unit; let r = loop (n = u8(1), o = g(), p = u8(4)) { if (n < u8(5)) { continue(n + u8(1), if (n < u8(2)) { unit } else { g() }, p); } else { let u = o; break n; } }; r }
fn main() -> unit { let r = f(Option<u8>::None); assert(r == u8(5)); let q = f(Option<u8>::Some(u8(3))); assert(q == u8(5)); unit }
""",
    "unit_match_0": """fn g() -> unit { unit }
fn f(e: Option<u8>) -> u8 { let w = u8(0); let h = unit; let r = loop (n = u8(1), o = unit, p = u8(4)) { if (n < u8(5)) { continue(n + u8(1), match e { None => { unit }, Some(k) => { g() }, }, p); } else { let u = o; break n; } }; r }
fn main() -> unit { let r = f(Option<u8>::None); assert(r == u8(5)); let q = f(Option<u8>::Some(u8(3))); assert(q == u8(5)); unit }
""",
    "unit_loan_3": """fn f(e: Option<u8>) -> u8 { let w = u8(0); let h = unit; let r = loop (n = u8(1), o = h, p = u8(4)) { if (n < u8(5)) { continue(n + u8(1), loan_read(w) { |q| let z = read(q); unit }, p); } else { let u = o; break n; } }; r }
fn main() -> unit { let r = f(Option<u8>::None); assert(r == u8(5)); let q = f(Option<u8>::Some(u8(3))); assert(q == u8(5)); unit }
""",
    "unit_nest": """fn main() -> unit { let r = loop (i = u8(0), o = unit) { if (i < u8(3)) { let j = loop (k = u8(0), p = o) { if (k < u8(2)) { continue(k + u8(1), p); } else { break k; } }; continue(i + u8(1), unit); } else { break i; } }; assert(r == u8(3)); unit }
""",
    "unit_only": """fn main() -> unit { loop (o = unit) { break o; } }
""",
    "return_loop": """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i < n) { continue(i + u8(1)); } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return i; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); assert(r == u8(3)); unit }, } }
""",
    "return_two": """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i == u8(9)) { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return u8(1); } else { if (i < n) { continue(i + u8(1)); } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return i; } } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); unit }, } }
""",
    "return_read": """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i < n) { continue(i + u8(1)); } else { let x = loan_read(d) { |s| let r = ref_from_ptr(read, p, s); read(r@x) }; let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return x; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); assert(r == u8(5)); unit }, } }
""",
    "return_unit": """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> unit { loop (i = u8(0)) { if (i < n) { continue(i + u8(1)); } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return unit; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); unit }, } }
""",
}

# The code of the first diagnostic.
WRONG = {
    "payload_stale": ("P6-OCCURRENCE-CONFLICT", """struct P { x: u8, y: u8 }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); let v = loan_write(o) { |r| match r { None => { u8(0) }, Some(p) => { let q = p@y; store(r, Option<P>::None); read(q) }, } }; unit }
"""),
    "payload_ro": ("P3-TYPE-MISMATCH", """struct P { x: u8, y: u8 }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_read(o) { |r| match r { None => { unit }, Some(p) => { store(p@y, u8(9)) }, } }; unit }
"""),
    "payload_fact": ("INTEGER-ARITHMETIC-RANGE", """struct P { x: u8, y: u8 }
fn main() -> unit { let o = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(o) { |r| match r { None => { unit }, Some(p) => { store(p@y, u8(250)) }, } }; match o { None => { unit }, Some(p) => { let a = p@y + u8(10); unit }, }; unit }
"""),
    "payload_fact2": ("INTEGER-ARITHMETIC-PRECISION", """struct P { x: u8, y: u8 }
struct Q { p: P, z: u32 }
sum S { Empty, One(P), Two(Q), Num(u8) }
fn t(r: ref<write,S>, z: u8) -> u8 { match r { Empty => { u8(0) }, One(p) => { if (read(p@y) < u8(10)) { store(p@y, z); let b = read(p@y); b + u8(200) } else { u8(1) } }, Two(q) => { u8(0) }, Num(n) => { u8(0) }, } }
fn main() -> unit { unit }
"""),
    "payload_two_field": ("INTEGER-ARITHMETIC-PRECISION", """struct P { x: u8, y: u8 }
struct R { o: P, k: u8 }
struct B { v: usize, n: usize }
sum S { Empty, W(R), A(B) }
fn put(r: ref<write,S>) -> usize { match r { Empty => { usize(0) }, W(p) => { usize(0) }, A(b) => { let i = read(b@n); let m = read(b@v); if (i < m) { store(b@n, i + usize(1)); m - read(b@n) - usize(1) } else { usize(2) } }, } }
fn main() -> unit {  unit }
"""),
    "payload_if_join": ("INTEGER-ARITHMETIC-PRECISION", """struct P { x: u8, y: u8 }
fn g(r: ref<write,Option<P>>, c: bool) -> u8 { match r { None => { u8(0) }, Some(p) => { store(p@y, u8(0)); if (c) { store(p@y, u8(250)) } else { unit }; read(p@y) + u8(10) }, } }
fn main() -> unit { unit }
"""),
    "payload_f_effect": ("INTEGER-ARITHMETIC-RANGE", """struct P { x: u8, y: u8 }
fn u(r: ref<write,Option<P>>) -> unit { match r { None => { unit }, Some(p) => { store(p@y, u8(250)) }, } }
fn main() -> unit { let s = Option<P>::Some(P { x: u8(1), y: u8(2) }); loan_write(s) { |r| u(r) }; let v = loan_read(s) { |r| match r { None => { u8(0) }, Some(p) => { read(p@y) + u8(10) }, } }; unit }
"""),
    "payload_loop_carry": ("INTEGER-ARITHMETIC-PRECISION", """struct P { x: u8, y: u8 }
fn g(r: ref<write,Option<P>>) -> unit { match r { None => { unit }, Some(p) => { store(p@y, u8(0)); loop (i = u8(0)) { if (i < u8(5)) { let z = read(p@y) + u8(100); store(p@y, z); continue(i + u8(1)); } else { break u8(0); } }; unit }, } }
fn main() -> unit { unit }
"""),
    "scalar_guard": ("SPAN-ELEMENT-BOUNDS", """fn h(s: span<read,u8>, i: usize) -> u8 { let a = i < len(s); loan_write(a) { |r| store(r, true) }; if (a) { read(element(s, i)) } else { u8(0) } }
fn main() -> unit {  unit }
"""),
    "scalar_guard2": ("SPAN-ELEMENT-BOUNDS", """fn set(r: ref<write,bool>) -> unit { store(r, true) }
fn h(s: span<read,u8>, i: usize) -> u8 { let a = i < len(s); loan_write(a) { |r| set(r) }; if (a) { read(element(s, i)) } else { u8(0) } }
fn main() -> unit {  unit }
"""),
    "scalar_guard3": ("SPAN-ELEMENT-BOUNDS", """fn h(s: span<read,u8>, i: usize, c: bool) -> u8 { let a = i < len(s); if (c) { loan_write(a) { |r| store(r, true) } } else { unit }; if (a) { read(element(s, i)) } else { u8(0) } }
fn main() -> unit {  unit }
"""),
    "scalar_guard4": ("SPAN-ELEMENT-BOUNDS", """fn h(s: span<read,u8>, i: usize, c: bool) -> u8 { let a = i < len(s); let n = loop (k = u8(0)) { if (k < u8(3)) { if (a) { let z = read(element(s, i)); unit } else { unit }; loan_write(a) { |r| store(r, true) }; continue(k + u8(1)); } else { break k; } }; u8(0) }
fn main() -> unit {  unit }
"""),
    "scalar_neg": ("SPAN-ELEMENT-BOUNDS", """fn h(s: span<read,u8>, i: usize) -> u8 { let a = i < len(s); if (a) { u8(0) } else { loan_write(a) { |r| store(r, true) }; if (a) { read(element(s, i)) } else { u8(1) } } }
fn main() -> unit {  unit }
"""),
    "scalar_esc": ("P8-EXIT-DEPENDENCY", """fn main() -> unit { let a = false; let q = loan_read(a) { |r| r }; unit }
"""),
    "scalar_p_ptr": ("P3-STALE-POINTER", """fn g(a: u8) -> ptr<u8> { let p = loan_read(a) { |r| ptr_from_ref(r) }; p }
fn h() -> u8 { let p = g(u8(1)); loan_read_ptr(p) { |r| read(r) } }
fn main() -> unit {  unit }
"""),
    "scalar_p_fact": ("INTEGER-ARITHMETIC-PRECISION", """fn g(a: u8, c: bool) -> u8 { if (a < u8(10)) { if (c) { loan_write(a) { |r| store(r, u8(250)) } } else { unit }; a + u8(10) } else { u8(1) } }
fn main() -> unit { unit }
"""),
    "scalar_p_sum": ("INTEGER-ARITHMETIC-RANGE", """fn g(a: u8) -> u8 { loan_write(a) { |r| store(r, u8(250)) }; a }
fn main() -> unit { let z = g(u8(1)) + u8(10); unit }
"""),
    "scalar_p_loop": ("INTEGER-ARITHMETIC-PRECISION", """fn g(a: u8) -> u8 { let n = loop (i = u8(0)) { if (i < u8(5)) { if (a < u8(100)) { let z = a + u8(100); loan_write(a) { |r| store(r, z) } } else { let k = a + u8(60); unit }; continue(i + u8(1)); } else { break i; } }; a }
fn main() -> unit { unit }
"""),
    "owner_owner_copy": ("FIELD-OWNER", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let q = t@d; let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
"""),
    "owner_owner_loan": ("FIELD-OWNER", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = loan_write(t@d) { |r| replace(r, lifetime_domain()) }; finalize_domain(k); let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
"""),
    "owner_owner_ref": ("FIELD-OWNER", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = loan_write(t) { |r| replace(r@d, lifetime_domain()) }; finalize_domain(k); let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
"""),
    "owner_leak": ("P5-SCOPE-OBLIGATION", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = t@n; unit }
"""),
    "owner_moved": ("FIELD-STALE-BASE", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let T { d: d, n: n, m: m } = t; finalize_domain(d); let k = t@n; unit }
"""),
    "owner_moved2": ("P3-REF-CONFLICT", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = loan_read(t@n) { |r| let T { d: d, n: n, m: m } = t; finalize_domain(d); read(r) }; unit }
"""),
    "owner_moved3": ("P3-REF-CONFLICT", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let k = loan_read(t) { |r| let q = r@n; let T { d: d, n: n, m: m } = t; finalize_domain(d); read(q) }; unit }
"""),
    "owner_fact": ("INTEGER-ARITHMETIC-RANGE", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; loan_write(t@n) { |r| store(r, u8(250)) }; let z = t@n; let y = z + u8(10); let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
"""),
    "owner_loopfact": ("INTEGER-ARITHMETIC-PRECISION", """struct T { d: LifetimeDomain, n: u8, m: usize }
fn main() -> unit { let t = T { d: lifetime_domain(), n: u8(4), m: usize(3) }; let q = loop (i = u8(0)) { if (i < u8(5)) { let z = t@n; let y = z + u8(100); loan_write(t@n) { |r| store(r, u8(200)) }; continue(i + u8(1)); } else { break i; } }; let T { d: d, n: n, m: m } = t; finalize_domain(d); unit }
"""),
    "domain_after": ("P3-USE-AFTER-CONSUME", """fn main() -> unit { let d = lifetime_domain(); finalize_domain(d); loan_read(d) { |s| unit }; unit }
"""),
    "domain_end_in": ("P3-REF-CONFLICT", """fn main() -> unit { let d = lifetime_domain(); loan_read(d) { |s| finalize_domain(d) }; unit }
"""),
    "domain_escape": ("P8-EXIT-DEPENDENCY", """fn main() -> unit { let d = lifetime_domain(); let q = loan_read(d) { |s| s }; finalize_domain(d) }
"""),
    "domain_excl_nest": ("P3-REF-CONFLICT", """fn main() -> unit { let d = lifetime_domain(); loan_read(d) { |s| loan_exclusive_read(d) { |t| unit } }; finalize_domain(d) }
"""),
    "domain_write": ("ALLOCATED-DOMAIN-LOAN", """fn main() -> unit { let d = lifetime_domain(); loan_write(d) { |s| unit }; finalize_domain(d) }
"""),
    "return_then_use": ("P3-USE-AFTER-CONSUME", """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i < n) { continue(i + u8(1)); } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return i; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); let z = loan_exclusive_read(d) { |w| destroy(p, w) }; unit }, } }
"""),
    "return_ended_in_loop": ("P14-CONTINUE-AVAILABILITY", """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v));  if (i < n) { continue(i + u8(1)); } else { return i; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); unit }, } }
"""),
    "return_one_leaks": ("P5-SCOPE-OBLIGATION", """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i < n) { if (i == u8(7)) { return i; } else { continue(i + u8(1)); } } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return i; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); assert(r == u8(3)); unit }, } }
"""),
    "return_finalized_twice": ("P3-USE-AFTER-CONSUME", """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i < n) { continue(i + u8(1)); } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return i; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); finalize_domain(d); unit }, } }
"""),
    "return_freed_twice": ("P3-USE-AFTER-CONSUME", """struct P { x: u8, y: u8 }
fn f(n: u8, d: LifetimeDomain, p: ptr<P>, a: Allocation) -> u8 { loop (i = u8(0)) { if (i < n) { continue(i + u8(1)); } else { let v = loan_exclusive_read(d) { |w| destroy(p, w) }; finalize_domain(d); deallocate(a, erase_slot<P>(v)); return i; } } }
fn main() -> unit { match try_allocate_one<P>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<P>(raw); let d = lifetime_domain(); let p = loan_read(d) { |w| initialize(e, P { x: u8(5), y: u8(6) }, w) }; let r = f(u8(3), d, p, allocation); deallocate(allocation, raw); unit }, } }
"""),
}


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, timeout=120)


def right(name):
    with tempfile.TemporaryDirectory() as directory:
        nl, c, exe = (Path(directory) / f"a{end}" for end in (".nl", ".c", ""))
        nl.write_text(RIGHT[name])
        done = run(newlangc, str(nl))
        if not done.returncode:
            c.write_text(done.stdout)
            done = run(cc, *FLAGS, str(c), "-o", str(exe))
        if not done.returncode:
            done = run(str(exe))
    return f"{name}: {done.returncode}: {done.stderr[:600]}" if done.returncode else None


def wrong(name):
    code, text = WRONG[name]
    with tempfile.TemporaryDirectory() as directory:
        nl = Path(directory) / "a.nl"
        nl.write_text(text)
        done = run(newlangc, "--check", str(nl))
    return None if done.returncode == 3 and f"[{code}]" in done.stderr else f"{name}: {done.returncode}: {done.stderr[:300]}"


with ThreadPoolExecutor() as pool:
    failures = [*filter(None, pool.map(right, RIGHT)), *filter(None, pool.map(wrong, WRONG))]
print(*failures, sep="\n")
print(f"{len(RIGHT)} programs run, {len(WRONG)} refused, {len(failures)} failures")
sys.exit(bool(failures))
