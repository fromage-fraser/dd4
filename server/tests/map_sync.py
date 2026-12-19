"""Use isolated worlds. Pass --capture DIR to retain only synthetic GMCP test frames."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import zlib

from exploration import build, server


def check(path, label):
    active = None
    rooms = {}
    links = []
    directory = {}
    pages = peak = 0
    for packet in path.read_bytes().splitlines():
        assert len(packet) + 5 <= 3072
        module, body = packet.split(b' ', 1)
        obj = json.loads(body)
        if module == b'DDMap.Begin':
            assert active is None
            active = obj
            key = active['area']
            header = '|'.join(obj[k] for k in ('session', 'id', 'kind', 'area', 'layout', 'revision')) + '\n'
            data = ''
            count = 0
        elif module == b'DDMap.Page':
            count += 1
            pages += 1
            assert obj['id'] == active['id'] and obj['session'] == active['session']
            assert obj['page'] == count and obj['data'].endswith('\n')
            data += obj['data']
        else:
            assert module == b'DDMap.End'
            checksum = obj.pop('checksum')
            assert obj == active and obj['pages'] == count and obj['bytes'] == len(data)
            assert checksum == zlib.adler32((header + data).encode('ascii'))
            peak = max(peak, count)
            rows = [json.loads(row) for row in data.splitlines()]
            for tag, field in [('r', 'rooms'), ('e', 'links'), ('a', 'areas')]:
                assert sum(r[0] == tag for r in rows) == obj[field]
            for row in rows:
                if row[0] == 'r':
                    assert row[1] not in rooms and row[1] != 2
                    rooms[row[1]] = key, row[2], row
                elif row[0] == 'e':
                    links.append((key, row))
                else:
                    assert row[0] == 'a' and not key and row[1] not in directory
                    directory[row[1]] = row[3]
            active = None
    assert not active
    if label == 'stress':
        assert rooms[3700][2][7] == '"!!SOUND(\\)\t\n\u00e9\U0001f409'
        assert any(len(e) == 137 for _, e in links)
        return
    assert len(set(directory.values())) == len(directory)
    assert (len(directory), len(rooms)) == ((5, 296) if label == 'pilots' else (155, 13052))
    assert len(links) == (515 if label == 'pilots' else 30216), len(links)
    assert len({(e[1], e[2]) for _, e in links}) == len(links)
    for key, e in links:
        assert key in directory and rooms[e[1]][0] == key
        assert rooms[e[3]][:2] == (e[5] or key, e[4])
    print('PASS', label, len(directory), 'areas,', len(rooms), 'rooms,', len(links),
          'links,', pages, 'pages, largest', peak, 'pages')


def exercise(base, args):
    exe = build(base, 'map_sync.c')
    area = base / 'area'
    shutil.copytree(server / 'area', area, ignore=shutil.ignore_patterns('layouts'))
    shutil.copytree(server / 'player_skeleton', base / 'player')
    for folder in ('api', 'log'):
        (base / folder).mkdir()
    for label, directory in [('none', None), ('pilots', args.pilots), ('full', args.full)]:
        if label == 'full' and not directory:
            continue
        if directory:
            shutil.copytree(directory, area / 'layouts')
            if label == 'full':
                shutil.copytree(args.pilots, area / 'layouts', dirs_exist_ok=True)
        p = subprocess.run([exe, label], cwd=area, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=60)
        log = p.stdout.decode(errors='replace')
        assert p.returncode == 0 and 'runtime error:' not in log, (label, p.returncode, log[-1100:])
        print(label, *[s for s in log.splitlines() if s.startswith('PASS ')], sep='\n', flush=True)
        if directory:
            check(area / 'frames.txt', label)
            check(area / 'stress.txt', 'stress')
            if args.capture:
                args.capture.mkdir(exist_ok=True)
                shutil.copy(area / 'frames.txt', args.capture / (label + '.txt'))
                shutil.copy(area / 'stress.txt', args.capture / 'stress.txt')
                shutil.copy(area / 'socket.txt', args.capture / 'socket.txt')
            shutil.rmtree(area / 'layouts')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('pilots', type=Path)
    parser.add_argument('full', type=Path, nargs='?')
    parser.add_argument('--capture', type=Path)
    with tempfile.TemporaryDirectory(prefix='dd4-sync-') as tmp:
        exercise(Path(tmp), parser.parse_args())
