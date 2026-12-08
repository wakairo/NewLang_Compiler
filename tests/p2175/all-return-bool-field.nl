struct Port { mode: bool, sibling: usize, tag: u8 }

fn choose_mode(destination: ref<write,bool>, take_first: bool, yes: bool, no: bool) -> bool {
    if (take_first) {
        let old = replace(destination, yes);
        return old;
    } else {
        let old = replace(destination, no);
        return old;
    }
}

fn main() -> unit {
    let yes = usize(1) < usize(4);
    let no = usize(4) < usize(1);
    let port = Port { mode: no, sibling: usize(95), tag: u8(7) };
    let old = loan_write(port@mode) { |writer| choose_mode(writer, yes, yes, no) };
    let current = port@mode;
    let sibling = port@sibling;
    old;
    current;
    sibling;
    unit
}
