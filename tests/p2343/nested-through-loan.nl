fn count(input: Array<u8,2>, n: usize) -> usize {
    loop (i = usize(0)) {
        if (i < n) {
            let inside = loan_read(input) { |root|
                loop (j = usize(0)) {
                    if (j < usize(2)) { continue(j + usize(1)); } else { break j; }
                }
            };
            inside;
            continue(i + usize(1));
        } else { break i; }
    }
}
fn main() -> unit {
    let observed = count(Array<u8,2>{u8(1), u8(2)}, usize(3));
    assert(observed == usize(3));
    unit
}
