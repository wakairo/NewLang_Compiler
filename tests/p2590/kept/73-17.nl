fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0)) {
        if (i_1 >= n) { return usize(0); } else { unit };
        let t_3 = usize(2);
        let r_4 = loop (i_5 = len(s)) {
            if (i_5 <= usize(0)) { break usize(0); } else { unit };
            let t_7 = i_5 - usize(1);
            if (m < len(s)) { store(element(s, m), u8(7)); } else { unit };
            let r_8 = loop (i_9 = t_3, c_10 = t_3) {
                if (i_9 >= m) { break i_9; } else { unit };
                let t_11 = i_5 / usize(1);
                continue(i_9 + usize(1), c_10 + usize(1));
            };
            continue(t_7);
        };
        continue(i_1 + usize(1));
    }
}
