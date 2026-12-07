struct Route { marker: u8, lane: u8 }

fn choose(input: Route) -> u8 {
    let old = loan_write(input@lane) { |field| replace(field, u8(58)) };
    let now = input@lane;
    let neighbor = input@marker;
    now
}

fn main() -> unit {
    let original = Route{lane: u8(147), marker: u8(26)};
    let selected = choose(original);
    let lane_after = original@lane;
    let marker_after = original@marker;
    let saved = selected;
    return unit;
}
