fn run(k: usize, x: u8) -> unit { let xs = Array<u8, 2>{u8(1), u8(2)}; loop (i = usize(0), a = xs) { if (i < k) { continue(i + usize(1), a); } else { break unit; } }; unit }
fn main() -> unit { run(usize(3), u8(1)); unit }
