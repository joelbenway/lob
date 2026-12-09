// Copyright (c) 2026  Joel Benway
// SPDX-License-Identifier: GPL-3.0-or-later
// Please see end of file for extended copyright information

@TestOn('vm')
library;

import 'dart:io';
import 'dart:isolate';

import 'package:lob/src/api.dart';
import 'package:test/test.dart';

String _loadHeader() {
  final apiUri = Isolate.resolvePackageUriSync(
    Uri.parse('package:lob/src/api.dart'),
  );
  if (apiUri == null) {
    fail('Could not resolve package:lob/src/api.dart');
  }
  final packageRoot = apiUri.resolve('../../');
  final staged = File.fromUri(packageRoot.resolve('native/include/lob/lob.h'));
  if (staged.existsSync()) {
    return staged.readAsStringSync();
  }
  final inRepo = File.fromUri(packageRoot.resolve('../include/lob/lob.h'));
  if (inRepo.existsSync()) {
    return inRepo.readAsStringSync();
  }
  fail(
    'Could not locate include/lob/lob.h at ${staged.path} or ${inRepo.path}',
  );
}

List<(String, int)> _parseEnumEntries(
  String header,
  String typeName,
  String prefix,
) {
  final start = header.indexOf('typedef uint8_t $typeName;');
  expect(start, greaterThanOrEqualTo(0), reason: 'missing $typeName in lob.h');
  final open = header.indexOf('enum {', start);
  final close = header.indexOf('};', open);
  final block = header.substring(open, close);

  final entries = <(String, int)>[];
  var previous = -1;
  final pattern = RegExp(
    '^\\s*$prefix(\\w+)(?:\\s*=\\s*(\\d+))?',
    multiLine: true,
  );
  for (final match in pattern.allMatches(block)) {
    final name = match.group(1)!;
    final rawValue = match.group(2);
    final value = rawValue == null ? previous + 1 : int.parse(rawValue);
    entries.add((name, value));
    previous = value;
  }
  return entries;
}

void main() {
  late String header;

  setUpAll(() {
    header = _loadHeader();
  });

  test('DragFunction matches LobDragFunctionT in lob.h', () {
    final expected = _parseEnumEntries(
      header,
      'LobDragFunctionT',
      'kLobDragFunction',
    );
    expect(DragFunction.values, hasLength(expected.length));
    for (var i = 0; i < expected.length; i++) {
      final (cName, cValue) = expected[i];
      final actual = DragFunction.values[i];
      expect(actual.name.toLowerCase(), equals(cName.toLowerCase()));
      expect(actual.value, equals(cValue));
    }
  });

  test('Atmosphere matches LobAtmosphereReferenceT in lob.h', () {
    final expected = _parseEnumEntries(
      header,
      'LobAtmosphereReferenceT',
      'kLobAtmosphereReference',
    );
    expect(Atmosphere.values, hasLength(expected.length));
    for (var i = 0; i < expected.length; i++) {
      final (cName, cValue) = expected[i];
      final actual = Atmosphere.values[i];
      expect(actual.name.toLowerCase(), equals(cName.toLowerCase()));
      expect(actual.value, equals(cValue));
    }
  });

  test('ClockAngle matches LobClockAngleT in lob.h', () {
    final expected = _parseEnumEntries(
      header,
      'LobClockAngleT',
      'kLobClockAngle',
    );
    expect(ClockAngle.values, hasLength(expected.length));
    for (var i = 0; i < expected.length; i++) {
      final (cName, cValue) = expected[i];
      final actual = ClockAngle.values[i];
      expect(actual.name.toLowerCase(), equals(cName.toLowerCase()));
      expect(actual.value, equals(cValue));
    }
  });

  test('LobErrorCode matches LobErrorT in lob.h', () {
    final expected = _parseEnumEntries(
      header,
      'LobErrorT',
      'kLobError',
    ).where((entry) => entry.$1 != 'NumberOfErrors').toList();
    expect(LobErrorCode.values, hasLength(expected.length));
    expect(LobErrorCode.values, hasLength(38));
    for (var i = 0; i < expected.length; i++) {
      final (cName, cValue) = expected[i];
      final actual = LobErrorCode.values[i];
      expect(actual.cName, equals(cName));
      expect(actual.name.toLowerCase(), equals(cName.toLowerCase()));
      expect(actual.code, equals(cValue));
    }
  });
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
