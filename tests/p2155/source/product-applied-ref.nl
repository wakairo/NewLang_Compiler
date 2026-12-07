struct Packet<A> { mark: u8, payload: A }
fn copy_packet(source: ref<read,u8>, value: Packet<usize>) -> Packet<usize> {
    value
}
