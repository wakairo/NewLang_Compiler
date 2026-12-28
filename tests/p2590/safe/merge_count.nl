fn pairs(a: span<read,u32>, b: span<read,u32>) -> usize {
    loop (i = usize(0), j = usize(0), same = usize(0)) {
        if (i < len(a) && j < len(b)) {
            let x = read(element(a, i));
            let y = read(element(b, j));
            if (x == y) { continue(i + usize(1), j + usize(1), same + usize(1)); } else { };
            if (x < y) { continue(i + usize(1), j, same); } else { continue(i, j + usize(1), same); }
        } else { break same; }
    }
}
fn main() -> unit {
    let a = Array<u32,3>{u32(1), u32(3), u32(5)};
    let b = Array<u32,4>{u32(1), u32(2), u32(5), u32(6)};
    let got = loan_read(a) { |r| loan_read(b) { |q| pairs(array_span(r), array_span(q)) } };
    assert(got == usize(2));
    unit
}
