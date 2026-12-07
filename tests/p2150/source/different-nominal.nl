struct Route { marker: u8, lane: u8 }

struct Impostor { marker: u8, lane: u8 }

fn choose(input: Route) -> u8 {
    let copied = input@lane;
    copied
}

fn main() -> unit {
    let original = Impostor{lane: u8(147), marker: u8(26)};
    let selected = choose(original);
    let lane_after = original@lane;
    let marker_after = original@marker;
    let saved = selected;
    return unit;
}
