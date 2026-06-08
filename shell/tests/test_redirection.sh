#!/bin/bash
# Redirection tests.  Sourced by run_tests.sh.

TMPFILE="/tmp/msh_test_$$.txt"
trap 'rm -f "$TMPFILE"' EXIT

run_test "> creates/truncates file" \
    "echo hello > $TMPFILE
cat $TMPFILE" \
    "hello"

run_test ">> appends to file" \
    "echo hello > $TMPFILE
echo world >> $TMPFILE
cat $TMPFILE" \
    "hello
world"

run_test "< reads from file" \
    "echo hello > $TMPFILE
cat < $TMPFILE" \
    "hello"

# Redirect to nonexistent directory — shell must print an error and not crash.
run_test "redirect to bad path prints error, no crash" \
    "echo hi > /nonexistent_dir/file.txt" \
    ""
