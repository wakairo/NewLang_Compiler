fn run(k: usize, x: u8) -> unit {  loop (i = usize(0)) { if (i < k) { let r = loop (j = usize(0)) { if (j < usize(2)) { continue(j + usize(1)); } else { break unit; } };continue(i + usize(1)); } else { break unit; } }; unit }
fn main() -> unit { run(usize(3), u8(1)); unit }
