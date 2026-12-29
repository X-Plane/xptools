#!/usr/bin/env bash
# Runs a test program and keeps its output in results/. Shows its failures as annotations. Usage: run_test.sh <name> <program> [arguments]
# From the environment: TIME_LIMIT in seconds. macOS has no timeout: there only run_wed_tests_here.py looks at it.
# macOS has bash 3.2, too.
set -uo pipefail
here="$(dirname "$0")"
log="results/test-$1.txt"
if command -v timeout > /dev/null; then
	timeout "${TIME_LIMIT:-900}" "${@:2}" 2>&1 | tee "$log"
else
	"${@:2}" 2>&1 | tee "$log"
fi
status=${PIPESTATUS[0]}
export LC_ALL=C		# the tools of macOS refuse what isn't UTF-8, such as half a character
lines() { tr -d '\r' < "$log" | grep -aE "$@"; }
# A program can end with 0 in the middle of its tests, or before the first one
wrong=
if [[ $status -eq 0 ]]; then
	begun=$(lines -c '^\*+ Start testing of ') ended=$(lines -c '^\*+ Finished testing of ')
	if [[ $begun -ne $ended ]]; then wrong="ended in the middle: $begun classes of tests began, $ended came to their end"
	elif [[ $(lines '^PASS' | grep -cvE '::(initTestCase|cleanupTestCase)\(\)$') -eq 0 ]]; then wrong="no test has passed"; fi
	[[ ! $wrong ]] || status=1
fi
level=notice; [[ $status -eq 0 ]] || level=error
others() {
	lines '^SCREEN'
	echo "--- $(lines -c '^SKIP') skipped ---"; lines '^SKIP' | sed 's/^SKIP *: //' | cut -c1-200
	echo "--- longest tests ---"
	awk '/^TIME /' "$log" | tr -d '\r' | sort -k3 -n -r | awk 'NR <= 12'
	local sums=$(lines '^SUM ')
	[[ ! $sums ]] || printf '%s\n' "--- all rows of a test together, and the helpers ---" "$sums"
}
{
	[[ ! $wrong ]] || echo "$wrong"
	if [[ $status -ne 0 ]]; then		# first all names, as there may be no room for everything
		echo "$(lines -c '^PASS') passed, $(lines -c '^FAIL!') failures:"
		lines '^FAIL!' | sed -E 's/^FAIL! *: (RunningWEDTests::)?//; s/\).*/)/' | cut -c1-100 | uniq | tr '\n' ' ' | fold -s -w 390; echo
		echo "--- end of the output ---"; lines -v '^SUM ' | tail -8
		echo "--- failures ---"
	fi
	# A failure with its values and its place, what was open then, and where a test hangs
	tr -d '\r' < "$log" | awk '/^(FAIL!|QFATAL|XPASS|CRASHED:|HANG:|STATE )/ { print; more = 3; next } more > 0 && (/^   / || /failure location$/) { print; --more; next } { more = 0 }' |
		cut -c1-1200 | fold -w 390
	if [[ $status -eq 0 ]]; then echo "$(lines -c '^PASS') passed"; others; fi
} | "$here/annotate.sh" $level "$1 (exit $status$([[ $status -ne 124 ]] || echo ': the time limit'))"
[[ $status -eq 0 ]] || others | "$here/annotate.sh" notice "$1: skipped, times"
exit $status
