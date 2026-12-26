fn run(x: usize) -> usize { let t = Array<u8,4>{u8(0), u8(1), u8(2), u8(3)}; let i = if (x == usize(2)) { x } else { usize(3) }; let j = i; loan_read(t) { |r| len(subspan(array_span(r), j, usize(2))) } }
fn main() -> unit { unit }
