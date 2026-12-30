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

sum Outcome { NoRoom, Rejected(u8), Opened(Claim), }

fn request(value: u8) -> Outcome {
    if (value > u8(9)) { return Outcome::Rejected(value); } else { unit };
    match open_letter(value) {
        Vacant => { Outcome::NoRoom },
        Sealed(claim) => { Outcome::Opened(claim) },
    }
}

fn main() -> unit {
    match request(u8(5)) {
        NoRoom => { unit },
        Rejected(why) => { assert(why > u8(9)) },
        Opened(claim) => {
            let seal = close_letter(Cabinet::Sealed(claim));
            assert(seal == u8(5))
        },
    }
}
