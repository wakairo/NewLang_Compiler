struct Depth { width: usize }
struct Route { depth: Depth, mode: u8, ready: bool }
struct Snapshot { previous: Depth, current: Route, original_width: usize }
fn build(mode: u8, depth: Depth, ready: bool) -> Route {
    Route { ready: ready, mode: mode, depth: depth }
}
fn update(left: Route, right: Route, use_left: bool, incoming: Depth) -> Snapshot {
    let joined = if (use_left) {
        let copied = left;
        copied
    } else {
        build(right@mode, right@depth, right@ready)
    };
    let displaced = loan_write(joined@depth) { |target| replace(target, incoming) };
    let start_depth = left@depth;
    Snapshot { previous: displaced, current: joined, original_width: start_depth@width }
}
fn main() -> unit {
    let yes = usize(2) < usize(5);
    let no = usize(5) < usize(2);
    let left = Route { mode: u8(23), ready: no, depth: Depth { width: usize(101) } };
    let right = Route { depth: Depth { width: usize(271) }, ready: yes, mode: u8(57) };
    let limit = Depth { width: usize(401) };
    let a = update(left, right, yes, limit);
    let Snapshot { previous, current, original_width } = a;
    let first_old = previous@width;
    let first_mode = current@mode;
    let first_ready = current@ready;
    let first_depth = current@depth;
    let first_now = first_depth@width;
    let b = update(left, right, no, limit);
    let before = b@previous;
    let second_old = before@width;
    let Route { depth, mode, ready } = b@current;
    let second_now = depth@width;
    let retained = right@depth;
    let original_right = retained@width;
    unit
}
