"""Compare live picks and full physics traces with different render meshes.

    make -j2 build/collapse_bench
    python3 tests/test_yard_art.py --blend build/Yard-04.blend
"""
import argparse
import csv
from pathlib import Path
import subprocess
import sys
import tempfile


def run(folder, exe, blend):
    blue = folder / 'Yard-Blue.obj'
    subprocess.run([sys.executable, 'scripts/yard_blue.py', blue], check=True)
    cases = [('original', None, 0), ('blue', blue, 34)]
    if blend:
        art = folder / 'Blender.obj'
        subprocess.run(['blender', '-b', blend, '-t', '2', '--python-exit-code', '1',
                        '--python', 'scripts/blender_export_art.py', '--', art], check=True)
        cases.append(('blender', art, 220))
    reference = None
    for name, skin, count in cases:
        trace = folder / (name+'.csv')
        cmd = [exe, '--bench', '--verify', '--pointer', '--edit-at', '0', '--frames', '600',
               '--csv', trace]
        if skin:
            cmd += ['--skin', skin]
        log = subprocess.check_output(cmd, text=True)
        if skin:
            assert f'on {count} pieces' in log, log
            print(log.splitlines()[0])
        fields = ('tick', 'hash', 'awake', 'loose', 'sleeping', 'overlap_mm',
                  'contacts', 'rubble_impacts', 'drop', 'contained')
        with trace.open() as stream:
            data = [tuple(row[key] for key in fields) for row in csv.DictReader(stream)]
        assert len(data) == 600 and data[-1][2:5] == ('0', '172', '172')
        if reference is None:
            reference = data
        for expected, actual in zip(reference, data):
            assert expected == actual, (name, expected, actual)
        print(f'{name} matched pointer and all {len(data)} steps, final hash {data[-1][1]}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, default=Path('build/collapse_bench'))
    parser.add_argument('--blend', type=Path, help='Also reimport the supplied full pier animation')
    parser.add_argument('--out', type=Path, help='Keep the OBJ files and per-tick CSVs')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        folder = args.out or Path(tmp)
        folder.mkdir(parents=True, exist_ok=True)
        run(folder, args.exe, args.blend)
