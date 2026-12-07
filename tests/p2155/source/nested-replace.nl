struct Pairing { data: Reading, tag: u8 }
struct Reading { count: usize }
fn changed(item: Pairing, incoming: Reading) -> Pairing {
    let prior = loan_write(item@data) { |w| replace(w, incoming) };
    let displaced = prior@count;
    let active = item@data;
    let updated = active@count;
    Pairing { data: item@data, tag: item@tag }
}
fn main() -> unit {
    let initial = Pairing { data: Reading { count: usize(4019) }, tag: u8(23) };
    let result = changed(initial, Reading { count: usize(7311) });
    let Pairing { data, tag } = result;
    let next = data@count;
    let origin = initial@data;
    let unchanged = origin@count;
    unit
}
