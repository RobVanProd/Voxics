"""Select an isolated Make build; verify policy with no physics steps."""
from hashlib import sha256
import json
from pathlib import Path
import subprocess

OBJECTS = ('brickmap', 'collision', 'manifold', 'plane', 'world', 'narrowphase_executor')


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def select(root, name, fixed, front=False, atlas=False):
    """Fail before recording evidence if a renamed/stale binary reports the wrong policy."""
    folder = root / 'build'
    recipe = 'make -j2'
    policy = 'fixed' if fixed else 'ordinary'
    if sum((fixed, front, atlas)) > 1:
        raise ValueError('select only one Make execution policy')
    if atlas:
        policy = 'stencil-atlas'
        folder /= 'stencil-atlas'
        recipe += ' research-atlas'
    elif front:
        policy = 'impact-front'
        folder /= 'impact-front'
        recipe += ' research-front'
    elif fixed:
        folder /= 'fixed-work'
        recipe += ' research-fixed'
    binary = folder / name
    objects = [folder / (s + '.o') for s in OBJECTS]
    if not all(p.is_file() for p in [binary, *objects]):
        raise ValueError(f'incomplete {policy} Make build; run {recipe} first')
    # The second argument makes old column observers reject this request
    # instead of mistaking it for a path to a real column experiment.
    probe = subprocess.run([binary, '--execution-policy', '--check-only'], capture_output=True, text=True)
    if probe.returncode or probe.stdout.strip() != policy:
        raise ValueError(f'wrong or stale {name} for policy {policy}; rebuild with {recipe}')
    flags = '-Iinclude -Itests '
    if fixed or front or atlas:
        flags += '-DVOXICS_PRP02_FIXED_WORK=1 '
    if front or atlas:
        flags += '-DVOXICS_PRP03_IMPACT_FRONT=1 '
    if atlas:
        flags += '-DVOXICS_PRP03_STENCIL_ATLAS=1 '
    flags += '-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -ffp-contract=off -pthread'
    return binary, {
        'execution_policy': policy, 'build_flags': flags,
        'build_flags_scope': 'Expected default Make recipe; flags not recovered from object code.',
        'binary_sha256': digest(binary),
        'object_sha256': {str(p.relative_to(root)): digest(p) for p in objects},
    }


def check(manifest, summary, root):
    """Check evidence against the declared execution policy, independently of physical flags."""
    def unchanged(path, expected):
        try:
            return digest(path) == expected
        except OSError:
            return False

    try:
        data = json.loads(Path(summary).read_text())
        if manifest['execution_policy'] in ('fixed', 'impact-front', 'stencil-atlas'):
            policy_ok = data.get('research_fixed_work', {}).get('enabled') is True
        else:
            policy_ok = 'research_fixed_work' not in data
        if manifest['execution_policy'] in ('impact-front','stencil-atlas'):
            policy_ok = policy_ok and data.get('research_impact_front', {}).get('enabled') is True
        else:
            policy_ok = policy_ok and 'research_impact_front' not in data
        if manifest['execution_policy'] == 'stencil-atlas':
            policy_ok = policy_ok and data.get('research_stencil_atlas', {}).get('enabled') is True
        else:
            policy_ok = policy_ok and 'research_stencil_atlas' not in data
        policy_ok = policy_ok and manifest['execution_policy'] in ('ordinary','fixed','impact-front','stencil-atlas')
        policy_ok = policy_ok and isinstance(data, dict) and 'fixture' in data and 'completed_ticks' in data
    except (OSError, ValueError, AttributeError, TypeError):
        policy_ok = False
    objects_ok = all(unchanged(root / p, h) for p, h in manifest['object_sha256'].items())
    binary_ok = unchanged(Path(manifest['command'][0]), manifest['binary_sha256'])
    manifest.update(reported_policy_matches=policy_ok, objects_unchanged_during_run=objects_ok,
                    binary_unchanged_during_run=binary_ok)
    return policy_ok and objects_ok and binary_ok
