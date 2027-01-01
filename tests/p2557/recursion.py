"""Functions that call each other again are checked by their signatures, and their stack has a limit (#2557).

usage: recursion.py NEWLANGC HOST SANITIZER

A call tells nothing but what the signature does: the result is any value of its type, and what a ref or span to write
names is unknown afterwards. The body has to be right for every overlap of the parameters."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part, turns  # noqa: E402

# These programs become C and run to their end.
RIGHT = {
    "fact": """fn fact(n: u64) -> u64 { if (n < u64(2)) { return u64(1); } else { unit }; let r = fact(n - u64(1)); if (r < u64(1000000)) { if (n < u64(1000)) { r * n } else { r } } else { r } }
fn main() -> unit { let r = fact(u64(6)); assert(r == u64(720)); unit }
""",
    "fib": """fn fib(n: m32) -> m32 { if (n == m32(0)) { return m32(0); } else { unit }; if (n == m32(1)) { return m32(1); } else { unit }; let a = fib(n - m32(1)); let b = fib(n - m32(2)); a + b }
fn main() -> unit { let r = fib(m32(20)); assert(r == m32(6765)); unit }
""",
    "count_out": """fn walk(n: usize, out: ref<write,usize>) -> unit { if (n == usize(0)) { return unit; } else { unit }; let c = read(out); if (c < usize(1000)) { store(out, c + usize(1)); } else { unit }; walk(n - usize(1), out) }
fn main() -> unit { let c = usize(0); loan_write(c) { |p| walk(usize(9), p) }; assert(c == usize(9)); unit }
""",
    "span_sum": """fn sum(a: span<read,u8>, i: usize) -> u32 { if (i < len(a)) { let r = sum(a, i + usize(1)); if (r < u32(100000)) { r + u32(read(element(a, i))) } else { r } } else { u32(0) } }
fn main() -> unit { let d = Array<u8,4>{u8(1),u8(2),u8(3),u8(250)}; let r = loan_read(d) { |p| sum(array_span(p), usize(0)) }; assert(r == u32(256)); unit }
""",
    "span_fill": """fn fill(a: span<write,u8>, v: u8) -> unit { let n = len(a); if (n == usize(0)) { return unit; } else { unit }; store(element(a, usize(0)), v); fill(subspan(a, usize(1), n - usize(1)), v) }
fn main() -> unit { let d = Array<u8,4>{u8(1),u8(2),u8(3),u8(250)}; loan_write(d) { |p| fill(array_span(p), u8(7)) }; let x = loan_read(d) { |p| read(element(array_span(p), usize(3))) }; assert(x == u8(7)); unit }
""",
    "quicksort": """fn swap2(a: span<write,u8>, i: usize, j: usize) -> unit { if (i < len(a)) { if (j < len(a)) { let x = read(element(a,i)); store(element(a,i), read(element(a,j))); store(element(a,j), x); } else { unit } } else { unit } }
fn part(a: span<write,u8>) -> usize { let n = len(a); if (n == usize(0)) { return usize(0); } else { unit }; let p = read(element(a, usize(0))); loop (i = usize(1), k = usize(0)) { if (i < n) { if (read(element(a,i)) < p) { if (k + usize(1) < n) { swap2(a, i, k + usize(1)); continue(i + usize(1), k + usize(1)); } else { continue(i + usize(1), k); } } else { continue(i + usize(1), k); } } else { swap2(a, usize(0), k); return k; } } }
fn sort(a: span<write,u8>) -> unit { let n = len(a); if (n < usize(2)) { return unit; } else { unit }; let k = part(a); if (k < n) { sort(subspan(a, usize(0), k)); sort(subspan(a, k + usize(1), n - k - usize(1))); } else { unit }; unit }
fn main() -> unit { let d = Array<u8,6>{u8(5),u8(2),u8(9),u8(1),u8(5),u8(0)}; loan_write(d) { |p| sort(array_span(p)) }; let x = loan_read(d) { |p| read(element(array_span(p), usize(0))) }; assert(x == u8(0)); let y = loan_read(d) { |p| read(element(array_span(p), usize(5))) }; assert(y == u8(9)); let z = loan_read(d) { |p| read(element(array_span(p), usize(2))) }; assert(z == u8(2)); unit }
""",
    "tree": """struct Node { left: usize, right: usize, value: u32 }
fn total(t: span<read,Node>, i: usize, fuel: usize) -> u32 { if (fuel == usize(0)) { return u32(0); } else { unit }; if (i < len(t)) { let n = element(t, i); let l = total(t, read(n@left), fuel - usize(1)); let r = total(t, read(n@right), fuel - usize(1)); if (l < u32(1000)) { if (r < u32(1000)) { if (read(n@value) < u32(1000)) { l + r + read(n@value) } else { l } } else { l } } else { l } } else { u32(0) } }
fn main() -> unit { let t = Array<Node,3>{Node{left:usize(1),right:usize(2),value:u32(5)},Node{left:usize(9),right:usize(9),value:u32(6)},Node{left:usize(9),right:usize(9),value:u32(7)}}; let r = loan_read(t) { |p| total(array_span(p), usize(0), usize(8)) }; assert(r == u32(18)); unit }
""",
    "tree_out": """struct Node { left: usize, right: usize, value: usize }
fn count(t: span<read,Node>, i: usize, out: ref<write,usize>) -> unit { if (i < len(t)) { let n = element(t, i); let c = read(out); if (c < usize(100)) { store(out, c + usize(1)); } else { return unit; }; let l = read(n@left); count(t, l, out); let r = read(n@right); count(t, r, out) } else { unit } }
fn main() -> unit { let t = Array<Node,3>{Node{left:usize(1),right:usize(2),value:usize(5)},Node{left:usize(9),right:usize(9),value:usize(6)},Node{left:usize(9),right:usize(9),value:usize(7)}}; let c = usize(0); loan_read(t) { |p| loan_write(c) { |q| count(array_span(p), usize(0), q) } }; assert(c == usize(3)); unit }
""",
    "parser": """struct P { at: usize, bad: bool }
