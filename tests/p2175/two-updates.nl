struct Reading { amount: usize, code: u8 }
struct Meter { entry: Reading, serial: u8 }
struct Result { displaced: Reading, current: Reading, serial: u8, selected: u8 }
struct Pick { old: Reading, tag: u8 }

fn choose(original: Meter, a: Reading, b: Reading, first: bool) -> Result {
    let pick = if (first) {
        let old = loan_write(original@entry) { |target| replace(target, a) };
        Pick { old: old, tag: u8(31) }
    } else {
        let old = loan_write(original@entry) { |target| replace(target, b) };
        Pick { tag: u8(93), old: old }
    };
    let Pick { old, tag } = pick;
    Result { displaced: old, current: original@entry, serial: original@serial, selected: tag }
}

fn main() -> unit {
    let yes = usize(3) < usize(7);
    let no = usize(7) < usize(3);
    let start = Meter { entry: Reading { amount: usize(51), code: u8(23) }, serial: u8(67) };
    let a = Reading { amount: usize(281), code: u8(89) };
    let b = Reading { code: u8(143), amount: usize(491) };
    let first = choose(start, a, b, yes);
    let second = choose(start, a, b, no);
    let original = start@entry;
    unit
}
