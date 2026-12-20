fn bool_break(n: usize) -> u8 {
    let work = Array<u8,1>{u8(1)};
    loan_write(work) { |w|
        let s = array_span(w);
        let changed = loop (i = n) {
            if (i == usize(0)) {
                store(element(s, usize(0)), u8(2));
                continue(usize(1));
            } else {
                break read(element(s, usize(0))) == u8(2);
            }
        };
        if (changed) { u8(1) } else { u8(0) }
    }
}

fn main() -> unit {
    let advanced = bool_break(usize(0));
    let direct = bool_break(usize(1));
    assert(advanced == u8(1));
    assert(direct == u8(0));
    unit
}
