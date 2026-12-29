sum Position { Empty, Held(LifetimeDomain), }

fn main() -> unit {
    let initial = Position::Held(lifetime_domain());
    let result = loop (value = initial, count = usize(0)) {
        match value {
            Empty => { break Position::Empty; },
            Held(life) => {
                if (count < usize(2)) {
                    continue(Position::Held(life), count + usize(1));
                } else {
                    break Position::Held(life);
                }
            },
        }
    };
    match result {
        Empty => { unit },
        Held(life) => { finalize_domain(life) },
    }
}
