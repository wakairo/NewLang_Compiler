fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = len(s), c_2 = m) {
        if (i_1 <= usize(0)) { return c_2; } else { unit };
        let t_3 = i_1 - usize(1);
        let t_4 = usize(1);
        if (t_3 < len(s)) { store(element(s, t_3), read(element(s, t_3))); } else { unit };
        let r_5 = loop (i_6 = usize(0)) {
            if (i_6 == m) { break c_2; } else { unit };
            continue(i_6 + usize(1));
        };
        continue(t_3, t_4);
    }
}
