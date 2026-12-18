struct Item { data: u8 }
sum Bundle { Held(Item) }
fn main() -> unit {
    let source = Bundle::Held(Item { data: u8(1) });
    let old = loan_read(source) { |live|
        match live { Held(payload) => { replace(payload, Item { data: u8(2) }) }, }
    };
    unit
}
