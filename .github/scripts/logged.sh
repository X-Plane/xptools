#!/usr/bin/env bash
# Runs a command; if it fails, repeats its errors and the end of its output as an annotation. Annotations can be
# read without a GitHub login, logs cannot. Usage: logged.sh <title> <command...>
set -uo pipefail
title="$1"; shift
log="$(mktemp)"
"$@" 2>&1 | tee "$log"
status=${PIPESTATUS[0]}
if [[ $status -ne 0 ]]; then
	text="$( { grep -aiE '(error|undefined|unresolved)' "$log" | grep -vaiE 'error\.(c|h|o)|Werror' | head -25; echo '--- end of log ---'; tail -40 "$log"; } | cut -c1-400 | tr -d '\r')"
	text="${text//'%'/%25}"
	echo "::error title=$title (exit $status)::${text//$'\n'/%0A}"
fi
exit $status
