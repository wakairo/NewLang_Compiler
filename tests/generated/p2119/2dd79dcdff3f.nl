struct Meter<T> { base: u8, reading: T }
fn main() -> unit {
    let first = Meter<u8>{base: u8(9), reading: u8(28)};
    let input = u8(42);
    let second = Meter<u8>{base: into_slot(input), reading: u8(101)};
    let Meter<u8>{base, reading} = second;
    let observed_base = base;
    let observed_reading = reading;
    unit
}
