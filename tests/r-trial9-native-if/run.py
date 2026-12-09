#!/usr/bin/env python3
"""R2178 frozen native/negative runner. No producer source/test inputs."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
BASE = "ec18dc28ae091e325b02a24bcb035508ba17b39f"
BUNDLE_BLOB = "f08a65a2b826e856a87370d9ef44d71c6f795bbe"
FLAGS = ["-std=c17", "-Wall", "-Wextra", "-Wpedantic", "-Werror"]
LEGACY = {
    "ORACLE.md": "82ef26448365091c07f8e768f8275c910e57052d",
    "all-return.nl": "26aefa239df4d8e2e74f7236b2976a7bc74b066f",
    "ending-scope.nl": "2a9325e76cf34a2d14aca24ea122176f5945c87e",
    "mixed-return.nl": "1944d9d37fb0b047961c6a62324521a05a8a9a85",
    "nested.nl": "cf5a95e420101c8977974df2d56cfb8bf70be91b",
    "nominal-mismatch.nl": "841dec2419f7e6faec26b98a93fd87189b0a9f0d",
    "observe.c": "15338c966ea6ffaae55053b7830ebbe90c3dd163",
    "older-field.nl": "ee387ae33d8f8101eccd2cc93417ad827be7bb1f",
    "return-type-mismatch.nl": "d313b5d303740863e95cd37b7e312de52e0ad452",
    "run.py": "1fc36a6d6f761caa892de63a0bc8090995cd1ccc",
    "two-normal.nl": "c05058722e70bff51a57035440f0df6b39316ff1",
    "unchanged.nl": "bbd303760704e12f19807686359647847465e8e6",
    "unilateral.nl": "481897bfeb4a3fb036d18e3b64794f0bdff1e2b4",
}
IDENT = re.compile(r"^[A-Za-z_][A-Za-z_0-9]*$")


def git_blob(data):
    return hashlib.sha1(("blob %d\0" % len(data)).encode() + data).hexdigest()


def digest(data):
    return hashlib.sha256(data).hexdigest()


def dump(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n",
                    encoding="utf-8")


def result(out, status, **detail):
    entry = {"status": status, **detail}
    out.append(entry)
    print(status, detail.get("row", ""), detail.get("layer", ""),
          flush=True)
    return entry


def invoke(directory, label, command, env=None, timeout=120):
    """Preserve all raw bytes, including timeout partial output, once."""
    directory.mkdir(parents=True, exist_ok=True)
    prefix = directory / label
    argv = [str(a) for a in command]
    try:
        p = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           env=env, timeout=timeout, check=False)
        rc, stdout, stderr = p.returncode, p.stdout, p.stderr
        infra = None
    except subprocess.TimeoutExpired as e:
        rc, stdout, stderr, infra = -124, e.stdout or b"", e.stderr or b"", "timeout"
    except OSError as e:
        rc, stdout, stderr, infra = -125, b"", str(e).encode(), "spawn"
    prefix.with_suffix(".stdout").write_bytes(stdout)
    prefix.with_suffix(".stderr").write_bytes(stderr)
    dump(prefix.with_suffix(".json"), {"command": argv, "exit": rc,
         "infrastructure": infra, "stdout_sha256": digest(stdout),
         "stderr_sha256": digest(stderr), "stdout_bytes": len(stdout),
         "stderr_bytes": len(stderr)})
    return rc, stdout, stderr, infra


def materialize(dest):
    raw = (ROOT / "cases.json").read_bytes()
    if git_blob(raw) != BUNDLE_BLOB:
        raise RuntimeError("frozen bundle differs")
    bundle = json.loads(raw)
    if len(bundle["cases"]) != 46:
        raise RuntimeError("fixed R denominator differs")
    previous = ROOT.parent / "r-trial8-check-if"
    for name, sha in LEGACY.items():
        if git_blob((previous / name).read_bytes()) != sha:
            raise RuntimeError("prior R evidence changed: " + name)
    frozen = json.loads((ROOT / "manifest.json").read_bytes())
    if (frozen["bundle"]["git_blob"] != BUNDLE_BLOB or
            frozen["bundle"]["bytes"] != len(raw) or
            frozen["bundle"]["sha256"] != digest(raw) or
            set(frozen["rows"]) != {c["id"] for c in bundle["cases"]}):
        raise RuntimeError("frozen manifest mismatch")
    manifest = {}
    for c in bundle["cases"]:
        data = c["source"].encode("utf-8")
        fixed = frozen["rows"][c["id"]]
        if fixed["bytes"] != len(data) or fixed["sha256"] != digest(data):
            raise RuntimeError("source hash mismatch: " + c["id"])
        path = dest / (c["id"] + ".nl")
        path.write_bytes(data)
        manifest[c["id"]] = {"bytes": len(data), "sha256": digest(data),
                              "git_blob": git_blob(data)}
    for name in LEGACY:
        data = (previous / name).read_bytes()
        manifest["legacy/" + name] = {"bytes": len(data), "sha256": digest(data),
                                      "git_blob": git_blob(data)}
    dump(dest / "manifest.json", manifest)
    return bundle, previous


def verify_head(checkout, head):
    p = subprocess.run(["git", "-C", str(checkout), "rev-parse", "HEAD"],
                       capture_output=True, check=True)
    if p.stdout.decode().strip() != head:
        raise RuntimeError("checkout HEAD mismatch: " + str(checkout))


def ast_nodes(node, kind):
    if isinstance(node, dict):
        if node.get("kind") == kind:
            yield node
        for child in node.get("inner", []):
            yield from ast_nodes(child, kind)


def choose_identifier(source_name, available, override=None):
    if override is not None:
        if IDENT.fullmatch(override) and override in available:
            return override
        raise ValueError("invalid explicit identifier mapping")
    if source_name in available:
        return source_name
    pattern = re.compile(r"(?:^|_)" + re.escape(source_name) + r"(?:_|$)")
    found = sorted({s for s in available if pattern.search(s)})
    if len(found) != 1:
        raise ValueError("missing/ambiguous identifier: " + source_name +
                         " candidates=" + repr(found))
    return found[0]


def make_adapter(d, generated, observations, mapping, clang):
    rc, raw, stderr, infra = invoke(d, "ast", [clang, *FLAGS,
        "-Xclang", "-ast-dump=json", "-fsyntax-only", generated])
    if rc or infra:
        raise ValueError("emitted C AST unavailable")
    tree = json.loads(raw)
    fns = {}
    for n in ast_nodes(tree, "FunctionDecl"):
        if any(x.get("kind") == "CompoundStmt" for x in n.get("inner", [])):
            name = n.get("name", "")
            if IDENT.fullmatch(name):
                fns[name] = n["type"]["qualType"]
    field_names = {n["name"] for n in ast_nodes(tree, "FieldDecl")
                   if IDENT.fullmatch(n.get("name", ""))}
    lines = ['#define main r2178_guest_main', '#include "candidate.c"',
             '#undef main', '#include <inttypes.h>', '#include <stdio.h>',
             'int main(void)', '{']
    actual_map = []
    expected = []
    for i, o in enumerate(observations):
        fn = choose_identifier(o["fn"], fns, mapping.get("functions", {}).get(o["fn"]))
        # No use of result data in mapping. Reject pointer/void results and
        # unfamiliar declarators rather than manufacture a representation.
        ret = fns[fn].split("(", 1)[0].strip()
        if not ret or ret == "void" or not re.fullmatch(r"[A-Za-z_0-9 ]+", ret):
            raise ValueError("unavailable direct result carrier: " + fns[fn])
        if any(x not in (0, 1) for x in o["args"]):
            raise ValueError("only existing boolean actuals authorized")
        args = ", ".join(str(x) for x in o["args"])
        var = "r2178_observed_" + str(i)
        lines.append("    " + ret + " " + var + " = " + fn + "(" + args + ");")
        values = []
        field_map = {}
        for path in o["fields"]:
            parts = path.split(".") if path else []
            chosen = []
            for j, part in enumerate(parts):
                key = ".".join(parts[:j+1])
                # Mapping entries are identifiers, never expressions or values.
                chosen.append(choose_identifier(part, field_names,
                    mapping.get("fields", {}).get(key)))
            field_map[path] = chosen
            values.append("(uintmax_t)" + var + "".join("." + x for x in chosen))
        fmt = '"R2178:' + str(i) + ''.join(':%' + '" PRIuMAX "' for _ in values) + '\\n"'
        lines.append("    printf(" + fmt + ", " + ", ".join(values) + ");")
        expected.append("R2178:" + str(i) + "".join(":" + str(x) for x in o["expected"]))
        actual_map.append({"source_function": o["fn"], "c_function": fn,
                           "return_type": ret, "fields": field_map,
                           "args": o["args"]})
    lines.extend(["    return 0;", "}", ""])
    adapter = d / "adapter.c"
    adapter.write_text("\n".join(lines), encoding="utf-8")
    dump(d / "native-map.json", {"resolved": actual_map,
                                "explicit_mapping": mapping})
    return adapter, ("\n".join(expected) + "\n").encode()


def checked(out, row, d, compiler, source, name):
    rc, stdout, stderr, infra = invoke(d, name, [compiler, "--check", source])
    ok = rc == 0 and not stdout and not stderr and not infra
    result(out, "PASS" if ok else ("INFRA" if infra else "NONPASS"),
           row=row, layer=name, exit=rc)
    return ok


def native_row(out, row, d, source, observations, args, mapping, required_old=False):
    d.mkdir(parents=True)
    check_ok = checked(out, row, d, args.compiler, source, "candidate-check")
    rc, new, err, infra = invoke(d, "candidate-emit", [args.compiler, source])
    baseline_rc, old, baseline_err, base_infra = invoke(
        d, "baseline-emit", [args.baseline_compiler, source])
    if not base_infra and baseline_rc == 0 and old:
        result(out, "PASS" if rc == 0 and new == old else "BYTE_DIFF_C_REVIEW",
               row=row, layer="baseline-C-byte-equality",
               baseline_sha256=digest(old), candidate_sha256=digest(new))
    elif base_infra or baseline_rc < 0 or old:
        result(out, "INFRA" if base_infra else "NONPASS", row=row,
               layer="baseline-emit", exit=baseline_rc,
               infrastructure=base_infra, stdout_bytes=len(old))
    elif required_old:
        result(out, "NONPASS", row=row, layer="baseline-known-native-control",
               exit=baseline_rc, infrastructure=base_infra)
    else:
        result(out, "BASELINE_NOT_NATIVE", row=row, layer="baseline-emit",
               exit=baseline_rc, infrastructure=base_infra,
               stdout_bytes=len(old))
    emit_ok = rc == 0 and bool(new) and not infra
    result(out, "PASS" if emit_ok else ("INFRA" if infra else "NONPASS"),
           row=row, layer="candidate-C17", exit=rc, stdout_bytes=len(new))
    if not emit_ok:
        if rc != 0 and new:
            result(out, "UNSAFE_PARTIAL_OUTPUT_STOP", row=row, layer="candidate-emit")
            raise RuntimeError("partial C output on failure")
        result(out, "NOT_RUN", row=row, layer="native")
        if not infra:
            raise RuntimeError("positive C17 refusal; C disposition required: " + row)
        return
    if not check_ok:
        raise RuntimeError("positive CHECK/C17 discrepancy: " + row)
    generated = d / "candidate.c"
    generated.write_bytes(new)
    # Unmodified ordinary emitted C is compiled and executed separately.
    adapter = None
    expected = None
    if observations:
        try:
            adapter, expected = make_adapter(d, generated, observations, mapping,
                                             args.clang)
            (d / "native-expected.stdout").write_bytes(expected)
        except (ValueError, KeyError, TypeError) as e:
            result(out, "NOT_OBSERVED", row=row, layer="native-map", reason=str(e))
    for cc, label in [(args.gcc, "gcc"), (args.clang, "clang")]:
        binary = d / (label + "-original")
        rc, _, _, infra = invoke(d, label + "-compile",
                                  [cc, *FLAGS, generated, "-o", binary])
        result(out, "PASS" if not rc and not infra else "NONPASS",
               row=row, layer=label + "-strict-C17", exit=rc)
        if not rc and not infra:
            rc, _, _, infra = invoke(d, label + "-run", [binary])
            result(out, "PASS" if not rc and not infra else "NONPASS",
                   row=row, layer=label + "-ordinary-native", exit=rc)
            if rc and not infra:
                raise RuntimeError("ordinary native discrepancy: " + row)
        else:
            result(out, "NOT_RUN", row=row, layer=label + "-ordinary-native")
        if not observations:
            continue
        if adapter is None:
            result(out, "NOT_OBSERVED", row=row, layer=label + "-values")
            continue
        probe = d / (label + "-probe")
        rc, _, _, infra = invoke(d, label + "-observer-build",
                                  [cc, *FLAGS, adapter, "-o", probe])
        if rc or infra:
            result(out, "NOT_OBSERVED", row=row, layer=label + "-values",
                   reason="adapter build", exit=rc)
            continue
        rc, actual, stderr, infra = invoke(d, label + "-observer-run", [probe])
        good = rc == 0 and actual == expected and not stderr and not infra
        result(out, "PASS" if good else "NONPASS", row=row,
               layer=label + "-values", exit=rc,
               actual_sha256=digest(actual), expected_sha256=digest(expected))
        if not good and not infra:
            raise RuntimeError("native value/exit discrepancy: " + row)


def sentinel(path):
    path.write_bytes(b"R2178 sentinel\x00\xff\n")
    os.utime(path, ns=(1700000000123456789, 1700000000123456789))
    s = path.stat()
    return (path.read_bytes(), s.st_ino, s.st_mtime_ns)


def untouched(path, previous, names):
    try:
        s = path.stat()
        return (path.read_bytes(), s.st_ino, s.st_mtime_ns) == previous and \
            set(p.name for p in path.parent.iterdir()) == names
    except OSError:
        return False


def named_failure(out, row, d, compiler, source, extra=(), env=None,
                  marker=None):
    target_dir = d / (row + "-target")
    target_dir.mkdir()
    target = target_dir / "prior.c"
    before = sentinel(target)
    names = {p.name for p in target_dir.iterdir()}
    rc, stdout, stderr, infra = invoke(d, row + "-named",
        [compiler, *extra, "--emit-c17-to", target, source], env=env)
    hit = marker is None or bool(marker.search(stderr.decode(errors="replace")))
    keep = untouched(target, before, names)
    if rc != 0 and (stdout or not keep):
        result(out, "UNSAFE_NO_CLOBBER_STOP", row=row, layer="named-failure",
               exit=rc, stdout_bytes=len(stdout), sentinel_unchanged=keep)
        raise RuntimeError("failed named publication clobbered output")
    good = not infra and rc > 0 and not stdout and keep and hit
    result(out, "PASS" if good else "NOT_OBSERVED", row=row,
           layer="named-failure", exit=rc, hit=hit, sentinel_unchanged=keep,
           stdout_bytes=len(stdout))
    return good


def negatives(out, bundle, previous, d, args):
    d.mkdir()
    for case in bundle["negative"]:
        row, source = case["id"], previous / case["file"]
        rc, stdout, stderr, infra = invoke(d, row + "-check",
                                           [args.compiler, "--check", source])
        good = rc == 3 and not stdout and case["diagnostic"].encode() in stderr and not infra
        result(out, "PASS" if good else "NONPASS", row=row,
               layer="CHECK exact diagnostic", exit=rc)
        if rc == 0 or stdout:
            raise RuntimeError("semantic negative accepted or produced output: " + row)
        rc, stdout, stderr, infra = invoke(d, row + "-emit", [args.compiler, source])
        result(out, "PASS" if rc == 3 and not stdout and not infra and
               case["diagnostic"].encode() in stderr else "NONPASS",
               row=row, layer="C17 rejection", exit=rc, stdout_bytes=len(stdout))
        if rc == 0 or stdout:
            raise RuntimeError("semantic negative emitted or was accepted: " + row)
        named_failure(out, row, d, args.compiler, source)
    scratch = d / "r8-scratch"
    scratch.mkdir()
    rc, stdout, stderr, infra = invoke(d, "r8-public",
        [sys.executable, previous / "run.py", "--compiler", args.compiler,
         "--include", args.include, "--libraries", args.libraries,
         "--cc", args.gcc, "--scratch", scratch], timeout=600)
    result(out, "PASS" if rc == 0 and not infra else "NONPASS",
           row="X2", layer="retained public validator/rollback controls", exit=rc)
    # A missing receipt is not a PASS; the original R8 runner returns nonzero.


def fault_tests(out, d, source, args):
    d.mkdir()
    libs = ["semantic", "checked", "parser", "syntax", "lexer", "source", "diagnostic"]
    binary = d / "fault-public"
    link = [args.gcc, *FLAGS, "-I", args.include, ROOT / "fault_public.c",
            "-Wl,--start-group"]
    link += [args.libraries / ("libnewlang_" + name + ".a") for name in libs]
    link += ["-Wl,--end-group", "-Wl,--wrap=malloc", "-Wl,--wrap=calloc",
             "-Wl,--wrap=realloc", "-o", binary]
    rc, _, _, infra = invoke(d, "public-build", link)
    if rc or infra:
        result(out, "NOT_TESTED", row="X3", layer="public allocation wrapper",
               exit=rc)
    else:
        for stage in ("register", "fragment"):
            rc, stdout, stderr, infra = invoke(d, stage + "-baseline",
                [binary, source, stage, "0"])
            match = re.search(rb"R2178 count=(\d+) hit=0 status=0", stdout)
            if rc or infra or not match:
                result(out, "NOT_TESTED", row="X3", layer=stage,
                       reason="public fault apparatus baseline", exit=rc)
                continue
            total = int(match.group(1))
            coverage = min(total, args.max_alloc)
            rejected = 0
            for index in range(1, coverage + 1):
                rc, stdout, stderr, infra = invoke(d, f"{stage}-{index}",
                    [binary, source, stage, str(index)])
                if rc or infra:
                    result(out, "NONPASS", row="X3", layer=stage, index=index, exit=rc)
                    if not infra:
                        raise RuntimeError("public fault/rollback discrepancy")
                    continue
                if b"R2178 rejected-and-rollback-and-retry" in stdout:
                    rejected += 1
            result(out, "PASS_WRAPPED_ALLOCATIONS_ONLY" if rejected and coverage == total else "PARTIAL",
                   row="X3", layer=stage, total=total, swept=coverage,
                   rejection_count=rejected)
    result(out, "NOT_TESTED", row="X3", layer="project-specific public allocator failpoint",
           reason="wrapper evidence is supplementary; C-approved seam not yet disclosed")
    # The project-specific existing CLI failpoint must be disclosed by C.
    # This runner freezes the assertions, not a guessed flag/env contract.
    if not args.fault_config:
        result(out, "NOT_TESTED", row="X6/X7", layer="existing CLI failpoint",
               reason="no C-approved public failpoint contract")
        return
    config = json.loads(args.fault_config.read_text())
    marker = re.compile(config["hit_stderr_regex"])
    tests = config["prepublication_indices"]
    if not tests or len(tests) > args.max_alloc:
        raise RuntimeError("invalid/beyond-bound fault indices")
    dump(d / "approved-fault-config.json", config)
    for i in tests:
        if not isinstance(i, int) or i <= 0:
            raise RuntimeError("invalid fault index")
        env = dict(os.environ)
        for key, value in config.get("env", {}).items():
            env[key] = str(value).replace("{n}", str(i))
        extra = [str(x).replace("{n}", str(i)) for x in config.get("args", [])]
        rc, stdout, stderr, infra = invoke(d, "X6-" + str(i),
            [args.compiler, *extra, source], env=env)
        hit = bool(marker.search(stderr.decode(errors="replace")))
        if rc != 0 and stdout:
            result(out, "UNSAFE_PARTIAL_OUTPUT_STOP", row="X6", index=i,
                   layer="stdout", exit=rc, stdout_bytes=len(stdout))
            raise RuntimeError("partial stdout on failing emission")
        result(out, "PASS" if rc > 0 and hit and not stdout and not infra else "NONPASS",
               row="X6", index=i, layer="pre-publication failure", exit=rc,
               hit=hit, stdout_bytes=len(stdout))
        named_failure(out, "X7-" + str(i), d, args.compiler, source,
                      extra=extra, env=env, marker=marker)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--materialize-only", action="store_true")
    p.add_argument("--head")
    p.add_argument("--candidate-checkout", type=Path)
    p.add_argument("--baseline-checkout", type=Path)
    p.add_argument("--compiler", type=Path)
    p.add_argument("--baseline-compiler", type=Path)
    p.add_argument("--include", type=Path)
    p.add_argument("--libraries", type=Path)
    p.add_argument("--provenance", type=Path)
    p.add_argument("--gcc", default="gcc")
    p.add_argument("--clang", default="clang")
    p.add_argument("--mapping", type=Path)
    p.add_argument("--fault-config", type=Path)
    p.add_argument("--max-alloc", type=int, default=512)
    args = p.parse_args()
    args.out = args.out.resolve()
    args.out.mkdir(parents=True, exist_ok=False)
    source_dir = args.out / "sources"
    source_dir.mkdir()
    bundle, previous = materialize(source_dir)
    if args.materialize_only:
        return 0
    for name in ("candidate_checkout", "baseline_checkout", "compiler",
                 "baseline_compiler", "include", "libraries", "provenance"):
        val = getattr(args, name)
        if val is None or not val.exists():
            p.error("missing " + name)
        setattr(args, name, val.resolve())
    if not args.head or not re.fullmatch(r"[0-9a-f]{40}", args.head):
        p.error("C-released exact candidate SHA required")
    if not 1 <= args.max_alloc <= 4096:
        p.error("finite allocation sweep bound required")
    verify_head(args.candidate_checkout, args.head)
    verify_head(args.baseline_checkout, BASE)
    shutil.copyfile(args.provenance, args.out / "build-provenance.raw")
    mapping = json.loads(args.mapping.read_text()) if args.mapping else {}
    dump(args.out / "first-mapping-input.json", mapping)
    dump(args.out / "inputs.json", {"head": args.head, "base": BASE,
         "compiler_sha256": digest(args.compiler.read_bytes()),
         "baseline_compiler_sha256": digest(args.baseline_compiler.read_bytes()),
         "provenance_sha256": digest(args.provenance.read_bytes()),
         "bundle_git_blob": BUNDLE_BLOB,
         "mapping_sha256": digest((args.out / "first-mapping-input.json").read_bytes())})
    results = []
    aborted = None
    try:
        for row in bundle["cases"]:
            native_row(results, row["id"], args.out / row["id"],
                       source_dir / (row["id"] + ".nl"), row["observations"],
                       args, mapping.get(row["id"], {}))
        for row in bundle["legacy"]:
            native_row(results, row["id"], args.out / row["id"],
                       previous / row["file"], row["observations"],
                       args, mapping.get(row["id"], {}))
        native_row(results, "OLD", args.out / "OLD",
                   previous / bundle["legacy_native_control"], [], args, {},
                   required_old=True)
        negatives(results, bundle, previous, args.out / "negatives", args)
        fault_tests(results, args.out / "faults", source_dir / "N02.nl", args)
    except Exception as e:
        aborted = repr(e)
        result(results, "STOP", layer="runner", reason=aborted)
    finally:
        attempted = {r.get("row") for r in results}
        for row in [c["id"] for c in bundle["cases"] + bundle["legacy"] + bundle["negative"]] + ["OLD", "X2", "X3", "X6", "X7"]:
            if row not in attempted and not (row in ("X6", "X7") and "X6/X7" in attempted):
                result(results, "NOT_RUN", row=row, layer="unreached")
        dump(args.out / "results.json", {"results": results, "stopped": aborted,
             "expected_new": 46, "expected_prior": 7,
             "note": "No observation or unavailable layer is not a PASS."})
    return 0 if not aborted and all(r["status"] in ("PASS", "BASELINE_NOT_NATIVE",
            "PASS_WRAPPED_ALLOCATIONS_ONLY") for r in results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
