struct Pair { a: u8, b: u8 }
sum Way { A, B(u8), C(Pair) }
struct State { a: u8, b: u8, n: u8 }
fn seen(w: Way) -> u8 { match w { A => { u8(100) }, B(v) => { v }, C(p) => { let z = p@b; z } } }
fn main() -> unit { let w = Way::B(u8(1)); loan_write(w) { |m| match m { A => { unit }, B(v) => {  loop (i = usize(0)) { if (i < usize(3)) { store(m, Way::B(u8(2))); continue(i + usize(1)); } else { break unit; } }; store(v, u8(7)); unit }, C(p) => { unit }, } }; unit }
