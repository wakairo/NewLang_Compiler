# P688: the same number for C by `export(c)`

`newlangc --experimental-c17-u8-export FUNCTION SOURCE` used to write one
function of no arguments and a `u8` result for C, under a fixed name. Since the
specification has `export(c)` (#2521), that option only repeated it, and it is
gone (#2596). The compiler refuses it with the way to write now:

```text
export(c) fn low_threshold() -> u8 { ... }
```

```sh
newlangc --emit-c-library OUTPUT SOURCE
```

`export.py` adds `export(c)` to the programs of the old test, calls them from C,
and finds the numbers of the old test: 17 for `threshold.nl` and
`rich_calibrated.nl`, and 53 for `limit.nl`. `evidence/` is the record of the old
option, as it was.
