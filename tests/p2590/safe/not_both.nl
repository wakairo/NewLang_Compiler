struct Pair { a: i64, b: i64 }
fn divide(a: i64, b: i64) -> i64 {
    if (b == i64(0)) { return i64(0); } else { unit };
    if (a == i64(-9223372036854775808) && b == i64(-1)) { i64(0) } else { a / b }
}
fn spelled(a: i64, b: i64) -> i64 {
    if (b != i64(0) && { a != i64(-9223372036854775808) || b != i64(-1) }) { a / b } else { i64(0) }
}
fn turned(a: i64, b: i64) -> i64 {
    let bad = b == i64(0) || !{ a != i64(-9223372036854775808) || b != i64(-1) };
    if (bad) { i64(0) } else { a / b }
}
fn stored(r: ref<write,Pair>) -> i64 {
    let a = read(r@a);
    let b = read(r@b);
    if (b == i64(0) || a == i64(-9223372036854775808) && b == i64(-1)) { return i64(0); } else { unit };
    store(r@a, a / b);
    read(r@a)
}
fn next(s: span<read,u8>, t: span<read,u8>, i: usize, j: usize) -> u8 {
    let left = i >= len(s);
    let right = j >= len(t);
    if (left && right) { return u8(0); } else { unit };
    if (left) { read(element(t, j)) } else { read(element(s, i)) }
}
fn put(w: span<write,u8>, used: usize) -> unit {
    let room = if (used <= len(w)) { len(w) - used } else { usize(0) };
    if (room > usize(0)) { store(element(w, used), u8(1)); } else { unit };
}
fn main() -> unit {
    let least = i64(-9223372036854775808);
    let one = divide(i64(9), i64(-2));
    assert(one == i64(-4));
    let two = spelled(least, i64(-1));
    assert(two == i64(0));
    let three = turned(least, i64(1));
    assert(three == least);
    let p = Pair { a: i64(12), b: i64(-1) };
    let four = loan_write(p) { |r| stored(r) };
    assert(four == i64(-12));
    let a = Array<u8,2>{u8(1), u8(2)};
    let b = Array<u8,2>{u8(3), u8(4)};
    let five = loan_read(a) { |x| loan_read(b) { |y| next(array_span(x), array_span(y), usize(2), usize(1)) } };
    assert(five == u8(4));
    let c = Array<u8,2>{u8(0), u8(0)};
    loan_write(c) { |w| put(array_span(w), usize(1)) };
    let d = Array<u8,2>{u8(0), u8(0)};
    loan_write(d) { |w| put(array_span(w), usize(2)) };
    unit
}
