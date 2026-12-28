fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = len(s), c_2 = n) {
        if (i_1 <= usize(0)) { return usize(1); } else { unit };
        let t_3 = i_1 - usize(1);
        let r_4 = loop (i_5 = usize(0), c_6 = t_3) {
            if (i_5 == m) { break c_6; } else { unit };
            continue(i_5 + usize(1), c_6);
        };
        if (r_4 >= n) { return r_4; } else { unit };
        continue(t_3, i_1);
    }
}
