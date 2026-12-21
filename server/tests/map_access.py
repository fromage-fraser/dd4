"""Run after make. Supply the five pilot maps and the private full set."""
import hashlib
import os
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zlib

from exploration import build, server
from layouts import signed


def inspect_packets(path, expected):
    frames = path.read_text().splitlines()
    rows = []
    peak = 0
    for frame in frames:
        module, raw = frame.split(' ', 1)
        peak = max(peak, len(frame.encode()) + 5)
        p = json.loads(raw)
        if module == 'DDMap.Begin':
            header = p
            data = ''
        elif module == 'DDMap.Page':
            data += p['data']
        elif module == 'DDMap.End' and p['kind'] == 'access':
            assert all(header[k] == p[k] for k in header)
            prefix = '|'.join(p[k] for k in ('session', 'id', 'kind', 'area', 'layout', 'revision')) + '\n'
            assert len(data) == p['bytes'] and zlib.adler32((prefix+data).encode()) == p['checksum']
            entries = [json.loads(r) for r in data.splitlines()]
            assert len(entries) == len({r[1] for r in entries}) == p['areas']
            rows.append({key: (mode, rev) for mode, key, rev in entries})
    assert peak <= 3072 and [len(r) for r in rows] == expected
    print('PASS access receipts', expected, 'peak frame', peak)
    return rows


def exercise(base, pilots, full):
    area = base/'area'
    shutil.copytree(server/'area', area, ignore=shutil.ignore_patterns('layouts', 'layout-staging'))
    shutil.copytree(server/'player_skeleton', base/'player')
    for name in ('api', 'log'):
        (base/name).mkdir()
    exe = build(base, 'map_access.c')
    policy = base/'map-pilot.conf'
    active = area/'layouts'
    staged = area/'layout-staging'
    staged.mkdir()
    shutil.copytree(pilots, active)
    source = full/'haon.map'
    candidate = staged/'haon.map'
    shutil.copyfile(source, candidate)
    original = 'DDMAP1 17 1 1 31 1\nTalora ' + '9'*32 + '\nEND\n'
    policy.write_text(original)
    policy.chmod(0o600)

    def run(mode):
        p = subprocess.run([exe, mode], cwd=area, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=60,
                           env=dict(os.environ, TEST_GRANT=(policy.read_text().splitlines()[1].split()[-1]
                                    if mode in ('blocked','forced') else ''), DD4_MAP_DELIVERY_OFF=str(int(mode=="forced"))))
        log = p.stdout.decode(errors='replace')
        assert not p.returncode and 'runtime error:' not in log, (mode, log[-1250:])
        print('PASS', mode, *[s for s in log.splitlines() if s.startswith(('PASS', 'Since boot', 'Active '))], flush=True)

    run('pilot')
    assert (base/'map-pilot.conf.v1').read_text() == original
    saved = policy.read_text()
    assert 'Talora ' + '9'*32 in saved and 'haon 0 1 ' + hashlib.sha256(source.read_bytes()).hexdigest() in saved
    rows = inspect_packets(area/'access.txt', [2, 4, 3, 4])
    assert set(rows[0]) == {'school', 'midgaard'} and rows[1]['midennir'] == ('l','0')
    assert 'haon' not in rows[2] and rows[1] == rows[3] and rows[3]['haon'] == ('m','1')
    candidate.unlink()
    run('held')
    policy.write_text(saved.replace('haon 0 ', 'haon 1 '))
    run('held')
    candidate.write_bytes(b'broken\n')
    run('held')
    body = source.read_bytes().split(b'SHA256 ')[0]
    candidate.write_bytes(signed(re.sub(br'(?m)^ROOM (\d+) (-?\d+) ',lambda m: b'ROOM '+m[1]+b' '+str(int(m[2])+1).encode()+b' ',body)))
    assert candidate.read_bytes() != source.read_bytes()
    run('mismatch')
    shutil.copyfile(source, active/'haon.map')
    candidate.write_bytes(signed(body.replace(b'REVISION 1\n', b'REVISION 2\n')))
    run('upgrade')
    run('restored')
    candidate.unlink()
    run('held')
    shutil.copytree(full, active, dirs_exist_ok=True)
    shutil.copytree(pilots, active, dirs_exist_ok=True)
    records = []
    for path in sorted(active.glob('*.map')):
        data = path.read_bytes()
        rev = int(re.search(br'REVISION (\d+)',data)[1])
        records.append(f'{path.stem} 1 {rev} {hashlib.sha256(data).hexdigest()}\n')
    assert len(records)==155
    policy.write_text('DDMAP2 25 1 1 0 155\n'+''.join(records)+'END\n')
    run('all')
    # Reverse the register. A saved slot number would select the wrong map.
    rows = policy.read_text().splitlines()
    policy.write_text('\n'.join(rows[:2]+list(reversed(rows[2:-1]))+['END','']))
    run('all')
    run('forced')
    old = policy.read_bytes()
    (base/'map-pilot.conf.next').mkdir()
    run('blocked')
    assert policy.read_bytes() == old
    (base/'map-pilot.conf.next').rmdir()
    assert all(v[0]=='m' for v in inspect_packets(area/'all.txt',[155])[0].values())
    grants = ''.join('H'*30+chr(65+i//26)+chr(65+i%26)+' '+f'{i+1:032x}\n' for i in range(32))
    records = [f'{i:064d} 0 2147483647 '+ 'f'*64 + '\n' for i in range(513)]
    for subset, mode in [(records[:-1],'max'), (records,'invalid'), ([records[0]]*2,'invalid')]:
        policy.write_text(f'DDMAP2 999999998 1 0 32 {len(subset)}\n'+grants+''.join(subset)+'END\n')
        run(mode)
    for bad in ['DDMAP2 1 1 1 0 1\n',original + 'oops',original.replace(' 31 ',' 32 '),
                'DDMAP2 1 1 1 0 1\n../x 0 0 -\nEND\n']:
        policy.write_text(bad)
        run('invalid')


if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exercise(Path(tmp), Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
