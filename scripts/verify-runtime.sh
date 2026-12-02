#!/usr/bin/env bash
# Run the current complete test suite on an authorized Linux host.
set -euo pipefail
export LC_ALL=C

if [[ "$(uname -s)" != Linux ]]; then
    echo "Run this checkpoint on Linux." >&2
    exit 2
fi

root="$(cd -- "$(dirname -- "$0")/.." && pwd -P)"
cd -- "$root"
if [[ -L build ]]; then
    echo "The project build directory must not be a symlink." >&2
    exit 2
fi
mkdir -p -- build
session="$(mktemp -d "$root/build/runtime-check.XXXXXXXX")"
echo "Checkpoint logs and clean build trees: $session"

status=0
for preset in linux-debug linux-release; do
    tree="$session/$preset"
    if ! cmake --preset "$preset" -B "$tree" -DBUILD_TESTING=ON 2>&1 |
        tee "$session/$preset-configure.log"; then
        status=1
        continue
    fi
    if ! cmake --build "$tree" 2>&1 | tee "$session/$preset-build.log"; then
        status=1
        continue
    fi
    log="$session/$preset-ctest.log"
    if ! ctest --preset "$preset" --test-dir "$tree" --verbose --output-on-failure 2>&1 |
        tee "$log"; then
        status=1
        continue
    fi
    if grep -Eiq '\*\*\*(Skipped|Not Run)|\(Skipped\)|\(Not Run\)' "$log"; then
        echo "$preset has skipped tests. The checkpoint is incomplete." >&2
        status=1
    fi
done

exit "$status"
