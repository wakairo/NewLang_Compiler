fn copy_some(out: span<write,u8>, from: span<read,u8>) -> usize {
    loop (i = usize(0), used = usize(0)) {
        if (i < len(from)) {
            let v = read(element(from, i));
            if (v != u8(32) && used < len(out)) {
                store(element(out, used), v);
                continue(i + usize(1), used + usize(1));
            } else { continue(i + usize(1), used); }
        } else { break used; }
    }
}
fn both(out: span<write,u8>, from: span<read,u8>) -> usize {
    let n = copy_some(out, from);
    len(out) - n
}
fn main() -> unit {
    let a = Array<u8,5>{u8(97), u8(32), u8(98), u8(32), u8(99)};
    let c = Array<u8,4>{u8(0), u8(0), u8(0), u8(0)};
    let got = loan_write(c) { |w| loan_read(a) { |r| both(array_span(w), array_span(r)) } };
    assert(got == usize(1));
    unit
}
