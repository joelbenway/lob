#!/usr/bin/env python3
# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Doxygen input filter for Dart source files."""

import re
import sys

_DOXYGEN_START = re.compile(
    r"^(\s*)// (@(?:defgroup|addtogroup|cond|endcond|\{|\}))"
)
_COMMENT_LINE = re.compile(r"^(\s*)//(?: (.*)|())$")

_DIRECTIVE_START = re.compile(
    r"^\s*(?:import|export|part(?:\s+of)?|library)\b"
)

_CLASS_MODIFIERS = re.compile(
    r"^(\s*(?:abstract\s+)?)(?:(?:final|base|sealed|interface|mixin)\s+)+(class\b)"
)
_CLASS_EXTENDS = re.compile(
    r"\b(class\s+[A-Za-z0-9_]+(?:\s*<[^>]+>)?)\s+extends\s+"
)
_CLASS_IMPLEMENTS = re.compile(
    r"\b(class\s+[A-Za-z0-9_]+(?:\s*<[^>]+>)?)\s+(?:implements|with)\s+"
)

_CONST_CONSTRUCTOR = re.compile(
    r"^(\s*)const\s+(?:(factory\s+))?([A-Z_][A-Za-z0-9_]*(?:\.[A-Za-z0-9_]+)?\s*\()"
)
_FACTORY_CONSTRUCTOR = re.compile(
    r"^(\s*)factory\s+([A-Z_][A-Za-z0-9_]*(?:\.[A-Za-z0-9_]+)?\s*\()"
)
_REQUIRED_MODIFIER = re.compile(r"\brequired\s+")
_THIS_PREFIX = re.compile(r"\bthis\.")

_ENUM_START = re.compile(r"^\s*enum\s+[A-Za-z_][A-Za-z0-9_]*\s*\{")
_ENUM_CONST = re.compile(
    r"^(\s*)([A-Za-z_][A-Za-z0-9_]*)\s*\(\s*([^,)]+)(?:,[^)]*)?\)\s*([,;])\s*$"
)
_ENUM_BARE_SEMI = re.compile(r"^(\s*[A-Za-z_][A-Za-z0-9_]*)\s*;\s*$")

_CTOR_INIT_SINGLE = re.compile(
    r"^(\s*[A-Z_][A-Za-z0-9_]*(?:\.[A-Za-z0-9_]+)?\([^)]*\))\s*:"
)
_CTOR_INIT_CONT = re.compile(r"^\s*:\s+_[A-Za-z0-9_]+\s*=")

_NAMED_PARAM_OPEN = re.compile(r"(\(|,\s*)\{")
_NAMED_PARAM_CLOSE = re.compile(r"\}(\s*\))")

_SINGLE_QUOTED_STR = re.compile(r"'((?:\\.|[^'\\])*)'")
_CLASS_LINE = re.compile(
    r"^(?:abstract\s+)?(?:(?:final|base|sealed|interface|mixin)\s+)*class\b"
)
_GETTER_DECL = re.compile(r"^(\s*[^\s]+\s+)get\s+([A-Za-z_][A-Za-z0-9_]*)")
_FINAL_FIELD = re.compile(r"^(\s*)(static\s+)?final\s+")
_PRIVATE_MEMBER = re.compile(
    r"^\s*(?:static\s+|readonly\s+|[^\s(]+\s+)*_[A-Za-z0-9_]"
)
_PRIVATE_NAMED_CTOR = re.compile(r"^\s*[A-Z][A-Za-z0-9_]*\._")

_CODE_SPAN_SPLIT = re.compile(r"(`[^`]*`)")
_DARTDOC_LINK = re.compile(
    r"\[([A-Za-z_][A-Za-z0-9_.]*)\](?![\(\[:])"
)


def _format_doc_line(line: str) -> str:
    """Translate `[Identifier]` links and normalize `'...'` inside code spans."""
    parts = _CODE_SPAN_SPLIT.split(line)
    for idx in range(len(parts)):
        if idx % 2 == 0:
            parts[idx] = _DARTDOC_LINK.sub(r"`\1`", parts[idx])
        elif "'" in parts[idx]:
            parts[idx] = parts[idx].replace("'", '"')
    return "".join(parts)


def _promote_comment(line: str) -> str:
    """Promote a `//` comment line to a `///` Doxygen comment line."""
    match = _COMMENT_LINE.match(line)
    if match is None:
        return line
    indent, text = match.group(1), match.group(2) or ""
    eol = "\n" if line.endswith("\n") else ""
    suffix = f" {text}" if text else ""
    return f"{indent}///{suffix}{eol}"


def _rewrite_class_header(line: str) -> str:
    """Strip Dart 3 class modifiers and translate `extends`/`implements`."""
    line = _CLASS_MODIFIERS.sub(r"\1\2", line)
    if _CLASS_EXTENDS.search(line):
        line = _CLASS_EXTENDS.sub(r"\1 : ", line)
        line = re.sub(r"\s+(?:implements|with)\s+", ", ", line)
    else:
        line = _CLASS_IMPLEMENTS.sub(r"\1 : ", line)
    return line


def _single_to_double_quotes(line: str) -> str:
    """Convert Dart `'...'` string literals into C#-safe `"..."` literals."""
    return _SINGLE_QUOTED_STR.sub(
        lambda m: '"' + m.group(1).replace('"', '\\"') + '"',
        line,
    )


def _annotate_class_member(line: str) -> str:
    """Add `public`/`private` visibility and C#-style field/getter modifiers."""
    line = _GETTER_DECL.sub(r"\1\2", line)
    line = _FINAL_FIELD.sub(
        lambda m: m.group(1) + ("static readonly " if m.group(2) else "readonly "),
        line,
    )
    head = re.split(r"(?:=>|=|\{|;)", line, maxsplit=1)[0]
    is_private = bool(
        _PRIVATE_MEMBER.match(head) or _PRIVATE_NAMED_CTOR.match(head)
    )
    vis = "private" if is_private else "public"
    return re.sub(r"^(\s*)", rf"\1{vis} ", line, count=1)


