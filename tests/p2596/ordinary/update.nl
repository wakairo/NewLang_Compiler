struct QueueSetting { mode: u8, reserve: u8 }

fn main() -> unit {
    let cells = Array<Option<u8>,4>{
        Option<u8>::None, Option<u8>::Some(u8(43)),
        Option<u8>::None, Option<u8>::None
    };
    let queue = QueueSetting { mode: u8(17), reserve: u8(109) };
    loan_read(cells) { |window|
        let display = match read(element(array_span(window), usize(1))) {
            None => { u8(43) },
            Some(incoming) => {
                loan_write(queue@mode) { |writer|
                    replace(writer, incoming);
                    unit
                };
                incoming
            },
        };
        assert(display == u8(43));
        unit
    };
    let mode_after = queue@mode;
    let reserve_after = queue@reserve;
    assert(mode_after == u8(43));
    assert(reserve_after == u8(109));
    unit
}
