sum Position { Empty, Held(LifetimeDomain), }

fn main() -> unit {
    let initial = Position::Held(lifetime_domain());
    let result = loop (value = initial, count = usize(0)) {
        if (count < usize(2)) {
            continue(value, count + usize(1));
        } else {
            break value;
        }
    };
    match result {
        Empty => { unit },
        Held(life) => { finalize_domain(life) },
    }
}
