fn run(k: usize, x: u8) -> unit { let xs = Array<u8, 2>{u8(1), u8(2)};let j = usize(0); loop (i = usize(0)) { if (i < k) { let v = loan_read(xs) { |r| read(element(array_span(r), j)) };loan_write(j) { |r| store(r, usize(5)) };continue(i + usize(1)); } else { break unit; } }; unit }
fn main() -> unit { run(usize(3), u8(1)); unit }
