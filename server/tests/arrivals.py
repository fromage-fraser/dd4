"""Exercise movement against disposable worlds. No player directory is shared."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from exploration import build, server


def exercise(base, pilots, full):
    exe = build(base, 'arrivals.c')
    area = base / 'area'
    shutil.copytree(server / 'area', area, ignore=shutil.ignore_patterns('layouts'))
    shutil.copytree(server / 'player_skeleton', base / 'player')
    for folder in ('api', 'log'):
        (base / folder).mkdir()
    layouts = area / 'layouts'
    for label, directory in [('none', None), ('pilots', pilots), ('full', full)]:
        if label == 'full' and not full:
            continue
        if directory:
            shutil.copytree(directory, layouts)
        p = subprocess.run([exe, label], cwd=area, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=60)
        log = p.stdout.decode(errors='replace')
        assert p.returncode == 0 and 'runtime error:' not in log, (label, p.returncode, log[-1300:])
        print(label, *[s for s in log.splitlines() if s.startswith('PASS ')], sep='\n', flush=True)
        if label == 'full':
            for name, destination in [('Lilian', 401), ('Mira', 427), ('Orin', 427)]:
                path = base / 'player' / name[0].lower() / name
                fields = [line.split() for line in path.read_bytes().splitlines()
                          if line.startswith(b'Room ')]
                assert fields == [[b'Room', str(destination).encode()]], (name, fields)
            print('PASS death saves contain the actual destination')
        if directory:
            shutil.rmtree(layouts)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='dd4-arrivals-') as tmp:
        exercise(Path(tmp), Path(sys.argv[1]).resolve(),
                 Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None)
