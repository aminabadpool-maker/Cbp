#!/usr/bin/env bash
set -euo pipefail

REPO_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_DIR"

TMP_WORK="$(mktemp -d)"
cleanup() {
    rm -rf "$TMP_WORK"
    rm -f "$REPO_DIR/cbp" "$REPO_DIR/cbp_asan" "$REPO_DIR/cbp_test"
}
trap cleanup EXIT

make test
make asan
BIN="$REPO_DIR/cbp_asan"
# libcurl's TLS dependencies may retain process-lifetime allocations under LSan.
export ASAN_OPTIONS="${ASAN_OPTIONS:+$ASAN_OPTIONS:}detect_leaks=0"

# 1. --help / -h
"$BIN" --help 2>&1 | grep "Usage:" >/dev/null
"$BIN" -h 2>&1 | grep "Usage:" >/dev/null

# 2. Missing file with -f
set +e
missing_out="$("$BIN" -f "$TMP_WORK/does_not_exist.txt" 2>&1)"
missing_rc=$?
set -e
[ "$missing_rc" -ne 0 ]
echo "$missing_out" | grep -qiE "failed to read|error|usage"

# 3. Valid -f without GEMINI_API_KEY
PROMPT_FILE="$TMP_WORK/prompt.txt"
printf "Summarize this file in one line.\n" > "$PROMPT_FILE"
set +e
no_key_out="$(env -u GEMINI_API_KEY "$BIN" -f "$PROMPT_FILE" 2>&1)"
no_key_rc=$?
set -e
[ "$no_key_rc" -ne 0 ]
echo "$no_key_out" | grep -q "GEMINI_API_KEY"

# 4. Piped stdin with dummy key (reaches HTTP layer cleanly)
set +e
stdin_out="$(printf "Hello from piped stdin\n" | env GEMINI_API_KEY="AIzaInvalidKeyForTest" "$BIN" 2>&1)"
stdin_rc=$?
set -e
[ "$stdin_rc" -ne 0 ]
echo "$stdin_out" | grep -qE "HTTP 403|Sending request to Gemini API|Error:"

# 5. Empty stdin with dummy key
set +e
empty_stdin_out="$(: | env GEMINI_API_KEY="AIzaInvalidKeyForTest" "$BIN" 2>&1)"
empty_stdin_rc=$?
set -e
[ "$empty_stdin_rc" -ne 0 ]
echo "$empty_stdin_out" | grep -qiE "empty|usage"

# 6. Empty file with -f should fail cleanly (non-zero)
EMPTY_FILE="$TMP_WORK/empty.txt"
: > "$EMPTY_FILE"
set +e
empty_file_out="$(env GEMINI_API_KEY="AIzaInvalidKeyForTest" "$BIN" -f "$EMPTY_FILE" 2>&1)"
empty_file_rc=$?
set -e
[ "$empty_file_rc" -ne 0 ]
echo "$empty_file_out" | grep -qiE "empty|usage|error"

# 7. Invalid flag should fail cleanly (non-zero)
set +e
bad_flag_out="$("$BIN" --definitely-invalid-flag 2>&1)"
bad_flag_rc=$?
set -e
[ "$bad_flag_rc" -ne 0 ]
echo "$bad_flag_out" | grep -qiE "unknown|invalid|unrecognized|usage|error"

echo "[OK] CLI integration checks passed."
