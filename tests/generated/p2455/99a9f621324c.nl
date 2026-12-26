fn main() -> unit { let p = u8(3); let q = u8(9); let swap = u8(1); loan_write(p) { |a| loan_write(q) { |b| swap(a, b) } }; unit }
