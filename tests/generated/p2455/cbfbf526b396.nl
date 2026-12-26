struct Node { next: Option<ptr<Node>>, payload: u8 }
fn main() -> unit { let m = Node { next: Option<ptr<Node>>::None, payload: u8(22) };
let p = loan_read(m) { |r| ptr_from_ref(r) }; let l = Node { next: Option<ptr<Node>>::Some(p), payload: u8(11) };
let c = u8(1); loop (i = usize(0)) { if (i < usize(3)) { let z = u8(9) / c; loan_write(c) { |w| store(w, u8(0)) }; continue(i + usize(1)); } else { break unit; } }; unit }
