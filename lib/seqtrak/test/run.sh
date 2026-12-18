#!/bin/sh
# Build and run the lib/seqtrak unit tests on a PC (needs g++ or clang++).
set -e
here=$(cd "$(dirname "$0")" && pwd)
lib="$here/.."
tmp="${TMPDIR:-/tmp}"
flags="-std=c++17 -Wall -Wextra -I $lib/include ${EXTRA_FLAGS:-}"
${CXX:-g++} $flags "$lib/sysex.cpp" "$here/test_sysex.cpp" \
  -o "$tmp/seqtrak_test_sysex"
"$tmp/seqtrak_test_sysex"
${CXX:-g++} $flags "$lib/sysex.cpp" "$lib/params.cpp" "$lib/params_gen.cpp" "$lib/tables_gen.cpp" \
  "$lib/sound_image.cpp" "$here/test_params.cpp" -o "$tmp/seqtrak_test_params"
"$tmp/seqtrak_test_params"
