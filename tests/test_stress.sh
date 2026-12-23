#!/usr/bin/env bash
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

PASS=0
FAIL=0
WARN=0

pass() { echo "[PASS] $1"; PASS=$((PASS + 1)); }
fail() { echo "[FAIL] $1"; FAIL=$((FAIL + 1)); }
warn() { echo "[WARN] $1"; WARN=$((WARN + 1)); }

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/cbp_stress.XXXXXX")"
trap 'chmod -R u+rwx "$TMP_DIR" 2>/dev/null || true; rm -rf "$TMP_DIR"' EXIT

STRICT_FLAGS="-std=c11 -O2 -Isrc -Wall -Wextra -Werror -Wshadow -Wformat=2 -g -fsanitize=address,undefined"

echo "=== 1. Strict build + ASan/UBSan ==="
if gcc $STRICT_FLAGS main.c src/http_curl.c src/json.c src/cli.c src/config.c -o "$TMP_DIR/cbp_stress" -lcurl 2>"$TMP_DIR/build.err"; then
    pass "Strict C11 + Wshadow + Wformat=2 + ASan/UBSan build"
else
    fail "Strict build failed:"
    cat "$TMP_DIR/build.err"
fi

BIN="$TMP_DIR/cbp_stress"
run_expect_fail() {
    local name="$1"
    shift
    local out rc
    out="$(env -i PATH="$PATH" GEMINI_API_KEY="AIzaInvalidKeyForTest" HOME="$TMP_DIR/home" "$@" 2>&1)"
    rc=$?
    if [ "$rc" -ne 0 ] && ! echo "$out" | grep -qE "AddressSanitizer|UndefinedBehaviorSanitizer|runtime error"; then
        pass "$name (rc=$rc)"
    else
        fail "$name (rc=$rc): ${out:0:240}"
    fi
}

mkdir -p "$TMP_DIR/home"

echo "=== 2. CLI & filesystem edge cases ==="
[ -x "$BIN" ] && run_expect_fail "missing -f arg" "$BIN" -f
[ -x "$BIN" ] && run_expect_fail "directory as -f" "$BIN" -f "$TMP_DIR"

UNREADABLE="$TMP_DIR/unreadable.txt"
printf "secret\n" > "$UNREADABLE"
chmod 000 "$UNREADABLE" 2>/dev/null || true
if [ -r "$UNREADABLE" ]; then
    warn "Skipped unreadable file check (running as root or permissive FS)"
elif [ -x "$BIN" ]; then
    run_expect_fail "unreadable -f file" "$BIN" -f "$UNREADABLE"
fi

echo "=== 3. Large, NUL-byte, and long-line inputs ==="
BIG_FILE="$TMP_DIR/big_prompt.txt"
python3 -c 'import sys; sys.stdout.write("A"*2000000 + "\n")' > "$BIG_FILE"
[ -x "$BIN" ] && run_expect_fail "2MB single-line -f input" "$BIN" -f "$BIG_FILE"

NUL_FILE="$TMP_DIR/nul_prompt.bin"
python3 -c 'import sys; sys.stdout.buffer.write(b"hello\x00world\x00tail\n")' > "$NUL_FILE"
[ -x "$BIN" ] && run_expect_fail "NUL-byte stdin" "$BIN" < "$NUL_FILE"

echo "=== 4. Env & config edge cases ==="
if [ -x "$BIN" ]; then
    out="$(env -i PATH="$PATH" GEMINI_API_KEY="  AIzaInvalidKeyForTest\n" HOME="/nonexistent_home_check" "$BIN" --help 2>&1)"
    rc=$?
    if [ "$rc" -eq 0 ] && ! echo "$out" | grep -qE "AddressSanitizer|UndefinedBehaviorSanitizer"; then
        pass "--help with dirty env and missing HOME"
    else
        fail "--help with dirty env failed (rc=$rc)"
    fi
fi

echo "=== 5. Parallel burst (32 concurrent --help / invalid flag) ==="
if [ -x "$BIN" ]; then
    pids=""
    burst_fail=0
    for i in $(seq 1 32); do
        if [ $((i % 2)) -eq 0 ]; then
            "$BIN" --help >"$TMP_DIR/p_$i.out" 2>&1 &
        else
            "$BIN" -Z >"$TMP_DIR/p_$i.out" 2>&1 &
        fi
        pids="$pids $!"
    done
    for pid in $pids; do
        wait "$pid" || true
    done
    if grep -rnE "AddressSanitizer|UndefinedBehaviorSanitizer|SUMMARY:" "$TMP_DIR"/p_*.out >/dev/null 2>&1; then
        fail "Sanitizer issue detected during parallel burst"
    else
        pass "32-way parallel CLI burst without sanitizer faults"
    fi
fi

echo "=== 6. Makefile & repo hygiene ==="
if awk '/^[^[:space:]#].*:/{want=1; next} want && /^[ ]+/{bad=1} {want=0} END{exit bad}' Makefile; then
    pass "Makefile recipes use TAB indentation"
else
    fail "Makefile has space-indented recipe lines"
fi

echo "SUMMARY: PASS=$PASS FAIL=$FAIL WARN=$WARN"
[ "$FAIL" -eq 0 ]
