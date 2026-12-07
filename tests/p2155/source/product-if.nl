struct Choice { count: usize }
fn choose(a: Choice, b: Choice, flag: bool) -> Choice {
    if (flag) { a } else { b }
}
fn main() -> unit {
    let flag = usize(5) > usize(3);
    let selection = choose(Choice { count: usize(15) }, Choice { count: usize(89) }, flag);
    let value = selection@count;
    unit
}
