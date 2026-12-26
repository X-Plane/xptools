#!/usr/bin/env bash
# Runs a command; if it fails, repeats its errors and the end of its output as annotations. Usage: logged.sh <title> <command...>
set -uo pipefail
title="$1"; shift
log="$(mktemp)"
"$@" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}
if [[ $status -ne 0 ]]; then
	{
		grep -aE -A3 '(FAIL!|HANG:)' "$log" | grep -avE '(PASS   :|^--$)' | head -100		# ctest puts "1: " before each line
		grep -aiE '(error|undefined|unresolved)' "$log" | grep -vaiE 'error\.(c|h|o)|Werror' | head -25
		echo '--- end of log ---'; tail -40 "$log"
	} | "$(dirname "$0")/annotate.sh" error "$title (exit $status)"
fi
exit $status
