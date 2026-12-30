struct Letter { seal: u8 }
struct Claim { root: ptr<Letter>, room: Allocation, rule: LifetimeDomain }
sum Cabinet { Vacant, Sealed(Claim), }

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

fn open_letter(v: u8) -> Cabinet {
    match try_allocate_one<Letter>() {
        None => { Cabinet::Vacant },
        Some(grant) => {
            let OneBacking { allocation: room, raw } = grant;
            let place = into_slot<Letter>(raw);
            let rule = lifetime_domain();
            let root = loan_read(rule) { |stable| initialize(place, Letter { seal: v }, stable) };
            Cabinet::Sealed(Claim { root: root, room: room, rule: rule })
        },
    }
}

struct Closed { first: u8, second: u8 }
fn close_two(first: Cabinet, second: Cabinet, limit: u8) -> Closed {
    let left = close_letter(first);
    let right = close_letter(second);
    if (left > limit) { return Closed { first: right, second: left }; } else { unit };
    Closed { first: left, second: right }
}
fn main() -> unit {
    let a = open_letter(u8(5));
    let b = open_letter(u8(9));
    let result = close_two(a, b, u8(0));
    let n = result@first;
    assert(n == u8(9) || n == u8(0));
    let empty = close_two(Cabinet::Vacant, Cabinet::Vacant, u8(0));
    assert(empty@first == u8(0))
}
