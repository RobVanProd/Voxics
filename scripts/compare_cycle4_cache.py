#!/usr/bin/env python3
"""Check that the projection cache changes cost, never the physical trajectory."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import sys


def read(prefix):
    csv_path = Path(str(prefix) + '.csv')
    json_path = Path(str(prefix) + '.json')
    with csv_path.open(newline='') as stream:
        reader = csv.DictReader(stream)
        fields = reader.fieldnames
        rows = list(reader)
    return fields, rows, json.loads(json_path.read_text()), {
        str(path): hashlib.sha256(path.read_bytes()).hexdigest()
        for path in (csv_path, json_path)
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference', type=Path, required=True)
    parser.add_argument('--candidate', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    if args.output.exists():
        parser.error('output already exists; refusing to overwrite evidence')
    af, a, aj, ah = read(args.reference)
    bf, b, bj, bh = read(args.candidate)
    # Work genuinely removed by the cache and elapsed time are deliberately not
    # expected to match. Every other shared column, including state hashes and
    # the independent geometry observers, must match as its exact CSV string.
    cost_columns = {
        'physics_ms', 'broadphase_ms', 'narrowphase_ms', 'solver_ms',
        'memory_bytes', 'sdf_queries', 'oracle_ms', 'projection_probes',
        'projection_face_tests',
    }
    columns = [name for name in af if name not in cost_columns]
    schema_equal = af == bf
    mismatches = []
    total_mismatches = 0
    for index, (left, right) in enumerate(zip(a, b), start=1):
        for column in columns:
            if left[column] != right.get(column):
                total_mismatches += 1
                if len(mismatches) < 20:
                    mismatches.append(dict(tick=index, column=column,
                                           reference=left[column], candidate=right.get(column)))
    complete = (len(a) == len(b) == 360 and aj['complete'] and bj['complete'])
    reset_replay = all(report['reset_exact'] and report['replay_bit_identical']
                       and report['replay_compared_ticks'] == 360 for report in (aj, bj))
    architecture = all(report['architecture_pass'] for report in (aj, bj))
    passed = schema_equal and complete and reset_replay and architecture and total_mismatches == 0
    result = dict(
        pass_equivalence=passed, complete_360_both=complete, identical_schema=schema_equal,
        reset_replay_both=reset_replay, architecture_both=architecture,
        reference_ticks=len(a), candidate_ticks=len(b),
        compared_columns=columns, excluded_cost_columns=sorted(cost_columns & set(af)),
        compared_observations=min(len(a), len(b)) * len(columns),
        total_mismatches=total_mismatches, first_mismatches=mismatches,
        state_hash_matches=sum(left.get('state_hash') == right.get('state_hash')
                               for left, right in zip(a, b)),
        inputs_sha256=ah | bh,
        reference_physics_ms=aj['physics_ms'], candidate_physics_ms=bj['physics_ms'],
        reference_gate_pass=aj['pass'], candidate_gate_pass=bj['pass'],
        scope='Exact physical equivalence is separate from Gate 1 qualification; cost columns may change.',
    )
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))
    return 0 if passed else 1


if __name__ == '__main__':
    sys.exit(main())
