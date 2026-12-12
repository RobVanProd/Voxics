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

import work_policy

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
    parser.add_argument('--research-fixed-work', action='store_true',
                        help='select the separately compiled make research-fixed executables')
    parser.add_argument('--research-floor-support', action='store_true')
    parser.add_argument('--research-impact-front', action='store_true',
                        help='select the isolated R9 + impact frontier build (make research-front)')
    parser.add_argument('--research-stencil-atlas', action='store_true',
                        help='select the isolated impact front + stencil atlas build (make research-atlas)')
    args = parser.parse_args()
    if not args.label or any(c not in "abcdefghijklmnopqrstuvwxyz0123456789-_" for c in args.label):
        parser.error("label must contain lowercase letters, digits, hyphens or underscores")
    try:
        binary, build = work_policy.select(ROOT, 'gate1_bench', args.research_fixed_work, args.research_impact_front, args.research_stencil_atlas)
    except ValueError as error:
        parser.error(str(error))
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
    if args.research_floor_support:
        command.append("--research-floor-support")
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
        **build,
        "source_sha256": source_hashes,
        "platform": platform.platform(),
        "cpu_affinity": sorted(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None,
        "reported_logical_cpus": os.cpu_count(),
        "command": command,
        "observer_sha256": {f"scripts/{name}.py": work_policy.digest(ROOT / f"scripts/{name}.py")
                            for name in ("run_gate", "work_policy")},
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
    manifest["engine_source_unchanged_during_run"] = all(
        work_policy.digest(ROOT / name) == h for name, h in source_hashes.items()
        if name.startswith(("src/", "include/")))
    manifest["output_sha256"] = {str(p.relative_to(ROOT)): work_policy.digest(p)
                                 for p in evidence_paths if p.is_file() and not str(p).endswith(".manifest.json")}
    verified = work_policy.check(manifest, output.with_suffix(".json"), ROOT)
    output.with_suffix(".manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    available = [str(path.relative_to(ROOT)) for path in sorted(evidence_paths) if path.exists()]
    print("Evidence: " + ", ".join(available), flush=True)
    if not verified or not manifest["engine_source_unchanged_during_run"]:
        print("ERROR: incomplete or inconsistent build evidence", file=sys.stderr)
        return 2
    return result


if __name__ == "__main__":
    sys.exit(main())
