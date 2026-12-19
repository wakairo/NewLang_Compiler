fn find(input: Array<u8,2>) -> usize {
    loan_read(input) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < len(view)) {
                let value = usize(read(element(view, i)));
                if (value == usize(73)) { break i; } else { continue(i + usize(1)); }
            } else { break i; }
        }
    }
}

fn main() -> unit {
    let found = find(Array<u8,2>{u8(31), u8(73)});
    assert(found == usize(1));
    unit
}
