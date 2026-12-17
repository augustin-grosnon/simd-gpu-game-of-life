#!/usr/bin/env bash

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cmake -S "$PROJECT_ROOT" --preset release
cmake --build "$PROJECT_ROOT/build/release" --target game-of-life

"$PROJECT_ROOT/build/release/viewer/game-of-life" "$@"
