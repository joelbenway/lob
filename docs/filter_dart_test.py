#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Tests for docs/filter_dart.py (stdlib unittest, no deps)."""

import io
import os
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from filter_dart import filter_source, main  # noqa: E402


class ClassModifierTest(unittest.TestCase):
    def test_strips_dart3_class_modifiers(self) -> None:
        src = (
            "final class Builder {\n"
            "  void dispose() {}\n"
            "}\n"
            "base class BaseSolver {}\n"
            "sealed class Result {}\n"
            "interface class Backend {}\n"
            "abstract final class Helpers {}\n"
            "mixin class MixinThing {}\n"
            "final class LobError implements Exception {}\n"
        )
        out = filter_source(src)
        self.assertTrue(out.startswith("namespace lob_dart {\n"))
        self.assertTrue(out.endswith("}\n"))
        self.assertIn("class Builder {", out)
        self.assertIn("  public void dispose() {}", out)
        self.assertIn("class BaseSolver {}", out)
        self.assertIn("class Result {}", out)
        self.assertIn("class Backend {}", out)
        self.assertIn("abstract class Helpers {}", out)
        self.assertIn("class MixinThing {}", out)
        self.assertIn("class LobError : Exception {}", out)
        self.assertNotIn("final class", out)
        self.assertNotIn("base class", out)
        self.assertNotIn("sealed class", out)
        self.assertNotIn("interface class", out)
        self.assertNotIn("mixin class", out)


class ConstructorAndRequiredTest(unittest.TestCase):
    def test_strips_required_const_named_braces_and_initializers(self) -> None:
        src = (
            "final class ForwardRow {\n"
            "  /// Creates an immutable [ForwardRow].\n"
            "  const ForwardRow({\n"
            "    required this.rangeFt,\n"
            "    required double elevationInch,\n"
            "    double? optionalVal,\n"
            "  });\n"
            "  const factory ForwardRow.empty() = _EmptyRow;\n"
            "  Builder() : _handle = lobBackend.createBuilder();\n"
            "  LobError(this.code)\n"
            "    : _errorCode = LobErrorCode.fromCode(code),\n"
            "      name = 'UnknownError';\n"
            "  final int code;\n"
            "  LobErrorCode? get errorCode => _errorCode;\n"
            "  String get message => 'lob: $name';\n"
            "}\n"
        )
        out = filter_source(src)
        self.assertNotIn("required ", out)
        self.assertNotIn("const ForwardRow", out)
        self.assertNotIn("const factory", out)
        self.assertNotIn("this.", out)
        self.assertNotIn("_handle", out)
        self.assertNotIn("_errorCode = ", out)
        self.assertIn("  public ForwardRow(", out)
        self.assertNotIn("ForwardRow({", out)
        self.assertIn("  public Builder();", out)
        self.assertIn("  public LobError(code)\n;", out)
        self.assertIn("  public readonly int code;", out)
        self.assertIn("  public LobErrorCode? errorCode => _errorCode;", out)
        self.assertIn('  public String message => "lob: $name";', out)
        self.assertIn("    double elevationInch,", out)


