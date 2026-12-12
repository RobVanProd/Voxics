#!/usr/bin/env python3
"""R3B: constructive one-step rigid stick on closed, rooted contact trees."""
import argparse
from collections import Counter, defaultdict
from hashlib import sha256
import json
from pathlib import Path

import numpy as np

import static_support as static
import turnover_census as census
from verify import require

RECEIPT = "41552dda80b1b64b16ecd46361deadd7ee2607cd1da884ced4f11bb679257b1e"
SLOP = .0015
SIX = tuple(range(25, 216, 36))
PEER = tuple(range(3, 216, 36))


def controls():
    static.controls()
    bodies = np.array([[1., 1., 0., -1., 0., 0., 0., 0., 0., 0., 0., 0.]])
    rows = np.array([[0., 1., -.001, 0., -1., 0., 0., 0., 0., x, -.1, z, 0., 0., 0., 0.]
                     for x in (-.2, .2) for z in (-.2, .2)])
    require(attempt(bodies, rows)[0] == "ok", "centered rest")
    bodies[0, 2] = .8
    require(attempt(bodies, rows)[0] == "cone", "over-speed slide")
    bodies[0, 2] = 0.
    rows[:, 9] += .5
    require(attempt(bodies, rows)[0] == "pull", "overhang")
    rows[:, 9] = 0
    require(attempt(bodies, rows)[0] == "singular", "collinear")


def order(ids, rows):
    links = defaultdict(list)
    neighbors = defaultdict(list)
    for i, r in enumerate(rows):
        a, b = r[:2].astype(int)
        require((not a or a in ids) and b in ids and a < b, "membership")
        links[a, b].append(i)
    for a, b in links:
        neighbors[a].append(b)
        neighbors[b].append(a)
    parent = {0: -1}
    queue = [0]
    for key in queue:
        for b in neighbors[key]:
            if b not in parent:
                queue.append(b)
                parent[b] = key
    require(len(parent) == len(ids)+1 == len(links)+1, "tree")
    for child in queue[:0:-1]:
        above = parent[child]
        indices = links[tuple(sorted((above, child)))]
        yield above, child, indices, child < above


def attempt(bodies, rows):
    ids = list(map(int, bodies[:, 0]))
    initial = np.column_stack((-bodies[:, 1:2]*bodies[:, 2:5], -bodies[:, 8:11]))
    demand = {i: p.copy() for i, p in zip(ids, initial, strict=True)}
    reaction = np.zeros((len(rows), 3))
    margin = np.inf
    for parent, child, indices, first in order(ids, rows):
        sub = rows[indices]
        arms, base = sub[:, 6:9], sub[:, 9:12]
        directions = sub[:, 3:6]
        if not first:
            arms, base, directions = base, arms, -directions
        if len(indices) < 3:
            return "singular", None
        p = demand[child]
        try:
            forces = static.support_wrench(arms, p[:3], p[3:])
        except np.linalg.LinAlgError:
            return "singular", None
        normal = (forces*directions).sum(axis=1)
        if normal.min() < 0:
            return "pull", None
        slack = .7*normal-np.linalg.norm(forces-normal[:, None]*directions, axis=1)
        if slack.min() < 0:
            return "cone", None
        margin = min(margin, float(slack.min()))
        reaction[indices] = forces if first else -forces
        if parent:
            demand[parent][:3] += forces.sum(axis=0)
            demand[parent][3:] += np.cross(base, forces).sum(axis=0)
    # Check from scratch. The reaction is on the lower ID regardless of traversal.
    residual = {i: -p.copy() for i, p in zip(ids, initial, strict=True)}
    for r, f in zip(rows, reaction, strict=True):
        a, b = r[:2].astype(int)
        if a:
            residual[a][:3] += f
            residual[a][3:] += np.cross(r[6:9], f)
        residual[b][:3] -= f
        residual[b][3:] -= np.cross(r[9:12], f)
    err = float(np.max(abs(np.stack(list(residual.values())))))
    if err >= 1e-9:
        return "residual", None
    return "ok", dict(error=err, margin=margin)


