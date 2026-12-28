"""Exercise a complete private release on Linux, independently of the five-map test."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

from exploration import build, server
from map_sync import check
from world_inventory import catalogue, inventory, DIRECTIONS


def exercise(tmp, args):
    exe = build(tmp, 'world_maps.c')
    area = tmp / 'area'
    shutil.copytree(server / 'area', area, ignore=shutil.ignore_patterns('layouts'))
    shutil.copytree(server / 'player_skeleton', tmp / 'player')
    for name in ('log', 'api'):
        (tmp / name).mkdir()
    layouts = area / 'layouts'
    layouts.mkdir()
    world = inventory(area)
    graph, owners, ids = world
    index = catalogue(world)
    assert {p.stem for p in args.layouts.glob('*.map')} == index.keys()
    drawings, excluded, policy = {}, set(), {}
    for key, expected in index.items():
        source = args.layouts / (key + '.map')
        data = source.read_bytes()
        fields = [row.split() for row in data.decode('ascii').splitlines()]
        assert fields[1] == ['AREA', key]
        assert fields[3] == ['TOPOLOGY', expected['topology']], key
        policy[key] = (int(fields[2][1]), hashlib.sha256(data).hexdigest())
        for row in fields:
            if row[0] not in ('ROOM', 'EXCLUDE'):
                continue
            n = int(row[1])
            assert owners[n] == key and n not in drawings and n not in excluded
            assert ids.get(n, (1, 'room')) == (int(row[2]), row[0].lower()), (key, n)
            if row[0] == 'EXCLUDE':
                excluded.add(n)
            else:
                label = '' if row[7] == '-' else bytes.fromhex(row[7]).decode()
                drawings[n] = [*map(int, row[2:7]), label]
    assert drawings.keys() | excluded == owners.keys()
    affected = {owners[n] for n in excluded}
    assert affected and len(affected) < len(policy)
    (area / 'expected.txt').write_text(''.join(f'{n}\n' for n in sorted(excluded)))
    print(len(affected), 'affected areas,', len(excluded), 'excluded rooms', flush=True)

    for revision, label in enumerate(('available', 'withdrawn', 'missing', 'restored'), 1):
        held = affected if label in ('withdrawn', 'missing') else set()
        approved = policy.keys() - held
        lines = [f'DDMAP3 {revision} 1 3 0 {len(policy)}']
        for key, (rev, sha) in policy.items():
            enabled = int(label != 'withdrawn' or key not in held)
            lines.append(f'{key} {enabled} {rev} {sha}')
            path = layouts / (key + '.map')
            if label == 'missing' and key in held:
                path.unlink()
            elif not path.exists():
                shutil.copyfile(args.layouts / path.name, path)
        config = tmp / 'map-pilot.conf'
        config.write_text('\n'.join(lines) + '\nEND\n')
        config.chmod(0o600)
        if label == 'available':
            trial = subprocess.run([exe, 'starter'], cwd=area, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                   env=dict(os.environ, DD4_MAP_ALLOW_GENERAL='1'), timeout=120)
            output = trial.stdout.decode(errors='replace')
            assert trial.returncode == 0 and 'runtime error:' not in output, output[-950:]
            print(output.splitlines()[-1])
        result = subprocess.run([exe, label], cwd=area, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                env=dict(os.environ, DD4_MAP_ALLOW_GENERAL='1'), timeout=120)
        log = result.stdout.decode(errors='replace')
        assert result.returncode == 0 and 'runtime error:' not in log, (label, log[-950:])
        print(log.splitlines()[-1])

        def verify(directory, rooms, links):
            assert directory.keys() == approved, sorted(directory.keys() ^ approved)
            assert rooms.keys() == {n for n in drawings if owners[n] in approved}
            for n, (key, _, row) in rooms.items():
                assert key == owners[n] and row[2:6] + row[8:10] == drawings[n], (n, row, drawings[n])
            expected = {(n, DIRECTIONS[d][0], dest) for n in rooms
                        for d, (dest, _, shuffle) in graph[n].items() if dest in rooms and not shuffle}
            actual = {tuple(e[1:4]) for key, e in links}
            assert actual == expected, (len(actual), len(expected), sorted(actual ^ expected)[:5])

        check(area / 'frames.txt', label, verify)
        if args.capture:
            args.capture.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(area / 'frames.txt', args.capture / (label + '.txt'))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('layouts', type=Path)
    parser.add_argument('--capture', type=Path, help='Private test output only. Includes all rooms.')
    with tempfile.TemporaryDirectory(prefix='dd4-world-') as tmp:
        exercise(Path(tmp), parser.parse_args())
