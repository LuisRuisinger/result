#!/usr/bin/env python3
"""Rewrite version references in README.md to match the CPP_RESULT_VERSION_* macros.

The header is the single source of truth. Exits non-zero if anything was rewritten so that
pre-commit stops and the fix can be reviewed and staged.
"""

import re
import sys

from versioning import ROOT, fmt, header_version

README = ROOT / "README.md"

# (pattern, replacement-template); group 1 is the text kept in front of the version.
README_PATTERNS = [
    (re.compile(r"(GIT_TAG\s+v)\d+\.\d+\.\d+"), r"\g<1>{version}"),
    (re.compile(r"(find_package\(cpp_result\s+)\d+\.\d+\.\d+"), r"\g<1>{version}"),
]


def main() -> int:
    version = fmt(header_version())
    original = README.read_text(encoding="utf-8")
    updated = original
    for pattern, template in README_PATTERNS:
        updated = pattern.sub(template.format(version=version), updated)

    if updated == original:
        return 0

    README.write_text(updated, encoding="utf-8")
    print(f"README.md: version references updated to {version}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