class DoxygenBlockPromotionTest(unittest.TestCase):
    def test_promotes_doxygen_comment_blocks(self) -> None:
        src = (
            "// Copyright (c) 2026 Joel Benway\n"
            "// SPDX-License-Identifier: GPL-3.0-or-later\n"
            "\n"
            "// @defgroup api_dart Dart & Flutter API (lob)\n"
            "// @brief Typed Dart bindings.\n"
            "// @see @ref okf_point_mass_model\n"
            "// @{\n"
            "\n"
            "// @cond INTERNAL\n"
            "void _helper() {}\n"
            "// @endcond\n"
            "\n"
            "// Regular comment stays untouched\n"
            "/// Doc comment stays triple slash for [Builder.build].\n"
            "void publicFn() {}\n"
            "\n"
            "// @addtogroup api_dart\n"
            "// @{\n"
            "// @}\n"
        )
        out = filter_source(src)
        self.assertIn("// Copyright (c) 2026 Joel Benway\n", out)
        self.assertIn("// Regular comment stays untouched\n", out)
        self.assertIn("/// @defgroup api_dart Dart & Flutter API (lob)\n", out)
        self.assertIn("/// @brief Typed Dart bindings.\n", out)
        self.assertIn("/// @see @ref okf_point_mass_model\n", out)
        self.assertIn("/// @{\n", out)
        self.assertIn("/// @cond INTERNAL\n", out)
        self.assertIn("/// @endcond\n", out)
        self.assertIn("/// @addtogroup api_dart\n", out)
        self.assertIn("/// @}\n", out)
        self.assertIn(
            "/// Doc comment stays triple slash for `Builder.build`.", out
        )

    def test_preserves_markdown_links_and_guards_single_quote_spans(
        self,
    ) -> None:
        src = (
            "/// See [guide](https://example.com) and "
            "`'lob: <name> (code <code>)'` and [LobError].\n"
        )
        out = filter_source(src)
        self.assertIn("[guide](https://example.com)", out)
        self.assertIn('`"lob: <name> (code <code>)"`', out)
        self.assertIn("`LobError`", out)


class DirectivesAndEnumsTest(unittest.TestCase):
    def test_strips_import_export_part_library_directives(self) -> None:
        src = (
            "library;\n"
            "import 'backend.dart';\n"
            "import 'dart:ffi' as ffi show DynamicLibrary;\n"
            "export 'src/api.dart';\n"
            "part 'src/impl.dart';\n"
            "part of '../lob.dart';\n"
            "String version() => lobBackend.version();\n"
        )
        out = filter_source(src)
        self.assertNotIn("import ", out)
        self.assertNotIn("export ", out)
        self.assertNotIn("part ", out)
        self.assertNotIn("library;", out)
        self.assertIn("version()", out)

    def test_preserves_enhanced_enum_constants(self) -> None:
        src = (
            "/// Standard drag functions.\n"
            "enum DragFunction {\n"
            "  /// G1 standard drag function.\n"
            "  g1(1),\n"
            "  /// G7 standard drag function.\n"
            "  g7(7);\n"
            "\n"
            "  const DragFunction(this.value);\n"
            "  /// Internal enum doc comment.\n"
            "  final int value;\n"
            "}\n"
        )
        out = filter_source(src)
        self.assertIn("enum DragFunction {", out)
        self.assertIn("/// G1 standard drag function.", out)
        self.assertIn("g1 = 1,", out)
        self.assertIn("g7 = 7\n", out)
        self.assertNotIn("final int value;", out)
        self.assertNotIn("Internal enum doc comment", out)


class CliMainTest(unittest.TestCase):
    def test_main_reads_file_argument(self) -> None:
        with tempfile.NamedTemporaryFile(
            "w", suffix=".dart", delete=False
        ) as tf:
            tf.write("final class Foo {}\n")
            path = tf.name
        try:
            buf = io.StringIO()
            with mock.patch.object(sys, "argv", ["filter_dart.py", path]):
                with mock.patch.object(sys, "stdout", buf):
                    main()
            self.assertEqual(
                buf.getvalue(), "namespace lob_dart {\nclass Foo {}\n}\n"
            )
        finally:
            os.unlink(path)

    def test_main_reads_stdin(self) -> None:
        buf = io.StringIO()
        with mock.patch.object(sys, "argv", ["filter_dart.py"]):
            with mock.patch.object(
                sys, "stdin", io.StringIO("final class Bar {}\n")
            ):
                with mock.patch.object(sys, "stdout", buf):
                    main()
        self.assertEqual(
            buf.getvalue(), "namespace lob_dart {\nclass Bar {}\n}\n"
        )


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
