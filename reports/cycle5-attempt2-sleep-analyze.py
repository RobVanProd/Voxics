#!/usr/bin/env python3
"""Certify and explain the frozen Attempt 2 sleep-predicate replay."""
import csv
import hashlib
import json
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REPORTS = ROOT / 'reports'
ENGINE = '7726c0f39c82afab04daab132de6cce87c437824'


def read_csv(name):
    return list(csv.DictReader((REPORTS / name).open()))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


baseline_ticks = read_csv('cycle5-attempt2-column-ticks.csv')
observed_ticks = read_csv('cycle5-attempt2-sleep-observation-ticks.csv')
assert len(baseline_ticks) == len(observed_ticks) == 360
cost_columns = {'physics_ms', 'broadphase_ms', 'narrowphase_ms', 'solver_ms'}
for a, b in zip(baseline_ticks, observed_ticks):
    assert set(a) == set(b)
    assert {k: v for k, v in a.items() if k not in cost_columns} == \
        {k: v for k, v in b.items() if k not in cost_columns}, ('tick mismatch', a['tick'])
baseline_bodies = REPORTS / 'cycle5-attempt2-column-bodies.csv'
observed_bodies = REPORTS / 'cycle5-attempt2-sleep-observation-bodies.csv'
assert baseline_bodies.read_bytes() == observed_bodies.read_bytes()
baseline_json = json.loads((REPORTS / 'cycle5-attempt2-column.json').read_text())
observed_json = json.loads((REPORTS / 'cycle5-attempt2-sleep-observation.json').read_text())
cost_summary_fields = {'physics_ms', 'contact_active_physics_ms', 'active_physics_ms', 'narrowphase_fraction'}
assert {k: v for k, v in baseline_json.items() if k not in cost_summary_fields} == \
    {k: v for k, v in observed_json.items() if k not in cost_summary_fields}

raw = read_csv('cycle5-attempt2-sleep-predicates.csv')
assert len(raw) == 4320
assert all(int(row['row']) == i for i, row in enumerate(raw))
rows = raw[:2160]
for a, b in zip(rows, raw[2160:]):
    assert {k: v for k, v in a.items() if k != 'row'} == {k: v for k, v in b.items() if k != 'row'}
equivalence = dict(engine_commit=ENGINE, observation_only=True,
                   state_hashes_equal=360, body_rows_byte_identical=2160,
                   body_csv_sha256=sha(baseline_bodies),
                   noncost_tick_fields_equal=True, excluded_tick_fields=sorted(cost_columns),
                   noncost_summary_fields_equal=True, excluded_summary_fields=sorted(cost_summary_fields),
                   replay_predicate_rows_equal=2160,
                   timing_note='Logging occurs inside World::step; none of the observed cost fields are valid performance evidence.')
(REPORTS / 'cycle5-attempt2-sleep-equivalence.json').write_text(json.dumps(equivalence, indent=2) + '\n')


def failures(r):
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
    return [name for name, value in checks.items() if not value]


def intervals(values):
    result, start, end = [], None, None
    for tick, quiet in values:
        if quiet:
            if start is None:
                start = tick
            end = tick
        elif start is not None:
            result.append(dict(start=start, end=end, ticks=end-start+1, seconds=(end-start+1)/60))
            start = end = None
    if start is not None:
        result.append(dict(start=start, end=end, ticks=end-start+1, seconds=(end-start+1)/60))
    return result


def longest(runs):
    return max(runs, key=lambda r: r['ticks'], default=dict(start=0, end=0, ticks=0, seconds=0))


by_body, by_tick = defaultdict(list), defaultdict(list)
for r in rows:
    failures(r)
    by_body[int(r['body'])].append(r)
    by_tick[int(r['tick'])].append(r)
after = {(int(r['tick']), int(r['id'])): r for r in read_csv('cycle5-attempt2-column-bodies.csv')}
for r in rows:
    expected = float(r['sleep_timer_before'])
    if not int(r['quiet']):
        expected = 0.
    elif not int(r['sleeping_before']):
        expected += 1/60
    assert expected == float(after[(int(r['tick']), int(r['body']))]['sleep_timer'])

summary = dict(
    engine_commit=ENGINE, observation_only=True, equivalence=equivalence,
    thresholds=dict(linear_m_s=.05, angular_rad_s=.05, correction_linear_path_m_s=.05,
                    correction_angular_path_rad_s=.05, final_anchor_m=.003,
                    last_discovery_m=.003, sleep_quiet_seconds=.4),
    actual_first_all_sleep_tick=baseline_json['first_all_sleep_tick'],
    whole_island_quiet_runs_before_tick150=intervals((t, all(int(r['quiet']) for r in group))
        for t, group in by_tick.items() if t < 150),
    whole_island_quiet_runs_before_first_sleep=intervals((t, all(int(r['quiet']) for r in group))
        for t, group in by_tick.items() if t <= 194),
    whole_island_physical_quiet_runs_before_first_sleep=intervals((t, all(float(r['speed']) < .05
        and float(r['angular_speed']) < .05 for r in group)) for t, group in by_tick.items() if t <= 194),
    body_summaries=[], selected_ticks={}, blockers_by_tick={})