fn expr(s: span<read,u8>, p: ref<write,P>, depth: usize) -> u32 { let a = term(s, p, depth); let i = read(p@at); if (i < len(s)) { if (read(element(s,i)) == u8(43)) { store(p@at, i + usize(1)); let b = expr(s, p, depth); if (a < u32(10000)) { if (b < u32(10000)) { a + b } else { u32(0) } } else { u32(0) } } else { a } } else { a } }
fn term(s: span<read,u8>, p: ref<write,P>, depth: usize) -> u32 { let i = read(p@at); if (i < len(s)) { let c = read(element(s,i)); store(p@at, i + usize(1)); if (c == u8(40)) { if (depth == usize(0)) { store(p@bad, true); return u32(0); } else { unit }; let v = expr(s, p, depth - usize(1)); let j = read(p@at); if (j < len(s)) { store(p@at, j + usize(1)); } else { store(p@bad, true); }; v } else { if (c >= u8(48)) { u32(c - u8(48)) } else { store(p@bad, true); u32(0) } } } else { store(p@bad, true); u32(0) } }
fn main() -> unit { let d = Array<u8,7>{u8(40),u8(49),u8(43),u8(50),u8(41),u8(43),u8(51)}; let p = P{at:usize(0),bad:false}; let r = loan_read(d) { |s| loan_write(p) { |q| expr(array_span(s), q, usize(10)) } }; assert(r == u32(6)); assert(!p@bad); unit }
""",
    "struct_val": """struct Q { x: u8, y: u8 }
struct R { a: u32, b: bool, c: Q }
fn f(n: u32, r: R) -> R { if (n == u32(0)) { return r; } else { unit }; f(n - u32(1), R{a: n, b: !r@b, c: Q{x:u8(1),y:u8(2)}}) }
fn main() -> unit { let r = f(u32(3), R{a:u32(9),b:false,c:Q{x:u8(0),y:u8(0)}}); assert(r@a == u32(1)); assert(r@b); unit }
""",
    "option": """fn find(a: span<read,u8>, i: usize, x: u8) -> Option<usize> { if (i < len(a)) { if (read(element(a,i)) == x) { return Option<usize>::Some(i); } else { unit }; find(a, i + usize(1), x) } else { Option<usize>::None } }
fn main() -> unit { let d = Array<u8,3>{u8(4),u8(5),u8(6)}; let r = loan_read(d) { |p| find(array_span(p), usize(0), u8(6)) }; match r { None => { assert(false) }, Some(i) => { assert(i == usize(2)) }, }; unit }
""",
    "option_arg": """fn f(n: usize, o: Option<u32>) -> u32 { if (n == usize(0)) { match o { None => { u32(0) }, Some(v) => { v }, } } else { f(n - usize(1), Option<u32>::Some(u32(8))) } }
fn main() -> unit { let r = f(usize(2), Option<u32>::None); assert(r == u32(8)); unit }
""",
    "sum_ref": """sum E { A(u32), B }
fn f(n: usize, e: ref<write,E>) -> unit { if (n == usize(0)) { return unit; } else { unit }; store(e, E::A(u32(n % usize(9)))); f(n - usize(1), e) }
fn main() -> unit { let e = E::B; loan_write(e) { |p| f(usize(3), p) }; match e { A(x) => { assert(x == u32(1)) }, B => { assert(false) }, }; unit }
""",
    "two_refs": """fn f(n: usize, a: ref<write,u32>, b: ref<write,u32>) -> unit { if (n == usize(0)) { return unit; } else { unit }; store(a, u32(1)); store(b, u32(2)); f(n - usize(1), b, a) }
fn main() -> unit { let x = u32(0); let y = u32(0); loan_write(x) { |p| loan_write(y) { |q| f(usize(1), p, q) } }; assert(x == u32(1)); loan_write(x) { |p| f(usize(1), p, p) }; assert(x == u32(2)); unit }
""",
    "array_ref": """fn f(n: usize, a: ref<write,Array<u32,4>>, k: ref<read,u32>) -> u32 { if (n < usize(4)) { store(element(array_span(a), n), u32(n)); f(n + usize(1), a, k) } else { read(k) } }
fn main() -> unit { let d = Array<u32,4>{u32(9),u32(9),u32(9),u32(9)}; let r = loan_write(d) { |p| f(usize(0), p, element(array_span(p), usize(2))) }; assert(r == u32(2)); unit }
""",
    "heap": """fn go(a: span<write,u32>, n: usize) -> unit { if (n == usize(0)) { return unit; } else { unit }; let m = n - usize(1); if (m < len(a)) { store(element(a,m), u32(m % usize(100))); } else { unit }; go(a, m) }
fn main() -> unit { match try_heap_array<u32>(usize(10)) { None => { unit }, Some(h) => { loan_write(h) { |p| go(array_span(p), usize(10)) }; let x = loan_read(h) { |p| read(element(array_span(p), usize(7))) }; assert(x == u32(7)); release_heap(h); unit }, }; unit }
""",
    "local_owner": """fn go(n: usize) -> usize { if (n == usize(0)) { return usize(0); } else { unit }; let r = match try_heap_array<u8>(n) { None => { usize(0) }, Some(h) => { let k = go(n - usize(1)); release_heap(h); k }, }; if (r < usize(100)) { r + usize(1) } else { r } }
fn main() -> unit { let r = go(usize(5)); assert(r == usize(5)); unit }
""",
    "helper_between": """fn a(n: usize, x: ref<write,u32>) -> unit { if (n == usize(0)) { return unit; } else { unit }; bump(x); b(n, x) }
fn bump(x: ref<write,u32>) -> unit { let v = read(x); if (v < u32(10)) { store(x, v + u32(1)); } else { unit }; unit }
fn b(n: usize, x: ref<write,u32>) -> unit { if (n > usize(0)) { a(n - usize(1), x) } else { unit } }
fn main() -> unit { let v = u32(0); loan_write(v) { |p| a(usize(3), p) }; assert(v == u32(3)); unit }
""",
    "two_cycles": """fn f(n: usize) -> usize { if (n == usize(0)) { usize(0) } else { g(n); f(n - usize(1)) } }
fn g(n: usize) -> usize { if (n == usize(0)) { usize(0) } else { g(n - usize(1)) } }
fn main() -> unit { let r = f(usize(3)); assert(r == usize(0)); unit }
""",
    "main_cycle": """fn main() -> unit { let r = go(usize(3)); assert(r == usize(0)); unit }
fn go(n: usize) -> usize { if (n == usize(77)) { main(); usize(1) } else { usize(0) } }
""",
    "calls_again": """fn f(p: ref<write,u32>, n: usize) -> u32 { let v = read(p); if (v < u32(100)) { store(p, v + u32(1)); } else { unit }; if (n == usize(0)) { read(p) } else { f(p, n - usize(1)) } }
fn w(p: ref<write,u32>, n: usize) -> u32 { let r = f(p, n); let v = read(p); if (v < u32(100)) { store(p, v + u32(10)); } else { unit }; r }
fn t(p: ref<write,u32>, n: usize) -> u32 { w(p, n); w(p, n); w(p, n) }
fn main() -> unit { let v = u32(0); let a = loan_write(v) { |p| t(p, usize(2)) }; assert(a == u32(29)); assert(v == u32(39)); let b = loan_write(v) { |p| t(p, usize(2)) }; assert(b == u32(68)); assert(v == u32(78)); unit }
""",
    "hanoi": """fn hanoi(n: u32, from: u8, to: u8, via: u8, moves: ref<write,u32>) -> unit { if (n == u32(0)) { return unit; } else { unit }; hanoi(n - u32(1), from, via, to, moves); let m = read(moves); if (m < u32(100000)) { store(moves, m + u32(1)); } else { unit }; hanoi(n - u32(1), via, to, from, moves) }
