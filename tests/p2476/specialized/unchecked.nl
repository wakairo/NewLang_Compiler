struct Unrelated { value: u8 }
struct Node { next: Option<ptr<Node>>, payload: u8 }
fn work(n: usize) -> unit {
    match try_allocate_one<Node>() {
        None => {
            unit },
        Some(bundle) => {
            let OneBacking { allocation: a_owner, raw: a_raw } = bundle;
            let a_slot = into_slot<Node>(a_raw);
            let a_life = lifetime_domain();
            let a = loan_read(a_life) { |s|
                initialize(a_slot, Node { next: Option<ptr<Node>>::None, payload: u8(7) }, s)
            };
            match try_allocate_one<Node>() {
                None => { let a_empty = loan_exclusive_read(a_life) { |e| destroy(a, e) };
                    let a_full = erase_slot<Node>(a_empty);
                    finalize_domain(a_life);
                    deallocate(a_owner, a_full);
                    unit },
                Some(bundle) => {
                    let OneBacking { allocation: b_owner, raw: b_raw } = bundle;
                    let b_slot = into_slot<Node>(b_raw);
                    let b_life = lifetime_domain();
                    let b = loan_read(b_life) { |s|
                        initialize(b_slot, Node { next: Option<ptr<Node>>::None, payload: u8(9) }, s)
                    };
                    let p = if (n < usize(2)) { a } else { b };
                    let x = loan_read(a_life) { |s| let r = unchecked ref_from_ptr(read, p, s); read(r@payload) };
                    assert(x == u8(7));
                    let b_empty = loan_exclusive_read(b_life) { |e| destroy(b, e) };
                    let b_full = erase_slot<Node>(b_empty);
                    finalize_domain(b_life);
                    deallocate(b_owner, b_full);
                    let a_empty = loan_exclusive_read(a_life) { |e| destroy(a, e) };
                    let a_full = erase_slot<Node>(a_empty);
                    finalize_domain(a_life);
                    deallocate(a_owner, a_full);
                    unit
                },
            };
            unit
        },
    }
}
fn main() -> unit { work(usize(1)); unit }
