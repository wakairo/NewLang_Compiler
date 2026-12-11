struct Register { code: u8 }

fn quantify(upper: bool) -> usize {
    if (upper) {
        let division_value = usize(23) / usize(4);
        let remainder_value = usize(23) % usize(4);
        let then_quantity = division_value + remainder_value;
        then_quantity
    } else {
        let subtraction_value = usize(10) - usize(3);
        let else_quantity = subtraction_value * usize(2);
        else_quantity
    }
}
fn receive_quantity(actual: usize) -> usize { actual }
fn main() -> unit {
    let marker = Register { code: u8(71) };
    let original_code = marker@code;
    let forward = receive_quantity(quantify(usize(2) < usize(3)));
    let backward = receive_quantity(quantify(usize(3) < usize(2)));
    let preserved_code = marker@code;
    unit
}
