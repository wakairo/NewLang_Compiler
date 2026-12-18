sum ByteResult { Present(u8), Absent }
fn project(input: ByteResult) -> u8 {
    match input {
        Absent => { return u8(17); },
        Present(n) => {
            if (n == u8(9)) {
                return u8(23);
            } else {
                n
            }
        },
    }
}

fn main() -> unit {
    let a = project(ByteResult::Present(u8(9)));
    let b = project(ByteResult::Present(u8(31)));
    let c = project(ByteResult::Absent);
    assert(a == u8(23));
    assert(b == u8(31));
    assert(c == u8(17));
    unit
}
