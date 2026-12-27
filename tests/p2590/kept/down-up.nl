fn f(s: span<write,u8>, n: usize, m: usize) -> usize {
    loop (i = len(s)) {
        if (i == usize(0)) { return n; } else { unit };
        let k = i - usize(1);
        let r = loop (j = usize(0)) {
            if (j == n) { break m; } else { unit };
            continue(j + usize(1));
        };
        continue(k);
    }
}
