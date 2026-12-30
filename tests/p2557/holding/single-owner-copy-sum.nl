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

sum Report { Empty, Had(u8), }

fn report(displaced: Cabinet) -> Report {
    match displaced {
        Vacant => { Report::Empty },
        Sealed(claim) => {
            let seal = delegated_close(Cabinet::Sealed(claim));
            Report::Had(seal)
        },
    }
}

fn delegated_close(displaced: Cabinet) -> u8 {
    let seal = close_letter(displaced);
    seal
}

fn main() -> unit {
    match report(open_letter(u8(5))) {
        Empty => { unit },
        Had(seal) => { assert(seal == u8(5)) },
    }
}
