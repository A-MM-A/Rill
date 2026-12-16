#!/bin/sh
# Runs every Rill test. Usage: sh tests/run_tests.sh   (or: make test)
#
#   tests/run/NAME.rill     must compile and run; its output must equal NAME.out
#   tests/errors/NAME.rill  must fail; every line of NAME.err must appear in the error output
#   tests/show_all/NAME.rill   is run with `compile --show-all` (or the options in
#                              NAME.args); every line of NAME.expect must appear in the
#                              output, except lines starting with "!", which must not;
#                              the exit status must be the one in NAME.status (0 if none)
#   NAME.in (optional)      is given to the program as its input

cd "$(dirname "$0")/.." || exit 1

RILL_BUILD_DIR=$(mktemp -d) || exit 1
export RILL_BUILD_DIR
trap 'rm -rf "$RILL_BUILD_DIR"' EXIT
ERRORS="$RILL_BUILD_DIR/stderr.txt"

passed=0
failed=0

pass() { passed=$((passed + 1)); }
fail() {
    failed=$((failed + 1))
    echo "FAIL $1"
    echo "$2" | sed 's/^/     /'
}

input_for() {
    if [ -f "$1.in" ]; then echo "$1.in"; else echo /dev/null; fi
}

for source in tests/run/*.rill; do
    [ -e "$source" ] || continue
    name=${source%.rill}
    actual=$(./rill compile "$source" < "$(input_for "$name")" 2> "$ERRORS")
    status=$?
    expected=$(cat "$name.out" 2>/dev/null)
    if [ $status -ne 0 ]; then
        fail "$source" "exited with status $status:
$(cat "$ERRORS")"
    elif [ "$actual" != "$expected" ]; then
        fail "$source" "output differs (expected first, actual second):
$(printf '%s\n' "$expected" > "$RILL_BUILD_DIR/expected.txt"; printf '%s\n' "$actual" | diff "$RILL_BUILD_DIR/expected.txt" -)"
    else
        pass
    fi

    # The generated C file must also work on its own: compiling it with a plain
    # C compiler (no extra flags) must give the same output as the Rill program.
    c_file="$RILL_BUILD_DIR/$(basename "$name").c"
    standalone="$RILL_BUILD_DIR/standalone"
    if ! ${CC:-cc} -std=c11 -w -o "$standalone" "$c_file" 2> "$ERRORS"; then
        fail "$c_file (on its own)" "did not compile:
$(cat "$ERRORS")"
    elif [ "$("$standalone" < "$(input_for "$name")")" != "$expected" ]; then
        fail "$c_file (on its own)" "output differs from the Rill program"
    else
        pass
    fi
done

for source in tests/errors/*.rill; do
    [ -e "$source" ] || continue
    name=${source%.rill}
    ./rill compile "$source" < "$(input_for "$name")" > /dev/null 2> "$ERRORS"
    status=$?
    if [ $status -eq 0 ]; then
        fail "$source" "expected an error, but it compiled and ran successfully"
        continue
    fi
    missing=""
    while IFS= read -r line || [ -n "$line" ]; do
        [ -z "$line" ] && continue
        grep -qF -- "$line" "$ERRORS" || missing="$missing
  missing: $line"
    done < "$name.err"
    if [ -n "$missing" ]; then
        fail "$source" "error output did not match.$missing
  actual:
$(sed 's/^/    /' "$ERRORS")"
    else
        pass
    fi
done

OUTPUT="$RILL_BUILD_DIR/show_all.txt"
for source in tests/show_all/*.rill; do
    [ -e "$source" ] || continue
    name=${source%.rill}
    options=--show-all
    [ -f "$name.args" ] && options=$(cat "$name.args")
    # $options is unquoted on purpose: NAME.args may hold several options.
    ./rill compile "$source" $options < "$(input_for "$name")" > "$OUTPUT" 2>&1
    status=$?
    expected_status=0
    [ -f "$name.status" ] && expected_status=$(cat "$name.status")
    if [ "$status" -ne "$expected_status" ]; then
        fail "$source" "exited with status $status, expected $expected_status:
$(cat "$OUTPUT")"
        continue
    fi
    missing=""
    while IFS= read -r line || [ -n "$line" ]; do
        [ -z "$line" ] && continue
        case $line in
        !*) grep -qF -- "${line#!}" "$OUTPUT" && missing="$missing
  should not appear: ${line#!}" ;;
        *)  grep -qF -- "$line" "$OUTPUT" || missing="$missing
  missing: $line" ;;
        esac
    done < "$name.expect"
    if [ -n "$missing" ]; then
        fail "$source" "output did not match.$missing"
    else
        pass
    fi
done

echo
echo "$passed passed, $failed failed"
[ $failed -eq 0 ]
