"""Draft 17.21 declaration/type-graph catch-up; the ordinary node route gives C."""
from pathlib import Path
import sys
import tempfile
from checked_c_v0_test import negative, run


def main() -> None:
    compiler = sys.argv[1]
    decl = "struct Node{next:Option<ptr<Node>>,payload:u8}"
    body = "fn main()->unit{let n=Node{next:Option<ptr<Node>>::None,payload:u8(7)};unit}"
    with tempfile.TemporaryDirectory(prefix="newlang-recursive-") as temp:
        root = Path(temp)
        for i, text in enumerate((decl + body, body + decl, decl + body.replace("unit}", "n@payload;unit}"))):
            source = root / f"accepted-{i}.nl"
            source.write_text(text, encoding="utf-8")
            first = run([compiler, str(source)])
            second = run([compiler, str(source)])
            if (first.returncode or second.returncode or first.stderr or
                    not first.stdout or first.stdout != second.stdout):
                raise SystemExit(f"valid declaration refused: {first}")
        negative(root, compiler, "unknown",
                 "struct Node{next:Option<ptr<Missing>>,payload:u8}" + body,
                 "P3-UNKNOWN-TYPE")
        negative(root, compiler, "payload", decl +
                 "fn main()->unit{let n=Node{next:Option<ptr<Node>>::Some(u8(7)),payload:u8(7)};unit}",
                 "P6-PAYLOAD-TYPE")
        negative(root, compiler, "field", decl +
                 "fn main()->unit{let n=Node{next:Option<ptr<Node>>::None,payload:u8(7)};n@absent;unit}",
                 "FIELD-UNKNOWN-FIELD")
        negative(root, compiler, "legacy", decl +
                 "fn main()->unit{let n=Node{next:Option<ptr<Node>>.None,payload:u8(7)};unit}",
                 "SOURCE-DOT-RESERVED")
        negative(root, compiler, "spaced", decl +
                 "fn main()->unit{let n=Node{next:Option<ptr<Node>>: :None,payload:u8(7)};unit}",
                 "SUM-CONSTRUCTOR-SEPARATOR")
        if list(root.glob("*.c")) or list(root.glob("*.o")):
            raise SystemExit("recursive catch-up emitted a backend artifact")
    print("recursive declaration: actual source accepted with C; invalid source emits no C")


if __name__ == "__main__":
    main()
