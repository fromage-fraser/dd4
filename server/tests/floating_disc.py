"""Run after make in server/src. Boot a disposable world without a listener."""
from pathlib import Path
import shutil
import subprocess
import tempfile

from exploration import build, server


def main():
    with tempfile.TemporaryDirectory(prefix='dd4-disc-') as tmp:
        base = Path(tmp)
        exe = build(base, 'floating_disc.c')
        shutil.copytree(server / 'area', base / 'area', ignore=shutil.ignore_patterns('layouts'))
        shutil.copytree(server / 'player_skeleton', base / 'player')
        for folder in ('api', 'log'):
            (base / folder).mkdir()
        for args in ([exe], [exe, "restart"]):
            p = subprocess.run(args, cwd=base / 'area', stdout=subprocess.PIPE,
                               stderr=subprocess.STDOUT, timeout=60)
            log = p.stdout.decode(errors='replace')
            if p.returncode:
                raise RuntimeError(f'harness exited {p.returncode}\n{log[-1500:]}')
            for line in log.splitlines():
                if line.startswith('PASS '):
                    print(line)


if __name__ == '__main__':
    main()
