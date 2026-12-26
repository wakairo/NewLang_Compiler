fn main() -> unit { let p = { let cell = usize(7); loan_write(cell) { |w| ptr_from_ref(w) } }; loan_read_ptr(p) { |r| unit }; unit }
