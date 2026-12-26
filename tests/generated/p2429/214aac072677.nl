struct Node { v: u16, back: Option<ptr<Node>>, on: bool, next: Option<ptr<Node>> }
fn main() -> unit { match try_allocate_one<Node>() { None => {  unit }, Some(g) => {
let OneBacking { allocation, raw } = g; let a0 = allocation; let s0 = into_slot<Node>(raw); let d = lifetime_domain(); let p0 = loan_read(d) { |s| initialize(s0, Node { v: u16(100), back: Option<ptr<Node>>::None, on: true, next: Option<ptr<Node>>::None }, s) };
match try_allocate_one<Node>() { None => { let e0 = loan_exclusive_read(d) { |z| destroy(p0, z) }; let r0 = erase_slot<Node>(e0); deallocate(a0, r0); finalize_domain(d); unit }, Some(g) => {
let OneBacking { allocation, raw } = g; let a1 = allocation; let s1 = into_slot<Node>(raw); let p1 = loan_read(d) { |s| initialize(s1, Node { v: u16(200), back: Option<ptr<Node>>::None, on: true, next: Option<ptr<Node>>::None }, s) };
let e1 = loan_exclusive_read(d) { |z| destroy(p1, z) }; let r1 = erase_slot<Node>(e1); deallocate(a1, r1);  loop (i = usize(0), l = Option<ptr<Node>>::None) { if (i < usize(2)) { match l { None => { unit }, Some(q) => { let v = loan_read(d) { |s| let r = ref_from_ptr(read, q, s); read(r@v) }; assert(v == u16(1)); unit }, };
 continue(i + usize(1), Option<ptr<Node>>::Some(p1)); } else { break unit; } };
let e0 = loan_exclusive_read(d) { |z| destroy(p0, z) }; let r0 = erase_slot<Node>(e0); deallocate(a0, r0); finalize_domain(d); unit }, } }, } }
