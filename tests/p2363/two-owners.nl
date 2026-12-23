fn main() -> unit {
    let left = Array<u8,2>{u8(1),u8(2)};
    let right = Array<u8,2>{u8(3),u8(4)};
    loan_write(left) { |a|
        let one = array_span(a);
        loan_write(right) { |b|
            let two = array_span(b);
            loop (i = usize(0)) {
                if (i < len(two)) {
                    store(element(two, i), u8(0));
                    store(element(one, usize(0)), u8(0));
                    continue(i + usize(1));
                } else { break unit; }
            }
        }
    };
    unit
}
