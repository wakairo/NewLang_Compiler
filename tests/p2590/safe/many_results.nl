fn put(d: span<write,u8>, at: usize, v: u8) -> usize {
    if (at < len(d)) { store(element(d, at), v); at + usize(1) } else { at }
}
fn one(d: span<write,u8>, at: usize, v: u8) -> usize { let x = put(d, at, v); let y = put(d, x, v); put(d, y, v) }
fn two(d: span<write,u8>, at: usize, v: u8) -> usize { let x = one(d, at, v); let y = one(d, x, v); one(d, y, v) }
fn three(d: span<write,u8>, at: usize, v: u8) -> usize { let x = two(d, at, v); let y = two(d, x, v); two(d, y, v) }
fn four(d: span<write,u8>, at: usize, v: u8) -> usize { let x = three(d, at, v); let y = three(d, x, v); three(d, y, v) }
fn five(d: span<write,u8>, at: usize, v: u8) -> usize { let x = four(d, at, v); let y = four(d, x, v); four(d, y, v) }
fn six(d: span<write,u8>, at: usize, v: u8) -> usize { let x = five(d, at, v); let y = five(d, x, v); five(d, y, v) }
fn place(d: span<write,u8>, end: usize, v: u8) -> usize {
    loop (low = usize(0), high = if (end < len(d)) { end } else { len(d) }) {
        if (low < high) {
            let middle = low + { high - low } / usize(2);
            if (read(element(d, middle)) < v) { continue(middle + usize(1), high); }
            else { continue(low, middle); }
        } else { break low; }
    }
}
fn fill(d: span<write,u8>, from: usize) -> usize {
    let end = six(d, from, u8(7));
    let at = place(d, end, u8(7));
    if (at < len(d)) { store(element(d, at), u8(9)) } else { unit };
    six(d, at, u8(8))
}
fn main() -> unit {
    let a = Array<u8,6>{u8(1), u8(2), u8(0), u8(0), u8(0), u8(0)};
    let n = loan_write(a) { |r| fill(array_span(r), usize(2)) };
    assert(n == usize(6));
    let first = loan_read(a) { |r| read(element(array_span(r), usize(1))) };
    let last = loan_read(a) { |r| read(element(array_span(r), usize(2))) };
    assert(first == u8(2));
    assert(last == u8(8));
    unit
}
