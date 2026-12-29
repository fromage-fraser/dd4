"""Run against a Linux build with private pilot layouts, optionally all 155.

python3 server/tests/exploration.py /private/pilots [/private/all]
The harness boots without opening a socket. It uses only temporary files.
"""
import gzip
import hashlib
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

server = Path(__file__).resolve().parents[1]
src = server / 'src'


def build(base, harness='exploration.c'):
    comm = base / 'comm_test.o'
    exe = base / 'test'
    subprocess.run(['objcopy', '--redefine-sym', 'main=dd4_main', src / 'comm.o', comm], check=True)
    objects = subprocess.check_output(['make', '-s', '-f', '-', 'list'], cwd=src,
        input='include Makefile\nlist:\n\t@echo $(O_FILES)\n', text=True).split()
    subprocess.run(['gcc', '-std=gnu17', '-O2', '-pedantic-errors', '-Wall', '-Werror',
                    '-Dlinux', '-Dunix', '-pthread', '-I.', f'../tests/{harness}', comm,
                    *(o for o in objects if o != 'comm.o'), '-lcrypt', '-lm', '-lcrypto',
                    '-ldl', *(['-Wl,--wrap=rename'] if harness == 'exploration.c' else []),
                    *(['-Wl,--wrap=number_bits'] if harness == 'recall_sounds.c' else []),
                    *(['-Wl,--wrap=number_percent'] if harness == 'arrivals.c' else []),
                    *(['-Wl,--wrap=number_percent'] if harness == 'brew_targets.c' else []),
                    *(['-Wl,--wrap=write'] if harness in ('map_sync.c', 'routes.c', 'map_access.c', 'world_maps.c') else []),
                    *(['-Wl,--wrap=number_percent,--wrap=number_bits,--wrap=number_range']
                      if harness == 'mob_stat_debuffs.c' else []),
                    '-o', exe], cwd=src, check=True)
    return exe


def exercise(base, pilots, all_maps):
    exe = build(base)
    area = base / 'area'
    player = base / 'player'
    shutil.copytree(server / 'area', area, ignore=shutil.ignore_patterns('layouts'))
    shutil.copytree(server / 'player_skeleton', player)
    for folder in ('api', 'log'):
        (base / folder).mkdir()
    layouts = area / 'layouts'
    shutil.copytree(pilots, layouts)

    def run(mode, name='Talora', expected=0):
        p = subprocess.run([exe, mode, name], cwd=area, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=45)
        log = p.stdout.decode(errors='replace')
        assert p.returncode == expected, (mode, p.returncode, log[-800:])
        assert 'runtime error:' not in log and 'ERROR: AddressSanitizer' not in log, log[-800:]
        print('PASS', mode, name, *[s for s in log.splitlines()
              if s.startswith(('LOAD ', 'BENCH ', 'PASS '))], flush=True)

    def identity(f):
        ids = re.findall(rb'^\*CharId +([0-9a-f]{32})$', f.read_bytes(), re.M)
        assert len(ids) == 1
        return ids[0].decode()

    def history(f):
        uid = identity(f)
        return player / 'exploration' / uid[:2] / (uid + '.map')

    def compressed(f):
        Path(str(f) + '.gz').write_bytes(gzip.compress(f.read_bytes()))
        f.unlink()

    def protect(data):
        snap.write_bytes(data)
        run('blocked')
        assert snap.read_bytes() == data and bak.read_bytes() == original_bak

    talora = player / 't/Talora'
    vault = talora.with_suffix('.vault')
    run('seed')
    uid = identity(talora)
    snap = history(talora)
    bak = Path(str(snap) + '.bak')
    original, original_bak = snap.read_bytes(), bak.read_bytes()
    assert original != original_bak and snap.stat().st_mode & 0o077 == 0
    assert talora.stat().st_mode & 0o077 == vault.stat().st_mode & 0o077 == 0
    ino = snap.stat().st_ino
    run('verify')
    assert snap.stat().st_ino == ino and snap.read_bytes() == original
    pair = talora.read_bytes(), vault.read_bytes()
    for f, data in zip((talora, vault), pair):
        f.write_bytes(data[:-5])
        run('reject')
        assert f.read_bytes() == data[:-5]
        f.write_bytes(data)
    talora.write_bytes(pair[0].replace(b'*CharId', b'*CharId invalid\n*CharId'))
    run('blocked')
    talora.write_bytes(pair[0])
    assert snap.read_bytes() == original
    compressed(talora)
    compressed(vault)
    run('verify')
    assert identity(talora) == uid
    renamed = player / 'n/Nalara'
    talora.rename(renamed)
    vault.rename(renamed.with_suffix('.vault'))
    run('verify', 'Nalara')
    assert identity(renamed) == uid
    renamed.rename(talora)
    renamed.with_suffix('.vault').rename(vault)
    layouts.rename(base / 'private')
    run('dormant')
    (base / 'private').rename(layouts)
    assert snap.read_bytes() == original
    for offset in (7, 11, 12, 59, len(original)-33):
        body = bytearray(original[:-32])
        body[offset] ^= 127
        protect(body + hashlib.sha256(body).digest())
    snap.write_bytes(original[:36])
    bak.write_bytes(b'also broken')
    run('blocked')
    assert snap.read_bytes() == original[:36] and bak.read_bytes() == b'also broken'
    bak.write_bytes(original_bak)
    run('recover')
    assert snap.read_bytes() == bak.read_bytes() == original_bak
    snap.write_bytes(original)
    run('mapcrash', expected=73)
    assert snap.read_bytes() == original
    run('verify')
    pair = talora.read_bytes(), vault.read_bytes()
    run('disk')
    assert (talora.read_bytes(), vault.read_bytes()) == pair
    run('verify')
    pair = talora.read_bytes(), vault.read_bytes()
    run('crash', expected=73)
    assert talora.with_suffix('.pending').exists()
    run('vault')
    assert not talora.with_suffix('.pending').exists()
    assert (talora.with_suffix('.bak').read_bytes(), vault.with_suffix('.vault.bak').read_bytes()) == pair
    run('retire')
    retired = Path(str(snap) + '.retired')
    assert retired.read_bytes() == original and not snap.exists()
    assert not talora.exists() and not vault.exists()
    run('empty')
    assert identity(talora) != uid and not history(talora).exists()
    talora.write_bytes(pair[0])
    vault.write_bytes(pair[1])
    retired.rename(snap)
    run('verify')
    run('empty', 'Seldon')
    empty = player / 's/Seldon'
    assert identity(empty) != uid and not history(empty).exists()
    previous = identity(empty)
    legacy = re.sub(rb'^\*CharId .*\n', b'', empty.read_bytes(), flags=re.M)
    empty.write_bytes(legacy)
    run('empty', 'Seldon')
    assert identity(empty) not in (previous, uid)
    if all_maps:
        shutil.rmtree(layouts)
        shutil.copytree(all_maps, layouts)
    for mode, name in [('partial', 'Hadrian'), ('full', 'Flora')]:
        run(mode, name)
        path = history(player / name[0].lower() / name)
        print('SIZE', mode, path.stat().st_size, 'bytes')
        if mode == 'full':
            run('all', name)


if __name__ == '__main__':
    with tempfile.TemporaryDirectory(prefix='dd4-exploration-') as folder:
        exercise(Path(folder), Path(sys.argv[1]).resolve(),
                 Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else None)