fn main() -> unit { let m = u32(0); loan_write(m) { |p| hanoi(u32(5), u8(0), u8(1), u8(2), p) }; assert(m == u32(31)); unit }
""",
    "loop_inside": """fn dfs(e: span<read,u8>, seen: span<write,bool>, n: usize, at: usize) -> unit { if (at < len(seen)) { if (read(element(seen, at))) { return unit; } else { unit }; store(element(seen, at), true); loop (j = usize(0)) { if (j < n) { if (at < usize(100)) { if (n < usize(100)) { let k = at * n + j; if (k < len(e)) { if (read(element(e, k)) == u8(1)) { dfs(e, seen, n, j) } else { unit } } else { unit } } else { unit } } else { unit }; continue(j + usize(1)); } else { return unit; } } } else { unit } }
fn main() -> unit { let e = Array<u8,9>{u8(0),u8(1),u8(0),u8(0),u8(0),u8(0),u8(1),u8(0),u8(0)}; let s = Array<bool,3>{false,false,false}; loan_read(e) { |p| loan_write(s) { |q| dfs(array_span(p), array_span(q), usize(3), usize(0)) } }; let x = loan_read(s) { |q| read(element(array_span(q), usize(1))) }; assert(x); let y = loan_read(s) { |q| read(element(array_span(q), usize(2))) }; assert(!y); unit }
""",
    "six_refs": """fn a(p: ref<write,usize>, q: ref<write,usize>, r: ref<write,usize>, s: ref<write,usize>, t: ref<write,usize>, u: ref<write,usize>, n: usize) -> unit { if (n == usize(0)) { return unit; } else { unit }; store(p, read(q)); store(r, read(s)); store(t, read(u)); a(q, r, s, t, u, p, n - usize(1)) }
fn main() -> unit { unit }
""",
    # A ref to read lends a struct with owned arrays.
    "owner_no_alias": """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; if (read(t@count) < len(g)) { unit } else { return u8(0); }; f(t, g, n - usize(1)); read(element(g, read(t@count))) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| let r = f(w, array_span(dd), usize(2)); assert(r == u8(1)) } }; let Bag { items, count } = b; release_heap(items); }, } }
""",
    "owner_recheck": """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, c: ref<write,usize>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; store(c, usize(1)); f(t, c, g, n - usize(1)); if (read(t@count) < len(g)) { read(element(g, read(t@count))) } else { u8(0) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| let r = f(w, w@count, array_span(dd), usize(2)); assert(r == u8(2)) } }; let Bag { items, count } = b; release_heap(items); }, } }
""",
    "owner_caller_fact_kept": """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, n: usize) -> u8 { if (n == usize(0)) { return if (read(t@count) == usize(0)) { u8(0) } else { u8(1) }; } else { unit };  f(t, n - usize(1)) }
fn run(h: HeapArray<usize>) -> unit { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, usize(2)) } }; let x = loan_read(d) { |dd| read(element(array_span(dd), b@count)) }; assert(x == u8(1)); let Bag { items, count } = b; release_heap(items); }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { run(h) }, } }
""",
    "owner_length_kept": """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, s: span<write,usize>, n: usize) -> usize { if (n == usize(0)) { return usize(0); } else { unit }; let k = len(array_span(t@items)); if (usize(2) < k) { if (usize(0) < len(s)) { store(element(s, usize(0)), usize(5)) } else { unit } } else { unit }; f(t, s, n - usize(1)); if (usize(2) < k) { read(element(array_span(t@items), usize(2))) } else { usize(0) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, array_span(w@items), usize(2)) } }; let Bag { items, count } = b; release_heap(items); }, } }
""",
    "owner_exchange_not_held": """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, s: span<read,usize>, n: usize) -> usize { if (n == usize(0)) { len(s) } else { f(t, s, n - usize(1)) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_write(b) { |w| match try_heap_array<usize>(usize(1)) { None => { unit }, Some(h) => { release_heap(replace(w@items, h)); let r = f(w, array_span(w@items), usize(2)); assert(r == usize(1)); unit }, } }; let Bag { items, count } = b; release_heap(items); }, } }
""",
    "owner_own_bag": """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { usize(0) }, Some(h) => { let b = Bag { items: h, count: n }; let r = loan_read(b) { |w| f(w, n - usize(1)) }; let c = read(t@count); let Bag { items, count } = b; release_heap(items); if (r < usize(100)) { if (c < usize(100)) { r + c } else { r } } else { r } }, } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| let r = f(w, usize(3)); assert(r == usize(6)) } }; let Bag { items, count } = b; release_heap(items); }, } }
""",
    # A ref to write lends one that the function can change and exchange.
    "write_exchange": """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let r = loan_write(b) { |w| grow(w, usize(3)) }; assert(r == usize(1)); assert(b@count == usize(1)); let k = loan_read(b) { |w| len(array_span(w@items)) }; assert(k == usize(1)); let Bag { items, count } = b; release_heap(items); }, } }
""",
    "write_span_ended": """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| { let s = array_span(w@items); at(s, usize(3)); unit }; grow(w, usize(3)); let r = at(array_span(w@items), usize(3)); assert(r == usize(7)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
""",
    "write_nested": """struct Bag { items: HeapArray<usize>, count: usize }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
struct Outer { bag: Bag, tag: usize }
fn inner(t: ref<read,Outer>) -> usize { let q = t@bag; at(array_span(q@items), usize(0)) }
fn f(t: ref<write,Outer>, n: usize) -> usize { if (n == usize(0)) { return inner(t); } else { unit }; store(t@tag, n); g(t@bag, n); f(t, n - usize(1)); inner(t) }
fn g(b: ref<write,Bag>, n: usize) -> unit { store(b@count, n); if (usize(0) < len(array_span(b@items))) { store(element(array_span(b@items), usize(0)), n); } else { unit }; }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let o = Outer { bag: b, tag: usize(0) }; let r = loan_write(o) { |w| f(w, usize(3)) }; assert(r == usize(1)); let Outer { bag, tag } = o; assert(tag == usize(1)); let Bag { items, count } = bag; assert(count == usize(1)); release_heap(items); }, } }
""",
    "write_held_apart": """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn mid(t: ref<write,Bag>) -> usize { grow(t, usize(3)) }
