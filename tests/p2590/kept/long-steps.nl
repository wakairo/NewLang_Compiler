sum Event { K0(usize), }
struct Record { used: usize, errors: usize, width: usize, last: u8 }
sum Class { Digit(usize), Letter, Space, Other(u8), }
fn find(s: span<read,u8>, from: usize, what: u8) -> Option<usize> {
    loop (i = from) {
        if (i >= len(s)) { return Option<usize>::None; } else { unit };
        if (read(element(s, i)) == what) { return Option<usize>::Some(i); } else { unit };
        continue(i + usize(1));
    }
}
fn classify(c: u8) -> Class {
    if (c == u8(32)) { Class::Space } else { Class::Other(c) }
}
fn total(s: span<read,u8>) -> usize {
    loop (i = usize(0), sum = usize(0)) {
        if (i >= len(s) || sum > usize(100000)) { break sum; } else { unit };
        continue(i + usize(1), sum + usize(read(element(s, i))));
    }
}
fn note(r: ref<write,Record>) -> unit {
}
fn long(e: Event, s: span<read,u8>, w: span<write,u8>, t: span<write,usize>, r: ref<write,Record>, n: usize) -> usize {
    if (len(s) >= usize(5)) {
        let part = subspan(s, usize(2), usize(3));
        let sum = total(part);
        if (sum == usize(110)) { return usize(223); } else { unit };
        if (n < len(part)) { store(r@last, read(element(part, n))); } else { unit };
    } else {
        store(r@width, usize(5));
    };
    let used7 = read(r@used);
    if (used7 >= len(w)) {
        note(r);
        return usize(154);
    } else { unit };
    store(element(w, used7), u8(122));
    if (len(s) <= usize(1)) {
        note(r);
        return usize(75);
    } else { unit };
    let head9 = read(element(s, usize(1)));
    match find(s, usize(3), u8(11)) {
        None => { store(r@errors, usize(6)); },
        Some(at) => {
            if (at < len(s) && at < len(w)) {
                store(element(w, at), read(element(s, at)));
            } else {
                note(r);
            };
        },
    };
    let pairs14 = loop (i = usize(0), found = usize(0)) {
        if (i >= len(s) || found > usize(64)) { break found; } else { unit };
        let more = loop (j = i + usize(1), c = usize(0)) {
            if (j >= len(s) || c > usize(6)) { break c; } else { unit };
            if (read(element(s, i)) == read(element(s, j))) { continue(j + usize(1), c + usize(1)); } else { unit };
            continue(j + usize(1), c);
        };
        if (more > usize(0) && i < len(w)) { store(element(w, i), u8(44)); } else { unit };
        continue(i + usize(1), found + usize(1));
    };
    if (pairs14 == usize(8)) { store(r@last, u8(1)); } else { unit };
    let used15 = read(r@used);
    if (used15 >= len(w)) {
        note(r);
        return usize(157);
    } else { unit };
    store(element(w, used15), u8(155));
    store(r@used, used15 + usize(1));
    if (len(s) <= usize(2)) {
        note(r);
        return usize(27);
    } else { unit };
    let want17 = read(r@width);
    if (want17 > len(w)) { return usize(375); } else { unit };
    let room17 = len(w) - want17;
    if (room17 >= usize(9)) {
        let place17 = want17 + usize(8);
        store(element(w, place17), u8(11));
    } else {
        note(r);
        if (n == usize(2)) { return room17; } else { unit };
    };
    loop (i = usize(1)) {
        if (i >= len(t)) { break unit; } else { unit };
        let before = read(element(t, i - usize(1)));
        let now = read(element(t, i));
        if (before > now) {
            store(element(t, i - usize(1)), now);
            store(element(t, i), before);
        } else { unit };
        continue(i + usize(1));
    };
    if (len(s) >= usize(2)) {
        let part = subspan(s, usize(0), usize(2));
        let sum = total(part);
        if (sum == usize(2)) { return usize(285); } else { unit };
        if (n < len(part)) { store(r@last, read(element(part, n))); } else { unit };
    } else {
        store(r@width, usize(2));
    };
    let count20 = loop (i = usize(0), c = usize(0)) {
        if (i >= len(s)) { break c; } else { unit };
        let here = read(element(s, i));
        if (here == u8(79)) { continue(i + usize(1), c + usize(1)); } else { unit };
        if (here == u8(80)) { break c; } else { unit };
        continue(i + usize(1), c);
    };
    if (count20 > usize(8)) { note(r); } else { unit };
    let want21 = read(r@width);
    if (want21 > len(w)) { return usize(374); } else { unit };
    let room21 = len(w) - want21;
    if (room21 >= usize(1)) {
        let place21 = want21 + usize(0);
        store(element(w, place21), u8(14));
    } else {
        note(r);
        if (n == usize(0)) { return room21; } else { unit };
    };
    if (len(s) >= usize(4)) {
        let part = subspan(s, usize(1), usize(3));
        let sum = total(part);
        if (sum == usize(39)) { return usize(253); } else { unit };
        if (n < len(part)) { store(r@last, read(element(part, n))); } else { unit };
    } else {
        store(r@width, usize(4));
    };
    let sum23 = total(s);
    let count32 = loop (i = usize(0), c = usize(0)) {
        if (i >= len(s)) { break c; } else { unit };
        let here = read(element(s, i));
        if (here == u8(11)) { continue(i + usize(1), c + usize(1)); } else { unit };
        if (here == u8(12)) { break c; } else { unit };
        continue(i + usize(1), c);
    };
    if (count32 > usize(9)) { note(r); } else { unit };
    if (n < len(s)) {
        match classify(read(element(s, n))) {
            Digit(d) => {
                if (d < len(t)) { store(element(t, d), n); } else { unit };
            },
            Letter => { store(r@width, usize(7)); },
            Space => { unit },
            Other(c) => {
                if (c > u8(127)) { note(r); } else { store(r@last, c); };
            },
        };
    } else { unit };
    let used37 = read(r@used);
    store(r@used, used37 + usize(1));
    let pairs38 = loop (i = usize(0), found = usize(0)) {
        if (i >= len(s) || found > usize(28)) { break found; } else { unit };
        let more = loop (j = i + usize(1), c = usize(0)) {
            if (j >= len(s) || c > usize(8)) { break c; } else { unit };
            if (read(element(s, i)) == read(element(s, j))) { continue(j + usize(1), c + usize(1)); } else { unit };
            continue(j + usize(1), c);
        };
        if (more > usize(0) && i < len(w)) { store(element(w, i), u8(178)); } else { unit };
        continue(i + usize(1), found + usize(1));
    };
    if (pairs38 == usize(0)) { store(r@last, u8(3)); } else { unit };
    let sum39 = total(s);
    let parts39 = read(r@width);
    let mean39 = if (parts39 != usize(0)) { sum39 / parts39 } else { usize(0) };
    if (len(s) >= usize(5)) {
        let part = subspan(s, usize(3), usize(2));
        let sum = total(part);
        if (sum == usize(23)) { return usize(222); } else { unit };
        if (n < len(part)) { store(r@last, read(element(part, n))); } else { unit };
    } else {
        store(r@width, usize(5));
    };
    let count43 = loop (i = usize(0), c = usize(0)) {
        if (i >= len(s)) { break c; } else { unit };
        let here = read(element(s, i));
        if (here == u8(111)) { continue(i + usize(1), c + usize(1)); } else { unit };
        if (here == u8(112)) { break c; } else { unit };
        continue(i + usize(1), c);
    };
    n
}
fn main() -> unit { unit }
