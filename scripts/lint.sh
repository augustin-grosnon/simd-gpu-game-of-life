#!/usr/bin/env bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cd "$PROJECT_ROOT"

options=()

if [[ "${1:-}" == "--fix" ]]; then
    options=(-fix '-warnings-as-errors=-*')
fi

cmake --preset lint

run-clang-tidy \
    -quiet \
    -p build/lint \
    -header-filter="^$PROJECT_ROOT/(include|src|viewer|tests)/.*" \
    "${options[@]}" \
    "^$PROJECT_ROOT/(src|viewer|benchmarks|tests)/.*"