fn outer(t: ref<write,Bag>) -> usize { mid(t) }
fn hold(t: ref<write,Bag>, o: ref<read,Bag>) -> usize { let s = array_span(o@items); outer(t); at(s, usize(3)) }
fn two(b: HeapArray<usize>, c: HeapArray<usize>) -> unit { let x = Bag { items: b, count: usize(0) }; let y = Bag { items: c, count: usize(0) }; let r = loan_write(x) { |w| loan_read(y) { |o| hold(w, o) } }; assert(r == usize(0)); let Bag { items: i, count: j } = x; let Bag { items: k, count: l } = y; release_heap(i); release_heap(k); }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(b) => { match try_heap_array<usize>(usize(4)) { None => { release_heap(b); }, Some(c) => { two(b, c) }, } }, } }
""",
}
# name: (code, program). With 0 in place of 99 the programs in SAFE are right.
WRONG = {
    "result_known": ("SPAN-ELEMENT-BOUNDS", """fn f(n: usize) -> usize { if (n == usize(0)) { usize(0) } else { f(n - usize(1)) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let r = f(usize(3)); let x = loan_read(d) { |p| read(element(array_span(p), r)) }; unit }
"""),
    "result_inside": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, n: usize) -> usize { if (n == usize(0)) { return usize(99); } else { unit }; let r = f(a, n - usize(1)); let x = read(element(a, r)); r }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let r = loan_read(d) { |p| f(array_span(p), usize(1)) }; unit }
"""),
    "ref_kept": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, i: ref<write,usize>, n: usize) -> u8 { if (n == usize(0)) { store(i, usize(99)); return u8(0); } else { unit }; if (read(i) < len(a)) { f(a, i, n - usize(1)); read(element(a, read(i))) } else { u8(0) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let i = usize(0); let r = loan_read(d) { |p| loan_write(i) { |q| f(array_span(p), q, usize(1)) } }; unit }
"""),
    "ref_kept_outer": ("SPAN-ELEMENT-BOUNDS", """fn f(i: ref<write,usize>, n: usize) -> unit { store(i, usize(99)); if (n > usize(0)) { f(i, n - usize(1)) } else { unit } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let i = usize(0); loan_write(i) { |q| f(q, usize(1)) }; let r = loan_read(d) { |p| read(element(array_span(p), i)) }; unit }
"""),
    "mutual_kept": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, i: ref<write,usize>, n: usize) -> u8 { if (read(i) < len(a)) { g(a, i, n); read(element(a, read(i))) } else { u8(0) } }
fn g(a: span<read,u8>, i: ref<write,usize>, n: usize) -> unit { store(i, usize(99)); if (n > usize(0)) { f(a, i, n - usize(1)); unit } else { unit } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let i = usize(0); let r = loan_read(d) { |p| loan_write(i) { |q| f(array_span(p), q, usize(1)) } }; unit }
"""),
    "alias_ref": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, i: ref<write,usize>, j: ref<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; store(i, usize(0)); store(j, usize(99)); if (n > usize(0)) { f(a, i, j, n - usize(1)) } else { read(element(a, read(i))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let i = usize(0); let r = loan_read(d) { |p| loan_write(i) { |q| f(array_span(p), q, q, usize(1)) } }; unit }
"""),
    "alias_rw": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, i: ref<read,usize>, j: ref<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; if (read(i) < len(a)) { unit } else { return u8(0); }; store(j, usize(99)); if (n > usize(0)) { f(a, i, j, n - usize(1)) } else { read(element(a, read(i))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let i = usize(0); let r = loan_read(d) { |p| loan_write(i) { |q| f(array_span(p), q, q, usize(1)) } }; unit }
"""),
    "alias_field": ("SPAN-ELEMENT-BOUNDS", """struct S { x: usize, y: usize }
fn f(a: span<read,u8>, s: ref<write,S>, j: ref<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; store(s@y, usize(0)); store(j, usize(99)); if (n > usize(0)) { f(a, s, j, n - usize(1)) } else { read(element(a, read(s@y))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = S{x:usize(0),y:usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), q, q@y, usize(1)) } }; unit }
"""),
    "alias_field_rev": ("SPAN-ELEMENT-BOUNDS", """struct S { x: usize, y: usize }
fn f(a: span<read,u8>, j: ref<write,usize>, s: ref<write,S>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; store(j, usize(0)); store(s, S{x:usize(0),y:usize(99)}); if (n > usize(0)) { f(a, j, s, n - usize(1)) } else { read(element(a, read(j))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = S{x:usize(0),y:usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), q@y, q, usize(1)) } }; unit }
"""),
    "alias_elem_span": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, t: span<write,usize>, j: ref<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; if (len(t) == usize(0)) { return u8(0); } else { unit }; store(j, usize(0)); store(element(t, usize(0)), usize(99)); if (n > usize(0)) { f(a, t, j, n - usize(1)) } else { read(element(a, read(j))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = Array<usize,2>{usize(0),usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), array_span(q), element(array_span(q), usize(0)), usize(1)) } }; unit }
"""),
    "alias_span_elem": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, t: span<write,usize>, j: ref<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; if (len(t) == usize(0)) { return u8(0); } else { unit }; store(element(t, usize(0)), usize(0)); store(j, usize(99)); if (n > usize(0)) { f(a, t, j, n - usize(1)) } else { read(element(a, read(element(t, usize(0))))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = Array<usize,2>{usize(0),usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), array_span(q), element(array_span(q), usize(0)), usize(1)) } }; unit }
"""),
    "alias_array": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, t: ref<write,Array<usize,2>>, j: ref<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; store(element(array_span(t), usize(1)), usize(0)); store(j, usize(99)); if (n > usize(0)) { f(a, t, j, n - usize(1)) } else { read(element(a, read(element(array_span(t), usize(1))))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = Array<usize,2>{usize(0),usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), q, element(array_span(q), usize(1)), usize(1)) } }; unit }
"""),
    "alias_array_span": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, t: ref<write,Array<usize,2>>, s: span<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; if (len(s) == usize(0)) { return u8(0); } else { unit }; store(element(array_span(t), usize(1)), usize(0)); store(element(s, usize(0)), usize(99)); if (n > usize(0)) { f(a, t, s, n - usize(1)) } else { read(element(a, read(element(array_span(t), usize(1))))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = Array<usize,2>{usize(0),usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), q, subspan(array_span(q), usize(1), usize(1)), usize(1)) } }; unit }
"""),
    "alias_spans": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, t: span<write,usize>, s: span<write,usize>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; if (len(s) == usize(0)) { return u8(0); } else { unit }; if (len(t) == usize(0)) { return u8(0); } else { unit }; store(element(t, usize(0)), usize(0)); store(element(s, usize(0)), usize(99)); if (n > usize(0)) { f(a, t, s, n - usize(1)) } else { read(element(a, read(element(t, usize(0))))) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = Array<usize,2>{usize(0),usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), array_span(q), array_span(q), usize(1)) } }; unit }
