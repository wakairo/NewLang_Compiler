struct Meter { count: usize, serial: u8 }
struct Report { previous: usize, current: usize, serial: u8, early: u8 }

fn choose(original: Meter, exit_now: bool) -> Report {
    let previous = if (exit_now) {
        let old = loan_write(original@count) { |target| replace(target, usize(197)) };
        return Report { previous: old, current: original@count, serial: original@serial, early: u8(1) };
    } else {
        loan_write(original@count) { |target| replace(target, usize(277)) }
    };
    Report { previous: previous, current: original@count, serial: original@serial, early: u8(0) }
}

fn reversed(original: Meter, continue_now: bool) -> Report {
    let previous = if (continue_now) {
        loan_write(original@count) { |target| replace(target, usize(571)) }
    } else {
        let old = loan_write(original@count) { |target| replace(target, usize(631)) };
        return Report { previous: old, current: original@count, serial: original@serial, early: u8(2) };
    };
    Report { previous: previous, current: original@count, serial: original@serial, early: u8(0) }
}

fn main() -> unit {
    let yes = usize(41) < usize(83);
    let no = usize(83) < usize(41);
    let start = Meter { count: usize(107), serial: u8(131) };
    let first = choose(start, yes);
    let second = choose(start, no);
    let third = reversed(start, yes);
    let fourth = reversed(start, no);
    let original = start@count;
    unit
}
