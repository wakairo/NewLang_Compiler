struct A { v: u8 }
struct B { v: u8 }
fn main() -> unit {
    let mismatch = if (usize(2) < usize(3)) { A { v: u8(7) } } else { B { v: u8(7) } };
    unit
}
