fn clear(a: Array<u8,6>) -> Array<u8,6> {
    let b = a;
    loan_write(b) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < len(view)) { loop (j = usize(0)) {
                if (j < len(view)) {
                    store(element(view, j), u8(0));
                    continue(j + usize(1));
                } else { break unit; }
            }; continue(i + usize(1)); } else { break unit; }
        }
    };
    b
}
fn main() -> unit { let a = Array<u8,6>{u8(1),u8(2),u8(3),u8(4),u8(5),u8(6)}; let c = clear(a); unit }
