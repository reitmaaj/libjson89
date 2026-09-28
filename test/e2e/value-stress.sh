#!/bin/sh -eu
# value-stress.sh - deep-destruction safety under a small process stack.
#
# Releasing a value chain nested to JSON89_MAX_DEPTH must not recurse on the
# C call stack: the same release that succeeds with a default stack must also
# succeed with a deliberately small one. This catches accidental recursive
# destruction that ordinary tests would miss.

cli=$1
build_dir=$(dirname "$cli")
stress="$build_dir/test_owned_stress"

if [ ! -x "$stress" ]; then
    echo "value-stress: $stress missing (run unit tests first)" >&2
    exit 1
fi

# 256 KiB: plenty for startup and the bounded conversion loop, far too
# little for 10000 recursive destruction frames.
(
    # shellcheck disable=SC3045
    ulimit -s 256
    "$stress" deep-release
)

echo "value-stress: ok"
