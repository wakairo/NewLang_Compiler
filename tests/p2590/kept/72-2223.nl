fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i_1 = usize(0), c_2 = n) {
        if (i_1 == len(s)) { return usize(1); } else { unit };
        let r_3 = loop (i_4 = usize(0)) {
            if (i_4 >= n) { break m; } else { unit };
            if (n == m) { break i_1; } else { unit };
            continue(i_4 + usize(1));
        };
        if (r_3 >= len(s)) { return c_2; } else { unit };
        continue(i_1 + usize(1), c_2);
    }
}
