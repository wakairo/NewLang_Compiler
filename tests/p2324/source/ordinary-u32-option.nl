fn measure(input: Option<u32>) -> u32 {
    match input {
        None => { u32(47) },
        Some(value) => { value },
    }
}
fn main() -> unit {
    let present = measure(Option<u32>::Some(u32(70001)));
    let absent = measure(Option<u32>::None);
    assert(present == u32(70001));
    assert(absent == u32(47));
    unit
}
