struct Meter { count: usize, serial: u8 }
struct Report { previous: usize, current: usize, serial: u8 }

fn choose(original: Meter, first: bool) -> Report {
    if (first) {
        let old = loan_write(original@count) { |target| replace(target, usize(127)) };
        return Report { previous: old, current: original@count, serial: original@serial };
    } else {
        let old = loan_write(original@count) { |target| replace(target, usize(179)) };
        return Report { previous: old, current: original@count, serial: original@serial };
    }
}

fn main() -> unit {
    let yes = usize(11) < usize(23);
    let no = usize(23) < usize(11);
    let start = Meter { count: usize(73), serial: u8(19) };
    let first = choose(start, yes);
    let second = choose(start, no);
    let original = start@count;
    unit
}
