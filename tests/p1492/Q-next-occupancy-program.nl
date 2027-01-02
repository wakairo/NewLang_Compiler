fn next_occupancy(occupied: usize) -> usize {
    if (occupied < usize(16)) {
        let next = occupied + usize(1);
        next
    } else {
        occupied
    }
}

fn answer() -> usize {
    let next = next_occupancy(usize(11));
    let saved = next;
    saved
}

fn main() -> unit {
    answer();
    unit
}
