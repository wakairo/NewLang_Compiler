struct Marker { stamp: unit }
fn wrap(m: Marker) -> Marker { m }
fn main() -> unit {
    let value = wrap(Marker { stamp: unit });
    let Marker { stamp } = value;
    unit
}
