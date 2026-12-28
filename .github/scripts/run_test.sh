#!/usr/bin/env bash
# Runs a test program and keeps its output in results/. Shows its failures as annotations. Usage: run_test.sh <name> <program>
# From the environment: TIME_LIMIT in seconds
set -uo pipefail
here="$(dirname "$0")"
log="results/test-$1.txt"
timeout "${TIME_LIMIT:-900}" "$2" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}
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
{
	[[ ! $wrong ]] || echo "$wrong"
	# A failure with its values and its place, and where a test hangs
	tr -d '\r' < "$log" | awk '/^(FAIL!|QFATAL|XPASS|HANG:)/ { print; more = 3; next } more > 0 && (/^   / || /failure location$/) { print; --more; next } { more = 0 }'
	if [[ $status -eq 0 ]]; then
		echo "$(lines -c '^PASS') passed"
	else
		echo "--- end of the output ---"; tr -d '\r' < "$log" | tail -8
	fi
	lines '^SCREEN'
	echo "--- $(lines -c '^SKIP') skipped ---"; lines '^SKIP' | sed 's/^SKIP *: //' | cut -c1-200
	echo "--- longest tests ---"
	awk '/^TIME /' "$log" | tr -d '\r' | sort -k3 -n -r | awk 'NR <= 12'
} | "$here/annotate.sh" $level "$1 (exit $status$([[ $status -ne 124 ]] || echo ': the time limit'))"
exit $status
