#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Tests verifying Python enums and error codes match ``include/lob/lob.h``."""

from __future__ import annotations

from pathlib import Path
import re
import unittest


def _read_header() -> str:
    header_path = (
        Path(__file__).resolve().parents[2] / "include" / "lob" / "lob.h"
    )
    if not header_path.is_file():
        raise FileNotFoundError(f"missing C header at {header_path}")
    return header_path.read_text(encoding="utf-8")


def _enum_entries(header: str, type_name: str, prefix: str) -> list[tuple[str, int]]:
    marker = f"typedef uint8_t {type_name};"
    start = header.find(marker)
    if start < 0:
        raise AssertionError(f"missing {type_name} in lob.h")
    open_idx = header.find("enum {", start)
    close_idx = header.find("};", open_idx)
    if open_idx < 0 or close_idx < 0:
        raise AssertionError(f"missing enum block for {type_name} in lob.h")
    block = header[open_idx:close_idx]
    pattern = re.compile(rf"^\s*{re.escape(prefix)}(\w+)(?:\s*=\s*(\d+))?", re.M)
    entries: list[tuple[str, int]] = []
    previous = -1
    for match in pattern.finditer(block):
        name = match.group(1)
        raw_val = match.group(2)
        value = previous + 1 if raw_val is None else int(raw_val)
        entries.append((name, value))
        previous = value
    return entries


class EnumAndErrorTest(unittest.TestCase):
    def test_header_exists(self) -> None:
        header_path = (
            Path(__file__).resolve().parents[2] / "include" / "lob" / "lob.h"
        )
        self.assertTrue(
            header_path.is_file(), f"expected header at {header_path}"
        )

    def test_drag_function_matches_header(self) -> None:
        from lob_ballistics._api import DragFunction

        header = _read_header()
        expected = _enum_entries(header, "LobDragFunctionT", "kLobDragFunction")
        actual = [(member.name, int(member.value)) for member in DragFunction]
        self.assertEqual(actual, expected)

    def test_atmosphere_matches_header(self) -> None:
        from lob_ballistics._api import Atmosphere

        header = _read_header()
        expected = _enum_entries(
            header, "LobAtmosphereReferenceT", "kLobAtmosphereReference"
        )
        name_map = {
            "ArmyStandardMetro": "ARMY_STANDARD_METRO",
            "Icao": "ICAO",
        }
        self.assertEqual(len(Atmosphere), len(expected))
        for c_name, value in expected:
            py_name = name_map[c_name]
            with self.subTest(name=py_name):
                self.assertEqual(int(Atmosphere[py_name].value), value)

    def test_lob_error_matches_header(self) -> None:
        from lob_ballistics._api import LobError

        header = _read_header()
        errors = _enum_entries(header, "LobErrorT", "kLobError")
        self.assertEqual(len(errors), 39)
        for name, code in errors:
            with self.subTest(name=name, code=code):
                err = LobError(code)
                self.assertIsInstance(err, Exception)
                self.assertEqual(err.code, code)
                self.assertEqual(str(err), f"lob: {name} (code {code})")

    def test_lob_error_unknown_codes(self) -> None:
        from lob_ballistics._api import LobError

        for code in (-1, -42, 39, 999):
            with self.subTest(code=code):
                err = LobError(code)
                self.assertEqual(err.code, code)
                self.assertEqual(str(err), f"lob: UnknownError (code {code})")


if __name__ == "__main__":
    unittest.main()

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
