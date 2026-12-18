struct Sample { count: u8 }
struct Different { count: u8 }
fn accept(input: Option<Sample>) -> unit { input; unit }
fn main() -> unit {
    accept(Option<Different>::Some(Different { count: u8(2) }));
    unit
}
