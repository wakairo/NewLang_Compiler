struct Pair { a: u8, b: u8 }
sum Way { A, B(u8) }
fn walk(w: ref<write, Way>, k: usize) -> Pair {
    let s = Pair { a: u8(1), b: u8(2) };
    loop (i = usize(0), t = Way::A) {
        if (i < k) {
            loan_write(s@a) { |r| store(r, u8(7)) };
            let old = replace(w, t);
            continue(i + usize(1), old);
        } else { return s; }
    }
}
fn main() -> unit {
    let w = Way::B(u8(5));
    let s = loan_write(w) { |r| walk(r, usize(1)) };
    let a = s@a;
    assert(a == u8(7));
    unit
}
