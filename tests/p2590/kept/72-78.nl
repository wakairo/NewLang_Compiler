fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = len(s)) {
        if (i_1 == usize(0)) { return m; } else { unit };
        let t_3 = i_1 - usize(1);
        let t_4 = usize(0);
        let r_5 = loop (i_6 = t_4, c_7 = n) {
            if (i_6 == m) { break usize(2); } else { unit };
            continue(i_6 + usize(1), if (t_3 > usize(0)) { t_4 } else { c_7 });
        };
        continue(t_3);
    }
}
