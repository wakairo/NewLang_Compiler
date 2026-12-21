struct Dial { reading: u16, sibling: u16 }
sum Mode { Preset, Trim, Manual, Default }

fn tune(writer: ref<write,u16>, mode: Mode, low: bool) -> u16 {
    let observed = match mode {
        Preset => {
            let old = replace(writer, u16(451));
            old
        },
        Trim => {
            let old = replace(writer, u16(563));
            u16(12)
        },
        Manual => {
            let old = replace(writer, u16(675));
            u16(13)
        },
        Default => {
            let old = replace(writer, u16(787));
            u16(14)
        },
    };
    observed
}

fn main() -> unit {
    let preset = Dial { reading: u16(523), sibling: u16(627) };
    let preset_value = loan_write(preset@reading) { |w| tune(w, Mode::Preset, true) };
    assert(preset_value == u16(523));
    assert(preset@reading == u16(451));
    assert(preset@sibling == u16(627));
    let trim = Dial { reading: u16(523), sibling: u16(627) };
    let trim_value = loan_write(trim@reading) { |w| tune(w, Mode::Trim, true) };
    assert(trim_value == u16(12));
    assert(trim@reading == u16(563));
    assert(trim@sibling == u16(627));
    let manual = Dial { reading: u16(523), sibling: u16(627) };
    let manual_value = loan_write(manual@reading) { |w| tune(w, Mode::Manual, true) };
    assert(manual_value == u16(13));
    assert(manual@reading == u16(675));
    assert(manual@sibling == u16(627));
    let default = Dial { reading: u16(523), sibling: u16(627) };
    let default_value = loan_write(default@reading) { |w| tune(w, Mode::Default, true) };
    assert(default_value == u16(14));
    assert(default@reading == u16(787));
    assert(default@sibling == u16(627));
    unit
}
