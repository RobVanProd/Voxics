#!/usr/bin/env python3
"""Build the same probe twice and compare every row. Run from any directory."""

import argparse
import hashlib
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

BASE = "e93ee9248c17f85e46ebb29c20df11d5d9360915"
ROOT = Path(__file__).resolve().parents[1]
FILES = ["src/narrowphase_executor.cpp", "src/lab/collapse/contact.cpp"]
FILES += ["src/lab/mill/" + name + ".cpp" for name in
          ("site", "support", "skin", "grains", "rigid", "world")]
FILES += ["apps/mill/" + name + ".cpp" for name in ("render", "game", "overlay")]


def build(path, exe):
    command = shlex.split(os.getenv("CXX", "c++"))
    command += ["-O3", "-DNDEBUG", "-std=c++20", "-pthread", "-ffp-contract=off",
                "-Iinclude", "-Iapps/mill", "-Isrc/lab/mill", "-Itests"]
    subprocess.run(command + FILES + [ROOT / "tests/mill_reference.cpp", "-o", exe],
                   cwd=path, check=True)


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("--out", type=Path, default=ROOT / "build/mill-reference")
    arg.add_argument("--ticks", type=int, default=2700)
    arg.add_argument("--plan", type=Path)
    arg.add_argument("--workers", nargs="+", type=int, default=[1, 2, 4])
    opt = arg.parse_args()
    opt.out.mkdir(parents=True, exist_ok=True)

    def trace(exe, workers, name):
        command = [exe, str(workers), str(opt.ticks)]
        if opt.plan:
            command.append(opt.plan)
        data = subprocess.check_output(command)
        (opt.out / (name + ".txt")).write_bytes(data)
        rows = data.splitlines()
        if len(rows) != opt.ticks or any(len(r.split()) != 11 for r in rows):
            raise ValueError("incomplete trace")
        sampled = sum(r.split()[3] != b"0" for r in rows)
        print(name, len(rows), "ticks", sampled, "images", hashlib.sha256(data).hexdigest(),
              flush=True)
        return rows

    with tempfile.TemporaryDirectory(dir=opt.out) as tmp:
        old = Path(tmp).resolve()
        # Read only tracked code files from the pinned parent. No checkout or
        # changes to the current working tree, index, build flags or objects.
        paths = subprocess.check_output(
            ["git", "ls-tree", "-r", "--name-only", BASE, "--", "include", "src", "apps", "tests"],
            cwd=ROOT, text=True).splitlines()
        for path in paths:
            if path in FILES or path.endswith((".h", ".hpp", ".inc", ".inl")):
                target = old / path
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(subprocess.check_output(["git", "show", BASE + ":" + path],
                                                            cwd=ROOT))
        build(old, old / "old")
        baseline = trace(old / "old", 1, "reference")
        build(ROOT, old / "current")
        for workers in opt.workers:
            result = trace(old / "current", workers, "workers" + str(workers))
            for i, (a, b) in enumerate(zip(baseline, result), 1):
                if a != b:
                    raise SystemExit(f"first mismatch at tick {i}\n{a.decode()}\n{b.decode()}")
    print("All rows match", BASE)


if __name__ == "__main__":
    main()
