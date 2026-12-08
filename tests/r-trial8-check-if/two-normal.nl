struct Gauge<A> { marker: u8, amount: A }
struct Crate { payload: Gauge<usize>, seal: u8 }
struct Ticket { code: u8, displaced: Gauge<usize> }
struct Report {
    ticket: Ticket, observed: Gauge<usize>, seal: u8, archive: Gauge<usize>
}

fn both_paths(choose: bool) -> Report {
    let working = Crate {
        seal: u8(109), payload: Gauge<usize> { amount: usize(513), marker: u8(19) }
    };
    let archive = working;
    let ticket = if (choose) {
        let old_left = loan_write(working@payload) { |left|
            replace(left, Gauge<usize> { marker: u8(29), amount: usize(701) })
        };
        Ticket { displaced: old_left, code: u8(41) }
    } else {
        let old_right = loan_write(working@payload) { |right|
            replace(right, Gauge<usize> { amount: usize(887), marker: u8(31) })
        };
        Ticket { code: u8(53), displaced: old_right }
    };
    let Ticket { displaced, code } = ticket;
    let Gauge<usize> { amount, marker } = displaced;
    let restored = Gauge<usize> { marker: marker, amount: amount };
    let observed = working@payload;
    let relayed = Ticket { code: code, displaced: restored };
    Report { ticket: relayed, observed: observed, seal: working@seal, archive: archive@payload }
}

fn main() -> unit {
    let small = usize(3);
    let large = usize(11);
    let take_left = small < large;
    let take_right = large < small;
    let left = both_paths(take_left);
    let right = both_paths(take_right);
    left;
    right;
    unit
}
