fn adler_join(a: u64, b: u64) -> u64 {
    let lo = a % u64(65521);
    let hi = b % u64(65521);
    let up = hi * u64(65536);
    lo + up
}

fn adler_tail(s: span<read,u8>, from: usize, a: u64, b: u64) -> u64 {
    loop (i = from, pa = a, pb = b) {
        if (i < len(s)) {
            let a0 = if (pa > u64(4294967295)) { pa % u64(65521) } else { pa };
            let b0 = if (pb > u64(4294967295)) { pb % u64(65521) } else { pb };
            let x = u64(read(element(s, i)));
            let a1 = a0 + x;
            let b1 = b0 + a1;
            continue(i + usize(1), a1, b1);
        } else {
            return adler_join(pa, pb);
        }
    }
}

fn adler_blocks(s: span<read,u8>, a: u64, b: u64) -> u64 {
    loop (i = usize(0), pa = a, pb = b) {
        if (i > len(s)) { return u64(0); } else { unit };
        let left = len(s) - i;
        if (left >= usize(16)) {
            let a0 = if (pa > u64(4294967295)) { pa % u64(65521) } else { pa };
            let b0 = if (pb > u64(4294967295)) { pb % u64(65521) } else { pb };
            let x0 = u64(read(element(s, i)));
            let a1 = a0 + x0;
            let b1 = b0 + a1;
            let at1 = i + usize(1);
            let x1 = u64(read(element(s, at1)));
            let a2 = a1 + x1;
            let b2 = b1 + a2;
            let at2 = i + usize(2);
            let x2 = u64(read(element(s, at2)));
            let a3 = a2 + x2;
            let b3 = b2 + a3;
            let at3 = i + usize(3);
            let x3 = u64(read(element(s, at3)));
            let a4 = a3 + x3;
            let b4 = b3 + a4;
            let at4 = i + usize(4);
            let x4 = u64(read(element(s, at4)));
            let a5 = a4 + x4;
            let b5 = b4 + a5;
            let at5 = i + usize(5);
            let x5 = u64(read(element(s, at5)));
            let a6 = a5 + x5;
            let b6 = b5 + a6;
            let at6 = i + usize(6);
            let x6 = u64(read(element(s, at6)));
            let a7 = a6 + x6;
            let b7 = b6 + a7;
            let at7 = i + usize(7);
            let x7 = u64(read(element(s, at7)));
            let a8 = a7 + x7;
            let b8 = b7 + a8;
            let at8 = i + usize(8);
            let x8 = u64(read(element(s, at8)));
            let a9 = a8 + x8;
            let b9 = b8 + a9;
            let at9 = i + usize(9);
            let x9 = u64(read(element(s, at9)));
            let a10 = a9 + x9;
            let b10 = b9 + a10;
            let at10 = i + usize(10);
            let x10 = u64(read(element(s, at10)));
            let a11 = a10 + x10;
            let b11 = b10 + a11;
            let at11 = i + usize(11);
            let x11 = u64(read(element(s, at11)));
            let a12 = a11 + x11;
            let b12 = b11 + a12;
            let at12 = i + usize(12);
            let x12 = u64(read(element(s, at12)));
            let a13 = a12 + x12;
            let b13 = b12 + a13;
            let at13 = i + usize(13);
            let x13 = u64(read(element(s, at13)));
            let a14 = a13 + x13;
            let b14 = b13 + a14;
            let at14 = i + usize(14);
            let x14 = u64(read(element(s, at14)));
            let a15 = a14 + x14;
            let b15 = b14 + a15;
            let at15 = i + usize(15);
            let x15 = u64(read(element(s, at15)));
            let a16 = a15 + x15;
            let b16 = b15 + a16;
            let j = i + usize(16);
            continue(j, a16, b16);
        } else { return adler_tail(s, i, pa, pb); }
    }
}
fn adler_some(s: span<read,u8>, adler: u64) -> u64 {
    let a = adler % u64(65536);
    let hi = adler >> usize(16);
    let b = hi % u64(65536);
    if (len(s) == usize(1)) {
        let x = u64(read(element(s, usize(0))));
        let a1 = a + x;
        let a2 = if (a1 >= u64(65521)) { a1 - u64(65521) } else { a1 };
        let b1 = b + a2;
        let b2 = if (b1 >= u64(65521)) { b1 - u64(65521) } else { b1 };
        let up = b2 * u64(65536);
        return a2 + up;
    } else { unit };
    if (len(s) < usize(16)) { return adler_tail(s, usize(0), a, b); } else { unit };
    adler_blocks(s, a, b)
}

fn adler32_z(adler: u64, buf: Option<span<read,u8>>) -> u64 {
    match buf {
        None => { u64(1) },
        Some(s) => { adler_some(s, adler) },
    }
}

fn adler32(adler: u64, buf: Option<span<read,u8>>) -> u64 {
    adler32_z(adler, buf)
}

fn main() -> unit {
    let t = Array<u8,40>{u8(3), u8(10), u8(17), u8(24), u8(31), u8(38), u8(45), u8(52), u8(59), u8(66), u8(73), u8(80), u8(87), u8(94), u8(101), u8(108), u8(115), u8(122), u8(129), u8(136), u8(143), u8(150), u8(157), u8(164), u8(171), u8(178), u8(185), u8(192), u8(199), u8(206), u8(213), u8(220), u8(227), u8(234), u8(241), u8(248), u8(255), u8(6), u8(13), u8(20)};
    let r0 = adler32(u64(300286872), Option<span<read,u8>>::None);
    assert(r0 == u64(1));
    let r1 = loan_read(t) { |p| adler32(u64(1), Option<span<read,u8>>::Some(subspan(array_span(p), usize(0), usize(40)))) };
    assert(r1 == u64(659493581));
    let r2 = loan_read(t) { |p| adler32(u64(1), Option<span<read,u8>>::Some(subspan(array_span(p), usize(0), usize(16)))) };
    assert(r2 == u64(339739513));
    let r3 = loan_read(t) { |p| adler32(u64(1), Option<span<read,u8>>::Some(subspan(array_span(p), usize(3), usize(15)))) };
    assert(r3 == u64(446628936));
    let r4 = loan_read(t) { |p| adler32(u64(1), Option<span<read,u8>>::Some(subspan(array_span(p), usize(3), usize(17)))) };
    assert(r4 == u64(616105297));
    let r5 = loan_read(t) { |p| adler32(u64(1), Option<span<read,u8>>::Some(subspan(array_span(p), usize(5), usize(1)))) };
    assert(r5 == u64(2555943));
    let r6 = loan_read(t) { |p| adler32(u64(300286872), Option<span<read,u8>>::Some(subspan(array_span(p), usize(2), usize(5)))) };
    assert(r6 == u64(627639347));
    let r7 = loan_read(t) { |p| adler32(u64(300286872), Option<span<read,u8>>::Some(subspan(array_span(p), usize(0), usize(0)))) };
    assert(r7 == u64(300286872));
    let r8 = loan_read(t) { |p| adler32(u64(300286872), Option<span<read,u8>>::Some(subspan(array_span(p), usize(40), usize(0)))) };
    assert(r8 == u64(300286872));
    let r9 = loan_read(t) { |p| adler32(u64(4294967295), Option<span<read,u8>>::Some(subspan(array_span(p), usize(0), usize(0)))) };
    assert(r9 == u64(917518));
    unit
}
