#!/usr/bin/env python3
"""Version helpers. The CPP_RESULT_VERSION_* macros in the header are the single source of truth.

    versioning.py version          print the header version
    versioning.py notes [VERSION]  print the CHANGELOG.md section for VERSION (default: header)
    versioning.py check            fail unless the header version is releasable

`check` passes when the version is unchanged since the latest tag (an ordinary PR). When it was
bumped (a release PR) the new version must be the direct successor of the latest tag (one patch,
minor or major step) and CHANGELOG.md must contain a non-empty section for it.
"""

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / "include" / "cpp" / "result" / "result.hpp"
CHANGELOG = ROOT / "CHANGELOG.md"

Version = tuple[int, int, int]


def fmt(version: Version) -> str:
    return ".".join(map(str, version))


def parse(text: str) -> Version:
    match = re.fullmatch(r"v?(\d+)\.(\d+)\.(\d+)", text)
    if match is None:
        sys.exit(f"error: '{text}' is not a MAJOR.MINOR.PATCH version")
    return int(match[1]), int(match[2]), int(match[3])


def header_version() -> Version:
    text = HEADER.read_text(encoding="utf-8")
    parts = []
    for part in ("MAJOR", "MINOR", "PATCH"):
        match = re.search(rf"^#\s*define\s+CPP_RESULT_VERSION_{part}\s+(\d+)\s*$", text, re.M)
        if match is None:
            sys.exit(f"error: CPP_RESULT_VERSION_{part} not found in {HEADER.relative_to(ROOT)}")
        parts.append(int(match[1]))
    return parts[0], parts[1], parts[2]


def tagged_versions() -> list[Version]:
    out = subprocess.run(
        ["git", "tag", "--list", "v[0-9]*"], cwd=ROOT, check=True, capture_output=True, text=True
    ).stdout
    return sorted(
        parse(tag) for tag in out.split() if re.fullmatch(r"v\d+\.\d+\.\d+", tag)
    )


def changelog_section(version: Version) -> str | None:
    """Body of the '## [X.Y.Z]' section, or None if there is no such heading."""
    text = CHANGELOG.read_text(encoding="utf-8")
    heading = re.compile(rf"^## \[{re.escape(fmt(version))}\].*$", re.M)
    match = heading.search(text)
    if match is None:
        return None
    rest = text[match.end():]
    end = re.search(r"^## ", rest, re.M)
    return (rest[: end.start()] if end else rest).strip()


def successors(version: Version) -> list[Version]:
    major, minor, patch = version
    return [(major, minor, patch + 1), (major, minor + 1, 0), (major + 1, 0, 0)]


def check() -> int:
    current = header_version()
    tags = tagged_versions()
    latest = tags[-1] if tags else None

    if current == latest:
        print(f"version {fmt(current)} unchanged since the latest tag; not a release")
        return 0

    errors = []
    if current in tags:
        errors.append(f"v{fmt(current)} is already tagged")
    elif latest is not None and current not in successors(latest):
        allowed = ", ".join(fmt(v) for v in successors(latest))
        errors.append(f"{fmt(current)} does not follow v{fmt(latest)}; expected one of {allowed}")

    if not changelog_section(current):
        errors.append(f"CHANGELOG.md has no non-empty '## [{fmt(current)}]' section")

    for error in errors:
        print(f"error: {error}", file=sys.stderr)
    if not errors:
        print(f"release {fmt(current)} OK (latest tag: {'v' + fmt(latest) if latest else 'none'})")
    return 1 if errors else 0


def main(argv: list[str]) -> int:
    command, args = (argv[0], argv[1:]) if argv else ("", [])
    if command == "version" and not args:
        print(fmt(header_version()))
        return 0
    if command == "notes" and len(args) <= 1:
        version = parse(args[0]) if args else header_version()
        notes = changelog_section(version)
        if not notes:
            sys.exit(f"error: CHANGELOG.md has no non-empty '## [{fmt(version)}]' section")
        print(notes)
        return 0
    if command == "check" and not args:
        return check()
    sys.exit(__doc__)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
