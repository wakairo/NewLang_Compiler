sum Two { A, B }
sum Three { C, D, E }
sum Level { Empty, Full(u8) }
struct Pair { left: u8, right: u8 }
fn run(first: bool, second: bool, side: Two) -> u8 {
    match try_allocate_one<u8>() { None => { u8(0) }, Some(grant) => { let OneBacking { allocation, raw } = grant; let seen = if (first) { deallocate(allocation, raw); u8(1) } else { deallocate(allocation, raw); u8(2) }; deallocate(allocation, raw); seen }, }
}
fn main() -> unit {
    let result0 = run(true, false, Two::A);
    let result1 = run(false, true, Two::B);
    unit
}
