sum Signal { Idle, Reading(u8) }

fn sample(value: Signal) -> u8 {
    match value {
        Reading(payload) => { payload },
        Idle => { u8(47) },
    }
}

fn observe(input: ref<read,Signal>) -> Signal { read(input) }
fn revise(output: ref<write,Signal>, value: Signal) -> Signal { replace(output, value) }

fn main() -> unit {
    let input = Signal::Reading(u8(23));
    loan_write(input) { |w|
        match w {
            Idle => { unit },
            Reading(held) => {
                let previous = revise(w, Signal::Idle);
                read(held);
                unit
            },
        }
    };
    unit
}
