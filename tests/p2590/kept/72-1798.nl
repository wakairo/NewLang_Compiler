fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = len(s), c_2 = m) {
        if (i_1 == usize(0)) { return n; } else { unit };
        let t_3 = i_1 - usize(1);
        let r_4 = loop (i_5 = usize(0), c_6 = usize(2)) {
            if (i_5 == n) { break m; } else { unit };
            continue(i_5 + usize(1), n);
        };
        continue(t_3, c_2 / usize(2));
    }
}
