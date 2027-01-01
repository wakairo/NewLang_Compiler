"""Route 7 from frozen source, through owned evidence and native observation."""
from collections import defaultdict
from pathlib import Path
import re
import subprocess
import sys
from tempfile import TemporaryDirectory

from cases import materialize

sys.path.append(str(Path(__file__).resolve().parents[1] / "support"))
from parts import part  # noqa: E402


FUNCTION = re.compile(r"^static \w+ nl_fn_(\d+)\([^\n]*\)\n\{\n(.*?)^\}\n", re.M | re.S)
LOAN = re.compile(r"^( +)\w+ \*const (nl_local_\d+) = &nl_local_(\d+)(?:\.f(\d+))?;$")
STORE = re.compile(r"^( +)\*(nl_local_\d+) = nl_incoming_(\d+);$")
LOCAL = re.compile(r"^ +(?:const )?\w+ (nl_local_(\d+)) = ")
RETURN = re.compile(r"^( +)return(?: .*?)?;$")


def run(*args):
    return subprocess.run(list(map(str, args)), capture_output=True, timeout=60)


def observe(probe, source, expected):
    measured = run(probe, source)
    assert measured.returncode == 0 and not measured.stderr, measured
    functions, locals_, values = {}, {}, defaultdict(list)
    writes = []
    unit_actuals = []
    last = {}
    for line in measured.stdout.decode().splitlines():
        kind, *fields = line.split()
        if kind == "function":
            name, id_ = fields
            functions[id_] = name
        elif kind == "binding":
            function, name, id_ = fields
            locals_.setdefault(function, defaultdict(list))[id_].append(name)
        elif kind == "value":
            function, activation, name, bits, value = fields
            values[function, name].append((int(bits), int(value)))
        elif kind == "unit-actual":
            function, position, packages = fields
            unit_actuals.append([function, int(position), int(packages)])
        elif kind == "root-write":
            base, old, new = fields
            writes.append([base, "root", int(old), int(new)])
        elif kind == "write":
            base, index, old, new, child, before, after, old_value = fields
            writes.append([base, int(index), int(old), int(new)])
            if child in last:
                assert last[child] == before, line
            last[child] = after
            assert old_value != "0" and before != after, line
        else:
            raise AssertionError(line)
    assert writes == list(expected["changes"]), (source, writes, expected["changes"])
    assert unit_actuals == expected.get("unit_actuals", []), (source, unit_actuals)
    if source.stem in ("b-independent", "b-equal-independent"):
        old = values["refresh_channel", "prior"][0]
        separate = values["refresh_channel", "separate"][0]
        assert old[1] != separate[1], (old, separate)
    return functions, locals_


def compile_native(folder, code, cc, sanitizer, tag):
    src, exe = folder / (tag + ".c"), folder / tag
    src.write_bytes(code)
    flags = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Werror"]
    if sanitizer != "none":
        flags.extend([f"-fsanitize={sanitizer}", "-fno-sanitize-recover=all",
                      "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"])
    for opt in ("-O0", "-O2"):
        compiled = run(cc, *flags, opt, src, "-o", exe)
        assert compiled.returncode == 0 and not compiled.stdout and not compiled.stderr, compiled
        guest = run(exe)
        assert guest.returncode == 0 and not guest.stdout and not guest.stderr, guest
    exe.unlink()


