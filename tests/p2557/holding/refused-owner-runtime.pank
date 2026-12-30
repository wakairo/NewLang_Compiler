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

sum Stored { Done(u8), Refused(Claim), }
fn try_put(claim: Claim, full: bool) -> Stored {
    if (full) { Stored::Refused(claim) } else { Stored::Done(close_letter(Cabinet::Sealed(claim))) }
}
fn work(full: bool) -> unit {
    match try_allocate_one<Letter>() {
        None => { unit },
        Some(grant) => {
            let OneBacking { allocation: room, raw } = grant;
            let place = into_slot<Letter>(raw);
            let rule = lifetime_domain();
            let root = loan_read(rule) { |stable| initialize(place, Letter { seal: u8(5) }, stable) };
            let claim = Claim { root: root, room: room, rule: rule };
            match try_put(claim, full) {
                Done(n) => { assert(n == u8(5)) },
                Refused(back) => { let n = close_letter(Cabinet::Sealed(back)); assert(n == u8(5)) },
            }
        },
    }
}
fn main() -> unit { work(true); work(false) }
