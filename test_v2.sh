#!/bin/sh
# POSIX runner. CC selects the recipe compiler, e.g. CC=clang sh test_v2.sh --sanitize
set -eu
src=$(CDPATH='' cd "$(dirname "$0")" && pwd)
CC=${CC:-cc}
export CC
case "${1:-}" in
    --sanitize) set -- -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all ;;
    '') set -- -O2 ;;
    *) echo "Usage: sh test_v2.sh [--sanitize]" >&2; exit 2 ;;
esac
work=$(mktemp -d "${TMPDIR:-/tmp}/sf-v2.XXXXXXXX")
cd "$work"
printf 'Test directory %s\n' "$PWD"
mkdir suite src
"$CC" -std=c11 -Wall -Wextra -Werror "$@" "$src/test_v2.c" -o tests
"$PWD/tests" "$PWD/suite"
cat >recipe.c <<'EOF'
#define SF_BUILD_IMPLEMENTATION
#include "sf_build_v2.h"
int main(int argc, char **argv) {
    return sf_project_main(argc, argv, (SF_Project){.workers=2});
}
EOF
"$CC" -std=c11 "$@" -I"$src" recipe.c -o recipe
printf '%s\n' '#include "config.h"' 'int main(void) { return VALUE; }' >src/main.c
echo '#define VALUE 0' >src/config.h
./recipe plan
test ! -e app
./recipe build -k --group-output
./app
touch -r app app.time
./recipe build -k --group-output
test ! app -nt app.time
touch -r src/config.h config.time
echo '#define VALUE 7' >src/config.h
touch -r config.time src/config.h
./recipe build -k --group-output
status=0
./app || status=$?
test "$status" -eq 7
cp app app.previous
cp .sf-build/app.state state.previous
printf '%s\n' 'extern int missing_symbol(void);' 'int main(void) { return missing_symbol(); }' >src/main.c
if ./recipe build -k --group-output; then
    echo 'Unexpected link success' >&2
    exit 1
fi
cmp app.previous app
cmp state.previous .sf-build/app.state
printf '%s\n' '#include "config.h"' 'int main(void) { return VALUE; }' >src/main.c
./recipe build -k --group-output
status=0
./app || status=$?
test "$status" -eq 7
./recipe clean
test ! -e app
echo 'Passed sf_build_v2.h'
