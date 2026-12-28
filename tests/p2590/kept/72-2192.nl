fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0), c_2 = n) {
        if (i_1 >= n) { return n; } else { unit };
        let r_3 = loop (i_4 = usize(0), c_5 = usize(1)) {
            if (i_4 == m) { break i_4; } else { unit };
            if (c_2 != len(s)) { break i_4; } else { unit };
            continue(i_4 + usize(1), c_5 / usize(2));
        };
        continue(i_1 + usize(1), c_2 / usize(2));
    }
}
