"""Keep private map releases together. Restore only into a new, empty staging tree."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile
import time
import zipfile


def require(test, message):
    if not test:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def regular(path):
    require(path.resolve() == path.absolute() and path.is_file(), f'Check file {path.name}')
    return path.read_bytes()


def private(folder):
    require(folder.resolve() == folder.absolute() and folder.is_dir()
            and folder.stat().st_uid == os.getuid() and not folder.stat().st_mode & 0o077,
            'Use a private directory owned by this account')


def approvals(raw):
    lines = raw.decode('ascii').splitlines()
    version, serial, record, mode, users, count = lines[0].split()
    require(version == 'DDMAP3' and serial.isdecimal() and record in ('0', '1')
            and mode in ('0', '1', '2', '3') and lines[-1] == 'END'
            and len(lines) == int(users) + int(count) + 2, 'Invalid approval file')
    rows = {}
    for line in lines[1 + int(users):-1]:
        key, enabled, revision, digest = line.split()
        require(re.fullmatch('[a-z0-9_-]+', key) and key not in rows and enabled in ('0', '1')
                and int(revision) > 0 and re.fullmatch('[a-f0-9]{64}', digest), 'Invalid drawing entry')
        rows[key] = dict(revision=int(revision), sha256=digest, enabled=int(enabled))
    require(rows, 'No approved drawings')
    return rows


def verify_parts(files, commit):
    require(re.fullmatch('[a-f0-9]{40}', commit), 'Expected the full release commit')
    rows = approvals(files['map-pilot.conf'])
    expected = {'map-pilot.conf', 'area/map-identities.txt'}
    for key, row in rows.items():
        layout = 'area/layouts/' + key + '.map'
        project = 'projects/' + key + '.ddmap'
        expected.update((layout, project))
        raw = files[layout]
        require(sha(raw) == row['sha256'] and raw.splitlines()[1:3] ==
                [('AREA ' + key).encode(), ('REVISION ' + str(row['revision'])).encode()],
                'Approval mismatch for ' + key)
        saved = json.loads(files[project].decode('utf-8-sig'))
        require(saved['MapSource']['FileName'] == key + '.are' and saved.get('MapDraft'),
                'Project mismatch for ' + key)
    require(expected == files.keys(), 'Unexpected release contents')
    return dict(commit=commit, drawings=rows, files={k: sha(v) for k, v in sorted(files.items())})


def read_bundle(path):
    require(path.resolve() == path.absolute() and path.is_file() and not path.stat().st_mode & 0o077,
            'Use a private archive')
    with zipfile.ZipFile(path) as archive:
        names = archive.namelist()
        require(len(names) == len(set(names)) and sum(i.file_size for i in archive.infolist()) < 256 << 20,
                'Unexpected archive size or duplicate entries')
        files = {k: archive.read(k) for k in names}
    manifest = json.loads(files.pop('release.json'))
    require(verify_parts(files, manifest['commit']) == manifest, 'Archive verification failed')
    return manifest, files


def restore(path, destination):
    manifest, files = read_bundle(path)
    private(destination.parent)
    destination.mkdir(mode=0o700)
    for name, data in files.items():
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open('xb') as out:
            os.fchmod(out.fileno(), 0o600)
            out.write(data)
    restored = {k: regular(destination / k) for k in files}
    require(verify_parts(restored, manifest['commit']) == manifest, 'Restore check failed')
    return manifest


def backup(game, root, commit, projects):
    private(root)
    policy = game / 'map-pilot.conf'
    require(policy.stat().st_uid == os.getuid() and not policy.stat().st_mode & 0o077, 'Check policy permissions')
    files = {name: regular(game / name) for name in ('map-pilot.conf', 'area/map-identities.txt')}
    rows = approvals(files['map-pilot.conf'])
    with zipfile.ZipFile(projects) as source:
        record = json.loads(source.read('index.json'))
        for key, row in rows.items():
            name = 'projects/' + key + '.ddmap'
            files[name] = source.read(name)
            require(record[key] == [row['sha256'], sha(files[name])], 'Refresh the reviewed project for ' + key)
            layout = 'area/layouts/' + key + '.map'
            files[layout] = regular(game / layout)
    manifest = verify_parts(files, commit)
    require(all(regular(game / k) == v for k, v in files.items() if not k.startswith('projects/')),
            'Release changed during the backup')
    raw = json.dumps(manifest, sort_keys=True, indent=2).encode() + b'\n'
    suffix = '-' + sha(raw)[:20] + '.zip'
    with tempfile.NamedTemporaryFile(dir=root) as temp:
        with zipfile.ZipFile(temp, 'w', zipfile.ZIP_DEFLATED) as archive:
            archive.writestr('release.json', raw)
            for key, value in sorted(files.items()):
                archive.writestr(key, value)
        temp.flush()
        os.fsync(temp.fileno())
        with tempfile.TemporaryDirectory(dir=root) as tmp:
            require(restore(Path(temp.name), Path(tmp) / 'rehearsal') == manifest, 'Recovery rehearsal failed')
        # Repeat checks of the same release must not crowd out rollback copies.
        previous = sorted((p for p in root.iterdir()
                           if re.fullmatch(r'world-[0-9]{19}-[a-f0-9]{20}\.zip', p.name)), reverse=True)
        if previous and previous[0].name.endswith(suffix):
            current = previous[0]
            require(read_bundle(current)[0] == manifest, 'Existing release does not match its name')
        else:
            current = root / ('world-' + str(time.time_ns()) + suffix)
            require(not previous or current.name > previous[0].name, 'Check the system clock')
            os.link(temp.name, current)
            previous.insert(0, current)
        for path in previous[:3]:
            read_bundle(path)
        for path in previous[3:]:
            read_bundle(path)
            path.unlink()
    return dict(archive=current.name, commit=commit, areas=len(rows), retained=min(3, len(previous)))


def check_boot(game, log):
    with log.open('rb') as stream:
        text = stream.read(8 * 1024 * 1024).decode('latin1').split('DD is ready to rock', 1)
    require(len(text) == 2, 'Missing boot confirmation')
    text = text[0]
    require('Drawing not loaded' not in text
            and 'Map unavailable:' not in text, 'Review boot messages')
    for key, row in approvals(regular(game / 'map-pilot.conf')).items():
        require(f"Layout {key} r{row['revision']}:" in text, 'Check boot revision for ' + key)


if __name__ == '__main__':
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='action', required=True)
    pair = commands.add_parser('projects')
    pair.add_argument('folder', type=Path)
    pair.add_argument('output', type=Path)
    save = commands.add_parser('backup')
    for arg in ('game', 'root', 'projects', 'boot_log'):
        save.add_argument(arg, type=Path)
    save.add_argument('commit')
    stage = commands.add_parser('restore')
    stage.add_argument('archive', type=Path)
    stage.add_argument('destination', type=Path)
    args = parser.parse_args()
    if args.action == 'projects':
        index = {}
        projects = {}
        for path in sorted((args.folder / 'layouts').glob('*.map')):
            key = path.stem
            require(re.fullmatch('[a-z0-9_-]+', key), 'Invalid key')
            name = 'projects/' + key + '.ddmap'
            draft = regular(args.folder / name)
            stamp = json.loads(draft.decode('utf-8-sig'))['MapDraft']['Baseline']
            data = regular(path)
            require(stamp['Key'] == key and stamp['Sha256'] == sha(data)
                    and data.splitlines()[2] == ('REVISION ' + str(stamp['Revision'])).encode(),
                    'Check the reviewed revision for ' + key)
            projects[name] = draft
            index[key] = [sha(data), sha(draft)]
        require(index, 'No reviewed drawings found')
        with zipfile.ZipFile(args.output, 'x', zipfile.ZIP_DEFLATED) as bundle:
            bundle.writestr('index.json', json.dumps(index, sort_keys=True))
            for name, data in projects.items():
                bundle.writestr(name, data)
        print('Paired projects', len(index))
    elif args.action == 'backup':
        check_boot(args.game, args.boot_log)
        print(json.dumps(backup(args.game, args.root, args.commit, args.projects)))
    else:
        record = restore(args.archive, args.destination)
        print('Checked staging tree for', record['commit'], len(record['drawings']), 'drawings')
