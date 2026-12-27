fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0), c_2 = n) {
        if (i_1 >= n) { return usize(2); } else { unit };
        let r_3 = loop (i_4 = c_2, c_5 = c_2) {
            if (i_4 == usize(0)) { break m; } else { unit };
            let t_6 = i_4 - usize(1);
            if (t_6 == m) { return i_1; } else { unit };
            let r_7 = loop (i_8 = i_1, c_9 = c_2) {
                if (i_8 == c_2) { break i_8; } else { unit };
                if (c_2 < i_4) { return c_9; } else { unit };
                if (n <= t_6) { break i_8; } else { unit };
                continue(i_8 + usize(1), i_4);
            };
            continue(t_6, if (c_5 == r_7) { c_5 } else { c_5 });
        };
        continue(i_1 + usize(1), c_2);
    }
}
