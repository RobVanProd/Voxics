#!/usr/bin/env python3
"""Analyze frozen Attempt 1's certified observation-only sleep trace."""
import csv
import json
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPORTS = ROOT / 'reports'
raw = list(csv.DictReader((REPORTS / 'cycle5-attempt1-sleep-predicates.csv').open()))
assert len(raw) == 4320
rows = raw[:2160]
assert all(int(r['row']) == i for i, r in enumerate(raw))
for a, b in zip(rows, raw[2160:]):
    assert {k: v for k, v in a.items() if k != 'row'} == {k: v for k, v in b.items() if k != 'row'}


def failed(r):
    checks = dict(
        linear_speed=float(r['speed']) < .05,
        angular_speed=float(r['angular_speed']) < .05,
        correction_linear_path_rate=float(r['correction_speed']) < .05,
        correction_angular_path_rate=float(r['correction_angular_speed']) < .05,
        final_anchor_penetration=float(r['body_penetration']) <= .003,
        last_discovery_penetration=float(r['discovery_penetration']) <= .003,
        discovery_envelope=bool(int(r['envelope_valid'])),
        support=bool(int(r['supported'])) or bool(int(r['gravity_zero'])))
    assert all(checks.values()) == bool(int(r['quiet']))
    return [key for key, value in checks.items() if not value]


def longest(values):
    best = current = 0
    start = best_start = best_end = 0
    for tick, value in values:
        if value:
            if not current:
                start = tick
            current += 1
            if current > best:
                best, best_start, best_end = current, start, tick
        else:
            current = 0
    return dict(ticks=best, start=best_start, end=best_end, seconds=best / 60)


by_body, by_tick = defaultdict(list), defaultdict(list)
for r in rows:
    failed(r)
    by_body[int(r['body'])].append(r)
    by_tick[int(r['tick'])].append(r)

summary = dict(
    engine_commit='530bad5fd1c7a5635b86a953eef522477921d9f2',
    observation_only=True,
    first_run_body_samples=len(rows),
    replay_sleep_predicates_identical=True,
    full_state_hash_comparisons=360,
    byte_identical_body_rows=2160,
    thresholds=dict(linear_m_s=.05, angular_rad_s=.05, correction_linear_path_m_s=.05,
                    correction_angular_path_rad_s=.05, final_anchor_m=.003,
                    last_discovery_m=.003, sleep_quiet_seconds=.4),
    all_body_physical_quiet=longest((tick, all(float(r['speed']) < .05 and
        float(r['angular_speed']) < .05 for r in group)) for tick, group in by_tick.items()),
    all_body_complete_quiet=longest((tick, all(int(r['quiet']) for r in group))
        for tick, group in by_tick.items()), bodies=[])

for body, samples in by_body.items():
    b = dict(body=body, windows={})
    for label, low in [('all360', 1), ('after_tick60', 61), ('last100', 261)]:
        selected = [r for r in samples if int(r['tick']) >= low]
        blockers = Counter()
        sole = Counter()
        for r in selected:
            fs = failed(r)
            blockers.update(fs)
            if len(fs) == 1:
                sole.update(fs)
        b['windows'][label] = dict(
            samples=len(selected), fail_counts=dict(blockers), sole_fail_counts=dict(sole),
            physically_quiet_samples=sum(float(r['speed']) < .05 and float(r['angular_speed']) < .05 for r in selected),
            completely_quiet_samples=sum(int(r['quiet']) for r in selected),
            longest_complete_quiet=longest((int(r['tick']), bool(int(r['quiet']))) for r in selected),
            maximum_correction_angular_path_rate=max(float(r['correction_angular_speed']) for r in selected),
            maximum_physical_angular_speed=max(float(r['angular_speed']) for r in selected))
    b['timer_resets'] = [dict(tick=int(r['tick']), timer_before=float(r['sleep_timer_before']),
        blockers=failed(r)) for r in samples if float(r['sleep_timer_before']) > 0 and not int(r['quiet'])]
    summary['bodies'].append(b)

summary['selected_ticks'] = {}
for tick in [48, 149, 150, 300, 360]:
    summary['selected_ticks'][str(tick)] = [dict(
        body=int(r['body']), island=int(r['island']),
        speed=float(r['speed']), angular_speed=float(r['angular_speed']),
        correction_speed=float(r['correction_speed']), correction_angular_speed=float(r['correction_angular_speed']),
        final_anchor_penetration=float(r['body_penetration']), last_discovery_penetration=float(r['discovery_penetration']),
        envelope_valid=bool(int(r['envelope_valid'])), supported=bool(int(r['supported'])),
        quiet=bool(int(r['quiet'])), timer_before=float(r['sleep_timer_before']), blockers=failed(r))
        for r in by_tick[tick]]

summary['late_island_membership'] = {str(body): sorted({int(r['island']) for r in samples if int(r['tick']) > 60})
                                    for body, samples in by_body.items()}
summary['zero_late_failures'] = {predicate: sum(predicate in failed(r) for r in rows if int(r['tick']) > 60)
                               for predicate in ['final_anchor_penetration', 'last_discovery_penetration', 'discovery_envelope', 'support']}
tick_metrics = {int(r['tick']): r for r in csv.DictReader((REPORTS / 'cycle5-attempt1-column-ticks.csv').open())}
full_warm_bottom = [r for r in by_body[1] if int(r['tick']) > 260 and
    int(tick_metrics[int(r['tick'])]['warm_hits']) == int(tick_metrics[int(r['tick'])]['total_contact_rows'])]
blocked_full_warm = [int(r['tick']) for r in full_warm_bottom if float(r['correction_angular_speed']) >= .05]
summary['last100_full_warm_correlation'] = dict(full_warm_ticks=len(full_warm_bottom),
    bottom_angular_correction_blocked_ticks=len(blocked_full_warm), blocked_ticks=blocked_full_warm,
    interpretation='Same-tick cache misses are not necessary for the observed correction-path blocker; this does not rule out effects inherited from earlier ticks.')
(REPORTS / 'cycle5-attempt1-sleep-summary.json').write_text(json.dumps(summary, indent=2) + '\n')
print(json.dumps({k: v for k, v in summary.items() if k not in ('bodies', 'selected_ticks')}, indent=2))
for b in summary['bodies']:
    print(json.dumps({'body': b['body'], 'last100': b['windows']['last100']}))
