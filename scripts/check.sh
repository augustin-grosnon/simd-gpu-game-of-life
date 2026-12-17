#!/usr/bin/env bash

set -euo pipefail

SCRIPTS="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

"$SCRIPTS/format.sh" --check
"$SCRIPTS/lint.sh"
"$SCRIPTS/test.sh"
