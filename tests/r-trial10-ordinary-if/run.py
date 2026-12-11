"""Run the frozen Trial 10 ordinary CLI cases after an exact C execution release."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
STRICT = ["-std=c17", "-pedantic-errors", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
IDENTIFIER = re.compile(r"[A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*", re.ASCII)
TRACE = re.compile(rb"R10 ([a-z][a-z_0-9]*) ([0-9]+)\n")
PIN = re.compile(r"[0-9a-f]{40}")


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def capture(directory, label, command):
    timed_out = False
    try:
        result = subprocess.run(command, cwd=directory, capture_output=True, timeout=40)
        status, out, err = result.returncode, result.stdout, result.stderr
    except subprocess.TimeoutExpired as error:
        timed_out = True
        status, out, err = None, error.stdout or b"", error.stderr or b""
    except OSError as error:
        status, out, err = None, b"", str(error).encode()
    (directory / (label + ".stdout")).write_bytes(out)
    (directory / (label + ".stderr")).write_bytes(err)
    write_json(directory / (label + ".json"), {"command": command, "status": status, "timeout": timed_out})
    return status, out, err


def overlay(case, original, source, mapping):
    if mapping["source_sha256"] != sha256(source) or mapping["emission_sha256"] != sha256(original):
        raise ValueError("mapping input digests differ")
    lines = original.decode("utf-8").splitlines(keepends=True)
    source_lines = source.decode("utf-8").splitlines()
    insertions = {}
    sites = mapping["sites"]
    elided = mapping.get("elided", {})
    expected = case["observations"]
    if any(key not in expected or expected[key] or not why.strip() for key, why in elided.items()):
        raise ValueError("only an unreachable expected-zero key can be justified as elided")
    seen = set()
    for site in sites:
        key, line, operand = site["key"], site["line"], site["operand"]
        source_line = site["source_line"]
        if key not in expected or not re.fullmatch(r"[a-z][a-z_0-9]*", key) or not IDENTIFIER.fullmatch(operand):
            raise ValueError("unrecognized observation key or non-read-only C operand")
        if not (1 <= source_line <= len(source_lines)) or not re.search(r"\b" + key + r"\b", source_lines[source_line - 1]):
            raise ValueError("source line does not identify the named observation")
        if not (1 <= line <= len(lines)) or lines[line - 1].rstrip("\r\n") != site["anchor"]:
            raise ValueError("emission anchor differs")
        if not site.get("relation", "").strip():
            raise ValueError("site lacks explicit source-to-C relationship")
        if (key, line, operand) in seen:
            raise ValueError("duplicate site")
        seen.add((key, line, operand))
        # Only read a value which generated code has already evaluated.
        insertions.setdefault(line, []).append(
            f'fprintf(stderr, "R10 %s %ju\\n", {json.dumps(key)}, (uintmax_t)({operand}));\n'
        )
    keys = {key for key, _, _ in seen}
    if keys & set(elided) or keys | set(elided) != set(expected):
        raise ValueError("mapping does not cover every frozen observation")
    output = ["#include <inttypes.h>\n#include <stdio.h>\n"]
    for number, line in enumerate(lines, start=1):
        output.extend(insertions.get(number, ()))
        output.append(line)
    return "".join(output).encode()


def inspect_trace(case, raw):
    actual = {key: [] for key in case["observations"]}
    order = []
    for line in raw.splitlines(keepends=True):
        match = TRACE.fullmatch(line)
        if match is None:
            raise ValueError("unexpected observer stderr")
        key, value = match.groups()
        name = key.decode("ascii")
        if name not in actual:
            raise ValueError("unexpected observer key")
        actual[name].append(int(value))
        order.append(name)
    good = actual == case["observations"] and (case.get("order", order) == order)
    return good, actual, order


def no_clobber(directory, compiler, source):
    exists = directory / "existing.c"
    absent = directory / "absent.c"
    sentinel = b"R trial 10 output sentinel\n"
    exists.write_bytes(sentinel)
    failures = []
    for label, output in (("named-existing", exists), ("named-absent", absent)):
        before = {path.name for path in directory.iterdir()}
        status, stdout, stderr = capture(directory, label, [compiler, "--emit-c17-to", str(output), str(source)])
        created = {path.name for path in directory.iterdir()} - before
        created.difference_update({label + ".stdout", label + ".stderr", label + ".json"})
        if status != 3 or stdout or not stderr or created:
            failures.append(label)
    if not exists.is_file() or exists.read_bytes() != sentinel or absent.exists() or absent.is_symlink():
        failures.append("destination state")
    return failures


def execute_case(args, config, output, case):
    directory = output / case["id"]
    directory.mkdir()
    source = ROOT / case["path"]
    source_bytes = source.read_bytes()
    result = {"id": case["id"], "source_sha256": sha256(source_bytes), "failures": [], "pending": []}
    failures, pending = result["failures"], result["pending"]
    if args.interface_bridge:
        status, stdout, stderr = capture(directory, "source", [args.interface_bridge, "--parse", str(source)])
        want = (0, b"SOURCE_OK\n") if case["source"] == "accept" else (3, b"SOURCE_REJECT\n")
        if (status, stdout) != want:
            failures.append("SOURCE contract")
        result["source_status"] = status
    else:
        pending.append("SOURCE parser layer without public bridge")
    check, stdout, diagnostic = capture(directory, "check", [args.newlangc, "--check", str(source)])
    if check != case["check"] or stdout or (bool(diagnostic) != (check == 3)):
        failures.append("CHECK contract")
    result["check_status"] = check
    emitted, generated, diagnostic = capture(directory, "emit", [args.newlangc, str(source)])
    result["emit_status"] = emitted
    if emitted != case["emit"] or (bool(generated) != (case["emit"] == 0)) or (bool(diagnostic) != (emitted == 3)):
        failures.append("C17 emission contract")
    if case["native"] is None:
        failures.extend(no_clobber(directory, args.newlangc, source))
        return result
    if failures:
        return result
    result["emission_sha256"] = sha256(generated)
    original = directory / "guest.c"
    original.write_bytes(generated)
    mapping = config.get("cases", {}).get(case["id"])
    probed = None
    if mapping is None:
        pending.append("native values/edges/state lack reviewed mapping")
    else:
        try:
            probed = directory / "probe.c"
            probed.write_bytes(overlay(case, generated, source_bytes, mapping))
        except (KeyError, TypeError, ValueError) as error:
            failures.append("mapping: " + str(error))
            return result
    hosts = (("gcc", args.gcc), ("clang", args.clang))
    for host, tool in hosts:
        for opt in ("O0", "O2"):
            lane = host + "-" + opt
            launch = directory / (lane + "-guest")
            status, _, _ = capture(directory, lane + "-build", [tool, *STRICT, "-" + opt, str(original), "-o", str(launch)])
            if status != 0:
                failures.append(lane + " strict native build")
                continue
            status, stdout, stderr = capture(directory, lane + "-run", [str(launch)])
            if status != case["native"] or stdout or stderr:
                failures.append(lane + " ordinary native exit/output")
                continue
            if probed is None:
                continue
            launch = directory / (lane + "-probe")
            status, _, _ = capture(directory, lane + "-probe-build", [tool, *STRICT, "-" + opt, str(probed), "-o", str(launch)])
            if status != 0:
                failures.append(lane + " mapped native build")
                continue
            status, stdout, stderr = capture(directory, lane + "-probe-run", [str(launch)])
            try:
                correct, actual, order = inspect_trace(case, stderr)
                write_json(directory / (lane + "-observed.json"), {"values": actual, "order": order, "exit": status})
                if status != case["native"] or stdout or not correct:
                    failures.append(lane + " mapped native result or order")
            except ValueError as error:
                failures.append(lane + " " + str(error))
    return result


def pinned_executable(name):
    p = Path(name)
    if not p.is_absolute() or not p.is_file() or not os.access(p, os.X_OK):
        raise argparse.ArgumentTypeError("give a verified absolute executable path")
    return str(p.resolve())


def executable_digest(path):
    with open(path, "rb") as executable:
        return hashlib.file_digest(executable, "sha256").hexdigest()


def verify_corpus():
    manifest = json.loads((ROOT / "manifest.json").read_text())
    for rel, expected in manifest["git_blobs"].items():
        data = (ROOT / rel).read_bytes()
        git_blob = b"blob " + str(len(data)).encode() + b"\0" + data
        if hashlib.sha1(git_blob).hexdigest() != expected:
            raise ValueError("frozen corpus blob differs: " + rel)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ("newlangc", "gcc", "clang"):
        parser.add_argument("--" + flag, required=True, type=pinned_executable)
    parser.add_argument("--interface-bridge", type=pinned_executable)
    parser.add_argument("--repo", required=True, type=Path)
    parser.add_argument("--head", required=True)
    parser.add_argument("--tree", required=True)
    parser.add_argument("--release", required=True, help="C exact HEAD RELEASE comment URL")
    parser.add_argument("--mapping", type=Path, help="separately reviewed, exact-emitted-C mapping data")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    os.umask(0o077)
    os.environ["LC_ALL"] = "C"
    if not PIN.fullmatch(args.head) or not PIN.fullmatch(args.tree) or "#issuecomment-" not in args.release:
        parser.error("use full C-released SHA/tree and exact release comment URL")
    verify_corpus()
    output = args.output.resolve()
    if output.is_relative_to(ROOT) or output.is_relative_to(args.repo.resolve()):
        parser.error("use fresh output outside the two checkouts")
    config = json.loads(args.mapping.read_text()) if args.mapping else {}
    if config and (config.get("head"), config.get("tree")) != (args.head, args.tree):
        parser.error("mapping pin differs from the released candidate")
    output.mkdir(mode=0o700)
    repo = str(args.repo.resolve())
    git, pins, _ = capture(output, "candidate-pin", ["git", "-C", repo, "rev-parse", "HEAD", "HEAD^{tree}"])
    status, dirty, _ = capture(output, "candidate-state", ["git", "-C", repo, "status", "--porcelain", "--untracked-files=no"])
    if git != 0 or pins.decode().splitlines() != [args.head, args.tree] or status != 0 or dirty:
        raise ValueError("candidate Git state differs from the C-released exact pin")
    tools = {"newlangc": args.newlangc, "gcc": args.gcc, "clang": args.clang}
    binary_before = {tool: executable_digest(path) for tool, path in tools.items()}
    for name, program in tools.items():
        if capture(output, name + "-version", [program, "--version"])[0] != 0:
            raise ValueError(name + " version command failed")
    oracle = json.loads((ROOT / "oracle.json").read_text())
    status, _, _ = capture(output, "candidate-ancestry", ["git", "-C", repo, "merge-base", "--is-ancestor", oracle["base"], args.head])
    if status != 0:
        raise ValueError("candidate ancestry must reach the fixed base")
    report = {"release": args.release, "head": args.head, "tree": args.tree,
              "binary_sha256": binary_before, "cases": []}
    for case in oracle["cases"]:
        report["cases"].append(execute_case(args, config, output, case))
        write_json(output / "report.json", report)
    if args.interface_bridge:
        for label, paths in {
            "T10-E01-PUBLIC": ["interface-product-if.nl"],
            "T10-E03-PUBLIC": ["interface-rollback.nl", "interface-product-if.nl"],
        }.items():
            argv = [args.interface_bridge, "--" + label, *[str(ROOT / "fixtures" / name) for name in paths]]
            status, _, _ = capture(output, label, argv)
            report[label] = status
    else:
        report["public_interface_pending"] = True
    if any(executable_digest(path) != binary_before[tool] for tool, path in tools.items()):
        raise ValueError("an executable changed during the run")
    write_json(output / "report.json", report)
    failed = any(entry["failures"] for entry in report["cases"]) or any(report.get(key, 0) not in (0, 4) for key in ("T10-E01-PUBLIC", "T10-E03-PUBLIC"))
    if failed:
        return 1
    incomplete = any(entry["pending"] for entry in report["cases"]) or report.get("public_interface_pending") or any(report.get(key) == 4 for key in ("T10-E01-PUBLIC", "T10-E03-PUBLIC"))
    return 4 if incomplete else 0


if __name__ == "__main__":
    sys.exit(main())
