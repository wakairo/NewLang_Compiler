sum Two { A, B }
sum Three { C, D, E }
sum Level { Empty, Full(u8) }
struct Pair { left: u8, right: u8 }
fn run(target: ref<write,u8>) -> u8 {
    match try_allocate_one<u8>() { None => { u8(0) }, Some(grant) => { let OneBacking { allocation, raw } = grant; store(target, u8(5)); u8(4) }, }
}
fn main() -> unit {
    let outside = u8(1);
    let result = loan_write(outside) { |w| run(w) };
    unit
}
