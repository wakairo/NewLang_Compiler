fn within(amount: usize) -> bool { amount >= usize(640) }
fn count(amount: usize) -> usize { amount }
fn use(left: usize, selected: usize, right: usize) -> usize { selected }

fn main() -> unit {
    let first = use(count(usize(9)),
                    if (within(usize(640))) { count(usize(511)) } else { count(usize(23)) },
                    count(usize(7)));
    let second = use(count(usize(9)),
                     if (within(usize(639))) { count(usize(511)) } else { count(usize(23)) },
                     count(usize(7)));
    let delivered = first;
    let retained = second;
}
