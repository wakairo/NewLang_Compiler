fn main() -> unit {
    let left = usize(23);
    let right = usize(4);
    let picked = if (right < left) { left / usize(4) } else { left % usize(4) };
    let reversed = if (left < right) { left / usize(4) } else { left % usize(4) };
    let copied = picked;
    unit
}
