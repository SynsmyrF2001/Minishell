#!/bin/bash
set -euo pipefail

SHELL_BIN="$(dirname "$0")/../minishell"
PASS=0
FAIL=0

run_test() {
    local name="$1"
    local input="$2"
    local expected="$3"
    local actual
    # Prompt goes to stderr; capture only stdout.
    actual=$(printf '%s\n' "$input" | "$SHELL_BIN" 2>/dev/null) || true
    if [ "$actual" = "$expected" ]; then
        echo "PASS: $name"
        PASS=$((PASS + 1))
    else
        echo "FAIL: $name"
        printf '  expected: |%s|\n' "$expected"
        printf '  actual:   |%s|\n' "$actual"
        FAIL=$((FAIL + 1))
    fi
}

TESTS_DIR="$(dirname "$0")"
# shellcheck source=tests/test_builtins.sh
source "$TESTS_DIR/test_builtins.sh"
# shellcheck source=tests/test_pipes.sh
source "$TESTS_DIR/test_pipes.sh"
# shellcheck source=tests/test_redirection.sh
source "$TESTS_DIR/test_redirection.sh"
# shellcheck source=tests/test_stress.sh
source "$TESTS_DIR/test_stress.sh"

echo ""
echo "Results: $PASS passed, $FAIL failed"

[ "$FAIL" -eq 0 ]
