# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

add_executable(fuzz_builder_config fuzz_builder_config.cpp)
target_link_libraries(fuzz_builder_config PRIVATE lob::lob)
target_compile_features(fuzz_builder_config PRIVATE cxx_std_14)
target_link_options(fuzz_builder_config PRIVATE
                    -fsanitize=fuzzer,address,undefined)

add_executable(fuzz_builder_tables fuzz_builder_tables.cpp)
target_link_libraries(fuzz_builder_tables PRIVATE lob::lob)
target_compile_features(fuzz_builder_tables PRIVATE cxx_std_14)
target_link_options(fuzz_builder_tables PRIVATE
                    -fsanitize=fuzzer,address,undefined)

add_folders(Fuzz)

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
