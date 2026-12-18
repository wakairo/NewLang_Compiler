sum Envelope { Start(Option<Leaf>), End }
sum Leaf { Line(u16) }

fn translate(packet: Envelope) -> Result<Envelope, i32> {
    match packet {
        End => { return Result<Envelope, i32>::Err(i32(-7)); },
        Start(input) => { Result<Envelope, i32>::Ok(Envelope::Start(input)) },
    }
}

fn inspect(result: Result<Envelope, i32>) -> u16 {
    match result {
        Err(code) => {
            assert(code == i32(-7));
            return u16(61);
        },
        Ok(packet) => {
            match packet {
                End => { u16(53) },
                Start(input) => {
                    match input {
                        None => { u16(47) },
                        Some(leaf) => { match leaf { Line(n) => { n }, } },
                    }
                },
            }
        },
    }
}

fn main() -> unit {
    let original = Envelope::Start(Option<Leaf>::Some(Leaf::Line(u16(513))));
    let decoded = inspect(translate(original));
    let retained = inspect(translate(original));
    let empty = inspect(translate(Envelope::Start(Option<Leaf>::None)));
    let failed = inspect(translate(Envelope::End));
    assert(decoded == u16(513));
    assert(retained == u16(513));
    assert(empty == u16(47));
    assert(failed == u16(61));
    unit
}
