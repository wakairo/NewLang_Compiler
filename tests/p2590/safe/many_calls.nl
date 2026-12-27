struct Out { pos: usize, spare: usize }
fn put(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit {
    let p = read(q@pos);
    if (p < len(d)) { store(element(d, p), v); store(q@pos, p + usize(1)) } else { unit };
}
fn one(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { put(d, q, v); put(d, q, v); put(d, q, v) }
fn two(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { one(d, q, v); one(d, q, v); one(d, q, v) }
fn three(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { two(d, q, v); two(d, q, v); two(d, q, v) }
fn four(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { three(d, q, v); three(d, q, v); three(d, q, v) }
fn five(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit { four(d, q, v); four(d, q, v); four(d, q, v) }
fn apart(d: span<write,u8>, q: ref<write,Out>, v: u8) -> unit {
    let n = len(d) / usize(2);
    loop (i = usize(0)) {
        if (i < n) {
            let low = read(element(d, i * usize(2)));
            let high = read(element(d, i * usize(2) + usize(1)));
            if (low == high) { store(q@spare, len(d) - i) } else { unit };
            continue(i + usize(1));
        } else { break unit; }
    };
}
fn fill(d: span<write,u8>, v: u8) -> usize {
    let o = Out { pos: usize(0), spare: usize(0) };
    loan_write(o) { |q| five(d, q, v); apart(d, q, v) };
    let Out { pos, spare } = o;
    assert(spare == usize(5));
    pos
}
fn main() -> unit {
    let a = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let n = loan_write(a) { |r| fill(array_span(r), u8(7)) };
    assert(n == usize(8));
    unit
}