"""),
    "alias_two_read": ("SPAN-ELEMENT-BOUNDS", """struct S { x: usize, y: usize }
fn f(a: span<read,u8>, r: ref<read,S>, t: ref<read,S>, w: ref<write,usize>, n: usize) -> u8 { if (read(r@y) < len(a)) { if (read(t@y) < len(a)) { store(w, usize(99)); if (n > usize(0)) { f(a, r, t, w, n - usize(1)) } else { if (read(r@y) == usize(99)) { read(element(a, read(t@y))) } else { u8(0) } } } else { u8(0) } } else { u8(0) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = S{x:usize(0),y:usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(p), q, q, q@y, usize(1)) } }; unit }
"""),
    "ptr_param": ("P11-RECURSIVE-ANALYSIS-PRECISION", """fn f(p: ptr<u8>, n: usize) -> unit { if (n > usize(0)) { f(p, n - usize(1)) } else { unit } }
fn main() -> unit { unit }
"""),
    "heap_param": ("P11-RECURSIVE-ANALYSIS-PRECISION", """fn f(h: HeapArray<u8>, n: usize) -> unit { if (n > usize(0)) { f(h, n - usize(1)) } else { release_heap(h) } }
fn main() -> unit { unit }
"""),
    "arity": ("P3-ARITY", """fn f(n: usize) -> unit { if (n > usize(0)) { f() } else { unit } }
fn main() -> unit { unit }
"""),
    "underflow": ("USIZE-SUBTRACTION-PRECISION", """fn f(n: usize) -> unit { f(n - usize(1)) }
fn main() -> unit { unit }
"""),
    "span_effect": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<write,usize>, d: span<read,u8>, n: usize) -> u8 { if (len(a) == usize(0)) { return u8(0); } else { unit }; if (n == usize(0)) { store(element(a, usize(0)), usize(99)); return u8(0); } else { unit }; if (read(element(a, usize(0))) < len(d)) { f(a, d, n - usize(1)); read(element(d, read(element(a, usize(0))))) } else { u8(0) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = Array<usize,2>{usize(0),usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(array_span(q), array_span(p), usize(1)) } }; unit }
"""),
    "struct_effect": ("SPAN-ELEMENT-BOUNDS", """struct S { x: usize, y: usize }
fn f(s: ref<write,S>, d: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { store(s@y, usize(99)); return u8(0); } else { unit }; if (read(s@y) < len(d)) { f(s, d, n - usize(1)); read(element(d, read(s@y))) } else { u8(0) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = S{x:usize(0),y:usize(0)}; let r = loan_read(d) { |p| loan_write(s) { |q| f(q, array_span(p), usize(1)) } }; unit }
"""),
    "struct_effect_outer": ("SPAN-ELEMENT-BOUNDS", """struct S { x: usize, y: usize }
fn f(s: ref<write,S>, n: usize) -> unit { if (n == usize(0)) { store(s@y, usize(99)); return unit; } else { unit }; f(s, n - usize(1)) }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = S{x:usize(0),y:usize(0)}; loan_write(s) { |q| f(q, usize(1)) }; let r = loan_read(d) { |p| read(element(array_span(p), s@y)) }; unit }
"""),
    "struct_field_outer": ("SPAN-ELEMENT-BOUNDS", """struct S { x: usize, y: usize }
fn f(s: ref<write,usize>, n: usize) -> unit { if (n == usize(0)) { store(s, usize(99)); return unit; } else { unit }; f(s, n - usize(1)) }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let s = S{x:usize(0),y:usize(0)}; loan_write(s) { |q| f(q@y, usize(1)) }; let t = s; let r = loan_read(d) { |p| read(element(array_span(p), t@y)) }; unit }
"""),
    "payload_overlap": ("RECURSIVE-OVERLAP", """fn f(a: span<read,u8>, e: ref<write,Option<usize>>, p: ref<write,usize>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; store(p, usize(0)); store(e, Option<usize>::Some(usize(99))); if (read(p) < len(a)) { f(a, e, p, n - usize(1)) } else { u8(1) } }
fn main() -> unit { let d = Array<u8,1>{u8(1)}; let o = Option<usize>::Some(usize(0)); let r = loan_read(d) { |q| loan_write(o) { |e| match e { None => { u8(0) }, Some(p) => { f(array_span(q), e, p, usize(1)) }, } } }; unit }
"""),
    "alias_sums": ("SPAN-ELEMENT-BOUNDS", """fn f(a: span<read,u8>, e: ref<write,Option<usize>>, g: ref<write,Option<usize>>, n: usize) -> u8 { store(e, Option<usize>::Some(usize(0))); store(g, Option<usize>::Some(usize(99))); if (len(a) == usize(0)) { return u8(0); } else { unit }; if (n > usize(0)) { return f(a, g, e, n - usize(1)); } else { unit }; match e { None => { u8(0) }, Some(i) => { read(element(a, read(i))) }, } }
fn main() -> unit { unit }
"""),
    "payload_live": ("P6-OCCURRENCE-CONFLICT", """fn f(e: ref<write,Option<usize>>, n: usize) -> usize { match e { None => { usize(0) }, Some(i) => { if (n > usize(0)) { f(e, n - usize(1)) } else { read(i) } }, } }
fn main() -> unit { let o = Option<usize>::Some(usize(4)); let r = loan_write(o) { |e| f(e, usize(2)) }; assert(r == usize(4)); unit }
"""),
    "owner_alias_span": ("SPAN-ELEMENT-BOUNDS", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, s: span<write,usize>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; if (usize(0) < len(s)) { unit } else { return u8(0); }; let i = read(t@count); store(element(s, usize(0)), usize(99)); if (usize(0) < len(array_span(t@items))) { unit } else { return u8(0); }; let e = element(array_span(t@items), usize(0)); let v = read(e); if (v < len(g)) { unit } else { return u8(0); }; store(element(s, usize(0)), usize(99)); f(t, s, g, n - usize(1)); read(element(g, read(e))) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, array_span(w@items), array_span(dd), usize(2)) } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_alias_count": ("SPAN-ELEMENT-BOUNDS", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, c: ref<write,usize>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; if (read(t@count) < len(g)) { unit } else { return u8(0); }; store(c, usize(99)); f(t, c, g, n - usize(1)); read(element(g, read(t@count))) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, w@count, array_span(dd), usize(2)) } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_alias_element": ("SPAN-ELEMENT-BOUNDS", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, c: ref<write,usize>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; if (usize(1) < len(array_span(t@items))) { unit } else { return u8(0); }; let e = element(array_span(t@items), usize(1)); if (read(e) < len(g)) { unit } else { return u8(0); }; store(c, usize(99)); f(t, c, g, n - usize(1)); read(element(g, read(e))) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| if (usize(1) < len(array_span(w@items))) { f(w, element(array_span(w@items), usize(1)), array_span(dd), usize(2)); unit } else { unit } } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_node_field": ("SPAN-ELEMENT-BOUNDS", """struct Node { next: usize, value: u32 }
