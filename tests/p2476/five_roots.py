"""The five-node programs: src, A, B, C and dst are nodes 1 to 5; next, prev and child are links 0 to 2."""

LINKS = "1.2=2 2.1=4 2.0=3 3.1=2 3.0=4 4.1=3"  # src.child A, A.prev C, A.next B, B.prev A, B.next C, C.prev B
DETACH = LINKS + " 3.0=- 2.1=3 4.1=-"  # C leaves: B.next None, A.prev B, C.prev None
CACHED = "r2.1 r3.0"  # A.prev, then next of the node that it names
ORDER = (5, 4, 3, 2, 1)


def checked_values(rows, steps):
    """The checked artifact names the original, access and field of the same steps. Returns the initial payloads."""
    initial = rows["INIT"]
    assert len(initial) == 5 and all(len({row[i] for row in initial}) == 5 for i in range(4))
    steps = [step for step in steps.split() if step[0] != "-"]
    assert len(rows["ROOT"]) == len(rows["FIELD"]) == len(steps)
    assert len(rows["CHANGE"]) == sum("=" in step for step in steps)
    assert all(before != after for before, after in rows["CHANGE"])
    reads = [step for step in steps if step[0] == "r"]
    assert len(rows.get("READ", [])) == len(reads)
    for step, root, field in zip(steps, rows["ROOT"], rows["FIELD"]):
        node, index, write = initial[int(step.strip("r")[0]) - 1], int(step.strip("r")[2]), int(step[0] != "r")
        assert root[2:5] == node[1:4] and root[6] == write, (step, root)
        assert field[:2] == [node[1], index] and field[6] == write, (step, field)
    for step, read in zip(reads, rows.get("READ", [])):
        assert read[:2] == [initial[int(step[1]) - 1][1], int(step[3])], (step, read)
    return [row[4] for row in initial]


def rows_of(text):
    rows = {}
    for line in text.splitlines():
        kind, *values = line.split()
        rows.setdefault(kind, []).append(list(map(int, values)))
    return rows
