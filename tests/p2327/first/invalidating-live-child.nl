struct Item { data: u8 }
sum Bundle { Held(Item) }
fn main() -> unit {
    let source = Bundle::Held(Item { data: u8(1) });
    loan_write(source) { |live|
        match live {
            Held(payload) => {
                let old = replace(live, Bundle::Held(Item { data: u8(2) }));
                let leaked = read(payload);
                unit
            },
        }
    };
    unit
}
