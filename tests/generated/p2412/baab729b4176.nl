sum Signal { Idle, Reading(u8) }

fn sample(value: Signal) -> u8 {
    match value {
        Reading(payload) => { payload },
        Idle => { u8(47) },
    }
}

fn observe(input: ref<read,Signal>) -> Signal { read(input) }
fn revise(output: ref<read,Signal>, value: Signal) -> Signal { replace(output, value) }

fn main() -> unit { unit }
