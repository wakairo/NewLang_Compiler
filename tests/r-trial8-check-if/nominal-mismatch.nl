struct East { value: u8, guard: u8 }
struct West { value: u8, guard: u8 }

fn bad_nominal(choose: bool) -> unit {
    let rejected = if (choose) {
        East { value: u8(42), guard: u8(69) }
    } else {
        West { value: u8(42), guard: u8(69) }
    };
    rejected;
    unit
}

fn main() -> unit {
    unit
}
