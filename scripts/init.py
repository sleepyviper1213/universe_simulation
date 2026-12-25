#!/usr/bin/env python3
"""Rename the template to your project. Run once, before the first build.

    python scripts/init.py order_book
    python scripts/init.py order_book --author "Ada Lovelace" --description "An order book"

Replaces my_project (targets, namespace, files) and MY_PROJECT (CMake options,
macros), reformats the code if clang-format is installed, then deletes itself.
"""
import argparse
import datetime
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SKIPPED_DIRS = {".git", "build", "vcpkg_installed", ".vs", ".vscode", ".idea", ".cache"}
# Not valid as a C++ namespace or CMake target prefix here.
RESERVED = {"std", "core", "app", "test", "benchmark", "my_project"}


def project_files():
    for folder, dirs, names in os.walk(ROOT):
        dirs[:] = [d for d in dirs if d not in SKIPPED_DIRS]
        yield from (Path(folder) / name for name in names)


def rewrite(path, replacements):
    raw = path.read_bytes()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        return False
    for old, new in replacements:
        text = text.replace(old, new)
    encoded = text.encode("utf-8")
    if encoded == raw:
        return False
    path.write_bytes(encoded)
    return True


def reformat():
    """A name of another length moves line breaks, which CI's format check rejects."""
    sources = [str(path) for folder in ("src", "test", "benchmark")
               for path in sorted((ROOT / folder).rglob("*.?pp"))]
    tool = shutil.which("clang-format")
    if tool and subprocess.run([tool, "-i", *sources], cwd=ROOT).returncode == 0:
        return
    print("note: clang-format did not run; format src, test and benchmark before you push", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("name", help="snake_case project name")
    parser.add_argument("--author", help="copyright holder in LICENSE")
    parser.add_argument("--description", help="one line for CMakeLists.txt")
    args = parser.parse_args()

    if not re.fullmatch(r"[a-z][a-z0-9]*(_[a-z0-9]+)*", args.name) or args.name in RESERVED:
        parser.error(f"'{args.name}' is not usable: choose a snake_case name other than {', '.join(sorted(RESERVED))}")

    cmake = ROOT / "CMakeLists.txt"
    if "my_project" not in cmake.read_text(encoding="utf-8"):
        sys.exit("error: this project has already been renamed")
    if args.description:
        quoted = json.dumps(args.description, ensure_ascii=False).replace("$", "\\$")
        rewrite(cmake, [('"A C++23 project"', quoted)])
    if args.author:
        licence = ROOT / "LICENSE"
        text = licence.read_text(encoding="utf-8")
        line = f"Copyright (c) {datetime.date.today().year} {args.author}"
        licence.write_text(re.sub(r"Copyright \(c\).*", lambda _: line, text, count=1), encoding="utf-8", newline="\n")

    replacements = [("my_project", args.name), ("MY_PROJECT", args.name.upper())]
    this = Path(__file__).resolve()
    changed = sum(rewrite(path, replacements) for path in project_files() if path != this)
    reformat()
    this.unlink()
    print(f"renamed to {args.name}: {changed} files changed")


if __name__ == "__main__":
    main()
