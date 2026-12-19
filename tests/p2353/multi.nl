struct Pair { pos: usize, tag: u8 }
sum Reply { Found(Pair), Short(Pair) }
fn scan(start: usize, octet: u8) -> Reply {
    loop (i = start, b = octet) {
        if (i == usize(0)) { continue(usize(2), u8(83)); }
        else {
            if (i < usize(4)) {
                break Reply::Found(Pair{pos:i, tag:b});
            } else {
                let missed = Pair{pos:i, tag:b};
                break Reply::Short(missed);
            }
        }
    }
}
fn observe(r: Reply, expected: usize, marker: u8) -> u8 {
    match r {
        Found(p) => {
            let pos = p@pos;
            let x = p@tag;
            assert(pos == expected);
            assert(x == marker);
            u8(11)
        },
        Short(q) => {
            let pos = q@pos;
            let x = q@tag;
            assert(pos == expected);
            assert(x == marker);
            u8(22)
        },
    }
}
fn main() -> unit {
    let a = observe(scan(usize(0), u8(7)), usize(2), u8(83));
    let b = observe(scan(usize(500), u8(39)), usize(500), u8(39));
    assert(a == u8(11));
    assert(b == u8(22));
    unit
}
