struct One { a: u8, }
struct Wide { a: usize, }
struct Flag { a: bool, }
struct Pair { a: u8, b: u8, }
struct Mixed { a: u16, b: u8, }
struct Three { a: u8, b: u8, c: u8, }

fn one() -> u8 { let p = One { a: u8(1) }; p@a }
fn one_ignored() -> u8 { let p = One { a: u8(1) }; let x = p@a; u8(9) }
fn one_copied() -> u8 { let p = One { a: u8(3) }; let q = p; q@a }
fn one_written() -> u8 {
    let p = One { a: u8(1) };
    loan_write(p@a) { |w| store(w, u8(4)) };
    p@a
}
fn one_unit() -> unit { let p = One { a: u8(1) }; let x = p@a; unit }
fn wide() -> usize { let p = Wide { a: usize(300) }; p@a }
fn wide_ignored() -> u8 { let p = Wide { a: usize(300) }; let x = p@a; u8(0) }
fn flag() -> u8 { let p = Flag { a: true }; if (p@a) { u8(5) } else { u8(6) } }
fn pair() -> u8 { let p = Pair { a: u8(1), b: u8(7) }; p@b }
fn mixed() -> u8 { let p = Mixed { a: u16(300), b: u8(8) }; p@b }
fn mixed_first() -> u16 { let p = Mixed { a: u16(300), b: u8(8) }; p@a }
fn three() -> u8 { let p = Three { a: u8(1), b: u8(2), c: u8(3) }; p@c }
fn both() -> u8 {
    let p = Pair { a: u8(1), b: u8(2) };
    let q = One { a: u8(10) };
    loan_write(p@b) { |w| store(w, u8(255)) };
    p@b
}

fn main() -> unit {
    let a = one(); assert(a == u8(1));
    let b = one_ignored(); assert(b == u8(9));
    let c = one_copied(); assert(c == u8(3));
    let d = one_written(); assert(d == u8(4));
    one_unit();
    let e = wide(); assert(e == usize(300));
    let f = wide_ignored(); assert(f == u8(0));
    let g = flag(); assert(g == u8(5));
    let h = pair(); assert(h == u8(7));
    let i = mixed(); assert(i == u8(8));
    let j = mixed_first(); assert(j == u16(300));
    let k = three(); assert(k == u8(3));
    let l = both(); assert(l == u8(255));
    unit
}
