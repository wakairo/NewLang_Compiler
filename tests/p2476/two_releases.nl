struct Cell { value: u8, }

fn main() -> unit {
    match try_allocate_one<Cell>() {
        None => { unit },
        Some(first) => {
            match try_allocate_one<Cell>() {
                None => {
                    let OneBacking { allocation, raw } = first;
                    deallocate(allocation, raw);
                    unit
                },
                Some(second) => {
                    let OneBacking { allocation, raw } = second;
                    deallocate(allocation, raw);
                    { let OneBacking { allocation, raw } = first; deallocate(allocation, raw); unit }
                },
            }
        },
    }
}
