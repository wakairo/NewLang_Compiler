fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0), c_2 = m) {
        if (i_1 == len(s)) { return i_1; } else { unit };
        let t_3 = c_2 - m;
        let r_4 = loop (i_5 = m) {
            if (i_5 >= t_3) { break i_5; } else { unit };
            continue(i_5 + usize(1));
        };
        if (r_4 >= c_2) { return c_2; } else { unit };
        continue(i_1 + usize(1), c_2 + usize(1));
    }
}
