fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = m, c_2 = n) {
        if (i_1 >= n) { return usize(0); } else { unit };
        let r_3 = loop (i_4 = i_1, c_5 = m) {
            if (i_4 >= n) { break c_5; } else { unit };
            continue(i_4 + usize(1), c_5 + usize(1));
        };
        continue(i_1 + usize(1), if (i_1 > i_1) { r_3 } else { c_2 });
    }
}
