#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${BUILD_DIR:-$ROOT/build}"
CC="${CC:-cc}"
CXX="${CXX:-c++}"
JOBS="${JOBS:-$( (nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4) )}"

RUN=1
SANITIZE=""
CLEAN=0
OPT="-O0"
DOCTEST_ARGS=()

usage()
{
    cat <<EOF
usage: tests/build_tests.sh [options] [-- doctest args]

  --no-run        only compile, do not run the tests
  --asan          build with AddressSanitizer + UndefinedBehaviorSanitizer
  --tsan          build with ThreadSanitizer
  --release       build with -O2 instead of -O0
  --clean         remove the build directory first
  -j N            parallel compile jobs (default: $JOBS)
  -h, --help      show this help

environment: CC, CXX, BUILD_DIR, JOBS

examples:
  tests/build_tests.sh
  tests/build_tests.sh --asan
  tests/build_tests.sh -- -ts="atomic save"
  tests/build_tests.sh --no-run && build/rein_tests -tc="*include*"
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
    --no-run) RUN=0 ;;
    --asan) SANITIZE="address,undefined" ;;
    --tsan) SANITIZE="thread" ;;
    --release) OPT="-O2" ;;
    --clean) CLEAN=1 ;;
    -j) shift; JOBS="$1" ;;
    -h | --help) usage; exit 0 ;;
    --) shift; DOCTEST_ARGS=("$@"); break ;;
    *) echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

if [ -n "$SANITIZE" ]; then
    BUILD="$BUILD-${SANITIZE%%,*}"
fi

[ "$CLEAN" = 1 ] && rm -rf "$BUILD"
mkdir -p "$BUILD"

CFLAGS=(-std=c11 -g "$OPT" -Wall -Wextra)
CXXFLAGS=(-std=c++17 -g "$OPT" -Wall -Wextra -pthread -DREIN_TEST_DIR="\"$ROOT/tests\"")
LDFLAGS=(-pthread)

if [ -n "$SANITIZE" ]; then
    CFLAGS+=("-fsanitize=$SANITIZE" -fno-omit-frame-pointer)
    CXXFLAGS+=("-fsanitize=$SANITIZE" -fno-omit-frame-pointer)
    LDFLAGS+=("-fsanitize=$SANITIZE")
fi

DEPS=("$ROOT/rein.h" "$ROOT/tests/doctest.h" "$ROOT/tests/test_util.h")
FLAGS_STAMP="$BUILD/.flags"
CURRENT_FLAGS="$CC $CXX ${CFLAGS[*]} ${CXXFLAGS[*]}"
if [ ! -f "$FLAGS_STAMP" ] || [ "$(cat "$FLAGS_STAMP")" != "$CURRENT_FLAGS" ]; then
    rm -f "$BUILD"/*.o
    echo "$CURRENT_FLAGS" >"$FLAGS_STAMP"
fi

needs_build()
{
    local src="$1" obj="$2"
    [ ! -f "$obj" ] && return 0
    [ "$src" -nt "$obj" ] && return 0
    for d in "${DEPS[@]}"; do
        [ "$d" -nt "$obj" ] && return 0
    done
    return 1
}

PIDS=()
FAILED=0
OBJS=()

wait_for_slot()
{
    while [ "${#PIDS[@]}" -ge "$JOBS" ]; do
        if ! wait "${PIDS[0]}"; then FAILED=1; fi
        PIDS=("${PIDS[@]:1}")
    done
}

IMPL_OBJ="$BUILD/rein_impl.o"
OBJS+=("$IMPL_OBJ")
if needs_build "$ROOT/tests/rein_impl.c" "$IMPL_OBJ"; then
    echo "[cc ] tests/rein_impl.c"
    "$CC" "${CFLAGS[@]}" -c "$ROOT/tests/rein_impl.c" -o "$IMPL_OBJ"
fi

for src in "$ROOT"/tests/test_*.cxx; do
    name="$(basename "${src%.cxx}")"
    obj="$BUILD/$name.o"
    OBJS+=("$obj")
    if needs_build "$src" "$obj"; then
        wait_for_slot
        echo "[c++] tests/$name.cxx"
        "$CXX" "${CXXFLAGS[@]}" -c "$src" -o "$obj" &
        PIDS+=("$!")
    fi
done

for pid in "${PIDS[@]:-}"; do
    [ -n "$pid" ] && { wait "$pid" || FAILED=1; }
done

if [ "$FAILED" != 0 ]; then
    echo "build failed" >&2
    exit 1
fi

BIN="$BUILD/rein_tests"
echo "[ld ] $BIN"
"$CXX" "${OBJS[@]}" "${LDFLAGS[@]}" -o "$BIN"

if [ "$RUN" = 1 ]; then
    cd "$ROOT"
    exec "$BIN" "${DOCTEST_ARGS[@]}"
fi

echo "built: $BIN"
