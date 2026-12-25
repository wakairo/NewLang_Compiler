struct Deflate { bi_valid: i32, bi_buf: u16, pending: usize, pending_buf: HeapArray<u8> }

fn put_byte(s: ref<write,Deflate>, c: u8) -> unit {
    let out = array_span(s@pending_buf);
    let at = read(s@pending);
    let size = len(out);
    assert(at < size);
    store(element(out, at), c);
    store(s@pending, at + usize(1))
}

fn put_short(s: ref<write,Deflate>, w: u16) -> unit {
    put_byte(s, u8(w % u16(256)));
    put_byte(s, u8(w / u16(256)))
}

fn bi_flush(s: ref<write,Deflate>) -> unit {
    let valid = read(s@bi_valid);
    let buf = read(s@bi_buf);
    if (valid == i32(16)) {
        put_short(s, buf);
        store(s@bi_buf, u16(0));
        store(s@bi_valid, i32(0))
    } else {
        if (valid >= i32(8)) {
            put_byte(s, u8(buf % u16(256)));
            store(s@bi_buf, buf / u16(256));
            store(s@bi_valid, valid - i32(8))
        } else { unit }
    }
}

fn t0() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(0), bi_buf: u16(0), pending: usize(0), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(0));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(0));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(0));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    release_heap(pending_buf);
        },
    }
}

fn t1() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(7), bi_buf: u16(85), pending: usize(1), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(7));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(85));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(1));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    release_heap(pending_buf);
        },
    }
}

fn t2() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(8), bi_buf: u16(171), pending: usize(0), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(0));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(0));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(1));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(171));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    release_heap(pending_buf);
        },
    }
}

fn t3() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(13), bi_buf: u16(6844), pending: usize(2), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(5));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(26));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(3));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(188));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    release_heap(pending_buf);
        },
    }
}

fn t4() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(15), bi_buf: u16(32767), pending: usize(3), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(7));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(127));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(4));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(255));
    release_heap(pending_buf);
        },
    }
}

fn t5() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(16), bi_buf: u16(48879), pending: usize(0), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(0));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(0));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(2));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(239));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(190));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(0));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(0));
    release_heap(pending_buf);
        },
    }
}

fn t6() -> unit {
    match try_heap_array<u8>(usize(4)) {
        None => { unit },
        Some(o) => {
    let s = Deflate { bi_valid: i32(16), bi_buf: u16(48879), pending: usize(2), pending_buf: o };
    loan_write(s) { |p| bi_flush(p) };
    let v = loan_read(s) { |p| read(p@bi_valid) };
    assert(v == i32(0));
    let b = loan_read(s) { |p| read(p@bi_buf) };
    assert(b == u16(0));
    let n = loan_read(s) { |p| read(p@pending) };
    assert(n == usize(4));
    let Deflate { bi_valid, bi_buf, pending, pending_buf } = s;
    let g0 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(0))) };
    assert(g0 == u8(0));
    let g1 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(1))) };
    assert(g1 == u8(0));
    let g2 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(2))) };
    assert(g2 == u8(239));
    let g3 = loan_read(pending_buf) { |q| read(element(array_span(q), usize(3))) };
    assert(g3 == u8(190));
    release_heap(pending_buf);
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
    unit
}
