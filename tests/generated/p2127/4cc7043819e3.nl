struct Measure<N> { marker: u8, amount: N }
fn main() -> unit {
    let packet = Measure<bool>{amount: usize(300), marker: u8(19)};
    let Measure<bool>{marker, amount} = packet;
    let saved_marker = marker;
    let saved_amount = amount;
    unit
}
