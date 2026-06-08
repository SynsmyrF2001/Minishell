#!/bin/bash
# Built-in command tests.  Sourced by run_tests.sh; uses run_test, SHELL_BIN, PASS, FAIL.

TMP_REAL=$(cd /tmp && pwd -P)   # resolves /tmp → /private/tmp on macOS
run_test "cd /tmp then pwd" \
    "cd /tmp
pwd" \
    "$TMP_REAL"

# cd - changes back to the directory before the most recent cd.
# pwd prints the restored directory; no extra print from cd - itself.
PREV_DIR=$(pwd)
run_test "cd - returns to previous dir" \
    "cd /tmp
cd -
pwd" \
    "$PREV_DIR"

run_test "cd with no argument does not crash" \
    "cd" \
    ""

run_test "history shows entered commands" \
    "echo one
echo two
echo three
history" \
    "one
two
three
  1  echo one
  2  echo two
  3  echo three
  4  history"

run_test "exit terminates cleanly" \
    "exit" \
    ""

# Verify exit code is 0.
(printf 'exit\n' | "$SHELL_BIN" 2>/dev/null; echo "exit_code:$?") | grep -q "exit_code:0" && {
    echo "PASS: exit returns code 0"
    PASS=$((PASS + 1))
} || {
    echo "FAIL: exit did not return code 0"
    FAIL=$((FAIL + 1))
}
