#!/usr/bin/env python3
"""contract.py — snapshot of surr's public surface, and a check against it.

Three modes:

  contract.py generate <ref>              print the JSON snapshot of git version <ref>
  contract.py check <json> [bin]          check the current tree against the snapshot
  contract.py refresh-hashes <json>       re-snapshot the "untouched" hashes

The snapshot records what 0.1.0 promised to people who already use surr:

  - the ~/.config/surrrc keys with each one's default (Settings.cpp);
  - the command-line options (main.cpp);
  - the D-Bus methods exported on /Control (Q_SCRIPTABLE);
  - the test case names, per file;
  - the SHA-256 of the test files the plan says to keep untouched.

"check" fails if anything in the snapshot is gone or changed its default.
Adding is free: the snapshot is a floor, not a ceiling. When a binary path is
passed, the options are also checked against the real `--help`.

The "untouched" hashes only change by a conscious decision. When one of the
files in UNTOUCHED is edited on purpose (for example, a translation of its
comments), re-snapshot the hashes from the working tree, keeping everything
else in the JSON as it is:

  python3 tools/contract/contract.py refresh-hashes tests/contract/0.1.0.json

Run it from the repository root.
"""

import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys

UNTOUCHED = ["tests/DictationStateMachineTest.cpp", "tests/TextReplacerTest.cpp"]


def read_ref(ref, path):
    return subprocess.run(["git", "show", f"{ref}:{path}"], check=True,
                          capture_output=True, text=True).stdout


def read_tree(path):
    return pathlib.Path(path).read_text(encoding="utf-8")


def list_ref(ref, pattern):
    out = subprocess.run(["git", "ls-tree", "-r", "--name-only", ref], check=True,
                         capture_output=True, text=True).stdout.split()
    return [s for s in out if re.fullmatch(pattern, s)]


def list_tree(pattern):
    return sorted(str(p) for p in pathlib.Path(".").rglob("*")
                  if p.is_file() and re.fullmatch(pattern, str(p)))


def normalize_default(expr):
    expr = expr.strip()
    m = re.fullmatch(r'QStringLiteral\("((?:[^"\\]|\\.)*)"\)', expr)
    if m:
        return m.group(1)
    if expr in ("QString()", "QString{}"):
        return ""
    return expr


def keys(settings_cpp):
    found = {}
    for g, k, default in re.findall(
            r'SURR_GET\(\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*(.+?)\)\s*;', settings_cpp):
        found[f"{g}/{k}"] = normalize_default(default)
    return found


def options(main_cpp):
    names = set(re.findall(r'QCommandLineOption\s+\w+\s*\(\s*(?:QStringList\s*\{\s*)?'
                           r'QStringLiteral\("([^"]+)"\)', main_cpp))
    if "addHelpOption" in main_cpp:
        names.add("help")
    if "addVersionOption" in main_cpp:
        names.add("version")
    return sorted(names)


def dbus_methods(headers):
    names = set()
    for text in headers:
        names.update(re.findall(r'Q_SCRIPTABLE\s+[\w:<>,\s\*&]*?\b(\w+)\s*\(', text))
    return sorted(names)


def cases(text):
    """Test functions: the private slots, without init/cleanup and without *_data."""
    names = []
    parts = re.split(r'(\n\s*(?:private|public|protected)\s*(?:Q_SLOTS|slots)?\s*:)', text)
    inside = False
    for part in parts:
        if re.fullmatch(r'\n\s*private\s*(?:Q_SLOTS|slots)\s*:', part):
            inside = True
            continue
        if re.fullmatch(r'\n\s*(?:private|public|protected)\s*(?:Q_SLOTS|slots)?\s*:', part):
            inside = False
            continue
        if inside:
            for name in re.findall(r'^\s*void\s+(\w+)\s*\(\s*\)', part, re.M):
                if name in ("init", "cleanup", "initTestCase", "cleanupTestCase") \
                        or name.endswith("_data"):
                    continue
                names.append(name)
    return names


