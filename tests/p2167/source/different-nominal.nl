struct First { count: usize }
struct Second { count: usize }
fn select(a: First, b: Second, flag: bool) -> First {
    if (flag) { a } else { b }
}
fn main() -> unit { unit }
