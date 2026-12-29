#!/usr/bin/env bash
# Runs a command beside the next steps of a job (Linux only). A later step waits for it, shows all that it prints, annotations too, and ends as it did.
# Usage: background.sh start <name> <command...>, then background.sh wait <name>
set -uo pipefail
base="${RUNNER_TEMP:-/tmp}/background-$2"
case "$1" in
start)
	rm -f "$base".*
	# Not a pipe of this step in there, or the step would not end
	( "${@:3}"; echo $? > "$base.status" ) > "$base.txt" 2>&1 < /dev/null &
	echo $! > "$base.pid" ;;
wait)
	tail -n +1 -f --pid="$(cat "$base.pid")" "$base.txt"
	if [[ ! -s "$base.status" ]]; then echo "::error title=$2::it was ended from outside, so it has no result"; exit 1; fi
	exit "$(cat "$base.status")" ;;
*)
	exit 2 ;;
esac
