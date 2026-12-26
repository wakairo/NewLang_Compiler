sum Two { A, B }
sum Three { C, D, E }
sum Level { Empty, Full(u8) }
struct Pair { left: u8, right: u8 }
fn run(first: bool, second: bool, side: Two) -> u8 {
    match try_allocate_one<u8>() { None => { u8(0) }, Some(grant) => { if (first) { let OneBacking { allocation, raw } = grant; deallocate(allocation, raw); u8(1) } else { u8(2) } }, }
}
fn main() -> unit {
    let result0 = run(true, false, Two::A);
    let result1 = run(false, true, Two::B);
    unit
}
