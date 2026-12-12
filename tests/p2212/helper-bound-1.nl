struct ChannelCell { limit: u8, flags: u8 }

fn update_slot(slot: ref<write,u8>, next: u8) -> u8 {
    replace(slot, next)
}

fn refresh_channel() -> u8 {
    let original = ChannelCell{limit: u8(174), flags: u8(83)};
    let desired = u8(9);
    let prior = loan_write(original@flags) { |permit|
        let displaced = update_slot(permit, desired);
        displaced
    };
    let current = original@flags;
    let nearby = original@limit;
    let result = prior;
    result
}

fn main() -> unit {
    let delivered = refresh_channel();
    let reported = delivered;
    return unit;
}
