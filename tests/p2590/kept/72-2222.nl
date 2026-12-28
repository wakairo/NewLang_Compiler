fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = n, c_2 = n) {
        if (i_1 >= m) { return i_1; } else { unit };
        let r_3 = loop (i_4 = m) {
            if (i_4 > n) { break usize(1); } else { unit };
            let t_6 = len(s) - usize(1);
            let r_7 = loop (i_8 = usize(0), c_9 = t_6) {
                if (i_8 == len(s)) { break usize(1); } else { unit };
                if (n >= usize(2)) { break n; } else { unit };
                continue(i_8 + usize(1), if (t_6 != usize(2)) { c_9 } else { c_9 });
            };
            continue(i_4 + usize(1));
        };
        if (i_1 == c_2) { return c_2; } else { unit };
        continue(i_1 + usize(1), i_1);
    }
}
