#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Doxygen input filter promoting PEP 8 `# @...` comments to `## @...`."""

import re
import sys

_DOXYGEN_START = re.compile(r"^(\s*)# (@(?:defgroup|addtogroup|cond|endcond|\{|\}))")
_COMMENT_LINE = re.compile(r"^(\s*)# (.*)$")


def filter_source(content: str) -> str:
    """Promote contiguous `# @...` Doxygen comment blocks to `##`."""
    out: list[str] = []
    in_block = False
    for line in content.splitlines(keepends=True):
        if _DOXYGEN_START.match(line):
            in_block = True
            out.append(_COMMENT_LINE.sub(r"\1## \2", line, count=1))
        elif in_block and _COMMENT_LINE.match(line):
            out.append(_COMMENT_LINE.sub(r"\1## \2", line, count=1))
        else:
            in_block = False
            out.append(line)
    return "".join(out)


def main() -> None:
    """Filter Python files for Doxygen ingestion."""
    if len(sys.argv) > 1:
        with open(sys.argv[1], "r", encoding="utf-8") as f:
            content = f.read()
    else:
        content = sys.stdin.read()
    sys.stdout.write(filter_source(content))


if __name__ == "__main__":
    main()

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
