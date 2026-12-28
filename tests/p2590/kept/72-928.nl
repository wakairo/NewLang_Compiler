fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = len(s), c_2 = m) {
        if (i_1 <= usize(0)) { return n; } else { unit };
        let t_3 = i_1 - usize(1);
        let r_4 = loop (i_5 = usize(0), c_6 = i_1) {
            if (i_5 == m) { break i_5; } else { unit };
            let t_7 = usize(0) + usize(1);
            continue(i_5 + usize(1), if (t_3 >= i_1) { c_2 } else { c_6 });
        };
        continue(t_3, if (t_3 > c_2) { t_3 } else { c_2 });
    }
}
