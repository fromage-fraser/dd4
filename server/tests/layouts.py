'''Run with python3 server/tests/layouts.py /private/path/to/five/layouts.

Requires a Linux build of DD4. Only disposable area and player copies are used.
'''
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from world_inventory import inventory


def signed(body):
    return body + b"SHA256 " + hashlib.sha256(body).hexdigest().encode() + b"\nEND\n"


def exercise(base, source):
    server = Path(__file__).resolve().parents[1]
    src = server / "src"
    area = base / "area"
    shutil.copytree(server / "area", area, ignore=shutil.ignore_patterns("layouts"))
    shutil.copytree(server / "player_skeleton", base / "player")
    for subdir in ("log", "api"):
        (base / subdir).mkdir()

    comm = base / "test_comm.o"
    boot = base / "boot"
    subprocess.run(["objcopy", "--redefine-sym", "main=dd4_main", src / "comm.o", comm], check=True)
    objects = subprocess.check_output(["make", "-s", "-f", "-", "list"], cwd=src,
        input="include Makefile\nlist:\n\t@echo $(O_FILES)\n", text=True).split()
    subprocess.run(["gcc", "-std=gnu17", "-O2", "-pedantic-errors", "-Wall", "-Werror",
                    "-Dlinux", "-Dunix", "-pthread", "-I.", "../tests/layout_boot.c", comm,
                    *(o for o in objects if o != "comm.o"), "-lcrypt", "-lm", "-lcrypto",
                    "-ldl", "-o", boot], cwd=src, check=True)

    rooms, owners, _ = inventory(area)
    slots = sum(map(len, rooms.values()))
    empty = sum(dest <= 0 for exits in rooms.values() for dest, _, _ in exits.values())

    def run(name, count, expected=None):
        proc = subprocess.run([boot, str(count)], cwd=area, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, timeout=40)
        output = proc.stdout.decode(errors="replace")
        summary = (f"Layouts: {count} loaded, {len(set(owners.values()))} areas, "
                   f"{len(rooms)} rooms, {slots} exit slots, {empty} without a destination.")
        messages = [s for s in output.splitlines() if "Drawing not loaded" in s]
        assert proc.returncode == 0 and summary in output, (name, messages, output[-900:])
        assert len(messages) == int(expected is not None), (name, messages)
        if expected:
            assert expected in messages[0] and re.search(r"line \d+:", messages[0]), messages
        print("PASS", name, *messages, flush=True)

    run("no layouts", 0)
    layouts = area / "layouts"
    layouts.mkdir()
    for key in ("abyss", "midgaard", "school", "gloomy", "lemmings"):
        shutil.copyfile(source / (key + ".map"), layouts / (key + ".map"))
    run("five pilots and reset checks", 5)
    identities = area / "map-identities.txt"
    original_ids = identities.read_bytes()
    for override in ("2 room", "1 exclude"):
        identities.write_text("abyss 7500 " + override + "\n")
        run("reject stale drawing " + override, 4, "map-identities")
    identities.write_bytes(original_ids)
    path = layouts / "abyss.map"
    original = path.read_bytes()
    path.unlink()
    run("one missing file", 4)
    os.mkfifo(path)
    run("non-regular file", 4, "regular file")
    path.unlink()
    body = original.split(b"SHA256 ")[0]
    path.write_bytes(original.replace(b"REVISION 2", b"REVISION 3"))
    run("bad checksum", 4, "checksum")

    def bad(name, data, reason):
        assert data != body
        path.write_bytes(signed(data))
        run(name, 4, reason)

    bad("area key", body.replace(b"AREA abyss", b"AREA school"), "key")
    bad("stale topology", re.sub(b"TOPOLOGY [0-9a-f]+", b"TOPOLOGY " + b"0"*64, body), "drawing")
    bad("foreign room", body.replace(b"ROOM 7500 ", b"ROOM 7399 "), "ownership")
    bad("count mismatch", body.replace(b"COUNTS 60", b"COUNTS 59"), "counts")
    bad("shade", body.replace(b" 0 -\n", b" 2 -\n", 1), "shading")
    bad("invalid UTF-8", body.replace(b" 0 -\n", b" 0 c080\n", 1), "landmark")
    bad("overlapping cells", re.sub(b"ROOM 7501 [^\n]+", b"ROOM 7501 1 0 0 0 0 -", body), "occupy")
    bad("line for shuffled exit", body.replace(b"60 0 0\n", b"60 0 1\n")
        + b"LINK 7500 north 7501 offpage\n", "stable")
    bad("invalid generation", body.replace(b"ROOM 7500 1 ", b"ROOM 7500 0 "), "generation")
    bad("retirement cycle", body + b"RETIRE 1 1 2 1\nRETIRE 2 1 1 1\n", "retirement")
    path.write_bytes(signed(body + b"RETIRE 1 1 2 1\nRETIRE 2 1 7500 1\n"))
    run("valid retirement chain", 5)
    legacy = body.replace(b"DDMAP 2\n", b"DDMAP 1\n").replace(b" 0 -\n", b"\n")
    path.write_bytes(signed(legacy))
    run("legacy Abyss with four version 2 files", 5)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="dd4-layouts-") as folder:
        exercise(Path(folder), Path(sys.argv[1]).resolve())
