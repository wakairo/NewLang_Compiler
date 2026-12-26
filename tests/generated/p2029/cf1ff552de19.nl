struct ReceiverConfig { mode: u8, signal: u8 }

fn consume(encoded: byte) -> u8 {
    let decoded = u8(encoded);
    let displayed = decoded;
    displayed
}

fn main() -> unit {
    let receiver = ReceiverConfig{signal: u8(219), mode: u8(17)};
    let incoming = u8(173);
    let displaced = loan_write(receiver@mode) { |permit| replace(permit, incoming) };
    let current = receiver@mode;
    let neighbor = receiver@signal;
    let previous = displaced;
    let wire_current = byte(current);
    let report_current = consume(current);
    let shown_current = report_current;
    return unit;
}
