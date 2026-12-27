"""Initial links from actual source and public owned evidence, with the trace of the local nodes and links (#2476)."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "p2476"))
from heap_trace import SOME, change  # noqa: E402
from local_trace import ends_with, follows, run_c17, traced  # noqa: E402

# The trace that the source of each fixture asks for: peer, the pointer to it, item, and item@next.
TRACES = {
    "node_initial_some": ["node0: 0=-,29", "0: 0=-,29", "node1: 0=-,29 1=0,61", "0: 0=-,29 1=0,61", "end: 0=-,29 1=0,61"],
    "node_initial_none": ["node0: 0=-,29", "0: 0=-,29", "node1: 0=-,29 1=-,61", "-: 0=-,29 1=-,61", "end: 0=-,29 1=-,61"],
}


def execute(command):
    return subprocess.run(command, capture_output=True, text=True)


def check_manifest(manifest, trace):
    """The owned evidence names the same nodes, payloads and links as the trace."""
    rows = [[int(x) for x in line.split()[1:]] for line in manifest.splitlines()]
    assert len(rows) == 4 and [row[1] for row in rows] == [1, 2, 1, 3]  # node, pointer, node, link
    nodes = [row[0] for row in rows if row[1] == 1]
    seen = []
    for symbol, kind, scalar, tag, target in rows:
        link = str(nodes.index(target)) if target else "-"
        assert kind == 2 or (tag == 1) == (target != 0)
        seen.append(f"{nodes.index(symbol)}={link},{scalar}" if kind == 1 else link)
    assert seen == [trace[0].split()[-1], trace[1].split(":")[0], trace[2].split()[-1], trace[3].split(":")[0]], seen


def corruptions(code):
    """Each entry breaks the initial link or the payload of one node."""
    yield "tag", change(code, SOME, 0, lambda m: "{0};\n(void)" + m[1] + ";")
    yield "pointer", change(code, SOME, 0, lambda m: m[0].replace(m[1], "0") + "\n(void)" + m[1] + ";")
    locals_ = re.findall(r"^ *(?:const )?(nl_type_\d+|nl_node) (nl_local_\d+|nl_b_\w+) = \w+;$", code, re.M)
    nodes = [name for kind, name in locals_ if kind == locals_[0][0]]  # the first local is a node
    assert len(nodes) == 2
    for name in nodes:
        yield "sibling " + name, change(code, r"^ *return(?: 0)?;$", 0,
                                        lambda m, name=name: f"*(volatile uint8_t *)&{name}.f1 ^= 1;\n{m[0]}")


def main():
    compiler, probe, cc, fixtures, sanitizer = sys.argv[1:]
    fixtures = Path(fixtures)
    records = []
    with tempfile.TemporaryDirectory(prefix="newlang-initial-") as tmp:
        root = Path(tmp)
        for name in ("node_initial_some", "node_initial_none"):
            source = fixtures / (name + ".nl")
            checked = execute([compiler, "--check", str(source)])
            assert (checked.returncode, checked.stdout, checked.stderr) == (0, "", "")
            emitted = execute([compiler, str(source)])
            again = execute([compiler, str(source)])
            assert (emitted.returncode, emitted.stderr) == (0, "")
            assert (again.returncode, again.stdout, again.stderr) == (0, emitted.stdout, "")
            owned = execute([probe, "view", str(source)])
            assert owned.returncode == 0 and not owned.stderr
            trace = TRACES[name]
            check_manifest(owned.stdout, trace)
            follows(emitted, cc, sanitizer, trace)
            mutants = []
            if name == "node_initial_some":
                for label, broken in corruptions(emitted.stdout):
                    run_c17(cc, "none", traced(broken), lambda out: out.splitlines() != trace)
                    mutants.append(label)
                assert len(mutants) == 4
            records.append({"source": name, "source_sha256": hashlib.sha256(source.read_bytes()).hexdigest(),
                            "C_bytes": len(emitted.stdout.encode()), "C_sha256": hashlib.sha256(emitted.stdout.encode()).hexdigest(),
                            "checked_public_manifest": owned.stdout, "trace": trace, "corruptions_noticed": mutants})
        text = (fixtures / "node_initial_some.nl").read_text()
        decl = "struct Node { next: Option<ptr<Node>>, payload: u8, }\n"
        negatives = {
            "wrong_type": (text.replace("::Some(peer_ptr)", "::Some(u8(3))"), "P6-PAYLOAD-TYPE"),
            "escape": (text.replace("ptr_from_ref(stable)", "stable"), "P8-EXIT-DEPENDENCY"),
            "expired": (decl + "fn main()->unit{let p={let dead=Node{next:Option<ptr<Node>>::None,payload:u8(7)};loan_read(dead){|r|ptr_from_ref(r)}};loan_read_ptr(p){|r|unit};unit}\n", "P3-STALE-POINTER"),
        }
        for name, (source, diagnostic) in negatives.items():
            path = root / (name + ".nl")
            path.write_text(source)
            for mode in ([], ["--check"]):
                bad = execute([compiler, *mode, str(path)])
                assert bad.returncode == 3 and not bad.stdout and diagnostic in bad.stderr
        # A Copy of the pointer names the same node (#2476).
        alias = root / "alias.nl"
        alias.write_text(text.replace("    let item=", "    let alias=peer_ptr;\n    let item=").replace("::Some(peer_ptr)", "::Some(alias)"))
        accepted = execute([compiler, "--check", str(alias)])
        assert (accepted.returncode, accepted.stdout, accepted.stderr) == (0, "", "")
        ends_with(execute([compiler, str(alias)]), cc, sanitizer, "0=-,29 1=0,61")
    print(json.dumps({"host": cc, "sanitizer": sanitizer, "cases": records,
                      "semantic_negatives": list(negatives), "alias": "CHECK0/C17/native final state"}, indent=2))


if __name__ == "__main__":
    main()