def filter_source(content: str) -> str:
    """Transform Dart source syntax into Doxygen-parseable declarations."""
    out: list[str] = []
    in_doxygen_block = False
    in_directive = False
    in_enum = False
    enum_depth = 0
    enum_skip_rest = False
    class_depths: list[int] = []
    brace_depth = 0
    in_ctor_init = False
    in_named_params = False
    in_decl_cont = False

    for line in content.splitlines(keepends=True):
        if in_directive:
            if ";" in line:
                in_directive = False
            continue

        if _DIRECTIVE_START.match(line):
            if ";" not in line:
                in_directive = True
            continue

        if _DOXYGEN_START.match(line):
            in_doxygen_block = True
            out.append(_promote_comment(line))
            continue

        if in_doxygen_block:
            if _COMMENT_LINE.match(line):
                out.append(_promote_comment(line))
                continue
            in_doxygen_block = False

        if in_enum and enum_skip_rest:
            brace_depth += line.count("{") - line.count("}")
            if brace_depth <= enum_depth:
                in_enum = False
                enum_skip_rest = False
                eol = "\n" if line.endswith("\n") else ""
                out.append(f"}}{eol}")
            continue

        stripped = line.lstrip()
        if stripped.startswith("///"):
            out.append(_format_doc_line(line))
            continue
        if stripped.startswith("//"):
            out.append(line)
            continue

        if re.match(r"^\s*@override\s*$", line):
            continue

        if not in_enum and _ENUM_START.match(line):
            in_enum = True
            enum_depth = brace_depth
            enum_skip_rest = False
            brace_depth += line.count("{") - line.count("}")
            out.append(line)
            continue

        if in_enum:
            open_b = line.count("{")
            close_b = line.count("}")
            if brace_depth == enum_depth + 1:
                m_const = _ENUM_CONST.match(line)
                if m_const is not None:
                    indent, cname, cval, term = m_const.groups()
                    eol = "\n" if line.endswith("\n") else ""
                    if term == ";":
                        enum_skip_rest = True
                        out.append(f"{indent}{cname} = {cval}{eol}")
                    else:
                        out.append(f"{indent}{cname} = {cval},{eol}")
                    continue
                m_bare = _ENUM_BARE_SEMI.match(line)
                if m_bare is not None:
                    enum_skip_rest = True
                    eol = "\n" if line.endswith("\n") else ""
                    out.append(f"{m_bare.group(1)}{eol}")
                    continue

            brace_depth += open_b - close_b
            if brace_depth <= enum_depth:
                in_enum = False
            out.append(line)
            continue

        if in_named_params and _NAMED_PARAM_CLOSE.search(line):
            line = _NAMED_PARAM_CLOSE.sub(r"\1", line, count=1)
            in_named_params = False

        if _NAMED_PARAM_OPEN.search(line):
            line = _NAMED_PARAM_OPEN.sub(r"\1", line, count=1)
            if _NAMED_PARAM_CLOSE.search(line):
                line = _NAMED_PARAM_CLOSE.sub(r"\1", line, count=1)
            else:
                in_named_params = True

        prev_depth = brace_depth
        brace_depth += line.count("{") - line.count("}")
        if _CLASS_LINE.match(stripped) and "{" in line:
            class_depths.append(prev_depth)
        while class_depths and brace_depth <= class_depths[-1]:
            class_depths.pop()
            in_decl_cont = False

        if in_ctor_init:
            if ";" in line:
                in_ctor_init = False
                in_decl_cont = False
                out.append(re.sub(r"^.*?;", ";", line))
            elif "{" in line:
                in_ctor_init = False
                in_decl_cont = False
                out.append(re.sub(r"^.*?\{", "{", line))
            continue

        if _CTOR_INIT_SINGLE.match(line):
            if ";" in line:
                line = re.sub(r"\)\s*:[^;]*;", ");", line)
            elif "{" in line:
                line = re.sub(r"\)\s*:[^\{]*\{", ") {", line)
            else:
                line = re.sub(r"\)\s*:.*$", ")", line)
                in_ctor_init = True
        elif _CTOR_INIT_CONT.match(line):
            eol = "\n" if line.endswith("\n") else ""
            if ";" in line:
                line = f";{eol}"
            elif "{" in line:
                line = f"{{{eol}"
            else:
                in_ctor_init = True
                continue

        line = _single_to_double_quotes(line)
        line = _rewrite_class_header(line)
        line = _CONST_CONSTRUCTOR.sub(r"\1\3", line)
        line = _FACTORY_CONSTRUCTOR.sub(r"\1\2", line)
        line = _REQUIRED_MODIFIER.sub("", line)
        line = _THIS_PREFIX.sub("", line)

        if class_depths and prev_depth == class_depths[-1] + 1 and not in_decl_cont:
            if stripped and not stripped.startswith("}"):
                line = _annotate_class_member(line)
                if ";" not in line and "{" not in line:
                    in_decl_cont = True
        elif in_decl_cont:
            if ";" in line or "{" in line:
                in_decl_cont = False

        if re.match(r"^\s*\)\s*[;{]", line) and out and out[-1].rstrip().endswith(","):
            out[-1] = re.sub(r",(\s*)$", r"\1", out[-1])

        out.append(line)

    body = "".join(out)
    if body and not body.endswith("\n"):
        body += "\n"
    return f"namespace lob_dart {{\n{body}}}\n"


def main() -> None:
    """Filter Dart files for Doxygen ingestion."""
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
