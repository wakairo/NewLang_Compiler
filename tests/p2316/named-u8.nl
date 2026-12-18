fn read_mode(input: ref<read,u8>) -> u8 {
    read(input)
}

fn write_mode(output: ref<write,u8>, fresh: u8) -> unit {
    store(output, fresh)
}

fn stage_mode(first: ref<write,u8>, second: ref<write,u8>, staged: u8) -> u8 {
    let alias = second;
    write_mode(first, staged);
    replace(alias, u8(91))
}

fn main() -> unit {
    let mode = u8(38);
    let sibling = u8(61);
    let initial = loan_read(mode) { |r| read_mode(r) };
    let displaced = loan_write(mode) { |w| stage_mode(w, w, u8(47)) };
    let current = loan_read(mode) { |r| read_mode(r) };
    assert(initial == u8(38));
    assert(displaced == u8(47));
    assert(current == u8(91));
    assert(mode == u8(91));
    assert(sibling == u8(61));
    unit
}
