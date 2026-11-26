#!/bin/sh
# Reports what makes code hard to read: long or tangled functions (lizard), clang-tidy findings,
# unformatted files and em dashes. It only reports; nothing here blocks a build.
#   tools/lint.sh            everything
#   tools/lint.sh quick      without clang-tidy, which takes a few minutes
cd "$(dirname "$0")/.."
status=0

echo "== Functions longer than 60 lines or with a cyclomatic complexity over 15 (lizard)"
lizard src engine/src -l cpp -l kotlin -l python -L 60 -C 15 -w || status=1

echo "== Em dashes (write a comma, colon or full stop instead)"
grep -rn --include='*.cpp' --include='*.h' --include='*.kt' --include='*.py' --include='*.md' "$(printf '\342\200\224')" src tests engine/src docs README.md CONTRIBUTING.md 2>/dev/null && status=1

echo "== Formatting"
find src tests -name '*.cpp' -o -name '*.h' | xargs "${CLANG_FORMAT:-clang-format}" --dry-run --Werror 2>&1 | head -20 | grep . && status=1

if [ "$1" != quick ]; then
    echo "== clang-tidy (needs build/compile_commands.json: cmake -B build)"
    find src -name '*.cpp' | xargs "${CLANG_TIDY:-clang-tidy}" -p build --quiet 2>/dev/null | grep -E 'warning:' || true
fi
exit $status
