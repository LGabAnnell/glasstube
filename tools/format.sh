#!/bin/sh
# Formats every C++ file with the project's .clang-format. Needs clang-format 17 or newer.
set -e
cd "$(dirname "$0")/.."
find src tests -name '*.cpp' -o -name '*.h' | xargs "${CLANG_FORMAT:-clang-format}" -i
