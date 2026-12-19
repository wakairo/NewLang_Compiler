fn main() -> unit {
    let a = Array<Option<u8>,4>{
        Option<u8>::Some(u8(17)), Option<u8>::None,
        Option<u8>::Some(u8(61)), Option<u8>::None
    };
    let size = loan_read(a) { |origin| len(array_span(origin)) };
    assert(size == usize(4));
    unit
}
