sum Forecast { Missing, Direct(Packet), Saved(Packet) }
struct ByteAndSize { octet: u8, count: usize }
struct Packet { values: ByteAndSize, marker: u8 }

fn echo(value: Forecast) -> Forecast {
    let copied = value;
    copied
}

fn route(value: Forecast) -> Result<Packet, Packet> {
    match value {
        Saved(packet) => { Result<Packet, Packet>::Err(packet) },
        Direct(packet) => { Result<Packet, Packet>::Ok(packet) },
        Missing => { Result<Packet, Packet>::Err(Packet { values: ByteAndSize { octet: u8(2), count: usize(70) }, marker: u8(3) }) },
    }
}

fn convert(value: Result<Packet, Packet>) -> Option<Packet> {
    match value {
        Ok(packet) => { Option<Packet>::Some(packet) },
        Err(_) => { Option<Packet>::None },
    }
}

fn decoded(packet: Packet) -> usize {
    let fields = packet@values;
    fields@count
}

fn inspect(value: Option<Packet>) -> usize {
    match value {
        Some(packet) => { decoded(packet) },
        None => { usize(13) },
    }
}

fn main() -> unit {
    let packet = Packet { values: ByteAndSize { octet: u8(11), count: usize(513) }, marker: u8(17) };
    let present = inspect(convert(route(echo(Forecast::Direct(packet)))));
    let saved = inspect(convert(route(echo(Forecast::Saved(packet)))));
    let absent = inspect(convert(route(Forecast::Missing)));
    let reused = decoded(packet);
    let marker = packet@marker;
    assert(present == usize(513));
    assert(saved == usize(13));
    assert(absent == usize(13));
    assert(reused == usize(513));
    assert(marker == u8(17));
    unit
}
