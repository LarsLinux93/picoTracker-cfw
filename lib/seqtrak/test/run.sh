#!/bin/sh
# Build and run the lib/seqtrak unit tests on a PC (needs g++ or clang++).
set -e
here=$(cd "$(dirname "$0")" && pwd)
lib="$here/.."
out="${TMPDIR:-/tmp}/seqtrak_test_sysex"
${CXX:-g++} -std=c++17 -Wall -Wextra -I "$lib/include" "$lib/sysex.cpp" \
  "$here/test_sysex.cpp" -o "$out"
"$out"
