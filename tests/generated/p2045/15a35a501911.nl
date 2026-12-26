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
        read(array_element(window, usize(0) + usize(1)));
        unit
    };
    unit
}
