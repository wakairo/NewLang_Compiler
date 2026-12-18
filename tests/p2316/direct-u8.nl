fn main() -> unit {
    let mode = u8(38);
    let sibling = u8(61);
    let initial = loan_read(mode) { |r| read(r) };
    let displaced = loan_write(mode) { |w|
        let alias = w;
        store(w, u8(47));
        replace(alias, u8(91))
    };
    let current = loan_read(mode) { |r| read(r) };
    assert(initial == u8(38));
    assert(displaced == u8(47));
    assert(current == u8(91));
    assert(mode == u8(91));
    assert(sibling == u8(61));
    unit
}