def snapshot(read, list_files):
    tests = {}
    for path in list_files(r"tests/[^/]+Test\.cpp"):
        tests[path] = cases(read(path))
    headers = [read(p) for p in list_files(r"src/.+\.h")]
    return {
        "surrrc": keys(read("src/platform/Settings.cpp")),
        "command_line": options(read("src/main.cpp")),
        "dbus_control": dbus_methods(headers),
        "tests": tests,
        "untouched": {p: hashlib.sha256(read(p).encode("utf-8")).hexdigest()
                      for p in UNTOUCHED},
    }


def generate(ref):
    snap = snapshot(lambda c: read_ref(ref, c), lambda p: list_ref(ref, p))
    snap = {"version": ref, **snap}
    print(json.dumps(snap, ensure_ascii=False, indent=2, sort_keys=False))


def tree_hash(path):
    return hashlib.sha256(pathlib.Path(path).read_text(encoding="utf-8").encode("utf-8")).hexdigest()


def refresh_hashes(path):
    """Rewrite only the "untouched" hashes of the JSON, from the working tree."""
    file = pathlib.Path(path)
    base = json.loads(file.read_text(encoding="utf-8"))
    for name in UNTOUCHED:
        if not pathlib.Path(name).exists():
            print(f"file missing, hash not refreshed: {name}")
            return 1
    before = base["untouched"]
    base["untouched"] = {name: tree_hash(name) for name in UNTOUCHED}
    file.write_text(json.dumps(base, ensure_ascii=False, indent=2, sort_keys=False) + "\n",
                    encoding="utf-8")
    for name, digest in base["untouched"].items():
        state = "unchanged" if before.get(name) == digest else "updated"
        print(f"{state}: {name} {digest}")
    return 0


def check(path, binary=None):
    base = json.loads(pathlib.Path(path).read_text(encoding="utf-8"))
    now = snapshot(read_tree, list_tree)
    errors = []

    for key, default in base["surrrc"].items():
        if key not in now["surrrc"]:
            errors.append(f"surrrc key is gone: {key}")
        elif now["surrrc"][key] != default:
            errors.append(f"default changed for {key}: was {default!r}, now "
                          f"{now['surrrc'][key]!r}")

    for option in base["command_line"]:
        if option not in now["command_line"]:
            errors.append(f"command-line option is gone from main.cpp: --{option}")

    if binary:
        help_run = subprocess.run([binary, "--help"], capture_output=True, text=True,
                                  timeout=20, env={**os.environ,
                                                   "QT_QPA_PLATFORM": "offscreen"})
        for option in base["command_line"]:
            if f"--{option}" not in help_run.stdout:
                errors.append(f"the binary's --help does not list --{option}")

    for method in base["dbus_control"]:
        if method not in now["dbus_control"]:
            errors.append(f"D-Bus method is gone from /Control: {method}")

    for path_, names in base["tests"].items():
        current = now["tests"].get(path_)
        if current is None:
            errors.append(f"test file is gone: {path_}")
            continue
        for name in names:
            if name not in current:
                errors.append(f"test case is gone: {path_}::{name}")

    for path_, digest in base["untouched"].items():
        p = pathlib.Path(path_)
        if not p.exists():
            errors.append(f"file that had to stay untouched is gone: {path_}")
        elif tree_hash(p) != digest:
            errors.append(f"file that had to stay untouched changed: {path_} "
                          "(if deliberate: contract.py refresh-hashes <json>)")

    for e in errors:
        print(e)
    if not errors:
        print(f"contract {base['version']} preserved: {len(base['surrrc'])} keys, "
              f"{len(base['command_line'])} options, {len(base['dbus_control'])} "
              f"D-Bus methods, {sum(len(v) for v in base['tests'].values())} test cases")
    return 1 if errors else 0


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "generate":
        generate(sys.argv[2])
    elif len(sys.argv) >= 3 and sys.argv[1] == "check":
        sys.exit(check(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else None))
    elif len(sys.argv) == 3 and sys.argv[1] == "refresh-hashes":
        sys.exit(refresh_hashes(sys.argv[2]))
    else:
        print(__doc__)
        sys.exit(2)
