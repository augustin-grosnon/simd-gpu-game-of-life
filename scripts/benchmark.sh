#!/usr/bin/env bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

if [[ $# -ne 1 ]]; then
    echo "Usage: $0 <machine>, with a machine listed in README.md such as laptop" >&2
    exit 1
fi

if grep -qs Discharging /sys/class/power_supply/BAT*/status; then
    echo "Plug in the machine first, the battery limits its speed" >&2
    exit 1
fi

cd "$PROJECT_ROOT"

cmake --preset release -DGAME_OF_LIFE_BUILD_VIEWER=OFF
cmake --build --preset release --target benchmark

mkdir -p benchmarks/results

results="benchmarks/results/$1.csv"

./build/release/benchmark > build/results.csv
mv build/results.csv "$results"

python3 scripts/report.py "$1"
