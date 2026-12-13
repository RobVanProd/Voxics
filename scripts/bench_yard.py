"""Collect independent runs of the opt-in Yard 04 benchmark (600 frames by default).

A frame starts before event polling and ends after presentation, audio
queueing and the simulation join. Idle time for pacing is outside the work
sample but inside both the reported elapsed time and submission intervals.
"""
import argparse
import csv
import gzip
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
LIMIT = 1000 / 60


def read(path):
    try:
        return Path(path).read_text().strip()
    except OSError:
        return ''


def sha(data):
    return hashlib.sha256(data).hexdigest()


def git(*args):
    try:
        return subprocess.check_output(['git', *args], text=True, cwd=ROOT,
                                       stderr=subprocess.DEVNULL).strip()
    except (OSError, subprocess.CalledProcessError):
        return ''


def counters():
    """VM and cgroup counters span the whole invocation including startup."""
    stat = read('/proc/stat').splitlines()
    cpu = read('/sys/fs/cgroup/cpu.stat')
    out = {}
    if stat:
        ticks = [int(x) for x in stat[0].split()[1:9]]
        if len(ticks) == 8:
            out.update(cpu_ticks=sum(ticks), steal_ticks=ticks[7])
    if cpu:
        out.update({k: int(n) for k, n in (s.split() for s in cpu.splitlines())})
    if sys.platform.startswith('linux'):
        import resource
        r = resource.getrusage(resource.RUSAGE_CHILDREN)
        out.update(child_cpu_s=r.ru_utime+r.ru_stime,
                   involuntary_context_switches=r.ru_nivcsw)
    return out


def host(args, binary):
    cpu = next((x.split(':', 1)[1].strip() for x in read('/proc/cpuinfo').splitlines()
                if x.startswith('model name')), platform.processor())
    return dict(cpu=cpu, logical_cpus=os.cpu_count(), system=platform.system(),
                architecture=platform.machine(), kernel=platform.release(),
                cpu_max=read('/sys/fs/cgroup/cpu.max'), binary=binary.name,
                binary_sha256=sha(binary.read_bytes()), commit=git('rev-parse', 'HEAD'),
                code_changes=git('status', '--porcelain', '--', 'apps/collapse',
                                 'src', 'include', 'Makefile', 'CMakeLists.txt'),
                build=args.build, plan=args.plan.name if args.plan else None,
                plan_sha256=sha(args.plan.read_bytes()) if args.plan else None,
                skin=args.skin.name if args.skin else None,
                skin_sha256=sha(args.skin.read_bytes()) if args.skin else None)


def stats(sample, key, limit):
    values = sorted(float(row[key]) for row in sample)
    if not values:
        return None
    assert all(math.isfinite(x) and x >= 0 for x in values)
    report = {name: round(values[math.ceil(q * len(values))-1], 6)
              for name, q in [('p50', .5), ('p95', .95), ('p99', .99), ('max', 1.)]}
    report.update(count=len(values), over=sum(x > limit for x in values),
                  limit_ms=limit, mean_ms=round(sum(values) / len(values), 6))
    return report


def summarize(sample, paced):
    result = {}
    for name, key, limit in [('frame', 'frame_ms', LIMIT), ('physics', 'physics_ms', 4.5),
                             ('submit_interval', 'submit_interval_ms', LIMIT),
                             ('render', 'render_ms', LIMIT)]:
        rows = sample if name != 'submit_interval' else [r for r in sample if int(r['tick']) > 1]
        result[name] = stats(rows, key, limit)
    if sample:
        result['throughput_fps'] = round(len(sample)*1000 / sum(float(r['frame_ms']) for r in sample), 4)
        if paced:
            result['late_submissions'] = sum(float(r['submitted_at_ms']) > int(r['tick'])*LIMIT for r in sample)
    return result


