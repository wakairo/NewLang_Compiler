struct Node { next: Option<ptr<Node>>, payload: u8, }

fn main() -> unit {
    match try_allocate_one<Node>() {
        None => { unit },
        Some(first) => {
            match try_allocate_one<Node>() {
                None => {
                let OneBacking { allocation, raw } = first;
                deallocate(allocation, raw);
                unit
                },
                Some(second) => {
                let keep_first = usize(1) < usize(2);
                let picked = if (keep_first) {
                    let OneBacking { allocation, raw } = second;
                    deallocate(allocation, raw);
                    let moved = first;
                    let repeated = first;
                    moved
                } else {
                    let OneBacking { allocation, raw } = first;
                    deallocate(allocation, raw);
                    second
                };
                let OneBacking { allocation, raw } = picked;
                deallocate(allocation, raw);
                unit
                },
            }
        },
    }
}
