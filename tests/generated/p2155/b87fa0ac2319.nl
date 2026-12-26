struct Envelope<T> { marker: u8, payload: T }
fn pass(input: Envelope<byte>) -> Envelope<byte> { input }
fn main() -> unit {
    let raw = usize(126);
    let bytes = byte(raw);
    let original = Envelope<byte> { marker: u8(7), payload: bytes };
    let result = pass(original);
    let current = result@payload;
    unit
}
