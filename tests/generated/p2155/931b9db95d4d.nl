struct Envelope<T> { marker: u8, payload: T }
fn pass(input: Envelope<u8>) -> Envelope<u8> { input }
fn main() -> unit {
    let raw = u8(126);
    let bytes = byte(raw);
    let original = Envelope<byte> { marker: u8(7), payload: bytes };
    let result = pass(original);
    let current = result@payload;
    unit
}
