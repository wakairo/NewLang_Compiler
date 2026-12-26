sum Two { A, B }
sum Three { C, D, E }
sum Level { Empty, Full(u8) }
struct Pair { left: u8, right: u8 }
fn run(first: bool, second: bool, side: Two) -> u8 {
    let held = u8(5); match side { A => { unit }, B => { loan_write(held) { |w| store(w, u8(250)) }; unit }, }; let more = held + u8(10); more
}
fn main() -> unit {
    let result0 = run(true, false, Two::A);
    let result1 = run(false, true, Two::B);
    unit
}
