fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = len(s), c_2 = m) {
        if (i_1 == usize(0)) { return n; } else { unit };
        let t_3 = i_1 - usize(1);
        if (i_1 < len(s)) { store(element(s, i_1), read(element(s, i_1))); } else { unit };
        let r_4 = loop (i_5 = i_1, c_6 = c_2) {
            if (i_5 == i_1) { break c_6; } else { unit };
            if (i_5 < len(s)) { store(element(s, i_5), read(element(s, i_5))); } else { unit };
            continue(i_5 + usize(1), c_6 + usize(1));
        };
        continue(t_3, if (t_3 != usize(1)) { n } else { c_2 });
    }
}
