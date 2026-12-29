struct Text { data: HeapArray<u8>, used: usize }

fn reserve(t: ref<write,Text>, more: usize) -> bool {
    let size = len(array_span(t@data));
    let used = read(t@used);
    if (used <= size && more <= size - used) {
        return true;
    } else { };
    if (used > usize(1000000) || more > usize(1000000)) {
        return false;
    } else { };
    match try_heap_array<u8>({ used + more } * usize(2)) {
        None => { false },
        Some(bigger) => {
            let copied = loan_write(bigger) { |w|
                let to = array_span(w);
                let from = array_span(t@data);
                if (used <= len(from) && used <= len(to)) {
                    copy_elements(subspan(to, usize(0), used), subspan(from, usize(0), used));
                    true
                } else {
                    false
                }
            };
            if (copied) {
                release_heap(replace(t@data, bigger));
                true
            } else {
                release_heap(bigger);
                false
            }
        },
    }
}

fn append(t: ref<write,Text>, piece: span<read,u8>) -> bool {
    if (!reserve(t, len(piece))) {
        return false;
    } else { };
    let data = array_span(t@data);
    let used = read(t@used);
    if (used <= len(data) && len(piece) <= len(data) - used) {
        copy_elements(subspan(data, used, len(piece)), piece);
        store(t@used, used + len(piece));
        true
    } else {
        false
    }
}

fn field_end(line: span<read,u8>, start: usize, mark: u8) -> usize {
    loop (i = start) {
        if (i < len(line)) {
            if (read(element(line, i)) == mark) { break i; } else { continue(i + usize(1)); }
        } else {
            break len(line);
        }
    }
}

fn rejoin(t: ref<write,Text>, line: span<read,u8>, mark: u8, glue: span<read,u8>) -> Option<usize> {
    loop (start = usize(0), fields = usize(0)) {
        let end = field_end(line, start, mark);
        if (start > end || end > len(line)) {
            break Option<usize>::None;
        } else { };
        let glued = fields == usize(0) || append(t, glue);
        if (!glued || !append(t, subspan(line, start, end - start))) {
            break Option<usize>::None;
        } else { };
        if (end == len(line)) {
            break Option<usize>::Some(fields + usize(1));
        } else {
            continue(end + usize(1), fields + usize(1));
        }
    }
}

fn holds(t: ref<read,Text>, want: span<read,u8>) -> bool {
    let data = array_span(t@data);
    if (read(t@used) != len(want) || len(want) > len(data)) {
        return false;
    } else { };
    loop (i = usize(0)) {
        if (i < len(want)) {
            if (read(element(data, i)) == read(element(want, i))) { continue(i + usize(1)); } else { break false; }
        } else {
            break true;
        }
    }
}

fn end_text(t: Text) -> unit {
    let Text { data, used } = t;
    release_heap(data)
}

fn main() -> unit {
    let line = Array<u8,15>{u8(114), u8(101), u8(100), u8(44), u8(103), u8(114), u8(101), u8(101), u8(110), u8(44), u8(44), u8(98), u8(108), u8(117), u8(101)};
    let glue = Array<u8,3>{u8(32), u8(124), u8(32)};
    let want = Array<u8,21>{u8(114), u8(101), u8(100), u8(32), u8(124), u8(32), u8(103), u8(114), u8(101), u8(101), u8(110), u8(32), u8(124), u8(32), u8(32), u8(124), u8(32), u8(98), u8(108), u8(117), u8(101)};
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(data) => {
            let t = Text { data: data, used: usize(0) };
            let fields = loan_write(t) { |w|
                loan_read(line) { |l|
                    loan_read(glue) { |g| rejoin(w, array_span(l), u8(44), array_span(g)) }
                }
            };
            let same = loan_read(t) { |r| loan_read(want) { |s| holds(r, array_span(s)) } };
            end_text(t);
            match fields {
                None => { assert(false) },
                Some(n) => { assert(n == usize(4)) },
            };
            assert(same);
        },
    }
}
