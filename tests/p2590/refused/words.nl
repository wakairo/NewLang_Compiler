struct Row { ok: bool, kind: u8, from: usize, line: usize }
fn word(in: span<read,u8>, s: usize, n: usize, k: u8) -> bool {
    if (s > len(in) || n > len(in) - s) { return false; } else { unit };
    if (k == u8(1)) { return n == usize(3) && read(element(in, s + usize(0))) == u8(114) && read(element(in, s + usize(1))) == u8(101) && read(element(in, s + usize(2))) == u8(100); } else { unit };
    if (k == u8(2)) { return n == usize(4) && read(element(in, s + usize(0))) == u8(98) && read(element(in, s + usize(1))) == u8(108) && read(element(in, s + usize(2))) == u8(117) && read(element(in, s + usize(3))) == u8(101); } else { unit };
    if (k == u8(3)) { return n == usize(5) && read(element(in, s + usize(0))) == u8(103) && read(element(in, s + usize(1))) == u8(114) && read(element(in, s + usize(2))) == u8(101) && read(element(in, s + usize(3))) == u8(101) && read(element(in, s + usize(4))) == u8(110); } else { unit };
    if (k == u8(4)) { return n == usize(5) && read(element(in, s + usize(0))) == u8(98) && read(element(in, s + usize(1))) == u8(108) && read(element(in, s + usize(2))) == u8(97) && read(element(in, s + usize(3))) == u8(99) && read(element(in, s + usize(4))) == u8(107); } else { unit };
    false
}
fn color(in: span<read,u8>, s: usize, n: usize) -> u8 {
    if (word(in, s, n, u8(1))) { return u8(1); } else { unit };
    if (word(in, s, n, u8(2))) { return u8(2); } else { unit };
    if (word(in, s, n, u8(3))) { return u8(3); } else { unit };
    if (word(in, s, n, u8(4))) { return u8(4); } else { unit };
    u8(0)
}
fn row(in: span<read,u8>, from: usize, to: usize, line: usize) -> Row {
    if (from >= to || to > len(in)) { return Row { ok: false, kind: u8(0), from: from, line: line }; } else { unit };
    let k = color(in, from, to - from);
    if (k == u8(0)) { return Row { ok: false, kind: u8(0), from: from, line: line }; } else { unit };
    Row { ok: true, kind: k, from: from, line: line }
}
export(c) fn count(nonnull in: span<read,u8>, first: usize) -> usize {
    loop (from = usize(0), at = usize(0), line = first, depth = usize(0)) {
        if (at >= len(in)) { return line; } else { unit };
        if (read(element(in, at)) != u8(10)) { continue(from, at + usize(1), line, depth); } else { unit };
        if (at == from) { return line; } else { unit };
        let r = row(in, from, at, line);
        if (!r@ok) { return line; } else { unit };
        let k = r@kind;
        if (k == u8(1)) { continue(at + usize(1), at + usize(1), line + usize(1), depth + usize(1)); } else { unit };
        if (k == u8(2) || k == u8(3) || k == u8(4)) {
            if (depth == usize(0)) { return usize(0); } else { unit };
            if (k == u8(2)) { continue(at + usize(1), at + usize(1), line + usize(1), depth - usize(1)); } else { continue(at + usize(1), at + usize(1), line + usize(1), depth); }
        } else { continue(at + usize(1), at + usize(1), line + usize(1), depth); }
    }
}