def instrument(code, functions, locals_, oracle):
    sources = oracle["values"]
    expected = {}
    early = set()
    watched_fields = defaultdict(dict)
    for function, rows in sources.items():
        for row in rows if isinstance(rows, list) else [rows]:
            for name, value in row.items():
                if name == "@early":
                    assert value
                    early.add(function)
                elif "." in name:
                    watched_fields[function][name] = value
                else:
                    expected.setdefault((function, name), []).append(value)

    # Index uses of a native carrier by their actual declaration. Stop counting
    # a loan at its lexical closing brace, before its local pointer ends.
    names = sorted({base for base, _, _, _ in oracle["changes"]})
    write_rows = ", ".join(f"{{{names.index(base)+1}, {0 if index == 'root' else index+1}, {old}, {next_}}}"
                           for base, index, old, next_ in oracle["changes"])
    descriptors = len(expected)

    def rewrite(match):
        key = functions[match[1]]
        # A later binding can have the number of one whose scope has ended.
        names_of = {id_: list(reversed(rows)) for id_, rows in locals_.get(key, {}).items()}
        symbol = {id_: rows[-1] for id_, rows in names_of.items()}
        scopes = []
        output = []
        for line in match[2].splitlines():
            loan = LOAN.match(line)
            store = STORE.match(line)
            local = LOCAL.match(line)
            returned = RETURN.match(line)
            if scopes and line == scopes[-1][0] + "}":
                pad, ref = scopes.pop()
                output.append(f"{pad}    end_loan({ref});")
            if store:
                indent, ref, id_ = store.groups()
                output.append(f"{indent}observe_store({ref}, nl_replace_old_{id_}, nl_incoming_{id_});")
            if returned:
                if len(returned[1]) > 4 and key in early:
                    output.append("        ++early_returns;")
                if key not in early or len(returned[1]) > 4:
                    for field, value in watched_fields[key].items():
                        name, member = field.split(".")
                        [carrier] = [id_ for id_, actual in symbol.items() if actual == name]
                        output.append(f"    if (nl_local_{carrier}.{member} != {value}) abort();")
            output.append(line)
            if loan:
                pad, ref, base, index = loan.groups()
                name = symbol[base]
                tag = names.index(name) + 1 if name in names else 0
                field = 0 if index is None else int(index) + 1
                output.append(f"{pad}begin_loan({ref}, {tag}, {field});")
                scopes.append((pad[:-4], ref))
            if local:
                if names_of.get(local[2]):
                    symbol[local[2]] = names_of[local[2]].pop()
                label = (key, symbol.get(local[2]))
                if label in expected:
                    row = list(expected).index(label)
                    output.append(f"    observe_value({row}, {local[1]});")
        assert not scopes, match[2]
        return match[0][:match.start(2)-match.start()] + "\n".join(output) + "\n}\n"

    text = FUNCTION.sub(rewrite, code.decode())
    entry = "    return 0;\n}"
    assert text.count(entry) == 1
    counts = "".join(f"    if (seen[{i}] != {len(values)}) abort();\n"
                     for i, values in enumerate(expected.values()))
    final = ("    (void)begin_loan;\n    (void)end_loan;\n    (void)observe_store;\n"
             "    (void)observe_value;\n"
             f"    if (changes != {len(oracle['changes'])} || loan_depth || "
             f"early_returns != {len(early)}) abort();\n" + counts)
    value_rows = ", ".join("{" + ", ".join([str(len(values)), *map(str, values)]) + "}"
                           for values in expected.values())
    prologue = f"""#include <stdlib.h>
#include <stdint.h>
static unsigned changes, loan_depth, early_returns;
static size_t seen[{max(1,descriptors)}];
static const uintmax_t values[][3] = {{{value_rows or '{0}'}}};
static const uintmax_t writes[][4] = {{{write_rows or '{0}'}}};
static struct {{ const void *place; unsigned base, field; }} loans[8];
static void begin_loan(const void *place, unsigned base, unsigned field)
{{
    if (loan_depth == 8) abort();
    loans[loan_depth].place = place;
    loans[loan_depth].base = base;
    loans[loan_depth++].field = field;
}}
static void end_loan(const void *place)
{{
    if (!loan_depth || loans[--loan_depth].place != place) abort();
    loans[loan_depth].place = NULL;
}}
static void observe_store(const void *place, uintmax_t old, uintmax_t next)
{{
    if (!loan_depth || changes >= {max(1,len(oracle['changes']))}) abort();
    if (loans[loan_depth-1].place != place ||
        loans[loan_depth-1].base != writes[changes][0] ||
        loans[loan_depth-1].field != writes[changes][1] ||
        old != writes[changes][2] || next != writes[changes][3]) abort();
    ++changes;
}}
static void observe_value(size_t slot, uintmax_t value)
{{
    size_t i = ++seen[slot];
    if (i > values[slot][0] || value != values[slot][i]) abort();
}}
"""
    return (prologue + text.replace(entry, final + entry)).encode()


def refuse(compiler, source, target, missing, diagnostic):
    for args in (["--check"], [], ["--emit-c17-to", target], ["--emit-c17-to", missing]):
        refused = run(compiler, *args, source)
        assert refused.returncode == 3 and not refused.stdout, (source, refused)
        assert diagnostic.encode() in refused.stderr, (source, refused)


def exercise(compiler, probe, cc, sanitizer, source, oracle, folder):
    target, absent = folder / "named.c", folder / "absent.c"
    sentinel = b"complete earlier C17\n"
    target.write_bytes(sentinel)
    before = target.stat()
    if oracle["diagnostic"]:
        refuse(compiler, source, target, absent, oracle["diagnostic"])
        after = target.stat()
        assert target.read_bytes() == sentinel and not absent.exists()
        assert (before.st_ino, before.st_mtime_ns, before.st_ctime_ns) == (
            after.st_ino, after.st_mtime_ns, after.st_ctime_ns)
        assert list(folder.iterdir()) == [target]
        return
    checked = run(compiler, "--check", source)
    assert checked.returncode == 0 and not checked.stdout and not checked.stderr, checked
    generated = run(compiler, source)
    assert generated.returncode == 0 and generated.stdout and not generated.stderr, generated
    for destination in (target, absent):
        named = run(compiler, "--emit-c17-to", destination, source)
        assert named.returncode == 0 and not named.stdout and not named.stderr, named
        assert destination.read_bytes() == generated.stdout
    functions, locals_ = observe(probe, source, oracle)
    compile_native(folder, generated.stdout, cc, sanitizer, "original")
    comment = instrument(generated.stdout, functions, locals_, oracle)
    compile_native(folder, comment, cc, sanitizer, "observed")
    if source.stem == "d-u16-writer":
        guard = b"_Static_assert(UINT16_MAX == 65535"
        assert generated.stdout.count(guard) == 1
        wrong = folder / "wrong-target.c"
        wrong.write_bytes(generated.stdout.replace(
            guard, b"#undef UINT16_MAX\n#define UINT16_MAX 255\n" + guard))
        denied = run(cc, "-std=c17", "-pedantic-errors", "-fsyntax-only", wrong)
        assert denied.returncode and b"NewLang requires the checked u16 target layout" in denied.stderr


def main(compiler, probe, cc, sanitizer):
    tests = Path(__file__).resolve().parents[1]
    with TemporaryDirectory(prefix="p2227-") as tmp:
        base = Path(tmp)
        rows = materialize(tests, base)
        for name, oracle in part(rows.items()):
            path = base / name
            path.mkdir()
            exercise(compiler, probe, cc, sanitizer, base / (name + ".nl"), oracle, path)
            print(oracle["row"], name, oracle["sha256"], "PASS", flush=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
