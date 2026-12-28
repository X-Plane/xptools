#!/usr/bin/env bash
# Shows its input as annotations, as those can be read without a GitHub login and logs cannot. Usage: annotate.sh <notice|error> <title> < text
# GitHub cuts an annotation at 4096 characters and shows 10 of a step, so a long text becomes several, at most 9.
LC_ALL=C awk -v level="$1" -v title="$2" '
	BEGIN { gsub(/%/, "%25", title); gsub(/,/, "%2C", title); gsub(/:/, "%3A", title) }		# a comma would end it
	function show() { if (text != "") { ++n; printf "::%s title=%s%s::%s\n", level, title, (n > 1 ? " (" n ")" : ""), text }; text = ""; size = 0 }
	{
		sub(/\r$/, ""); line = substr($0, 1, 400)
		if (size + length(line) + 1 > 4000) { if (n == 8) line = "(there is more in the log)"; else show() }
		if (done) next
		size += length(line) + 1
		gsub(/%/, "%25", line); text = text (text == "" ? "" : "%0A") line
		if (line == "(there is more in the log)") done = 1
	}
	END { show() }'