def run(args, binary, i):
    case = 'plan' if args.plan else args.scenario
    name = f'{case}-{args.motion}-{"paced" if args.paced else "uncapped"}-{i:02d}'
    raw = args.out / (name + '.csv')
    edits = ['--plan', str(args.plan)] if args.plan else ['--scenario', args.scenario, '--edit-at', '30']
    command = [str(binary), '--bench', *edits, '--frames', str(args.frames),
               '--width', str(args.width), '--height', str(args.height),
               '--render-workers', str(args.render_workers), '--physics-workers', str(args.physics_workers)]
    if args.motion != 'track':
        command.append('--'+args.motion)
    if args.left:
        command.append('--left')
    if args.skin:
        command.extend(['--skin', str(args.skin)])
    if args.portable:
        command.append('--portable')
    if args.paced:
        command.append('--paced')
    env = os.environ.copy()
    if args.window or args.xvfb:
        command.append('--window')
    if args.xvfb:
        env['SDL_AUDIODRIVER'] = 'dummy'
        dims = f'{max(1600, args.width+128)}x{max(1000, args.height+128)}x24'
        command = ['xvfb-run', '-a', '-s', f'-screen 0 {dims} -nolisten tcp'] + command

    before = counters()
    text = subprocess.check_output(command+['--csv', str(raw)], text=True, env=env)
    rates = {k: v-before[k] for k, v in counters().items() if k in before}
    if rates.get('cpu_ticks'):
        rates['vm_steal_fraction'] = round(rates['steal_ticks']/rates['cpu_ticks'], 6)
    (args.out / (name+'.txt')).write_text(text)
    with raw.open(newline='') as f:
        rows = list(csv.DictReader(f))
    if len(rows) != args.frames or [int(r['tick']) for r in rows] != list(range(1, args.frames+1)):
        raise RuntimeError('incomplete frame log')
    if any(r['hash'] for r in rows):
        raise RuntimeError('hashing is not part of timing')
    if f'warmup 60  steps {args.frames}  discarded ticks 0' not in text:
        raise RuntimeError('unexpected warmup, steps or time loss')
    if args.plan and 'Missed cuts 0, pending cuts 0' not in text.splitlines():
        raise RuntimeError('incomplete cut plan, check input IDs and --frames')
    elapsed = float(re.search(r'elapsed ([0-9.]+) ms', text)[1])
    data = raw.read_bytes()
    raw.with_suffix('.csv.gz').write_bytes(gzip.compress(data, mtime=0))
    raw.unlink()
    moving = [r for r in rows if int(r['awake'])]
    window = 'xvfb' if args.xvfb else 'native' if args.window else 'headless'
    result = dict(run=name, mode=window, csv_sha256=sha(data), warmup=60, discarded_ticks=0,
                  command=[Path(x).name if x == str(binary) else x for x in command],
                  counters=rates, elapsed_ms=elapsed, wall_fps=round(args.frames*1000/elapsed, 4),
                  full=summarize(rows, args.paced), moving=summarize(moving, args.paced),
                  final={k: float(rows[-1][k]) for k in ('loose', 'sleeping', 'drop', 'contained')})
    print(name, f"wall {result['wall_fps']:.2f}/s", flush=True)
    for key in ('full', 'moving'):
        record = result[key]
        if not record['frame']:
            continue
        print(f"  {key}: {record['throughput_fps']:.2f} FPS work throughput", end='')
        for metric in ('frame', 'physics'):
            r = record[metric]
            values = '/'.join(f'{r[q]:.2f}' for q in ('p50', 'p95', 'p99', 'max'))
            print(f"  {metric} {values} ms, {r['over']}/{r['count']} over", end='')
        print(flush=True)
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('out', type=Path)
    p.add_argument('--binary', type=Path)
    p.add_argument('--skin', type=Path, help='Time a specific set of replacement meshes')
    p.add_argument('--portable', action='store_true', help='Disable the optional vector pixel path')
    display = p.add_mutually_exclusive_group()
    display.add_argument('--xvfb', action='store_true')
    display.add_argument('--window', action='store_true')
    p.add_argument('--paced', action='store_true')
    p.add_argument('--motion', choices=('track', 'pointer', 'orbit', 'fixed-camera'), default='track')
    p.add_argument('--left', action='store_true', help='View the yard from the other side')
    edits = p.add_mutually_exclusive_group()
    edits.add_argument('--scenario', choices=('pier', 'corner', 'trim', 'bay', 'none'), default='pier')
    edits.add_argument('--plan', type=Path, help='Time an entire .yard file')
    p.add_argument('--frames', type=int, default=600)
    p.add_argument('--runs', type=int, default=3)
    p.add_argument('--width', type=int, default=1280)
    p.add_argument('--height', type=int, default=720)
    p.add_argument('--render-workers', type=int, default=3)
    p.add_argument('--physics-workers', type=int, default=1)
    p.add_argument('--build', default='unspecified', help='record compiler and flags used for this executable')
    args = p.parse_args()
    if args.motion == 'pointer' and (args.plan or args.left or args.scenario != 'pier'):
        p.error('pointer mode targets the pier from the initial camera')
    if not 1 <= args.frames <= 60000 or (not args.plan and args.scenario != 'none' and args.frames <= 30):
        p.error('choose 1 to 60000 frames, including the input at tick 30 for presets')
    if args.plan and not args.plan.is_file():
        p.error('specify an existing plan file')
    if args.runs < 1:
        p.error('specify at least one run')
    if args.skin and not args.skin.is_file():
        p.error('specify an existing OBJ for --skin')
    binary = args.binary or ROOT / 'build' / ('voxics_collapse' if args.window or args.xvfb else 'collapse_bench')
    binary = binary.resolve()
    if not binary.is_file():
        p.error(f'build {binary.name} first')
    args.out.mkdir(exist_ok=True, parents=True)
    report = args.out / 'summary.json'
    if report.exists():
        p.error('choose a separate output directory for each measurement set')
    audit = {'host': host(args, binary), 'runs': []}
    for i in range(1, args.runs + 1):
        audit['runs'].append(run(args, binary, i))
        report.write_text(json.dumps(audit, indent=2)+'\n')


if __name__ == '__main__':
    main()
