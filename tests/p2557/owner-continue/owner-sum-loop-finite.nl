sum Position { Empty, Held(LifetimeDomain), }

fn main() -> unit {
    let initial = Position::Held(lifetime_domain());
    loop (value = initial, again = true) {
        if (again) {
            continue(value, false);
        } else {
            match value {
                Empty => { unit },
                Held(life) => { finalize_domain(life) },
            };
            break unit;
        }
    }
}
