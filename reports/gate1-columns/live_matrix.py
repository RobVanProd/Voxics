#!/usr/bin/env python3
"""Fresh sequential stock/opt-in Gate 1 runs. No process runs concurrently here."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import subprocess
import sys

from verify import require

ROOT = Path(__file__).resolve().parents[2]


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("label", help="new lowercase label, for example prp02-r4a")
    p.add_argument("--horizon", action="store_true")
    args = p.parse_args()
    require(re.fullmatch(r"[a-z][a-z0-9_-]{0,44}", args.label), "bad label")
    output = ROOT/"build"/args.label
    output.mkdir()
    bench = ROOT/"build/gate1_bench"
    binary = digest(bench)
    source = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    for i, n in enumerate((8, 4, 2, 1)):
        for optin in (i % 2 == 0, i % 2 != 0):
            mode = "block" if optin else "stock"
            label = f"{args.label}-{mode}-{n}"
            prefix = ROOT/"reports"/label
            require(not any(prefix.parent.glob(label+".*")) and not any(prefix.parent.glob(label+"-peak-*")),
                    "output exists: "+label)
            command = [sys.executable, "scripts/run_gate.py", "--label", label, "--threads", str(n)]
            if optin:
                command.append("--research-load-horizon" if args.horizon else "--research-contact-blocks")
            print(label, flush=True)
            result = subprocess.run(command, cwd=ROOT)
            require(result.returncode in (0, 1), "gate invocation")
            paths = [prefix.with_suffix(s) for s in (".log", ".json", ".csv", ".manifest.json")]
            paths.extend(sorted(prefix.parent.glob(label+"-peak-*.json")))
            data = json.loads(paths[1].read_text())
            manifest = json.loads(paths[3].read_text())
            require(manifest["binary_sha256"] == binary == digest(bench) and
                    manifest["source_commit"] == source and data["threads"] == n and
                    data.get("research_load_horizon", False) == (optin and args.horizon) and
                    ("research_contact_blocks" in data) == optin, "source/configuration drift")
            require(data["pass"] == (result.returncode == 0), "exit code vs gate")
            for path in paths:
                dest = output/path.name
                require(not dest.exists(), "archive exists")
                path.rename(dest)
            print(json.dumps(dict(label=label, ticks=data["completed_ticks"], sleep=data["final_sleeping"],
                                  SAT=data["max_independent_voxel_overlap_m"], timing=data["physics_ms"],
                                  exit_code=result.returncode, fault=data["fault"])), flush=True)
            require(data["complete"], "incomplete; inspect before proceeding")


if __name__ == "__main__":
    main()
