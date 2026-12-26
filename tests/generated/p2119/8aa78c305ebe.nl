struct Reading<T> { reserve: u8, active: T }
fn main() -> unit {
    let bits = u8(71);
    let octet = byte(bits);
    let sample = Reading<u8>{reserve: u8(19), active: u8(71)};
    let wire = Reading<byte>{active: octet, reserve: u8(19)};
    let Reading<u8>{reserve, active} = wire;
    let reserve_copy = reserve;
    let active_copy = active;
    unit
}
