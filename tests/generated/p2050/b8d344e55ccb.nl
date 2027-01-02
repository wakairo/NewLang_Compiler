fn main() -> unit {
    let received = Array<Option<u8>,4>{
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::Some(u8(83)),
        Option<u8>::None
    };
    let spare = Array<Option<u8>,4>{
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::Some(u8(219)),
        Option<u8>::None
    };
    loan_read(received) { |window|
        let visible = match read(element(array_span(window), usize(0) + usize(2))) {
            None => { u8(83) },
            Some(active_byte) => { active_byte },
        };
        visible;
        unit
    };
    unit
}
