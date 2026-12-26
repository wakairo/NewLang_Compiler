fn main() -> unit { let p = u8(3); let q = u8(9); loan_write(p) { |a| loan_read(q) { |b| swap(a, b) } }; unit }
