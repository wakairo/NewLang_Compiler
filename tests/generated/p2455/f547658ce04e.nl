struct Node { p: u8, q: usize }
fn main() -> unit { let t = u8(0); match try_allocate_one<Node>() { None => { unit }, Some(g) => {
let OneBacking { allocation, raw } = g; let d = lifetime_domain(); let s0 = into_slot<Node>(raw);
let p = loan_read(d) { |s| initialize(s0, Node { p: u8(3), q: usize(4) }, s) }; loop (i = usize(0)) { if (i < usize(2)) { let e = loan_exclusive_read(d) { |z| let (old, empty) = take(p, z);  empty }; let r = erase_slot<Node>(e); deallocate(allocation, r); finalize_domain(d); continue(i + usize(1)); } else { let e = loan_exclusive_read(d) { |z| let (old, empty) = take(p, z);  empty }; let r = erase_slot<Node>(e); deallocate(allocation, r); finalize_domain(d); break unit; } }; unit }, }; unit }
