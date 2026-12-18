sum Slot { Vacant, Ready(u8) }
fn main() -> unit {
    let stored = Slot::Ready(u8(3));
    let chosen = loan_read(stored) { |same|
        match same { Vacant => { u8(0) }, Ready(value) => { read(value) }, }
    };
    assert(chosen == u8(3));
    unit
}
