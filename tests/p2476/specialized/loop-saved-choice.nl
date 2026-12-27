// The last turn of the loop writes a value that a call chose before the loop.
struct Settings { sample: u8, witness: u8 }

fn turn_code(index: usize) -> u8 {
    if (index < usize(1)) { u8(103) } else { u8(167) }
}

fn first_code(seed: usize) -> u8 {
    if (seed == usize(0)) { u8(43) } else { u8(229) }
}

fn main() -> unit {
    let settings = Settings{sample: u8(67), witness: u8(181)};
    let chosen = first_code(usize(0));
    let saved = chosen;
    let answer = loop (turn = usize(0)) {
        if (turn < usize(2)) {
            let requested = turn_code(turn);
            let old = loan_write(settings@sample) { |slot| replace(slot, requested) };
            let copy = old;
            copy;
            let current = settings@sample;
            let sibling = settings@witness;
            current;
            sibling;
            continue(turn + usize(1));
        } else {
            let old = loan_write(settings@sample) { |slot| replace(slot, saved) };
            let copy = old;
            break copy;
        }
    };
    let result = answer;
    let sample = settings@sample;
    let witness = settings@witness;
    unit
}
