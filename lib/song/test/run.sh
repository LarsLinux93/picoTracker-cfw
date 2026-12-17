#!/bin/sh
# Build and run the lib/song unit tests on a PC (needs g++ or clang++).
set -e
here=$(cd "$(dirname "$0")" && pwd)
lib="$here/.."
libs="$lib/.."
out="${TMPDIR:-/tmp}/song_tests"
${CXX:-g++} -std=c++17 -Wall -Wextra ${CXXFLAGS:-} -I "$lib/include" \
  -I "$libs/seqtrak/include" -I "$libs/modgen/include" -I "$libs/midifx/include" \
  "$lib"/*.cpp "$libs/seqtrak/sysex.cpp" "$libs/modgen/resources.cpp" \
  "$here/test_song.cpp" -o "$out"
"$out"
