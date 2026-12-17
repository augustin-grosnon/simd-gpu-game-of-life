#!/usr/bin/env bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cd "$PROJECT_ROOT"

options=(-i)

if [[ "${1:-}" == "--check" ]]; then
    options=(--dry-run --Werror)
fi

find include src viewer benchmarks tests -type f \( -name '*.cpp' -o -name '*.hpp' \) -print0 |
    xargs -0 clang-format "${options[@]}"
