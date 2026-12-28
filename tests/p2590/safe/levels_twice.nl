fn f000(s: span<read,u8>, n: usize) -> u8 { let a = f001(s, n); let b = f001(s, n + usize(0)); if (a < b) { a } else { b } }
fn f001(s: span<read,u8>, n: usize) -> u8 { let a = f002(s, n); let b = f002(s, n + usize(0)); if (a < b) { a } else { b } }
fn f002(s: span<read,u8>, n: usize) -> u8 { let a = f003(s, n); let b = f003(s, n + usize(0)); if (a < b) { a } else { b } }
fn f003(s: span<read,u8>, n: usize) -> u8 { let a = f004(s, n); let b = f004(s, n + usize(0)); if (a < b) { a } else { b } }
fn f004(s: span<read,u8>, n: usize) -> u8 { let a = f005(s, n); let b = f005(s, n + usize(0)); if (a < b) { a } else { b } }
fn f005(s: span<read,u8>, n: usize) -> u8 { let a = f006(s, n); let b = f006(s, n + usize(0)); if (a < b) { a } else { b } }
fn f006(s: span<read,u8>, n: usize) -> u8 { let a = f007(s, n); let b = f007(s, n + usize(0)); if (a < b) { a } else { b } }
fn f007(s: span<read,u8>, n: usize) -> u8 { let a = f008(s, n); let b = f008(s, n + usize(0)); if (a < b) { a } else { b } }
fn f008(s: span<read,u8>, n: usize) -> u8 { let a = f009(s, n); let b = f009(s, n + usize(0)); if (a < b) { a } else { b } }
fn f009(s: span<read,u8>, n: usize) -> u8 { let a = zz(s, n); let b = zz(s, n + usize(0)); if (a < b) { a } else { b } }
fn zz(s: span<read,u8>, n: usize) -> u8 {
    let stop = least(n, len(s));
    loop (i = usize(0)) { if (i < stop) { if (read(element(s, i)) == u8(3)) { break u8(1); } else { continue(i + usize(1)); } } else { break u8(0); } }
}
fn least(a: usize, b: usize) -> usize { if (a < b) { return a; } else { return b; } }
fn main() -> unit {
    let a = Array<u8,3>{u8(7), u8(3), u8(9)};
    let got = loan_read(a) { |r| f000(array_span(r), usize(9)) };
    assert(got == u8(1));
    unit
}
