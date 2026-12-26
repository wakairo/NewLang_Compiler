struct Node { v: u16, back: Option<ptr<Node>>, on: bool, next: Option<ptr<Node>> }
fn main() -> unit { match try_allocate_one<Node>() { None => {  unit }, Some(g) => {
let OneBacking { allocation, raw } = g; let a0 = allocation; let s0 = into_slot<Node>(raw); let d = lifetime_domain(); let p0 = loan_read(d) { |s| initialize(s0, Node { v: u16(100), back: Option<ptr<Node>>::None, on: true, next: Option<ptr<Node>>::None }, s) };
let l = loan_read(d) { |s| let t = u8(1) + u16(1); let r = ref_from_ptr(read, p0, s); read(r@next) }; match l { None => {  unit }, Some(q) => { let v = loan_read(d) { |s| let t = u8(1) + u16(1); let r = ref_from_ptr(read, q, s); read(r@v) }; assert(v == u16(1)); unit }, };
let e0 = loan_exclusive_read(d) { |z| destroy(p0, z) }; let r0 = erase_slot<Node>(e0); deallocate(a0, r0); finalize_domain(d); unit }, } }
