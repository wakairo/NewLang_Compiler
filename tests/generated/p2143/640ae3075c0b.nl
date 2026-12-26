fn keep(count: usize, unused: usize) -> usize {
    let saved = count;
    return saved;
}

fn choose(input: usize, large: usize, small: usize) -> usize {
    let enough = input >= usize(640);
    if (enough) {
        let chosen = keep(large, small);
        chosen
    } else {
        let keep = large;
        keep(small, large)
    }
}

fn main() -> unit {
    let wide = choose(usize(704), usize(9001), usize(57));
    let short = choose(usize(639), usize(9001), usize(57));
    let observed = keep(wide, short);
    let retained = short;
    unit
}
