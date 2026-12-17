#!/bin/sh
# Build and run the lib/modgen unit tests on a PC (needs g++ or clang++).
set -e
here=$(cd "$(dirname "$0")" && pwd)
lib="$here/.."
out="${TMPDIR:-/tmp}/modgen_tests"
${CXX:-g++} -std=c++17 -Wall -Wextra ${CXXFLAGS:-} -I "$lib/include" "$lib"/*.cpp \
  "$here/test_modgen.cpp" -o "$out"
"$out" "$@"
