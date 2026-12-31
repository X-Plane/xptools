#!/bin/bash
# Runs a program on a virtual display of its own, so that it can't touch the mouse, keyboard or clipboard of whoever is
# logged in. Prints the program's output and returns its exit code.
#
# usage: headless.sh <wayland|x11> <program> [args]
#
# From the environment:
#   TIMEOUT=600   time limit in seconds; the exit code is then 124. A program that doesn't end by itself then is killed 5 seconds later.
#   SCALE=1.5     display scale: the real one on Wayland, Qt's own (QT_SCALE_FACTOR) on X11
#   SCREENS=2     so many screens, beside each other
#   KEEP=1        don't delete the temporary folder at the end, and print where it is. The program's own temporary files are in its tmp:
#                 the scratch folders of test/mcp and of WEDQtTest, which then also keeps the packages of failed tests, in "failed".
#   SOFTWARE=1    nothing in here can use the graphics card, KWin included. For anything that runs beside something else: several at once have
#                 hung a graphics driver. LIBGL_ALWAYS_SOFTWARE=1 alone isn't enough, KWin still takes the card. Needs bwrap and gdbus.
#                 KWin 6.8 also needs /dev/udmabuf for it, which is for the active session of the seat and the group kvm.
#   POINTER=0     no fake mouse on Wayland; Qt then opens no popups (see fake_pointer.c)
#
# Exit code 125: KWin, the fake mouse, the scale or SOFTWARE failed, so the program did not run.
# Needs kwin_wayland and dbus-run-session, Xwayland for x11, cc and libwayland-client for the fake mouse, and
# kscreen-doctor for SCALE on Wayland.

