struct Settings { speed: u8, checksum: u8 }

fn inspect(tag: u8, state: Settings) -> u8 {
    let Settings{checksum, speed} = state;
    let still_live = state@speed;
    return checksum;
}

fn main() -> unit {
    let knobs = Settings{checksum: u8(219), speed: u8(83)};
    let revision = u8(5);
    let answer = inspect(revision, knobs);
    let checksum = knobs@checksum;
    let original_speed = knobs@speed;
    let retained_answer = answer;
    unit
}
