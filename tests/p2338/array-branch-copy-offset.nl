fn change(input: Array<usize,3>, i: usize, requested: usize, incoming: usize) -> Array<usize,3> {
    let copied = input;
    loan_write(copied) { |root|
        let whole = array_span(root);
        let other = subspan(whole, usize(0), usize(1));
        let checked_i = i;
        if (checked_i == requested && checked_i < usize(1)) {
            let index = checked_i + usize(1);
            replace(element(whole, index), incoming);
            unit
        } else { unit };
        unit
    };
    copied
}

fn pick(input: Array<usize,3>, index: usize) -> usize {
    loan_read(input) { |root|
        let whole = array_span(root);
        if (index < len(whole)) { read(element(whole, index)) } else { usize(0) }
    }
}

fn main() -> unit {
    let original = Array<usize,3>{usize(29), usize(57), usize(83)};
    let written = change(original, usize(0), usize(0), usize(71));
    let untouched = change(written, usize(1), usize(1), usize(103));
    let next = change(untouched, usize(0), usize(0), usize(97));
    let result_1 = pick(original, usize(1));
    assert(result_1 == usize(57));
    let result_2 = pick(written, usize(1));
    assert(result_2 == usize(71));
    let result_3 = pick(untouched, usize(1));
    assert(result_3 == usize(71));
    let result_4 = pick(next, usize(1));
    assert(result_4 == usize(97));
    let result_5 = pick(next, usize(0));
    assert(result_5 == usize(29));
    let result_6 = pick(next, usize(2));
    assert(result_6 == usize(83));
    unit
}
