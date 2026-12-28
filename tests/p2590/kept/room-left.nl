fn f(s: span<read,usize>, n: usize, t: span<read,usize>, q: usize, x: usize) -> usize {
 if (n <= len(s)) {
 let r = loop (p = usize(0), n = n) {
 if (n > usize(0)) {
 let e = read(element(s, p));
 continue(p + usize(1), n - usize(1));
 }
 else { break p;
 } };
 r }
 else { usize(91) } }
fn main() -> unit {
 let a = Array<usize,6>{usize(11), usize(12), usize(13), usize(16), usize(15), usize(17)};
 let b = Array<usize,6>{usize(17), usize(16), usize(15), usize(14), usize(13), usize(11)};
 let c = Array<usize,8>{usize(1), usize(2), usize(3), usize(4), usize(5), usize(6), usize(7), usize(8)};
 let v0 = loan_read(a) { |r| loan_read(c) { |z| f(subspan(array_span(r), usize(0), usize(0)), usize(0), array_span(z), usize(13), usize(9)) } };
 assert(v0 == usize(0));
 let v1 = loan_read(b) { |r| loan_read(c) { |z| f(subspan(array_span(r), usize(0), usize(0)), usize(0), array_span(z), usize(15), usize(9)) } };
 assert(v1 == usize(0));
 let v2 = loan_read(a) { |r| loan_read(c) { |z| f(subspan(array_span(r), usize(0), usize(1)), usize(1), array_span(z), usize(13), usize(9)) } };
 assert(v2 == usize(1));
 let v3 = loan_read(b) { |r| loan_read(c) { |z| f(subspan(array_span(r), usize(0), usize(1)), usize(1), array_span(z), usize(15), usize(9)) } };
 assert(v3 == usize(1));
 let v4 = loan_read(a) { |r| loan_read(c) { |z| f(array_span(r), usize(2), array_span(z), usize(13), usize(9)) } };
 assert(v4 == usize(2));
 let v5 = loan_read(b) { |r| loan_read(c) { |z| f(array_span(r), usize(2), array_span(z), usize(15), usize(9)) } };
 assert(v5 == usize(2));
 let v6 = loan_read(a) { |r| loan_read(c) { |z| f(subspan(array_span(r), usize(0), usize(6)), usize(6), array_span(z), usize(13), usize(9)) } };
 assert(v6 == usize(6));
 let v7 = loan_read(b) { |r| loan_read(c) { |z| f(subspan(array_span(r), usize(0), usize(6)), usize(6), array_span(z), usize(15), usize(9)) } };
 assert(v7 == usize(6));
 unit
}
