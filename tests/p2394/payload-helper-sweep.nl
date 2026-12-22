sum Signal { Idle, Reading(u8) }

fn exchange(input: ref<write,u8>) -> u8 { replace(input, u8(52)) }

fn main() -> unit {
    let value = Signal::Reading(u8(24));
    let old = loan_write(value) { |held|
        match held {
            Idle => { u8(9) },
            Reading(payload) => { exchange(payload) },
        }
    };
    assert(old == u8(24));
    unit
}
