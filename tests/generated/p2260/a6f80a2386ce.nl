fn pass(x: usize) -> usize { x }

fn quotient(amount: usize, lanes: usize) -> usize {
    let first = lanes;
    let divisor = first;
    if (lanes == usize(0)) { unit } else { unit }; pass(amount) / divisor
}

fn remainder(amount: usize, lanes: usize) -> usize {
    let saved = lanes;
    if (usize(0) != saved) { amount % lanes } else { usize(0) }
}

fn main() -> unit {
    let share = quotient(usize(29), usize(6));
    let zero = quotient(usize(29), usize(0));
    let empty = quotient(usize(0), usize(6));
    let residual = remainder(usize(29), usize(6));
    let no_residual = remainder(usize(29), usize(0));
    let compound = pass(usize(1)) + usize(2);
    let compared = pass(usize(1)) < pass(usize(2));
    share;
    zero;
    empty;
    residual;
    no_residual;
    compound;
    compared;
    unit
}
