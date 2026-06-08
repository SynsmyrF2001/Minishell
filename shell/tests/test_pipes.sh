#!/bin/bash
# Pipe tests.  Sourced by run_tests.sh.

run_test "echo hello | cat" \
    "echo hello | cat" \
    "hello"

run_test "two-command pipe with cut" \
    "echo hello world | cut -d' ' -f1" \
    "hello"

run_test "three-command pipeline (sort -r)" \
    "echo a:b:c | tr ':' '\n' | sort -r" \
    "c
b
a"

run_test "true | echo done — left produces no output" \
    "true | echo done" \
    "done"
