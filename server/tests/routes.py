"""Run python3 server/tests/routes.py PILOTS [--capture DIR] after the Linux build."""
import argparse
import json
import subprocess, shutil, tempfile
from pathlib import Path
from exploration import build, server


def links(stream):
    return [json.loads(row) for line in stream.splitlines() if line.startswith('DDMap.Page ')
            for row in json.loads(line.split(' ', 1)[1])['data'].splitlines()]

crossing = ['e', 3030, 's', 3504, 1, 'midennir']
parser=argparse.ArgumentParser()
parser.add_argument('pilots', type=Path)
parser.add_argument('full', type=Path, nargs='?')
parser.add_argument('--capture', type=Path)
args=parser.parse_args()
with tempfile.TemporaryDirectory(dir=server.parent) as tmp:
    base=Path(tmp)
    capture=args.capture or base
    capture.mkdir(exist_ok=True, parents=True)
    exe=build(base,'routes.c')
    for v in (['no-layouts', 'pilots', 'full'] if args.full else ['no-layouts', 'pilots']):
        a=base/v
        shutil.copytree(server/'area', a/'area', ignore=shutil.ignore_patterns('layouts'))
        if v != 'no-layouts':
            shutil.copytree(getattr(args, v), a/'area'/'layouts')
        shutil.copytree(server/'player_skeleton',a/'player')
        for sub in ('api','log'):(a/sub).mkdir()
        for role in ['staff','mortal']:
            for cycle in ['learn','reload']:
                r=subprocess.run([exe,role,cycle],cwd=a/'area',stderr=subprocess.STDOUT,stdout=subprocess.PIPE,timeout=20)
                if r.returncode:
                    print(r.stdout.decode(errors='replace')[-700:]);raise SystemExit(1)
                data=r.stdout.decode(errors='replace').splitlines()
                rows=[json.loads(l.split("Room.Info ",1)[1]) for l in data if l.startswith("CAPTURE Room.Info ")]
                if cycle=='learn':
                    first=[json.loads(l.split("Room.Info ",1)[1]) for l in data if l.startswith("FIRST Room.Info ")]
                    assert len(first)==15
                    for origin, arrival in zip(first[:7], first[1:8]):
                        assert int(arrival["exit_details"]["n"]["to"]) == int(origin["vnum"])
                    (capture/(v+"-"+role+"-first.json")).write_text(json.dumps(first))
                assert len(rows)==8
                assert all(int(r["exit_details"]["s"]["to"])==int(t["vnum"]) for r,t in zip(rows,rows[1:]))
                (capture/(v+"-"+role+"-"+cycle+".json")).write_text(json.dumps(rows))
                if cycle=='reload' and v!='no-layouts':
                    prefix = 'full-' if v == 'full' else ''
                    learned=(a/'area'/'learned.txt').read_text()
                    # Miden'nir stays local even with a draft in the loader.
                    assert (crossing in links(learned))
                    assert not any(row[0]=='p' for row in links(learned))
                    (capture/(prefix+role+'-learned.txt')).write_text(learned)
                    if v=='full':
                        assert not (a/'area'/'far.txt').exists()
                    if role=='staff':
                        preview=(a/'area'/'preview.txt').read_text()
                        assert (crossing in links(preview))
                        assert any(row[0]=='p' for row in links(preview))
                        (capture/(prefix+'staff-preview.txt')).write_text(preview)
                print(v,next(l for l in data if l.startswith("CENSUS")),data[-1],"GMCP 7/7")

        if v == 'no-layouts':
            # A replacement vnum must not inherit a route from the old room.
            (a/'area'/'map-identities.txt').write_text("midennir 3504 2 room\nmidennir 3505 1 exclude\n")
            check = subprocess.run([exe, 'staff', 'replacement'], cwd=a/'area', timeout=20,
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            assert check.returncode == 0, check.stdout[-500:]
            print("PASS dormant discoveries after replacement and exclusion")
