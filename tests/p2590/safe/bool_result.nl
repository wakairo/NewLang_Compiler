struct Look { ok: bool, at: usize }
fn same(s: span<read,u8>, t: span<read,u8>) -> bool {
    if (len(s) == len(t)) { return true; } else { return false; }
}
fn seek(s: span<read,u8>, c: u8) -> Look {
    loop (i = usize(0)) {
        if (i >= len(s)) { return Look { ok: false, at: i }; } else { unit };
        if (read(element(s, i)) == c) { return Look { ok: true, at: i }; } else { continue(i + usize(1)); }
    }
}
fn after(s: span<read,u8>, t: span<read,u8>, c: u8) -> u8 {
    let equal = same(s, t);
    let look = seek(s, c);
    if (equal && look@ok) { read(element(t, look@at)) } else { u8(0) }
}
fn last(s: span<read,u8>, c: u8) -> u8 {
    loop (i = usize(0), found = false, at = usize(0)) {
        if (i < len(s)) {
            if (read(element(s, i)) <= c) { continue(i + usize(1), true, i); } else { continue(i + usize(1), found, at); }
        } else {
            if (found) { break read(element(s, at)); } else { break u8(0); }
        }
    }
}
fn main() -> unit {
    let a = Array<u8,3>{u8(7), u8(8), u8(9)};
    let b = Array<u8,3>{u8(1), u8(2), u8(3)};
    let got = loan_read(a) { |x| loan_read(b) { |y| after(array_span(x), array_span(y), u8(9)) } };
    assert(got == u8(3));
    let c = Array<u8,3>{u8(7), u8(8), u8(9)};
    let d = Array<u8,2>{u8(1), u8(2)};
    let none = loan_read(c) { |x| loan_read(d) { |y| after(array_span(x), array_span(y), u8(9)) } };
    assert(none == u8(0));
    let e = Array<u8,3>{u8(7), u8(8), u8(9)};
    let low = loan_read(e) { |x| last(array_span(x), u8(8)) };
    assert(low == u8(8));
    unit
}
