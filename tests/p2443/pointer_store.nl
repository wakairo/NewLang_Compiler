fn f(ys: ref<write, Array<u8, 3>>, x: usize, n: usize, v: u8) -> u8 {
  let ys_ = array_span(ys);
  if (x == usize(2)) { store(element(ys_, x), u8(0)); } else { unit };
  loop (i = usize(0), w = v) { if (i < n) { continue(i + usize(1), if (w < u8(100)) { u8(7) } else { if (w < u8(200)) { w / u8(3) } else { u8(90) } }); } else { break w; } } }
fn main() -> unit {
let y0 = Array<u8, 3>{u8(4), u8(5), u8(6)}; let r0 = loan_write(y0) { |b| f(b, usize(2), usize(5), u8(3)) }; assert(r0 == u8(7)); let z0 = loan_read(y0) { |a| read(element(array_span(a), usize(2))) }; assert(z0 == u8(0));
let y1 = Array<u8, 3>{u8(4), u8(5), u8(6)}; let r1 = loan_write(y1) { |b| f(b, usize(1), usize(12), u8(43)) }; assert(r1 == u8(7)); let z1 = loan_read(y1) { |a| read(element(array_span(a), usize(2))) }; assert(z1 == u8(6));
let y2 = Array<u8, 3>{u8(4), u8(5), u8(6)}; let r2 = loan_write(y2) { |b| f(b, usize(2), usize(19), u8(83)) }; assert(r2 == u8(7)); let z2 = loan_read(y2) { |a| read(element(array_span(a), usize(2))) }; assert(z2 == u8(0));
let y3 = Array<u8, 3>{u8(4), u8(5), u8(6)}; let r3 = loan_write(y3) { |b| f(b, usize(1), usize(26), u8(123)) }; assert(r3 == u8(7)); let z3 = loan_read(y3) { |a| read(element(array_span(a), usize(2))) }; assert(z3 == u8(6));
let y4 = Array<u8, 3>{u8(4), u8(5), u8(6)}; let r4 = loan_write(y4) { |b| f(b, usize(2), usize(33), u8(163)) }; assert(r4 == u8(7)); let z4 = loan_read(y4) { |a| read(element(array_span(a), usize(2))) }; assert(z4 == u8(0));
let y5 = Array<u8, 3>{u8(4), u8(5), u8(6)}; let r5 = loan_write(y5) { |b| f(b, usize(1), usize(40), u8(203)) }; assert(r5 == u8(7)); let z5 = loan_read(y5) { |a| read(element(array_span(a), usize(2))) }; assert(z5 == u8(6));
unit }