def stream(directory, counts):
    raw = (directory/"balance.tree").read_bytes()
    require(sha256(raw).hexdigest() == RECEIPT, "tree receipts")
    trace = (directory/"balance.trace").read_bytes()
    require(sha256(trace).hexdigest() == census.TRACE, "stock replay")
    lines = iter(raw.decode("ascii").splitlines())
    for t in range(1, 361):
        for s in range(4):
            tag, tick, sub, groups = next(lines).split(",")
            require((tag, int(tick), int(sub)) == ("S", t, s), "coverage")
            seen = set()
            for _ in range(int(groups)):
                tag, *v = next(lines).split(",")
                n, fixed, edges, nr, closed, record, *ids = map(int, v)
                require(tag == "C" and len(ids) == n and ids == sorted(set(ids)) and not seen.intersection(ids),
                        "group")
                require(bool(record) == (bool(closed) and fixed == 1 and edges == n), "selection")
                counts["groups"] += 1
                counts["closed"] += closed
                counts["rooted"] += record
                seen.update(ids)
                if not record:
                    continue
                b = np.array([np.fromstring(next(lines)[2:], dtype=float, sep=",") for _ in ids])
                r = np.array([np.fromstring(next(lines)[2:], dtype=float, sep=",") for _ in range(nr)])
                require(b.shape == (n, 12) and list(b[:, 0]) == ids and np.all(np.isfinite(b)), "bodies")
                require(r.shape == (nr, 16) and np.all(np.isfinite(r)) and np.max(r[:, 2]) <= 0 and
                        max(abs(np.linalg.norm(r[:, 3:6], axis=1)-1)) < 1e-10, "contacts")
                yield (t, s, tuple(ids)), b, r
    require(next(lines, None) is None, "extra groups")


def metrics(key, b, r):
    t, s, ids = key
    status, info = attempt(b, r)
    gap = -r[:, 2]
    v = b[:, 2:5].copy()
    v[:, 1] += 9.81/240
    speed = float(np.linalg.norm(v, axis=1).max())
    spin = float(np.linalg.norm(b[:, 5:8], axis=1).max())
    floor = float(max(gap[r[:, 0] == 0]))
    bound = None
    if ids == SIX and max(gap) <= SLOP:
        # The only remaining all-stick opportunities after requiring the
        # current anchors to be within slop. Test the necessary top wrench,
        # not just the sufficiency of a minimum-norm construction.
        top = r[r[:, 1] == ids[-1]]
        require(len(top) == 4 and list(b[:, 0]) == list(SIX), "top contact coverage")
        bound = static.top_separation(top[:, 9:12], -top[:, 3:6],
                                      -b[-1, 1]*b[-1, 2:5], -b[-1, 8:11])
        require(not info or not bound, "contradictory necessity check")
    return dict(t=t, s=s, ids=ids, n=len(ids), rows=len(r), speed=speed, spin=spin, quiet=max(speed, spin) < .05,
                top_exclusion=bound,
                floor_mm=floor*1000, depth_mm=float(max(gap))*1000, floor_ok=floor <= SLOP,
                depth_ok=bool(max(gap) <= SLOP), timer=float(min(b[:, -1])), status=status, proof=info)


def summary(rows):
    valid = [r for r in rows if r["status"] == "ok"]
    safe = [r for r in valid if r["depth_ok"]]
    return dict(count=len(rows), by_status=Counter(r["status"] for r in rows),
                by_count=sorted(Counter(r["n"] for r in rows).items()),
                max_error=max((r["proof"]["error"] for r in valid), default=None),
                in_slop=sum(r["depth_ok"] for r in rows),
                proof_in_floor=sum(r["floor_ok"] for r in valid), proof_in_slop=len(safe),
                safe_components=len({r["ids"] for r in safe}),
                safe_bodies=len({i for r in safe for i in r["ids"]}),
                first=next(iter(valid), None), first_in_slop=next(iter(safe), None))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("directory", type=Path)
    p.add_argument("--audit", type=Path)
    args = p.parse_args()
    controls()
    counts = Counter()
    rows = [metrics(k, b, r) for k, b, r in stream(args.directory, counts)]
    data = json.dumps(rows, indent=2, allow_nan=False)+"\n"
    if args.audit:
        args.audit.write_text(data)
    start = [r for r in rows if r["ids"] == SIX]
    window = [r for r in start if 116 <= r["t"] <= 136]
    require(len(window) == 84 and [(r["t"], r["s"]) for r in window if r["proof"]] == [(119, 2)],
            "R1 independent support")
    report = dict(input=RECEIPT, stock=census.TRACE, table_sha256=sha256(data.encode()).hexdigest(),
                  exposure=counts, all=summary(rows), multi=summary([r for r in rows if r["n"] > 1]),
                  six=summary(start), six_until_276=summary([r for r in start if r["t"] <= 276]),
                  six_window=summary(window), peer=summary([r for r in rows if r["ids"] == PEER]),
                  six_proofs=[r for r in start if r["proof"]],
                  six_in_slop=[r for r in start if r["depth_ok"]])
    print(json.dumps(report, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
