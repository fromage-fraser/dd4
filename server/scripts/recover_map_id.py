#!/usr/bin/env python3
"""Prepare a new pfile after an old DD4 writer dropped *CharId.

Use offline, before logging back into current DD4. Confirm continuity from
the rollback record. A name alone does not establish character ownership.
Always work from private copies. This tool never overwrites an input or
changes a vault, map, or backup. See the P02 recovery procedure.
"""
import argparse
import hashlib
import os
from pathlib import Path
import re


def require(condition, message):
    if not condition:
        raise ValueError(message)


def player(path):
    require(path.is_file() and not path.is_symlink(), "Expected an ordinary player file.")
    raw = path.read_bytes()
    require(b'\0' not in raw and raw.startswith(b'#PLAYER\n')
            and raw.rstrip().endswith(b'#END') and raw.count(b'#PLAYER\n') == 1,
            "Expected a complete, uncompressed Linux pfile.")
    header, end, _ = raw.partition(b'\nEnd\n')
    require(end, "Incomplete player section.")
    names = re.findall(rb'(?mi)^Nm[ \t]+([a-z]+)~$', header)
    require(len(names) == 1 and names[0].lower() == path.name.encode('ascii').lower(),
            "Check the character name and file name.")
    return raw, names[0]


def prepare(checkpoint, current, history, expected, output):
    require(re.fullmatch('[0-9a-f]{32}', expected) and int(expected, 16),
            "Supply the original nonzero ID from the checkpoint record.")
    ident = expected.encode('ascii')
    before, owner = player(checkpoint)
    after, name = player(current)
    require(owner == name, "Different characters.")
    marker = rb'(?mi)^[ \t]*\*charid\b.*$'
    tags = re.findall(marker, before)
    require(len(tags) == 1 and tags[0].split() == [b'*CharId', ident],
            "The checkpoint does not have the expected ID.")
    require(not re.search(marker, after), "The newer save already has an ID. Review both histories.")
    require(history.name == expected + '.map' and history.is_file() and not history.is_symlink(),
            "Select the matching exploration file.")
    data = history.read_bytes()
    require(len(data) >= 92 and data[:8] == b'DD4EXP\x00\x01'
            and data[8:12] == (1).to_bytes(4, 'big') and data[12:44] == ident
            and hashlib.sha256(data[:-32]).digest() == data[-32:],
            "Exploration file, world or checksum mismatch.")
    candidate = after.replace(b'#PLAYER\n', b'#PLAYER\n' + tags[0] + b'\n', 1)
    with os.fdopen(os.open(output, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), 'wb') as f:
        f.write(candidate)
        f.flush()
        os.fsync(f.fileno())
    require(output.read_bytes() == candidate, "Candidate verification failed.")
    return int.from_bytes(data[52:56], 'big')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ('checkpoint', 'current', 'history', 'output'):
        parser.add_argument('--' + key, required=True, type=Path)
    parser.add_argument('--expected-id', required=True)
    parser.add_argument('--confirmed-same-character', required=True, action='store_true',
                        help='I checked the offline rollback record for continued ownership.')
    args = parser.parse_args()
    try:
        count = prepare(args.checkpoint, args.current, args.history, args.expected_id, args.output)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
    print(f'Prepared a separate candidate for {count} room records. Test it in isolation.')
