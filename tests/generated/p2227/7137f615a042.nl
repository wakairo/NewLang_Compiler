struct ChannelCell { limit: u8, flags: u8 }

fn update_slot(slot: ref<write,u8>, next: u8) -> u8 {
    replace(slot, next)
}

fn refresh_channel(desired: u8) -> u8 {
    let original = ChannelCell{flags: u8(211), limit: u8(61)};
    return loan_write(original@limit) { |permit|
        { return unit; }
    };
}

fn main() -> unit {
    let incoming = u8(143);
    let delivered = refresh_channel(incoming);
    let reported = delivered;
    return unit;
}
