sum Signal { Idle, Reading(u8) }

fn use_read(r: ref<read,Signal>, fallback: ref<read,u8>) -> u8 {
    let escaped = match r {
        Reading(payload) => { payload },
        Idle => { fallback },
    };
    read(escaped)
}

fn main() -> unit { unit }
