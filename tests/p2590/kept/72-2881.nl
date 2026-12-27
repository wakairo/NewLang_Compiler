fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = n) {
        if (i_1 == usize(0)) { return m; } else { unit };
        let t_3 = i_1 - usize(1);
        let r_4 = loop (i_5 = i_1) {
            if (i_5 >= len(s)) { break len(s); } else { unit };
            let r_7 = loop (i_8 = t_3, c_9 = i_1) {
                if (i_8 == n) { break len(s); } else { unit };
                continue(i_8 + usize(1), c_9);
            };
            continue(i_5 + usize(1));
        };
        continue(t_3);
    }
}
