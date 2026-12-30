struct Cell { v: u8, w: u8 }
struct Own { p: ptr<Cell>, a: Allocation, d: LifetimeDomain }
sum T { No, Held(Own) }
fn put(s: ref<write,T>, o: Own) -> T { replace(s, T::Held(o)) }
fn main() -> unit { match try_allocate_one<Cell>() { None => { unit }, Some(g) => { let OneBacking { allocation, raw } = g; let e = into_slot<Cell>(raw); let d = lifetime_domain(); let p = loan_read(d) { |s| initialize(e, Cell { v: u8(1), w: u8(2) }, s) };let t = T::No; let o = Own { p: p, a: allocation, d: d }; let old = loan_write(t) { |w| put(w, o) }; match old { No => { unit }, Held(o3) => { let Own { p: q3, a: a3, d: d3 } = o3; let e3 = loan_exclusive_read(d3) { |z| destroy(q3, z) }; let r3 = erase_slot<Cell>(e3); finalize_domain(d3); deallocate(a3, r3) }, }; match t { No => { unit }, Held(o4) => { let Own { p: q4, a: a4, d: d4 } = o4; let e4 = loan_exclusive_read(d4) { |z| destroy(q4, z) }; let r4 = erase_slot<Cell>(e4); finalize_domain(d4); deallocate(a4, r4) }, }; unit }, } }
