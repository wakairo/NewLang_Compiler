struct Node { next: Option<ptr<Node>>, payload: u8, }
fn run(k: usize, x: u8) -> unit { let head = Node { next: Option<ptr<Node>>::None, payload: u8(1) }; loop (i = usize(0)) { if (i < k) { let t = Node { next: Option<ptr<Node>>::None, payload: u8(2) }; let p = loan_read(t) { |r| ptr_from_ref(r) }; let old = loan_write(head@next) { |r| replace(r, Option<ptr<Node>>::Some(p)) };continue(i + usize(1)); } else { break unit; } }; let seen = head@next; match seen { None => { unit }, Some(q) => { loan_read_ptr(q) { |r| unit } }, }; }
fn main() -> unit { run(usize(3), u8(1)); unit }
