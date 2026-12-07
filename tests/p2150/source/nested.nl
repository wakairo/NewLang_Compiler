struct Route { marker: u8, lane: u8 }

fn choose(input: Route) -> u8 {
    let copied = input@lane;
    copied
}

fn relay(item: Route) -> u8 {
    let delivered = choose(item);
    delivered
}

fn main() -> unit {
    let original = Route{lane: u8(147), marker: u8(26)};
    let selected = relay(original);
    let lane_after = original@lane;
    let marker_after = original@marker;
    let saved = selected;
    return unit;
}
