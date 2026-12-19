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
fn main() -> unit {
    let result = scan(usize(0), u8(7));
    unit
}
