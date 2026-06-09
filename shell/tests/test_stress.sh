#!/bin/bash
# Stress and edge-case tests.  Sourced by run_tests.sh.

STRESS_TMP="/tmp/msh_stress_$$.txt"
STRESS_TMP2="/tmp/msh_stress2_$$.txt"
trap 'rm -f "$STRESS_TMP" "$STRESS_TMP2"' EXIT

# --- Longer pipelines ----------------------------------------------------------

run_test "four-command pipeline (tr + sort + head)" \
    'echo "a:b:c:d" | tr ":" "\n" | sort -r | head -2' \
    "d
c"

run_test "five-command pipeline (filter + sort + head)" \
    'echo "a:b:c:d:e" | tr ":" "\n" | grep -v b | sort -r | head -2' \
    "e
d"

run_test "pipeline result fed into cut" \
    'echo "name:age:city" | tr ":" "\n" | head -2 | tail -1' \
    "age"

# --- Quoted strings ------------------------------------------------------------

run_test "double-quoted string preserves internal spaces" \
    'echo "hello world"' \
    "hello world"

run_test "single-quoted string preserves internal spaces" \
    "echo 'hello world'" \
    "hello world"

run_test "quoted string piped through tr" \
    'echo "hello world" | tr a-z A-Z' \
    "HELLO WORLD"

run_test "multiple quoted arguments" \
    'echo "foo bar" "baz qux"' \
    "foo bar baz qux"

# --- Many arguments ------------------------------------------------------------

run_test "echo with ten arguments" \
    "echo a b c d e f g h i j" \
    "a b c d e f g h i j"

run_test "echo with ten arguments piped through wc -w" \
    'echo a b c d e f g h i j | tr " " "\n" | grep -c .' \
    "10"

# --- Error handling and robustness ---------------------------------------------

run_test "cd to nonexistent directory prints error, no crash" \
    "cd /no_such_path_xyz_abc" \
    ""

run_test "unknown command does not crash the shell" \
    "no_such_command_xyz_abc" \
    ""

run_test "two unknown commands in sequence do not crash" \
    "no_such_command_xyz_abc
another_missing_command_xyz" \
    ""

run_test "empty-output command piped to echo" \
    "true | echo after" \
    "after"

run_test "multiple empty-output commands in pipeline" \
    "true | true | true | echo end" \
    "end"

# --- I/O redirection edge cases ------------------------------------------------

run_test "three consecutive appends then cat" \
    "echo line1 > $STRESS_TMP
echo line2 >> $STRESS_TMP
echo line3 >> $STRESS_TMP
cat $STRESS_TMP" \
    "line1
line2
line3"

run_test "input and output redirection on the same command" \
    "echo hello > $STRESS_TMP
cat < $STRESS_TMP > $STRESS_TMP2
cat $STRESS_TMP2" \
    "hello"

run_test "file redirection overrides pipe on the right side" \
    "echo hello | cat > $STRESS_TMP
cat $STRESS_TMP" \
    "hello"

run_test "file redirection overrides pipe on the left side" \
    "echo hello > $STRESS_TMP
cat < $STRESS_TMP | tr a-z A-Z" \
    "HELLO"

run_test "overwrite truncates previous content" \
    "echo first > $STRESS_TMP
echo second > $STRESS_TMP
cat $STRESS_TMP" \
    "second"

# --- cd + pwd combinations -----------------------------------------------------

run_test "cd then two consecutive pwd calls return same path" \
    "cd /tmp
pwd
pwd" \
    "$TMP_REAL
$TMP_REAL"

run_test "cd - after two directory changes returns to second dir" \
    "cd /tmp
cd /
cd -
pwd" \
    "$TMP_REAL"

# --- Sequences and history -----------------------------------------------------

run_test "five commands then history shows all five" \
    "echo one
echo two
echo three
echo four
echo five
history" \
    "one
two
three
four
five
  1  echo one
  2  echo two
  3  echo three
  4  echo four
  5  echo five
  6  history"
