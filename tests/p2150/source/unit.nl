struct Route { marker: u8, lane: u8 }

fn choose(input: Route) -> unit {
    let copied = input@lane;
    unit
}

fn main() -> unit {
    let original = Route{lane: u8(147), marker: u8(26)};
    choose(original);
    let lane_after = original@lane;
    let marker_after = original@marker;
    return unit;
}
