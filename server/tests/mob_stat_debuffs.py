"""Run after make in server/src. Boot a disposable world without a listener."""
from pathlib import Path
import shutil
import subprocess
import tempfile

from exploration import build, server


def main():
    with tempfile.TemporaryDirectory(prefix='dd4-mob-stat-') as tmp:
        base = Path(tmp)
        exe = build(base, 'mob_stat_debuffs.c')
        shutil.copytree(server / 'area', base / 'area', ignore=shutil.ignore_patterns('layouts'))
        shutil.copytree(server / 'player_skeleton', base / 'player')
        for folder in ('api', 'log'):
            (base / folder).mkdir()
        p = subprocess.run([exe], cwd=base / 'area', stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=60)
        log = p.stdout.decode(errors='replace')
        if p.returncode:
            raise RuntimeError(f'harness exited {p.returncode}\n{log[-1500:]}')
        for line in log.splitlines():
            if line.startswith('PASS '):
                print(line)


if __name__ == '__main__':
    main()
