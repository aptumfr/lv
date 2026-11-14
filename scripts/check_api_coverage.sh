#!/bin/bash
# Report the generator's complete public-header inventory, including unhandled families.
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -n "${LVGL_DIR:-}" ]; then
    exec python3 "$SCRIPT_DIR/gen_wrappers.py" --lvgl-src "$LVGL_DIR/include/lvgl" --report "$@"
fi
exec python3 "$SCRIPT_DIR/gen_wrappers.py" --report "$@"
