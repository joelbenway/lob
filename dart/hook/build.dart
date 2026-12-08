// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

import 'dart:io';

import 'package:code_assets/code_assets.dart';
import 'package:hooks/hooks.dart';
import 'package:native_toolchain_c/native_toolchain_c.dart';

const _sources = [
  'lob_builder.cpp',
  'lob_convert.cpp',
  'lob_solve.cpp',
  'solve_step.cpp',
  'wind.cpp',
];

const _portableLobExportHpp = '''
// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef LOB_EXPORT_HPP
#define LOB_EXPORT_HPP

#ifdef LOB_STATIC_DEFINE
#  define LOB_EXPORT
#  define LOB_NO_EXPORT
#else
#  if defined(_WIN32) || defined(__CYGWIN__)
#    ifdef LOB_BUILDING_DLL
#      define LOB_EXPORT __declspec(dllexport)
#    else
#      define LOB_EXPORT __declspec(dllimport)
#    endif
#    define LOB_NO_EXPORT
#  elif (defined(__GNUC__) && __GNUC__ >= 4) || defined(__clang__)
#    define LOB_EXPORT __attribute__((visibility("default")))
#    define LOB_NO_EXPORT __attribute__((visibility("hidden")))
#  else
#    define LOB_EXPORT
#    define LOB_NO_EXPORT
#  endif
#endif

#endif  // LOB_EXPORT_HPP
''';

void main(List<String> args) async {
  await build(args, (input, output) async {
    if (!input.config.buildCodeAssets) {
      return;
    }

    final packageRoot = input.packageRoot;
    final nativeDir = packageRoot.resolve('native/');
    final stagedSourceDir = Directory.fromUri(nativeDir.resolve('source/'));
    final isStaged = stagedSourceDir.existsSync();

    final Uri sourceDirUri;
    final List<String> sourcePaths;
    final List<String> includePaths;
    final List<String> extraFlags = [];
    final List<Uri> extraDependencies = [];

    final targetOS = input.config.code.targetOS;
    final isWindows = targetOS == OS.windows;

    if (isStaged) {
      sourceDirUri = nativeDir.resolve('source/');
      sourcePaths = [for (final file in _sources) 'native/source/$file'];
      includePaths = const ['native/include', 'native/generated'];
    } else {
      final repoRoot = packageRoot.resolve('../');
      sourceDirUri = repoRoot.resolve('source/');
      final cmakeListsUri = repoRoot.resolve('CMakeLists.txt');
      final version = _readCmakeVersion(cmakeListsUri);

      final generatedDirUri = input.outputDirectory.resolve('generated/');
      _writeIfChanged(
        File.fromUri(generatedDirUri.resolve('version.hpp')),
        _renderVersionHpp(version),
      );
      _writeIfChanged(
        File.fromUri(generatedDirUri.resolve('lob/lob_export.hpp')),
        _portableLobExportHpp,
      );

      sourcePaths = [for (final file in _sources) '../source/$file'];
      // Pass generatedDir via compiler flag rather than CBuilder.includes so
      // CBuilder does not register hook-generated outputs as input
      // dependencies (which triggers "File modified during build").
      includePaths = const ['../include'];
      final includeFlagPrefix = isWindows ? '/I' : '-I';
      final generatedIncludePath = generatedDirUri.toFilePath().replaceFirst(
        RegExp(r'[/\\]+$'),
        '',
      );
      extraFlags.add('$includeFlagPrefix$generatedIncludePath');
      extraDependencies.add(cmakeListsUri);
    }

    final flags = [
      if (isWindows)
        '/MT'
      else ...const [
        '-fvisibility=hidden',
        '-fvisibility-inlines-hidden',
        '-fno-exceptions',
        '-fno-rtti',
      ],
      ...extraFlags,
    ];
    final cppLinkStdLib = targetOS == OS.android ? 'c++_static' : null;

    final cbuilder = CBuilder.library(
      name: 'lob',
      assetName: 'src/backend_ffi.dart',
      language: Language.cpp,
      std: 'c++14',
      sources: sourcePaths,
      includes: includePaths,
      frameworks: const [],
      defines: const {'LOB_BUILDING_DLL': '1', 'NDEBUG': '1'},
      ndebugDefine: false,
      optimizationLevel: OptimizationLevel.o2,
      flags: flags,
      cppLinkStdLib: cppLinkStdLib,
    );

    await cbuilder.run(input: input, output: output);

    final sourceHeaders =
        Directory.fromUri(sourceDirUri)
            .listSync()
            .whereType<File>()
            .where((file) => file.uri.path.endsWith('.hpp'))
            .map((file) => file.uri)
            .toList()
          ..sort((a, b) => a.path.compareTo(b.path));

    // CBuilder.run() already registers source files and all files under
    // `includes` (including `include/lob/lob.h`). Register private headers
    // under `source/` and in-repo `../CMakeLists.txt` as well.
    output.dependencies.addAll([...sourceHeaders, ...extraDependencies]);
  });
}

String _readCmakeVersion(Uri cmakeListsUri) {
  final content = File.fromUri(cmakeListsUri).readAsStringSync();
  final match = RegExp(
    r'^\s*VERSION\s+(\d+\.\d+\.\d+)\s*$',
    multiLine: true,
  ).firstMatch(content);
  if (match == null) {
    throw StateError(
      'Could not find PROJECT_VERSION in ${cmakeListsUri.toFilePath()}',
    );
  }
  return match.group(1)!;
}

String _renderVersionHpp(String version) =>
    '''
// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace lob {
constexpr const char* kProjectVersion = "$version";
}  // namespace lob
''';

void _writeIfChanged(File file, String content) {
  if (file.existsSync() && file.readAsStringSync() == content) {
    return;
  }
  file.parent.createSync(recursive: true);
  file.writeAsStringSync(content);
}

// This file is part of lob.
//
// lob is free software: you can redistribute it and/or modify it under the
// terms of the GNU General Public License as published by the Free Software
// Foundation, either version 3 of the License, or (at your option) any later
// version.
//
// lob is distributed in the hope that it will be useful, but WITHOUT ANY
// WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See the GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License along with
// lob. If not, see <https://www.gnu.org/licenses/>.
