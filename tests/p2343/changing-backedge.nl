fn count(input: Array<u8,2>, n: usize) -> usize {
    loan_write(input) { |root|
        let view = array_span(root);
        loop (i = usize(0)) {
            if (i < n) {
                store(element(view, usize(0)), u8(97));
                continue(i + usize(1));
            } else { break i; }
        }
    }
}
fn main() -> unit { unit }
