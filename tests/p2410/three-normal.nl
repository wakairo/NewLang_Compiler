struct Dial { reading: u8, sibling: u8 }
sum Mode { Preset, Trim, Manual }

fn tune(writer: ref<write,u8>, mode: Mode, low: bool) -> u8 {
    let observed = match mode {
        Preset => {
            let old = replace(writer, u8(51));
            old
        },
        Trim => {
            let old = replace(writer, u8(63));
            u8(12)
        },
        Manual => {
            let old = replace(writer, u8(75));
            u8(13)
        },
    };
    observed
}

fn main() -> unit {
    let preset = Dial { reading: u8(23), sibling: u8(27) };
    let preset_value = loan_write(preset@reading) { |w| tune(w, Mode::Preset, true) };
    assert(preset_value == u8(23));
    assert(preset@reading == u8(51));
    assert(preset@sibling == u8(27));
    let trim = Dial { reading: u8(23), sibling: u8(27) };
    let trim_value = loan_write(trim@reading) { |w| tune(w, Mode::Trim, true) };
    assert(trim_value == u8(12));
    assert(trim@reading == u8(63));
    assert(trim@sibling == u8(27));
    let manual = Dial { reading: u8(23), sibling: u8(27) };
    let manual_value = loan_write(manual@reading) { |w| tune(w, Mode::Manual, true) };
    assert(manual_value == u8(13));
    assert(manual@reading == u8(75));
    assert(manual@sibling == u8(27));
    unit
}
