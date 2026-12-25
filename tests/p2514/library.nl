export(c) fn cfg_value_kind(cstr value: Option<span<read,u8>>) -> u8 {
    match value {
        None => { u8(0) },
        Some(text) => { if (len(text) == usize(0)) { u8(1) } else { u8(2) } },
    }
}

export(c) fn cfg_find(nonnull text: span<read,u8>, x: u8, nonnull out: ref<write,usize>) -> bool {
    store(out, usize(0));
    loop (i = usize(0)) {
        if (i < len(text)) {
            if (read(element(text, i)) == x) { store(out, i); return true; } else { continue(i + usize(1)); }
        } else { return false; }
    }
}

export(c) fn text_length(nonnull cstr text: span<read,u8>) -> usize { len(text) }

export(c) fn first_or(d: Option<i32>, nonnull flags: ref<read,Array<bool,4>>, other: i32) -> i32 {
    match d {
        None => { other },
        Some(v) => { if (read(element(array_span(flags), usize(3)))) { v } else { other } },
    }
}

export(c) fn copy_first(from: Option<span<read,u32>>, to: Option<span<write,u32>>) -> u8 {
    match from {
        None => { u8(1) },
        Some(a) => { match to {
            None => { u8(2) },
            Some(b) => {
                if (usize(0) < len(a)) {
                    if (usize(0) < len(b)) { store(element(b, usize(0)), read(element(a, usize(0)))); u8(0) }
                    else { u8(4) }
                } else { u8(3) }
            },
        } },
    }
}

export(c) fn set_pair(nonnull pair: ref<write,Array<u16,2>>, nonnull seen: ref<read,u64>, a: u16) -> unit {
    let s = array_span(pair);
    if (read(seen) == u64(7)) { store(element(s, usize(1)), a); unit } else { unit }
}

export(c) fn mixed(nonnull a: span<write,u8>, nonnull b: span<read,i8>, nonnull c: span<write,u8>) -> usize {
    if (len(a) == len(c)) { len(b) } else { usize(99) }
}

export(c) fn is_seven(a: i8, b: u16, c: i16, d: u32, e: i32, f: u64, g: i64, h: usize, i: bool) -> bool {
    a == i8(7) && b == u16(7) && c == i16(7) && d == u32(7) && e == i32(7) &&
    f == u64(7) && g == i64(7) && h == usize(7) && i
}

export(c) fn same_byte(x: byte) -> byte { x }

export(c) fn same_word(x: m32) -> m32 { x }

export(c) fn choose(nonnull c: ref<read,bool>, nonnull a: ref<read,byte>, nonnull b: ref<write,byte>) -> byte {
    if (read(c)) { read(a) } else { store(b, read(a)); read(b) }
}

export(c) fn next_column(nonnull last: ref<write,usize>, column: usize) -> usize {
    if (column > usize(1000)) { return column; } else { unit };
    store(last, column);
    column + usize(8)
}

export(c) fn nothing() -> unit { hidden() }

fn hidden() -> unit { unit }

export(c) fn export(nonnull: u8, cstr: u8) -> bool { nonnull == cstr }

fn unused(x: u8) -> u8 { x }

fn main() -> unit { let k = unused(u8(1)); nothing() }
