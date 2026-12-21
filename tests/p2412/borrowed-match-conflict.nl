sum Signal { Idle, Reading(u8) }

fn update(w: ref<write,Signal>) -> u8 {
    match w {
        Reading(payload) => {
            let old = replace(w, Signal::Idle);
            read(payload)
        },
        Idle => { u8(7) },
    }
}

fn main() -> unit {
    let first = Signal::Reading(u8(23));
    let result = loan_write(first) { |w| update(w) };
    assert(result == u8(23));
    unit
}