struct Net { nodes: HeapArray<Node>, used: usize }
fn f(o: ref<read,Net>, c: ref<write,usize>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; if (usize(0) < len(array_span(o@nodes))) { unit } else { return u8(0); }; let e = element(array_span(o@nodes), usize(0)); if (read(e@next) < len(g)) { unit } else { return u8(0); }; store(c, usize(99)); f(o, c, g, n - usize(1)); read(element(g, read(e@next))) }
fn main() -> unit { unit }
"""),
    "owner_whole_node": ("SPAN-ELEMENT-BOUNDS", """struct Node { next: usize, value: u32 }
struct Net { nodes: HeapArray<Node>, used: usize }
fn f(o: ref<read,Net>, c: ref<write,Node>, g: span<read,u8>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; if (usize(0) < len(array_span(o@nodes))) { unit } else { return u8(0); }; let e = element(array_span(o@nodes), usize(0)); if (read(e@next) < len(g)) { unit } else { return u8(0); }; store(c, Node { next: usize(99), value: u32(1) }); f(o, c, g, n - usize(1)); read(element(g, read(e@next))) }
fn main() -> unit { unit }
"""),
    "owner_write_through_read": ("P3-TYPE-MISMATCH", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; store(t@count, usize(1)); f(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, usize(2)) } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_release_through_read": ("P3-TYPE-MISMATCH", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; match try_heap_array<usize>(usize(1)) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)) }, }; f(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, usize(2)) } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_caller_fact_lost": ("SPAN-ELEMENT-BOUNDS", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, c: ref<write,usize>, n: usize) -> u8 { store(c, usize(99)); if (n == usize(0)) { return u8(0); } else { unit };  f(t, c, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_read(d) { |dd| loan_write(b) { |w| f(w, w@count, usize(2)) } }; let x = loan_read(d) { |dd| read(element(array_span(dd), b@count)) }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_exchange_held": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, s: span<read,usize>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; f(t, s, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; let d = Array<u8,2>{u8(1),u8(2)}; loan_write(b) { |w| let s = array_span(w@items); match try_heap_array<usize>(usize(1)) { None => { unit }, Some(h) => { release_heap(replace(w@items, h)); f(w, s, usize(2)); unit }, } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "owner_after_release": ("P3-REF-CONFLICT", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<read,Bag>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; f(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_read(b) { |w| let Bag { items, count } = b; release_heap(items); f(w, usize(2)); unit }; }, } }
"""),
    "owner_payload": ("RECURSIVE-OVERLAP", """struct Box { items: HeapArray<Array<usize,2>>, count: usize }
fn f(t: ref<read,Box>, c: ref<write,usize>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; store(c, usize(1)); f(t, c, n - usize(1)) }
fn main() -> unit { unit }
fn cell(b: ref<read,Box>, r: ref<write,Array<usize,2>>) -> unit { f(b, element(array_span(r), usize(0)), usize(1)); unit }
fn g(b: ref<write,Box>) -> unit { if (usize(0) < len(array_span(b@items))) { cell(b, element(array_span(b@items), usize(0))) } else { unit } }
"""),
    "owner_ptr_inside": ("P8-SIGNATURE-PRECISION", """struct P { at: ptr<usize>, memory: Allocation }
fn f(t: ref<read,P>, n: usize) -> u8 { if (n == usize(0)) { return u8(0); } else { unit }; f(t, n - usize(1)) }
fn main() -> unit { unit }
"""),
    "write_held_span": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| let s = array_span(w@items); grow(w, usize(3)); at(s, usize(3)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_element": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| if (usize(2) < len(array_span(w@items))) { let e = element(array_span(w@items), usize(2)); grow(w, usize(3)); read(e); unit } else { unit } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_by_caller": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn twice(t: ref<write,Bag>) -> usize { grow(t, usize(2)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| twice(w); let s = array_span(w@items); twice(w); at(s, usize(3)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_in_cycle": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn f(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return usize(0); } else { unit }; let s = array_span(t@items); g(t, n - usize(1)); at(s, usize(0)) }
fn g(t: ref<write,Bag>, n: usize) -> usize { match try_heap_array<usize>(usize(1)) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; if (n == usize(0)) { return usize(0); } else { unit }; f(t, n - usize(1)) }
fn main() -> unit { unit }
"""),
    "write_span_formal": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn f(t: ref<write,Bag>, s: span<read,usize>, n: usize) -> usize { match try_heap_array<usize>(usize(1)) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; if (n == usize(0)) { return at(s, usize(0)); } else { unit }; f(t, s, n - usize(1)) }
fn main() -> unit { unit }
"""),
    "write_stale_length": ("SPAN-ELEMENT-BOUNDS", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| if (usize(2) < len(array_span(w@items))) { grow(w, usize(3)); read(element(array_span(w@items), usize(2))); unit } else { unit } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_stale_field": ("SPAN-ELEMENT-BOUNDS", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| let z = read(w@count); if (z < len(array_span(w@items))) { grow(w, usize(3)); read(element(array_span(w@items), z)); unit } else { unit } }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_stale_divisor": ("USIZE-DIVISION-NONZERO", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| store(w@count, usize(3)); grow(w, usize(3)); let q = usize(9) / read(w@count); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_read_beside": ("USIZE-DIVISION-ZERO", """struct Bag { items: HeapArray<usize>, count: usize }
fn f(t: ref<write,Bag>, o: ref<read,Bag>, n: usize) -> usize { if (read(o@count) == usize(0)) { return usize(0); } else { unit }; store(t@count, usize(0)); let q = usize(9) / read(o@count); if (n == usize(0)) { q } else { f(t, o, n - usize(1)) } }
fn main() -> unit { unit }
"""),
    "write_two_owners_cycle": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn f(t: ref<write,Bag>, o: ref<write,Bag>, n: usize) -> usize { let s = array_span(o@items); match try_heap_array<usize>(usize(1)) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; if (n == usize(0)) { return at(s, usize(0)); } else { unit }; f(t, o, n - usize(1)) }
fn g(t: ref<write,Bag>, o: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { f(t, o, n) } else { g(o, t, n - usize(1)) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| g(w, w, usize(2)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_far_out": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn mid(t: ref<write,Bag>) -> usize { grow(t, usize(3)) }
fn outer(t: ref<write,Bag>) -> usize { mid(t) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| let s = array_span(w@items); outer(w); at(s, usize(3)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_by_formal": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn mid(t: ref<write,Bag>) -> usize { grow(t, usize(3)) }
fn outer(t: ref<write,Bag>) -> usize { mid(t) }
fn hold(t: ref<write,Bag>) -> usize { let s = array_span(t@items); outer(t); at(s, usize(3)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| hold(w); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_as_argument": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn mid(t: ref<write,Bag>) -> usize { grow(t, usize(3)) }
fn outer(t: ref<write,Bag>) -> usize { mid(t) }
fn hold(t: ref<write,Bag>, s: span<read,usize>) -> usize { outer(t); at(s, usize(3)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| hold(w, array_span(w@items)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_out_of_block": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| let s = array_span(w@items); let z = usize(1); loan_read(z) { |y| grow(w, usize(3)); unit }; at(s, usize(3)); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_by_read_ref": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn grow(t: ref<write,Bag>, n: usize) -> usize { if (n == usize(0)) { return read(t@count); } else { unit }; match try_heap_array<usize>(n) { None => { unit }, Some(h) => { release_heap(replace(t@items, h)); }, }; store(t@count, n); grow(t, n - usize(1)) }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn mid(t: ref<write,Bag>) -> usize { grow(t, usize(3)) }
fn outer(t: ref<write,Bag>) -> usize { mid(t) }
fn hold(t: ref<write,Bag>, o: ref<read,Bag>) -> usize { let s = array_span(o@items); outer(t); at(s, usize(3)) }
fn main() -> unit { match try_heap_array<usize>(usize(4)) { None => { unit }, Some(h) => { let b = Bag { items: h, count: usize(0) }; loan_write(b) { |w| hold(w, w); unit }; let Bag { items, count } = b; release_heap(items); }, } }
"""),
    "write_held_by_read_ref_in_cycle": ("HEAP-ARRAY-IN-USE", """struct Bag { items: HeapArray<usize>, count: usize }
fn at(s: span<read,usize>, i: usize) -> usize { if (i < len(s)) { read(element(s, i)) } else { usize(7) } }
fn f(t: ref<write,Bag>, o: ref<read,Bag>, n: usize) -> usize { if (n == usize(0)) { return usize(0); } else { unit }; let s = array_span(o@items); f(t, o, n - usize(1)); at(s, usize(3)) }
fn main() -> unit { unit }
"""),
}
SAFE = ("alias_field", "alias_field_rev", "alias_ref", "alias_rw", "alias_sums", "alias_two_read")
# Each program calls itself DEPTH times, and keeps something to do after the call. The call stands in other places too:
# what passes the end of the stack has to find it there. An optimizer may make a loop of some of them. A loop needs no
# more stack and never stops here, so these are built with -O0.
DEEP = {
    "plain": "fn f(n: usize) -> m32 { if (n == usize(0)) { m32(0) } else { let r = g(n - usize(1)); r + m32(1) } }\n"
             "fn g(n: usize) -> m32 { if (n == usize(0)) { m32(0) } else { let r = f(n - usize(1)); r + m32(1) } }\n",
    "match": "fn f(n: usize) -> m32 { let w = if (n == usize(0)) { Option<usize>::None } else { "
             "Option<usize>::Some(n - usize(1)) }; let r = match w { None => { m32(0) }, Some(k) => { let s = f(k); "
             "s + m32(1) }, }; r }\n",
    "loan": "fn f(n: usize) -> m32 { let x = m32(1); if (n == usize(0)) { return m32(0); } else { unit }; "
            "loan_write(x) { |p| let r = f(n - usize(1)); store(p, r + m32(1)); unit }; x }\n",
    "loop": "fn f(n: usize) -> m32 { if (n == usize(0)) { return m32(0); } else { unit }; let m = n - usize(1); "
            "let r = loop (i = usize(0)) { if (i < usize(1)) { let s = f(m); if (s == m32(0)) { break m32(1); } else { "
            "break s + m32(1); } } else { break m32(9); } }; r }\n",
}
MAIN = "fn main() -> unit { let r = f(usize(DEPTH)); assert(r == m32(DEPTH)); unit }\n"
# One call takes 16 KiB, twice the limit of its test. An optimizer may do without the arrays.
WIDE = ("fn block(n: usize) -> Array<usize,512> { Array<usize,512>{" + ", ".join(["n"] * 512) + "} }\n"
        "fn f(n: usize) -> m32 { " + "".join(f"let a{i} = block(n); " for i in range(4)) +
        "let r = if (n == usize(0)) { m32(0) } else { let s = f(n - usize(1)); s + m32(1) }; " +
        "".join(f"let v{i} = loan_read(a{i}) {{ |z| read(element(array_span(z), usize(511))) }}; assert(v{i} == n); "
                for i in range(4)) + "r }\n" + MAIN)
# All bodies together have more values than one entry may have.
LARGE = "".join(f"fn f{i}(n: usize) -> m32 {{ let a0 = m32({i}); " +
                "".join(f"let a{j} = a{j - 1} + m32(1); " for j in range(1, 300)) +
                f"if (n == usize(0)) {{ a299 }} else {{ f{(i + 1) % 20}(n - usize(1)) }} }}\n" for i in range(20)
                ) + "fn main() -> unit { let r = f0(usize(3)); assert(r == m32(302)); unit }\n"
THREADS = """#include <pthread.h>
int nl_main(void);
static void *work(void *p) { (void)p; (void)nl_main(); return 0; }
int main(void)
{
    pthread_t t[4];
    pthread_attr_t a;
    if (pthread_attr_init(&a) || pthread_attr_setstacksize(&a, 2u << 20))
        return 2;
    for (int i = 0; i < 4; ++i)
        if (pthread_create(&t[i], &a, work, 0))
            return 2;
    for (int i = 0; i < 4; ++i)
        pthread_join(t[i], 0);
    return 0;
}
"""
# Ordinary functions lead from each cycle to the next one. All of them together have one limit.
CHAIN = "".join(
    f"fn f{i}(n: usize) -> m32 {{ if (n == usize(0)) {{ let r = {f'p{i + 1}()' if i < 11 else 'm32(0)'}; r }} else {{ "
    f"let s = f{i}(n - usize(1)); s + m32(1) }} }}\nfn p{i}() -> m32 {{ let r = f{i}(usize(DEPTH)); r }}\n"
    for i in range(12)) + "fn main() -> unit { let r = p0(); assert(r == m32(TOTAL)); unit }\n"
# The call of the cycle is in an arm that is never entered.
UNUSED = """fn f(n: usize) -> usize { if (n == usize(0)) { n } else { let r = f(n - usize(1)); r } }
fn once(a: bool) -> usize { if (a) { f(usize(3)) } else { usize(1) } }
fn main() -> unit { let r = once(false); assert(r == usize(1)); unit }
"""
LIBRARY = """#include <stdlib.h>
#include "deep.h"
int main(int count, char **words) { (void)count; return again(strtoull(words[1], 0, 10)) != 7; }
"""

# These never return, so they stop at the limit. Earlier tests expected p1579 and nested_u8 to be refused.
ENDLESS = {
    "p1579": (Path(__file__).resolve().parents[1] / "p1579/source/recursive-call.nl").read_text(),
    "main": "fn main() -> unit { let r = go(usize(3)); unit }\nfn go(n: usize) -> usize { main(); n }\n",
    "nested_u8": "fn echo(x:u8)->u8{echo(x)} fn main()->unit{echo(u8(9));unit}\n",
}
# It never returns, whatever an optimizer makes of it. A failed assertion would show that it did.
SPIN = """fn spin(n: usize) -> usize { let r = spin(n); r }
fn main() -> unit { let r = spin(usize(3)); assert(r < usize(0)); unit }
"""


def main():
    compiler, host, sanitizer = sys.argv[1:]
    flags = ["-std=c17", "-O1", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
    if sanitizer != "none":
        flags += [f"-fsanitize={sanitizer}", "-Wno-tautological-compare"]

    def run(root, name, text, defines=(), driver=None, seconds=60):
        source, c, program = (root / f"{name}{suffix}" for suffix in (".nl", ".c", ""))
        source.write_text(text)
        check = subprocess.run([compiler, "--check", source], capture_output=True, text=True, timeout=180)
        made = subprocess.run([compiler, source], capture_output=True, text=True, timeout=180)
        if check.returncode or made.returncode:
            return f"{name}: refused {check.returncode} {made.returncode} {check.stderr}{made.stderr}"
        c.write_text(made.stdout)
        if driver:
            part = root / f"{name}.o"
            subprocess.run([host, *flags, *defines, c, "-o", part], check=True, timeout=120)
            subprocess.run([host, *flags, driver, part, "-pthread", "-o", program], check=True, timeout=120)
        else:
            subprocess.run([host, *flags, *defines, c, "-o", program], check=True, timeout=120)
        return subprocess.run([program], capture_output=True, text=True, timeout=seconds)

    def right(case):
        done = run(root, *case)
        return "" if not isinstance(done, str) and done.returncode == 0 else f"{case[0]}: {done}"

    def wrong(case):
        name, (code, text) = case
        source = root / f"wrong-{name}.nl"
        source.write_text(text)
        done = subprocess.run([compiler, "--check", source], capture_output=True, text=True, timeout=180)
        found = re.findall(r"error\(\w+\)\[([^]]+)\]", done.stderr)
        return "" if done.returncode == 3 and found == [code] else f"{name}: {done}"

    with TemporaryDirectory(prefix="newlang-recursion-") as temporary, ThreadPoolExecutor(2) as pool:
        root = Path(temporary)
        safe = [(f"safe-{name}", WRONG[name][1].replace("usize(99)", "usize(0)")) for name in SAFE]
        failures = [f for f in (*pool.map(right, part([*RIGHT.items(), *safe])),
                                *pool.map(wrong, part(WRONG.items()))) if f]
        mine = turns()

        def stops(name, done, expected):
            if expected is None and not isinstance(done, str):  # both are right, but a crash is not
                expected = done.returncode != 0
            if isinstance(done, str) or (done.returncode != 0) != expected or (
                    "recursion limit" in done.stderr) != expected:
                failures.append(f"{name}: {done}")

        for name, text in DEEP.items():
            for depth, limit, expected in ((100, None, False), (10000000, None, True), (100, 256, True)):
                if not mine():
                    continue
                defines = ["-O0", *([f"-DNEWLANG_RECURSION_STACK={limit}"] if limit else [])]
                stops(f"{name} {depth} {limit}", run(root, name, (text + MAIN).replace("DEPTH", str(depth)), defines),
                      expected)
        for level in ("-O0", "-O2"):
            for depth, limit, expected in ((20, 1048576, False), (1, 8192, True), (10000, 1048576, True)):
                if not mine():
                    continue
                stops(f"wide {level} {depth} {limit}",
                      run(root, "wide", WIDE.replace("DEPTH", str(depth)),
                          [level, f"-DNEWLANG_RECURSION_STACK={limit}"]),
                      None if expected and level == "-O2" else expected)
        # These take the longest. No run of seven takes two of them.
        if mine():
            stops("large", run(root, "large", LARGE), False)
        for depth, limit, expected in ((20, None, False), (100, 32768, True), (3000, None, True)):
            if not mine():
                continue
            defines = ["-O0", *([f"-DNEWLANG_RECURSION_STACK={limit}"] if limit else [])]
            text = CHAIN.replace("DEPTH", str(depth)).replace("TOTAL", str(12 * depth))
            stops(f"chain {depth} {limit}", run(root, "chain", text, defines), expected)
        if mine():
            stops("unused", run(root, "unused", UNUSED), False)
        driver = root / "threads.c"
        driver.write_text(THREADS)
        for depth, expected in ((100, False), (10000000, True)):
            if not mine():
                continue
            text = (DEEP["plain"] + MAIN).replace("DEPTH", str(depth))
            stops(f"threads {depth}", run(root, "threaded", text, ["-O0", "-Dmain=nl_main", "-c"], driver), expected)
        (root / "deep.nl").write_text(
            "export(c) fn again(n: usize) -> usize { if (n == usize(0)) { usize(7) } else { let r = again(n - usize(1)); "
            "if (r == usize(7)) { r } else { usize(8) } } }\n")
        (root / "use.c").write_text(LIBRARY)
        subprocess.run([compiler, "--emit-c-library", root / "deep", root / "deep.nl"], check=True, timeout=60)
        subprocess.run([host, *flags, "-O0", root / "deep.c", root / "use.c", "-o", root / "use"], check=True, timeout=120)
        if "stack" in (root / "deep.h").read_text().lower():
            failures.append("the header shows the limit")
        for depth, expected in ((100, False), (10000000, True)):
            stops(f"library {depth}", subprocess.run([root / "use", str(depth)], capture_output=True, text=True,
                                                     timeout=60), expected)
        for level in ("-O0", "-O1", "-O2", "-O3"):
            if not mine():
                continue
            try:
                done = run(root, "spin", SPIN, [level, "-Wno-infinite-recursion"], seconds=2)
            except subprocess.TimeoutExpired as spinning:
                if spinning.cmd != [root / "spin"]:
                    raise
            else:
                stops(f"spin {level}", done, True)
        for case in part(ENDLESS.items()):
            done = run(root, *case, ["-O0", "-Wno-infinite-recursion"])
            if isinstance(done, str) or done.returncode == 0 or "recursion limit" not in done.stderr:
                failures.append(f"{case[0]}: {done}")
    if failures:
        raise SystemExit("\n".join(failures))
    print(f"RECURSION right={len(RIGHT) + len(SAFE)} wrong={len(WRONG)} deep={3 * len(DEEP) + 15} endless={len(ENDLESS) + 1}")


if __name__ == "__main__":
    main()
