struct Node { p: u8, q: u8 }
fn f(n: usize) -> unit { match try_allocate_one<Node>() { None => { unit }, Some(g) => {
  let OneBacking { allocation, raw } = g; let a = allocation; let v = into_slot<Node>(raw); let d = lifetime_domain();
  let p = loan_read(d) { |s| initialize(v, Node { p: u8(1), q: u8(2) }, s) };
  loop (i = usize(0), old = p) { if (i < n) { match try_allocate_one<Node>() { None => { continue(i + usize(1), old); },
    Some(h) => {
      let OneBacking { allocation, raw } = h; let b = allocation; let w = into_slot<Node>(raw);
      let q = loan_read(d) { |s| initialize(w, Node { p: u8(3), q: u8(4) }, s) }; 
      let e = loan_exclusive_read(d) { |z| destroy(q, z) }; let m = erase_slot<Node>(e); deallocate(b, m);
      continue(i + usize(1), q); }, } } else { break unit; } };
  let e = loan_exclusive_read(d) { |z| destroy(p, z) }; let m = erase_slot<Node>(e); deallocate(a, m);
  finalize_domain(d); unit }, } }
fn main() -> unit { f(usize(2)); unit }
