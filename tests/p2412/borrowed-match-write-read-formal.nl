sum Signal { Idle, Reading(u8) }

fn use_read(r: ref<read,Signal>) -> u8 {
    match r {
        Reading(payload) => { replace(payload, u8(41)) },
        Idle => { u8(7) },
    }
}

fn main() -> unit { unit }
