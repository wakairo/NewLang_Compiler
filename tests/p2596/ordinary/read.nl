fn main() -> unit {
    let rx_slots = Array<Option<u8>,4>{
        Option<u8>::Some(u8(1)),
        Option<u8>::None,
        Option<u8>::Some(u8(3)),
        Option<u8>::Some(u8(4))
    };
    let tx_slots = Array<Option<u8>,4>{
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None
    };
    loan_read(rx_slots) { |window|
        let empty = match read(element(array_span(window), usize(1))) {
            None => { true },
            Some(held) => { false },
        };
        assert(empty);
        unit
    };
    unit
}
