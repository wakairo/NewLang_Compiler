// The arm for a refused allocation ends the function.
struct Node { next: Option<ptr<Node>>, value: u8 }

fn run() -> unit {
    match try_allocate_one<Node>() {
        None => { return unit; },
        Some(backing) => {
            let OneBacking { allocation, raw } = backing;
            let life = lifetime_domain();
            let slot = into_slot<Node>(raw);
            let node = loan_read(life) { |stable|
                initialize(slot, Node{next: Option<ptr<Node>>::None, value: u8(41)}, stable)
            };
            let value = loan_read(life) { |stable|
                let reader = ref_from_ptr(read, node, stable);
                read(reader@value)
            };
            let empty = loan_exclusive_read(life) { |ending| destroy(node, ending) };
            let storage = erase_slot<Node>(empty);
            finalize_domain(life);
            deallocate(allocation, storage);
            unit
        },
    }
}

fn main() -> unit { run() }
