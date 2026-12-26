fn observe(value: u8) -> u8 {
    if (value == u8(4)) { match try_allocate_one<u8>() {
        None => { u8(9) },
        Some(grant) => {
            let OneBacking { allocation, raw } = grant;
            value
        },
    } } else { u8(3) }
}
fn main() -> unit {
    let seen = observe(u8(4));
    assert(seen == u8(4));
    unit
}
