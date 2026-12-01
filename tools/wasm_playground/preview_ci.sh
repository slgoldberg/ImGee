#!/usr/bin/env bash
# ============================================================================
# preview_ci.sh -- Download and locally serve the CI-built WASM Playground
# ----------------------------------------------------------------------------
# Downloads the `imgee-wasm-playground` artifact from GitHub Actions (default:
# latest successful `ci.yml` run on `dev`) into a temporary directory and serves
# it on http://localhost:<port>/ via Python's built-in HTTP server -- zero local
# Emscripten installation required.
#
# Usage:
#   ./tools/wasm_playground/preview_ci.sh              # latest green dev run, port 8765
#   ./tools/wasm_playground/preview_ci.sh 46584940525  # specific CI run ID, port 8765
#   ./tools/wasm_playground/preview_ci.sh latest 9000  # latest green dev run, port 9000
# ============================================================================

set -euo pipefail

RUN_ID="${1:-latest}"
PORT="${2:-8765}"

if ! command -v gh >/dev/null 2>&1; then
    echo "[ERROR] GitHub CLI ('gh') is required. Install it via Homebrew: brew install gh" >&2
    exit 1
fi
if ! command -v python3 >/dev/null 2>&1; then
    echo "[ERROR] python3 is required to serve the downloaded WASM bundle." >&2
    exit 1
fi

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/../.." && pwd)"
cd "${REPO_ROOT}"

if [ -z "${RUN_ID}" ] || [ "${RUN_ID}" = "latest" ]; then
    echo "[ImGee WASM Preview] Looking up latest successful CI run on 'dev'..."
    RUN_ID="$(gh run list --workflow ci.yml --branch dev --status success --limit 1 --json databaseId --jq '.[0].databaseId')"
    if [ -z "${RUN_ID}" ] || [ "${RUN_ID}" = "null" ]; then
        echo "[ERROR] No successful 'ci.yml' run found on branch 'dev'." >&2
        exit 1
    fi
fi

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/imgee-wasm-preview.XXXXXX")"
trap 'rm -rf "${TMP_DIR}"' EXIT

echo "[ImGee WASM Preview] Downloading 'imgee-wasm-playground' from run ${RUN_ID}..."
gh run download "${RUN_ID}" -n imgee-wasm-playground -D "${TMP_DIR}"

echo ""
echo "[ImGee WASM Preview] Serving run ${RUN_ID} at:"
echo "  http://localhost:${PORT}/"
echo "  Deep-link examples: http://localhost:${PORT}/?tab=2&theme=dark  |  ?tab=1&theme=light"
echo "  Press Ctrl+C to stop and clean up temporary files."
echo ""

python3 -m http.server "${PORT}" --bind 127.0.0.1 --directory "${TMP_DIR}"
