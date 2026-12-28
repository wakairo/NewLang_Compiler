fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0)) {
        if (i_1 >= m) { return len(s); } else { unit };
        let t_3 = n / usize(1);
        let r_4 = loop (i_5 = len(s), c_6 = i_1) {
            if (i_5 == usize(0)) { break usize(0); } else { unit };
            let t_7 = i_5 - usize(1);
            let r_8 = loop (i_9 = usize(0), c_10 = m) {
                if (i_9 == c_6) { break i_1; } else { unit };
                let t_11 = usize(2);
                continue(i_9 + usize(1), if (m >= i_1) { t_7 } else { c_10 });
            };
            continue(t_7, if (i_5 >= i_1) { n } else { c_6 });
        };
        if (n <= n) { return i_1; } else { unit };
        continue(i_1 + usize(1));
    }
}