mode=$1; shift
if [[ $mode != wayland && $mode != x11 ]] || [[ $# -eq 0 ]]; then sed -n 's/^# usage/usage/p' "$0" >&2; exit 2; fi
here=$(cd "$(dirname "$0")" && pwd)
scale=${SCALE:-1}

# Forget the user's own session before anything starts
unset DISPLAY WAYLAND_DISPLAY WAYLAND_SOCKET XAUTHORITY SESSION_MANAGER DBUS_SESSION_BUS_ADDRESS QT_QPA_PLATFORM

d= session=
trap 'if [[ ! $d ]]; then :; elif [[ ${KEEP:-0} != 0 ]]; then echo "headless.sh: kept $d" >&2; else chmod -R u+rwX "$d"; rm -rf "$d"; fi' EXIT		# chmod: a stopped test can leave a folder read-only
trap '[[ ${session:-$!} ]] || exit 125; kill ${session:-$!} 2>/dev/null' HUP INT TERM		# $!: just before session is set
d=$(mktemp -d /tmp/headless.XXXXXX) || exit 125			# short, as the path of a socket has a limit
mkdir -m 700 "$d/run" "$d/config" "$d/cache" "$d/tmp"
touch "$d/out"

# No service files, so no portal or wallet starts in here
cat > "$d/dbus.conf" <<-EOF
	<busconfig>
	  <type>session</type>
	  <listen>unix:dir=$d</listen>
	  <auth>EXTERNAL</auth>
	  <policy context="default"><allow send_destination="*" eavesdrop="true"/><allow eavesdrop="true"/><allow own="*"/></policy>
	</busconfig>
EOF

printf '[Wayland]\nInputMethod=\n' > "$d/config/kwinrc"		# else KWin starts Plasma's keyboard for the screen

# Without its devices nothing can draw with the card. In bwrap the folder of the X sockets has an owner that KWin doesn't trust, so it gets a new one.
# dbus-run-session stays outside: SELinux reports each one that is started in bwrap.
software=()
if [[ ${SOFTWARE:-0} != 0 ]]; then
	software=(bwrap --dev-bind / / --perms 1777 --tmpfs /tmp/.X11-unix)
	for device in /dev/dri /dev/nvidia*; do
		if [[ -d $device ]]; then software+=(--tmpfs "$device"); elif [[ -e $device ]]; then software+=(--dev-bind /dev/null "$device"); fi
	done
	export LIBGL_ALWAYS_SOFTWARE=1
	printf '[KDE]\nAnimationDurationFactor=0\n' > "$d/config/kdeglobals"
fi

pointer=0
kwin=(kwin_wayland --virtual --output-count "${SCREENS:-1}" --no-lockscreen --no-global-shortcuts --socket "wl-$$")
kwin+=(--width "$(awk "BEGIN { print int(1920*$scale) }")" --height "$(awk "BEGIN { print int(1200*$scale) }")")
if [[ $mode == x11 ]]; then
	kwin+=(--xwayland)
else
	pointer=${POINTER:-1}
fi
if [[ $pointer == 1 ]]; then
	cc "$here/fake_pointer.c" -o "$d/fake_pointer" -lwayland-client || exit 125
fi

# What KWin runs. KWin ends when this does.
{
	echo '#!/bin/bash'
	if [[ ${#software[@]} -gt 0 ]]; then
		echo "gdbus call --session --dest org.kde.KWin --object-path /KWin --method org.kde.KWin.supportInformation > $d/drawing 2>&1"
		echo "grep -q 'OpenGL renderer string: llvmpipe' $d/drawing && [[ ! \$(ls /dev/dri 2>/dev/null) ]] || { echo 'KWin does not draw in software'; [[ -r /dev/udmabuf && -w /dev/udmabuf ]] || echo 'Perhaps because it cannot open /dev/udmabuf: see gui-framework.md'; exit; }"
	fi
	if [[ $mode == x11 ]]; then
		echo "unset WAYLAND_DISPLAY; export QT_QPA_PLATFORM=xcb XWINQT_EXPECT_PLATFORM=xcb"
		[[ $scale != 1 ]] && echo "export QT_SCALE_FACTOR=$scale"
	else
		echo "unset DISPLAY; export QT_QPA_PLATFORM=wayland XWINQT_EXPECT_PLATFORM=wayland"
		if [[ $scale != 1 ]]; then			# --scale of KWin only makes a virtual screen larger
			echo "kscreen-doctor output.1.scale.$scale > /dev/null 2>&1; sleep 1"
			echo "NO_COLOR=1 kscreen-doctor -o 2>&1 | sed 's/\x1b\[[0-9;]*m//g' | grep -q 'Scale: $scale\$' || { echo 'no scale $scale'; exit; }"
		fi
	fi
	if [[ $pointer == 1 ]]; then
		echo "$d/fake_pointer > $d/pointer 2>&1 & pointer=\$!"
		echo "for i in {1..100}; do grep -q ready $d/pointer && break; kill -0 \$pointer 2>/dev/null || break; sleep .1; done"
		echo "grep -q ready $d/pointer || exit"
	fi
	echo "TMPDIR=$d/tmp $(printf '%q ' "$@") > $d/out 2>&1"
	echo "echo \$? > $d/status"
	[[ $pointer == 1 ]] && echo 'kill $pointer'
} > "$d/session.sh"
chmod +x "$d/session.sh"

XDG_RUNTIME_DIR=$d/run XDG_CONFIG_HOME=$d/config XDG_CACHE_HOME=$d/cache KWIN_WAYLAND_NO_PERMISSION_CHECKS=1 \
	timeout -k 10 "${TIMEOUT:-600}" dbus-run-session --config-file="$d/dbus.conf" -- "${software[@]}" \
	"${kwin[@]}" --exit-with-session "$d/session.sh" > "$d/kwin" 2>&1 &
session=$!
tail ---disable-inotify -n +1 -f --pid=$session "$d/out" &		# all programs of the user share a small number of these, and some tests need one
wait $session; status=$?
wait

# timeout doesn't wait for a program that ignores its signal. All are in its process group: a few seconds to end, then they must.
for i in {1..50}; do kill -0 -- -$session 2>/dev/null || break; sleep .1; done
kill -KILL -- -$session 2>/dev/null

if [[ -s $d/status ]]; then exit "$(cat "$d/status")"; fi
if [[ $status -eq 124 || $status -eq 137 ]]; then echo "headless.sh: stopped after ${TIMEOUT:-600} seconds" >&2; exit 124; fi
{ echo "headless.sh: the program did not run or did not finish. KWin ended with $status:"; tail -30 "$d/kwin"; cat "$d/pointer" 2>/dev/null; } >&2
exit 125
