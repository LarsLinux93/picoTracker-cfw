#!/bin/sh
# Build and run the lib/midifx unit tests on a PC (needs g++ or clang++).
set -e
here=$(cd "$(dirname "$0")" && pwd)
lib="$here/.."
out="${TMPDIR:-/tmp}/midifx_tests"
modgen="$lib/../modgen"
${CXX:-g++} -std=c++17 -Wall -Wextra ${CXXFLAGS:-} -I "$lib/include" -I "$modgen/include" \
  "$lib"/*.cpp "$modgen"/*.cpp "$here/test_midifx.cpp" -o "$out"
"$out"
