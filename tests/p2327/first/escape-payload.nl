struct Item { data: u8 }
sum Bundle { Held(Item) }
fn main() -> unit {
    let source = Bundle::Held(Item { data: u8(1) });
    let escaped = loan_read(source) { |live|
        match live { Held(payload) => { payload }, }
    };
    let stale = read(escaped);
    unit
}
