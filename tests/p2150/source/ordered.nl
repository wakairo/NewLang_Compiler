struct Route { marker: u8, lane: u8 }

fn choose(input: Route) -> u8 {
    let copied = input@lane;
    copied
}

fn signal(code: u8) -> u8 {
    let saved = code;
    saved
}

fn main() -> unit {
    let original = Route{lane: u8(147), marker: u8(26)};
    let selected = choose(Route{marker: signal(u8(209)), lane: signal(u8(51))});
    let lane_after = original@lane;
    let marker_after = original@marker;
    let saved = selected;
    return unit;
}
