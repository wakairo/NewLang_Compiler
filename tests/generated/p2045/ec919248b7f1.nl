fn main() -> unit {
    let rx_slots = Array<Option<u8>,4>{
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None
    };
    let tx_slots = Array<Option<u8>,4>{
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None,
        Option<u8>::None
    };
    loan_read(rx_slots) { |window|
        let selected = match read(element(array_span(window), usize(1))) {
            None => { u8(256) },
            Some(payload) => { payload },
        };
        selected;
        unit
    };
    unit
}
