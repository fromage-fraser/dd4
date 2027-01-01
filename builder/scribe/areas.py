#!/usr/bin/env python3
"""Build or check DD4 areas from their sources in server/area/scribe."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import os
import tempfile

from are2src import AreaError, compile_source, read_sections

TOOLS = Path(__file__).resolve().parent
# The development container mounts server/ and builder/ together under /dd4-dev.
AREA = TOOLS.parents[1] / "server" / "area"
if TOOLS in (Path("/dd4-dev/builder/scribe"), Path("/dd4-builder/scribe")):
    AREA = Path("/dd4-dev/area")


def matches(current, compiled):
    if current == compiled:
        return True
    # Older builders used different spacing, flags and section order. Keep
    # game strings (including final line breaks) and record order significant.
    def records(text):
        sections = read_sections(text, keep_newlines=True)
        return [(s.name, s.data) for s in sorted(sections, key=lambda s: s.name)]

    try:
        return records(current) == records(compiled)
    except (AreaError, ValueError):
        # Unparsed legacy files must match exactly.
        return False


def inventory(root):
    for folder in (root, root / "inactive"):
        for file in folder.glob("*.src"):
            raise AreaError(f"Misplaced source: {file}. Move it into the scribe tree.")
        for file in folder.glob("*.are"):
            yield file.relative_to(root).with_suffix("")
    source = root / "scribe"
    for file in source.rglob("*.src"):
        key = file.relative_to(source).with_suffix("")
        if key.parent not in (Path("."), Path("inactive")):
            raise AreaError(f"Unexpected source location: {file}")
        yield key


def run(root, command, names):
    keys = set(inventory(root))
    if not keys:
        raise AreaError(f"No areas in {root}")
    if names:
        selected = set()
        for name in names:
            key = Path(name)
            if key.suffix in (".src", ".are"):
                key = key.with_suffix("")
            if key not in keys:
                raise AreaError(f"Unknown area {name}. Use a name like midgaard or inactive/help_olc.")
            selected.add(key)
        keys = selected

    def prepare(key):
        source = root / "scribe" / (str(key) + ".src")
        area = root / (str(key) + ".are")
        if not source.is_file():
            raise AreaError(f"Missing source {source}")
        if command == "check" and not area.is_file():
            raise AreaError(f"Missing output {area}")
        with tempfile.TemporaryDirectory(prefix="dd4-check-") as tmp:
            compiled = compile_source(source.read_text(encoding="utf-8"), TOOLS / "scribe.pl", Path(tmp))
        if command == "check":
            current = area.read_text(encoding="utf-8")
            if current != compiled:
                kind = "formatting" if matches(current, compiled) else "data"
                raise AreaError(f"{area} differs from {source} ({kind}). Rebuild {key}.")
        return area, compiled

    # Validate the entire selection before replacing any runtime file.
    ready, failures = [], []
    with ThreadPoolExecutor(max_workers=4) as pool:
        jobs = [(key, pool.submit(prepare, key)) for key in sorted(keys)]
        for key, job in jobs:
            try:
                ready.append(job.result())
            except (AreaError, OSError, UnicodeError) as exc:
                failures.append(f"{key}: {exc}")
    if failures:
        raise AreaError("\n".join(failures))

    if command == "build":
        for area, compiled in ready:
            area.parent.mkdir(exist_ok=True)
            output = compiled.replace("\n", os.linesep).encode("utf-8")
            if area.is_file() and area.read_bytes() == output:
                continue
            with tempfile.TemporaryDirectory(dir=area.parent, prefix=".scribe-") as tmp:
                new = Path(tmp) / area.name
                new.write_bytes(output)
                if area.exists():
                    new.chmod(area.stat().st_mode)
                os.replace(new, area)
    print(f"{'Built' if command == 'build' else 'Checked'} {len(ready)} area file(s).")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("check", "build"))
    parser.add_argument("names", nargs="*", help="area names, e.g. eakos_city inactive/help_olc")
    parser.add_argument("--all", action="store_true", help="select the entire area tree")
    args = parser.parse_args()
    if args.all and args.names:
        parser.error("Choose area names or --all")
    if args.command == "build" and not (args.all or args.names):
        parser.error("Give the area names to rebuild or use --all")
    try:
        run(AREA, args.command, args.names)
    except (AreaError, OSError) as exc:
        parser.exit(1, str(exc) + "\n")


if __name__ == "__main__":
    main()
