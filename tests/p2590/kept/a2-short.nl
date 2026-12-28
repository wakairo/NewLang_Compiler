fn step2(a: usize) -> usize { if (a > usize(0)) { a - usize(1) } else { a } }
fn f(x: usize, g0: usize) -> u8 {
    if (x < usize(8)) {
        if (g0 <= x) {
        let v0 = x - g0;
        let v1 = loop (i1 = usize(0)) { if (i1 < v0) { continue(i1 + usize(1)); } else { break i1; } };
        let v2 = step2(v1);
        u8(usize(6) - v2) } else { u8(2) }
    } else { u8(4) }
}
fn main() -> unit { let m2 = f(usize(7), usize(0)); assert(m2 == u8(0)); unit }
