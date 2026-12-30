struct Letter { seal: u8 }
struct Claim { root: ptr<Letter>, room: Allocation, rule: LifetimeDomain }
sum Cabinet { Vacant, Sealed(Claim), }

fn put_letter(slot: ref<write,Cabinet>, claim: Claim) -> Cabinet {
    replace(slot, Cabinet::Sealed(claim))
}

fn close_letter(displaced: Cabinet) -> u8 {
    match displaced {
        Vacant => { u8(0) },
        Sealed(claim) => {
            let Claim { root, room, rule } = claim;
            let letter = loan_read(rule) { |stable|
                let actual = ref_from_ptr(read, root, stable);
                read(actual)
            };
            let open = loan_exclusive_read(rule) { |ending| destroy(root, ending) };
            let all = erase_slot<Letter>(open);
            finalize_domain(rule);
            deallocate(room, all);
            letter@seal
        },
    }
}

fn take_letter(slot: ref<write,Cabinet>) -> Cabinet { replace(slot, Cabinet::Vacant) }

fn main() -> unit {
    match try_allocate_one<Letter>() {
        None => { unit },
        Some(first_grant) => {
            let OneBacking { allocation: first_room, raw: first_raw } = first_grant;
            let first_slot = into_slot<Letter>(first_raw);
            let first_rule = lifetime_domain();
            let first_root = loan_read(first_rule) { |stable|
                initialize(first_slot, Letter { seal: u8(5) }, stable)
            };
            let cabinet = Cabinet::Vacant;
            let previous = loan_write(cabinet) { |w|
                put_letter(w, Claim { root: first_root, room: first_room, rule: first_rule })
            };
            let absent = close_letter(previous);
            assert(absent == u8(0));

            match try_allocate_one<Letter>() {
                None => {
                    let kept = loan_write(cabinet) { |w| take_letter(w) };
                    let seen = close_letter(kept);
                    assert(seen == u8(5));
                    let empty = close_letter(cabinet);
                    assert(empty == u8(0))
                },
                Some(second_grant) => {
                    let OneBacking { allocation: second_room, raw: second_raw } = second_grant;
                    let second_slot = into_slot<Letter>(second_raw);
                    let second_rule = lifetime_domain();
                    let second_root = loan_read(second_rule) { |stable|
                        initialize(second_slot, Letter { seal: u8(9) }, stable)
                    };
                    let first = loan_write(cabinet) { |w|
                        put_letter(w, Claim { root: second_root, room: second_room, rule: second_rule })
                    };
                    let prior = close_letter(first);
                    assert(prior == u8(5));
                    let second = loan_write(cabinet) { |w| take_letter(w) };
                    let current = close_letter(second);
                    assert(current == u8(9));
                    let empty = close_letter(cabinet);
                    assert(empty == u8(0))
                },
            }
        },
    }
}
