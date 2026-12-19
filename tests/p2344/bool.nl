struct Flags { true: bool, false: bool }
sum Flag { true(u8), false }

fn True(False: bool) -> bool {
    if (False) { return false; } else { true }
}

fn decode(flag: Flag) -> u8 {
    match flag { true(payload) => { payload }, false => { u8(11) } }
}

fn main() -> unit {
    let yes = true;
    let no = false;
    true;
    false;
    let flags = Flags{true: yes, false: no};
    let copied_false = flags@false;
    let inverted_false = True(copied_false);
    let inverted_true = True(flags@true);
    let selected = if (inverted_true) { false } else { true };
    let decoded_true = decode(Flag::true(u8(42)));
    let decoded_false = decode(Flag::false);
    assert(true);
    assert(flags@true);
    assert(inverted_false && selected);
    assert(decoded_true == u8(42));
    assert(decoded_false == u8(11));
    unit
}
