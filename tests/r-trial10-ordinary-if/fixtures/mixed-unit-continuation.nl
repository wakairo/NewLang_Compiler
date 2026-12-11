fn echo_unit_path(payload: u8) -> u8 {
    let actual_helper_argument = payload;
    actual_helper_argument
}
fn continue_once(flag: bool) -> unit {
    if (flag) { return unit; } else { unit };
    let continuation_result = echo_unit_path(u8(74));
    unit
}
fn main() -> unit {
    continue_once(usize(2) < usize(3));
    let early_caller_resumed = usize(2) < usize(3);
    continue_once(usize(3) < usize(2));
    let normal_caller_resumed = usize(2) < usize(3);
    unit
}
