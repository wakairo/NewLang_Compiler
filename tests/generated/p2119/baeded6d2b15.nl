struct Reading<T> { reserve: u8, active: T }
fn main() -> unit {
    let byte = u8(1);
    let bits = u8(143);
    let octet = byte(bits);
    let sample = Reading<u8>{reserve: u8(19), active: u8(71)};
    let wire = Reading<byte>{active: octet, reserve: u8(29)};
    let Reading<byte>{reserve, active} = wire;
    let reserve_copy = reserve;
    let active_copy = active;
    unit
}
