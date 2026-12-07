struct Packet<T> { tag: u8, data: T }
struct Capture { contents: Packet<byte> }
fn relay(input: Packet<byte>) -> Capture {
    let current = input@data;
    let tag = input@tag;
    Capture { contents: Packet<byte> { tag: tag, data: current } }
}
