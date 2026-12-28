"""Compare area data with the reviewed room graph, without private map files."""
from pathlib import Path
import argparse
import hashlib
import json
import re

AREA = Path(__file__).resolve().parents[1] / 'area'
CATALOGUE = Path(__file__).with_name('world-inventory.json')
DIRECTIONS = ('north', 'east', 'south', 'west', 'up', 'down')


def require(ok, message):
    if not ok:
        raise ValueError(message)


def read_rooms(text, key):
    pos = 0

    def field(pattern=r'[^~]*~'):
        nonlocal pos
        match = re.compile(r'\s*(' + pattern + ')').match(text, pos)
        require(match, f'{key} cannot read room near offset {pos}')
        pos = match.end()
        return match[1]

    def number():
        return sum(map(int, field(r'[+-]?\d+(?:\|[+-]?\d+)*').split('|')))

    while True:
        field('#')
        vnum = number()
        if not vnum:
            return
        field()
        field()
        number()
        number()
        number()
        exits = {}
        while True:
            tag = field('[SsED]')
            if tag in 'Ss':
                break
            if tag == 'E':
                field()
                field()
                continue
            direction = number()
            require(0 <= direction < 6, f'{key} #{vnum} invalid direction')
            field()
            field()
            lock = number()
            number()
            target = number()
            require(0 <= lock <= 13, f'{key} #{vnum} unknown lock {lock}')
            flags = (int(1 <= lock <= 8 or lock in (10, 11))
                     + 2 * (lock >= 10) + 4 * (lock in (9, 13)))
            # DD4 keeps the last definition for a repeated direction.
            exits[direction] = [target, flags, 0]
        yield vnum, exits


def inventory(folder=AREA):
    rooms, owners, resets, ids = {}, {}, [], {}
    keys = set()
    for filename in (folder / 'area.lst').read_text().split('$')[0].split():
        key = Path(filename).stem.lower()
        require(filename == key + '.are' and re.fullmatch(r'[a-z0-9_-]+', key)
                and key not in keys, f'Invalid or duplicate filename {filename}')
        keys.add(key)
        text = (folder / filename).read_bytes().decode('latin1')
        for section in re.finditer(r'(?im)^\s*#ROOMS\b', text):
            for n, exits in read_rooms(text[section.end():], key):
                require(n > 0 and n not in rooms, f'Duplicate or invalid room #{n} in {key}')
                owners[n], rooms[n] = key, exits
        for block in re.findall(r'(?ims)^\s*#RESETS\b(.*?)(?=^\s*[Ss]\b|^\s*#|\Z)', text):
            resets.extend(re.findall(r'(?im)^\s*R\s+\d+\s+(\d+)\s+(-?\d+)\b', block))
    for rid, count in resets:
        n, limit = int(rid), abs(int(count))
        if n not in rooms or not 2 <= limit <= 6:
            continue
        affected = [x for d, x in rooms[n].items() if d < limit]
        if int(count) > 0 or len(affected) >= 2:
            for x in affected:
                x[2] = int(count)
    identities = (folder / 'map-identities.txt').read_text(encoding='ascii')
    require(not identities or identities.endswith('\n'), 'End the identity file with a newline')
    for line in identities.splitlines():
        if not line or line.startswith('#'):
            continue
        key, rid, generation, mode = line.split()
        n = int(rid)
        require(owners.get(n) == key and n not in ids and generation.isdecimal()
                and 1 <= int(generation) <= 2147483647
                and mode in ('room', 'exclude'), f'Invalid identity {line}')
        ids[n] = (int(generation), mode)
    for n, exits in rooms.items():
        for d, (target, _, _) in exits.items():
            require(target <= 0 or target in owners,
                    f'{owners[n]} #{n} {DIRECTIONS[d]} points to missing room {target}')
    return rooms, owners, ids


def catalogue(world):
    rooms, owners, ids = world
    result = {}
    for key in sorted(set(owners.values())):
        numbers = sorted(i for i in owners if owners[i] == key)
        graph = ['DDTOPO 1'] + [f'R {n}' for n in numbers]
        identities, boundaries = [], []
        for n in numbers:
            gen, mode = ids.get(n, (1, 'room'))
            identities.append(f'{n} {gen} {mode}')
            for d in sorted(rooms[n], key=DIRECTIONS.__getitem__):
                to, flags, shuffle = rooms[n][d]
                graph.append(f'D {n} {DIRECTIONS[d]} {to} {flags} {shuffle}')
                if to > 0 and owners[to] != key:
                    boundaries.append(f'{n} {d} {to} {owners[to]}')
        def digest(lines):
            return hashlib.sha256(('\n'.join(lines) + '\n').encode('ascii')).hexdigest()
        result[key] = dict(rooms=len(numbers), topology=digest(graph),
                           identities=digest(identities), boundaries=digest(boundaries))
    return result


def compare(previous, current):
    for key in sorted(previous.keys() | current.keys()):
        if key not in previous or key not in current:
            yield key + (' added' if key in current else ' removed')
        else:
            for part in current[key]:
                if previous[key].get(part) != current[key][part]:
                    yield f'{key} changed {part}'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--record', action='store_true',
                        help='Record a new baseline once the changed areas have been reviewed.')
    args = parser.parse_args()
    world = inventory()
    current = catalogue(world)
    previous = json.loads(CATALOGUE.read_text()) if CATALOGUE.exists() else {}
    differences = list(compare(previous, current))
    print(f'{len(current)} areas, {len(world[0])} rooms, {sum(map(len, world[0].values()))} exits')
    for difference in differences:
        print(difference)
    if args.record:
        CATALOGUE.write_text(json.dumps(current, indent=2) + '\n', encoding='ascii')
    elif differences:
        raise SystemExit('Review the affected drawings, identities and boundary exits before recording the change.')