for body, samples in by_body.items():
    data = dict(body=body, windows={}, timer_resets=[])
    for label, lo, hi in [('before_target', 1, 149), ('ticks60_to149', 60, 149),
                          ('ticks60_to194', 60, 194), ('ticks150_to193', 150, 193)]:
        selected = [r for r in samples if lo <= int(r['tick']) <= hi]
        counts, sole = Counter(), Counter()
        for r in selected:
            failed = failures(r)
            counts.update(failed)
            if len(failed) == 1:
                sole.update(failed)
        runs = intervals((int(r['tick']), bool(int(r['quiet']))) for r in selected)
        data['windows'][label] = dict(samples=len(selected), fail_counts=dict(counts),
            sole_fail_counts=dict(sole), quiet_runs=runs, longest_quiet=longest(runs),
            physically_quiet_samples=sum(float(r['speed']) < .05 and float(r['angular_speed']) < .05 for r in selected),
            completely_quiet_samples=sum(int(r['quiet']) for r in selected),
            maximum_actual_correction_angular_rate=max(float(r['correction_angular_speed']) for r in selected),
            maximum_virtual_correction_angular_rate=max(float(r['virtual_correction_angular_speed']) for r in selected))
    data['timer_resets'] = [dict(tick=int(r['tick']), timer_before=float(r['sleep_timer_before']),
        blockers=failures(r), speed=float(r['speed']), angular_speed=float(r['angular_speed']),
        correction_speed=float(r['correction_speed']), correction_angular_speed=float(r['correction_angular_speed']))
        for r in samples if int(r['tick']) <= 194 and float(r['sleep_timer_before']) > 0 and not int(r['quiet'])]
    late_failed = [r for r in samples if int(r['tick']) <= 194 and not int(r['quiet'])]
    last = late_failed[-1]
    data['last_blocker'] = dict(tick=int(last['tick']), conditions=failures(last),
        speed=float(last['speed']), angular_speed=float(last['angular_speed']),
        correction_speed=float(last['correction_speed']), correction_angular_speed=float(last['correction_angular_speed']))
    summary['body_summaries'].append(data)
for tick in [42, 60, 75, 76, 88, 94, 100, 111, 119, 120, 124, 125, 136, 137,
             141, 146, 147, 149, 150, 157, 158, 163, 168, 169, 170, 193, 194]:
    summary['selected_ticks'][str(tick)] = [dict(
        body=int(r['body']), island=int(r['island']), speed=float(r['speed']),
        angular_speed=float(r['angular_speed']), correction_speed=float(r['correction_speed']),
        correction_angular_speed=float(r['correction_angular_speed']),
        virtual_correction_angular_speed=float(r['virtual_correction_angular_speed']),
        final_anchor_penetration=float(r['body_penetration']), discovery_penetration=float(r['discovery_penetration']),
        envelope_valid=bool(int(r['envelope_valid'])), supported=bool(int(r['supported'])),
        quiet=bool(int(r['quiet'])), timer_before=float(r['sleep_timer_before']),
        timer_after=float(after[(tick,int(r['body']))]['sleep_timer']), blockers=failures(r)) for r in by_tick[tick]]
for tick, group in by_tick.items():
    if 60 <= tick <= 194:
        summary['blockers_by_tick'][str(tick)] = [dict(body=int(r['body']), conditions=failures(r),
            speed=float(r['speed']), angular_speed=float(r['angular_speed']),
            correction_speed=float(r['correction_speed']), correction_angular_speed=float(r['correction_angular_speed']))
            for r in group if failures(r)]
summary['late_island_membership'] = {str(body): sorted({int(r['island']) for r in rs if 60 <= int(r['tick']) <= 194})
                                    for body, rs in by_body.items()}
summary['ticks60_to194_nonphysical_blocker_counts'] = dict(Counter(reason for r in rows
    if 60 <= int(r['tick']) <= 194 for reason in failures(r)
    if reason not in ('linear_speed', 'angular_speed')))
timer24 = 0.
for _ in range(24):
    timer24 += 1/60
summary['existing_timer_roundoff'] = dict(after_24_increments_s=timer24,
    after_25_increments_s=timer24+1/60, threshold_s=.4,
    earliest_uninterrupted_final_island_run=170,
    tick193_body6_timer=float(after[(193,6)]['sleep_timer']),
    tick194_body6_timer=float(after[(194,6)]['sleep_timer']),
    interpretation='The unchanged floating-point timer needs its 25th increment to reach .4 s; this accounts for one tick only, not the missed 149-tick deadline.')
(REPORTS / 'cycle5-attempt2-sleep-summary.json').write_text(json.dumps(summary, indent=2) + '\n')
print(json.dumps(equivalence, indent=2))
print('island quiet runs before150:', summary['whole_island_quiet_runs_before_tick150'])
print('island quiet runs through194:', summary['whole_island_quiet_runs_before_first_sleep'])
print('nonphysical blockers60–194:', summary['ticks60_to194_nonphysical_blocker_counts'])
for body in summary['body_summaries']:
    print(json.dumps(dict(body=body['body'], last_blocker=body['last_blocker'],
        pretarget=body['windows']['ticks60_to149'])))
