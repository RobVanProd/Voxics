#!/usr/bin/env python3
"""Run one explicit Gate 1 experiment and retain reproducible evidence."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--label", required=True)
    parser.add_argument("--count", type=int, default=216)
    parser.add_argument("--frames", type=int, default=360)
    parser.add_argument("--substeps", type=int, choices=(2,4), default=4)
    parser.add_argument("--threads", type=int, choices=range(1,65), default=1)
    parser.add_argument("--seed", type=int, default=0x564F5849)
    parser.add_argument("--fixture", choices=("infinite-plane-v2", "finite-pad-v1"),
                        default="infinite-plane-v2")
    parser.add_argument("--no-sleep", action="store_true")
    parser.add_argument("--research-contact-blocks", action="store_true")
    parser.add_argument("--research-load-horizon", action="store_true")
    args = parser.parse_args()
    if not args.label or any(c not in "abcdefghijklmnopqrstuvwxyz0123456789-_" for c in args.label):
        parser.error("label must contain lowercase letters, digits, hyphens or underscores")
    binary = ROOT / "build/gate1_bench"
    if not binary.is_file():
        parser.error("build/gate1_bench is missing; run make first")
    output = ROOT / "reports" / args.label
    output.parent.mkdir(parents=True, exist_ok=True)
    evidence_paths = [output.with_suffix(suffix) for suffix in (".manifest.json", ".log", ".csv", ".json")]
    evidence_paths += [Path(str(output) + suffix) for suffix in ("-peak-sat.json", "-peak-floor.json")]
    if any(path.exists() for path in evidence_paths):
        parser.error("this label already has evidence; use a new label")
    source_hashes = {}
    for subdir in ("include", "src", "tests", "apps"):
        for path in sorted((ROOT / subdir).rglob("*")):
            if path.is_file():
                source_hashes[str(path.relative_to(ROOT))] = hashlib.sha256(path.read_bytes()).hexdigest()
    command = [str(binary), "--output", str(output), "--count", str(args.count),
               "--frames", str(args.frames), "--seed", str(args.seed),
               "--fixture", args.fixture, "--substeps", str(args.substeps), "--threads", str(args.threads)]
    if args.no_sleep:
        command.append("--no-sleep")
    if args.research_load_horizon:
        command.append("--research-load-horizon")
    elif args.research_contact_blocks:
        command.append("--research-contact-blocks")
    manifest = {
        "label": args.label,
        "fixture": args.fixture,
        "substeps": args.substeps,
        "threads_including_caller": args.threads,
        "source_commit": git("rev-parse", "HEAD"),
        "branch": git("branch", "--show-current"),
        "worktree_status": git("status", "--porcelain"),
        "binary_sha256": hashlib.sha256(binary.read_bytes()).hexdigest(),
        "source_sha256": source_hashes,
        "platform": platform.platform(),
        "cpu_affinity": sorted(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None,
        "reported_logical_cpus": os.cpu_count(),
        "command": command,
        "build_flags": "-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off -pthread",
        "start_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
    }
    started = time.monotonic()
    with output.with_suffix(".log").open("w") as log:
        process = subprocess.Popen(command, cwd=ROOT, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, text=True)
        for line in process.stdout:
            log.write(line)
            log.flush()
            print(line, end="", flush=True)
        result = process.wait()
    manifest["exit_code"] = result
    manifest["wall_s"] = time.monotonic() - started
    manifest["end_utc"] = time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())
    output.with_suffix(".manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    available = [str(path.relative_to(ROOT)) for path in sorted(evidence_paths) if path.exists()]
    print("Evidence: " + ", ".join(available), flush=True)
    return result


if __name__ == "__main__":
    sys.exit(main())
