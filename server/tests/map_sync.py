"""Use isolated worlds. Pass --capture DIR to retain only synthetic GMCP test frames."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import zlib

from exploration import build, server


def check(path, label, world=None):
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
    if world is None:
        # Even loading the entire builder sweep may only serve the approved five.
        assert set(directory) == {'school', 'midgaard', 'gloomy', 'lemmings', 'abyss'}
        assert len(rooms) == 296
        assert len(links) == 515, len(links)
    else:
        world(directory, rooms, links)
    assert len({(e[1], e[2]) for _, e in links}) == len(links)
    for key, e in links:
        assert key in directory and rooms[e[1]][0] == key
        assert rooms[e[3]][:2] == (e[5] or key, e[4])
    print('PASS', label, len(directory), 'areas,', len(rooms), 'rooms,', len(links),
          'links,', pages, 'pages, largest', peak, 'pages')


def check_updates(area):
    def frames(name):
        for raw in (area / name).read_bytes().splitlines():
            assert len(raw) + 5 <= 3072
            module, payload = raw.split(b' ', 1)
            yield module[6:].decode(), json.loads(payload)

    def rows(data):
        return [json.loads(line) for line in data.splitlines()]

    def check_sum(msg, data, delta):
        fields = ('area', 'base') if delta else ('kind', 'area')
        fields = ('session', 'id', *fields, 'layout', 'revision')
        header = '|'.join(msg[k] for k in fields) + '\n'
        assert zlib.adler32((header + data).encode('ascii')) == msg['checksum']

    def copies():
        for verb, msg in frames('oracle.txt'):
            if verb == 'Begin':
                data = ''
            elif verb == 'Page':
                data += msg['data']
            else:
                assert verb == 'End'
                check_sum(msg, data, False)
                yield msg, rows(data)

    def index(row):
        return (row[1], row[2] if row[0] in ('e', 'd') else '')

    refs = copies()
    views, confirmed, seen = {}, {}, {}
    retries = 0
    for verb, msg in frames('updates.txt'):
        if verb == 'Ready':
            sid = msg['session']
            continue
        assert msg['session'] == sid
        if verb == 'Begin':
            data = ''
            continue
        if verb == 'Page':
            data += msg['data']
            continue
        assert verb in ('Delta', 'End')
        key, ident = msg['area'], msg['id']
        if ident in seen:
            assert seen[ident] == msg and ident == confirmed[key]
            retries += 1
            continue
        if verb == 'Delta':
            assert confirmed[key] == msg['base']
            data = msg['data']
        else:
            views[key] = {}
        check_sum(msg, data, verb == 'Delta')
        for row in rows(data):
            k = index(row)
            if row[0] in ('x', 'd'):
                old = views[key].pop(k)
                assert row[0] != 'x' or row[2] == old[2]
            else:
                assert row[0] in ('r', 'e')
                views[key][k] = row
        exact, expected = next(refs)
        assert all(exact[k] == msg[k] for k in ('area', 'layout', 'revision'))
        assert sorted(views[key].values()) == sorted(expected)
        confirmed[key] = ident
        seen[ident] = msg
    assert next(refs, None) is None and retries == 2 and len(seen) >= 13
    print('PASS', len(seen), 'copies match every filtered row and checksum,', retries, 'exact retries')


def check_hints(file, label):
    packets = [line.split(' ', 1) for line in file.read_bytes().decode('latin1').splitlines()]
    start = {'mode': 'local', 'area': 'school', 'generation': 1} if label == 'none' else {'mode': 'managed', 'area': 'school', 'generation': 1}
    expected = [start] + ([] if label == 'none' else [{'mode': 'excluded'}]) + [False, None, start]
    assert len(packets) == len(expected)
    for (topic, raw), hint in zip(packets, expected):
        room = json.loads(raw)
        if hint is False:
            assert topic == 'Room.Visibility' and room == {'visible': False}
        else:
            assert topic == 'Room.Info' and int(room['vnum']) == 3700
            assert (room['map'] == hint) if hint else ('map' not in room)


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
        check_hints(area / 'room-hints.txt', label)
        if args.capture:
            args.capture.mkdir(parents=True, exist_ok=True)
            shutil.copy(area / 'room-hints.txt', args.capture / (label + '-rooms.txt'))
        print(label, *[s for s in log.splitlines() if s.startswith('PASS ')], sep='\n', flush=True)
        if directory:
            check(area / 'frames.txt', label)
            check(area / 'stress.txt', 'stress')
            check_updates(area)
            if args.capture:
                args.capture.mkdir(exist_ok=True)
                shutil.copy(area / 'frames.txt', args.capture / (label + '.txt'))
                shutil.copy(area / 'stress.txt', args.capture / 'stress.txt')
                shutil.copy(area / 'socket.txt', args.capture / 'socket.txt')
                for name in ('updates.txt', 'oracle.txt'):
                    shutil.copy(area / name, args.capture / name)
            shutil.rmtree(area / 'layouts')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('pilots', type=Path)
    parser.add_argument('full', type=Path, nargs='?')
    parser.add_argument('--capture', type=Path)
    with tempfile.TemporaryDirectory(prefix='dd4-sync-') as tmp:
        exercise(Path(tmp), parser.parse_args())
