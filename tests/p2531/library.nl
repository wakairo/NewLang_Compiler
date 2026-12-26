extern(c) type List;
extern(c, struct tagged) type Tagged;
unchecked extern(c) fn list_put(l: ref<write,List>, text: span<read,u8>) -> i32;
unchecked extern(c) fn list_used(l: ref<read,List>) -> usize;
unchecked extern(c) fn list_join(to: ref<write,List>, from: ref<read,Tagged>) -> unit;
unchecked extern(c, sort4) fn sort(v: ref<write,Array<i32,4>>) -> unit;
unchecked extern(c) fn sum(p: span<read,u8>) -> u32;
unchecked extern(c) fn move(to: span<write,u8>, from: span<read,u8>) -> unit;
unchecked extern(c) fn maybe(p: Option<span<read,u32>>, out: ref<write,Array<bool,1>>) -> unit;
unchecked extern(c) fn bump(x: ref<write,i32>, by: ref<read,i32>) -> unit;
unchecked extern(c) fn is_big(v: u64) -> bool;
unchecked extern(c) fn tick() -> i64;
unchecked extern(c, read) fn c_read(from: i32, to: span<write,u8>) -> i64;
// The names of the parameters are those of C that a wrapper could hide.
unchecked extern(c) fn plus(plus: i32, stderr: i32) -> i32;

fn put(l: ref<write,List>, text: span<read,u8>) -> i32 {
    if (len(text) == usize(0)) { i32(-2) } else { list_put(l, text) }
}
export(c) fn add_name(nonnull l: ref<write,List>, nonnull text: span<read,u8>) -> i32 { put(l, text) }
export(c) fn used(nonnull l: ref<read,List>) -> usize { list_used(l) }
export(c) fn join(nonnull to: ref<write,List>, nonnull from: ref<read,Tagged>) -> unit { list_join(to, from) }
export(c) fn both(nonnull a: ref<read,List>, nonnull b: ref<read,List>) -> usize {
    let n = list_used(a);
    let k = list_used(b);
    if (n < usize(1000)) { if (k < usize(1000)) { n + k } else { n } } else { k }
}
export(c) fn smallest(a: i32, b: i32, c: i32, d: i32) -> i32 {
    let v = Array<i32,4>{a, b, c, d};
    loan_write(v) { |r| sort(r); };
    loan_read(v) { |r| read(element(array_span(r), usize(0))) }
}
export(c) fn total(nonnull p: span<read,u8>) -> u32 { sum(p) }
export(c) fn empty_heap() -> u32 {
    match try_heap_array<u8>(usize(0)) { None => { u32(9) }, Some(h) => {
        let b = h;
        let s = loan_read(b) { |r| sum(array_span(r)) };
        release_heap(b); s }, }
}
export(c) fn copy(nonnull to: span<write,u8>, nonnull from: span<read,u8>) -> unit { move(to, from) }
export(c) fn none(p: Option<span<read,u32>>) -> bool {
    let b = Array<bool,1>{false};
    loan_write(b) { |r| maybe(p, r); };
    loan_read(b) { |r| read(element(array_span(r), usize(0))) }
}
export(c) fn twice(x: i32) -> i32 {
    let v = x; let w = x;
    loan_write(v) { |r| loan_read(w) { |q| bump(r, q); }; };
    v
}
export(c) fn add(nonnull x: ref<write,i32>, nonnull y: ref<read,i32>) -> unit { bump(x, y) }
export(c) fn big(v: u64) -> bool { is_big(v) }
// Every call runs, also one whose result nothing uses.
export(c) fn ticks() -> i64 { tick(); let a = tick(); let b = tick(); tick(); if (a < b) { b } else { i64(0) } }
export(c) fn first_byte(from: i32) -> i32 {
    let v = Array<u8,2>{u8(7), u8(7)};
    let n = loan_write(v) { |r| c_read(from, array_span(r)) };
    if (n <= i64(0)) { return i32(-1); } else { unit };
    loan_read(v) { |r| i32(read(element(array_span(r), usize(0)))) }
}
export(c) fn sum_of(a: i32, b: i32) -> i32 { plus(a, b) }

// An owner that a sum carries is lent to C, and a sum carries it back (section 26.26a).
struct Unsent { data: HeapArray<u8>, code: i64 }
sum Sent { Done(u32), Refused(Unsent), }
fn receive(old: Unsent, from: i32) -> Sent {
    let Unsent { data, code } = old;
    let n = loan_write(data) { |r| c_read(from, array_span(r)) };
    if (n <= i64(0)) {
        let next = if (code < i64(9000)) { code + i64(1) } else { code };
        return Sent::Refused(Unsent { data: data, code: next });
    } else { unit };
    let s = loan_read(data) { |r| sum(array_span(r)) };
    release_heap(data);
    Sent::Done(s)
}
// A sum comes in and goes out with the same owner, which C has written.
fn fill(s: Sent) -> Sent {
    match s {
        Done(n) => { Sent::Done(n) },
        Refused(u) => {
            let Unsent { data, code } = u;
            let nine = Array<u8,2>{u8(9), u8(9)};
            loan_write(data) { |r| loan_read(nine) { |q| move(array_span(r), array_span(q)); }; };
            if (code == i64(7)) { release_heap(data); return Sent::Done(u32(7)); } else { unit };
            Sent::Refused(Unsent { data: data, code: code })
        },
    }
}
export(c) fn receive_twice(first: i32, second: i32) -> i64 {
    match try_heap_array<u8>(usize(2)) { None => { i64(-1) }, Some(h) => {
        match receive(Unsent { data: h, code: i64(0) }, first) {
            Done(n) => { i64(n) },
            Refused(u) => {
                let Unsent { data, code } = u;
                match receive(Unsent { data: data, code: i64(1000) }, second) {
                    Done(n) => { i64(n) },
                    Refused(v) => { let Unsent { data: d, code: c } = v; release_heap(d); c },
                }
            },
        }
    }, }
}
export(c) fn refill(code: i64) -> i64 {
    match try_heap_array<u8>(usize(3)) { None => { i64(-1) }, Some(h) => {
        if (code < i64(0)) { release_heap(h); return i64(-2); } else { unit };
        match fill(fill(receive(Unsent { data: h, code: code }, i32(-1)))) {
            Done(n) => { i64(n) },
            Refused(u) => {
                let Unsent { data, code: c } = u;
                let s = loan_read(data) { |r| sum(array_span(r)) };
                release_heap(data);
                i64(s)
            },
        }
    }, }
}
