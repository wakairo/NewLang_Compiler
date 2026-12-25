struct Inflate { mode: u32, whave: u32, wnext: u32, window: HeapArray<u8> }

fn copy_into(from: span<read,u8>, to: span<write,u8>) -> unit {
    loop (i = usize(0)) {
        if (i < len(from)) {
            if (i < len(to)) {
                store(element(to, i), read(element(from, i)));
                continue(i + usize(1));
            } else { return unit; }
        } else { return unit; }
    }
}

fn state_ok(st: ref<read,Inflate>) -> bool {
    let mode = read(st@mode);
    if (mode < u32(16180)) { false } else { mode <= u32(16211) }
}

fn get_dictionary(st: ref<read,Inflate>, dictionary: Option<span<write,u8>>, length: Option<span<write,u32>>) -> i32 {
    if (state_ok(st)) { unit } else { return i32(-2); };
    let window = array_span(st@window);
    let have = usize(read(st@whave));
    let next = usize(read(st@wnext));
    if (have > len(window)) { return i32(-2); } else { unit };
    if (next > have) { return i32(-2); } else { unit };
    match dictionary {
        None => { unit },
        Some(d) => {
            if (have > len(d)) { return i32(-5); } else { unit };
            let tail = have - next;
            copy_into(subspan(window, next, tail), subspan(d, usize(0), tail));
            copy_into(subspan(window, usize(0), next), subspan(d, tail, next));
        },
    };
    match length {
        None => { unit },
        Some(n) => { if (len(n) > usize(0)) { store(element(n, usize(0)), read(st@whave)) } else { unit } },
    };
    i32(0)
}

fn fill(to: span<write,u8>) -> unit {
    loop (i = usize(0), x = u32(3)) {
        if (i < len(to)) {
            let y = x % u32(251);
            store(element(to, i), u8(y));
            continue(i + usize(1), y + u32(7));
        } else { return unit; }
    }
}

fn t0() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(8), wnext: u32(3), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(8))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(8));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(24));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(31));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(38));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(45));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(52));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(3));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(10));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(17));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t1() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(8), wnext: u32(0), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(8))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(8));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(3));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(10));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(17));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(24));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(31));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(38));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(45));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(52));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t2() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(5), wnext: u32(5), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(8))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(5));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(3));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(10));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(17));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(24));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(31));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t3() -> unit {
    let d = Array<u8,12>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(8), wnext: u32(3), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(12))), Option<span<write,u32>>::None) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(24));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(31));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(38));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(45));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(52));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(3));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(10));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(17));
    let g8 = loan_read(d) { |q| read(element(array_span(q), usize(8))) };
    assert(g8 == u8(0));
    let g9 = loan_read(d) { |q| read(element(array_span(q), usize(9))) };
    assert(g9 == u8(0));
    let g10 = loan_read(d) { |q| read(element(array_span(q), usize(10))) };
    assert(g10 == u8(0));
    let g11 = loan_read(d) { |q| read(element(array_span(q), usize(11))) };
    assert(g11 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t4() -> unit {
    let d = Array<u8,2>{u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(0)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(0), wnext: u32(0), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(0))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t5() -> unit {
    let d = Array<u8,4>{u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(0)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(0), wnext: u32(0), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(4))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(0));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t6() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(8), wnext: u32(7), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::None, Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(8));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t7() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(8), wnext: u32(7), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::None, Option<span<write,u32>>::None) } } };
    assert(r == i32(0));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t8() -> unit {
    let d = Array<u8,7>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(8), wnext: u32(3), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(7))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(-5));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t9() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16100), whave: u32(8), wnext: u32(3), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(8))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(-2));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t10() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16300), whave: u32(8), wnext: u32(3), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(8))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(-2));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t11() -> unit {
    let d = Array<u8,12>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(9), wnext: u32(3), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(12))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(-2));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let g8 = loan_read(d) { |q| read(element(array_span(q), usize(8))) };
    assert(g8 == u8(0));
    let g9 = loan_read(d) { |q| read(element(array_span(q), usize(9))) };
    assert(g9 == u8(0));
    let g10 = loan_read(d) { |q| read(element(array_span(q), usize(10))) };
    assert(g10 == u8(0));
    let g11 = loan_read(d) { |q| read(element(array_span(q), usize(11))) };
    assert(g11 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn t12() -> unit {
    let d = Array<u8,8>{u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0), u8(0)};
    let l = Array<u32,1>{u32(99)};
    match try_heap_array<u8>(usize(8)) {
        None => { unit },
        Some(w) => {
    loan_write(w) { |p| fill(array_span(p)) };
    let st = Inflate { mode: u32(16191), whave: u32(5), wnext: u32(6), window: w };
    let r = loan_read(st) { |p| loan_write(d) { |q| loan_write(l) { |z| get_dictionary(p, Option<span<write,u8>>::Some(subspan(array_span(q), usize(0), usize(8))), Option<span<write,u32>>::Some(array_span(z))) } } };
    assert(r == i32(-2));
    let told = loan_read(l) { |z| read(element(array_span(z), usize(0))) };
    assert(told == u32(99));
    let g0 = loan_read(d) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(d) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(d) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(d) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    let g4 = loan_read(d) { |q| read(element(array_span(q), usize(4))) };
    assert(g4 == u8(0));
    let g5 = loan_read(d) { |q| read(element(array_span(q), usize(5))) };
    assert(g5 == u8(0));
    let g6 = loan_read(d) { |q| read(element(array_span(q), usize(6))) };
    assert(g6 == u8(0));
    let g7 = loan_read(d) { |q| read(element(array_span(q), usize(7))) };
    assert(g7 == u8(0));
    let Inflate { mode, whave, wnext, window } = st;
    release_heap(window);
        },
    }
}

fn main() -> unit {
    t0();
    t1();
    t2();
    t3();
    t4();
    t5();
    t6();
    t7();
    t8();
    t9();
    t10();
    t11();
    t12();
    unit
}
