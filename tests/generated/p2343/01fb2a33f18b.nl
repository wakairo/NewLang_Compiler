fn count(input: Array<u8,2>) -> usize {
    loop (i = usize(0)) {
        loan_read(input) { |root| break i; }
    }
}
fn main() -> unit { unit }
