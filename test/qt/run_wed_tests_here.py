#!/usr/bin/env python3
"""Runs WEDQtTest on the screen of whoever is logged in, for CI on the Mac. On Linux use run_wed_tests.py, which has displays of its own.

usage: run_wed_tests_here.py <program> [tests]

A test that hangs, blocks the main thread or crashes ends only itself: this says where it was and starts the program again with the tests after it.
Prints what the program prints, with a FAIL! line for each of these, so run_test.sh can read it. TIME_LIMIT is for all together, in seconds. This
stops a minute earlier, so that run_test.sh doesn't stop it first where there is a timeout.
"""
import glob, json, os, queue, re, shutil, signal, subprocess, sys, tempfile, threading, time

LOOK, STOP = [int(s) for s in os.environ.get("SILENCE", "105,135").split(",")]      # seconds without a line. The program's own limit is 120, and it says more.
RESTARTS = 15
OPTIONS = ["-v1"]               # says which test begins. Behind the tests: the program takes a word behind an option for its value.
if sys.platform == "darwin":
    OPTIONS.append("-nocrashhandler")       # Qt's own calls lldb, which may ask for a password. macOS writes a report anyway.

def say(text):
    sys.stdout.write(text + "\n")
    sys.stdout.flush()

def frames(names):
    """The innermost first, some in each line, as an annotation cuts a line at 400 characters."""
    line = ""
    for name in names[:70]:
        name = name[:120]
        if len(line) + len(name) > 370:
            say("HANG: " + line)
            line = ""
        line += name + " < "
    say("HANG: " + line)

def look(at, *args):
    """What it finds is only a help, so nothing in there may end the run."""
    try:
        at(*args)
    except Exception as e:
        say("HANG: can't look where it was: %r" % e)

def stack_of_running():
    """Of the newest process of the program, as WED runs in one of its own. Only the Mac has sample."""
    if not shutil.which("sample"):
        return
    pid = subprocess.run(["pgrep", "-n", "-x", "WEDQtTest"], capture_output=True, text=True).stdout.strip()
    out = tempfile.mktemp()
    for sudo in ([], ["sudo", "-n"]):
        try:
            if pid and subprocess.run(sudo + ["sample", pid, "1", "-file", out], capture_output=True, timeout=60).returncode == 0:
                break
        except subprocess.TimeoutExpired:
            pass
    if not os.path.exists(out):
        say("HANG: sample shows nothing of process " + pid)
        return
    with open(out, encoding="utf-8", errors="replace") as f:
        text = f.read()
    found, depth = [], -1
    for line in text[text.find("main-thread"):].splitlines()[1:]:       # the first branch of each fork is where it was most of the time
        m = re.match(r"^([\s+!:|]*)\d+ (.*?)  \(in ", line)
        if not m or len(m[1]) <= depth:
            break
        depth = len(m[1])
        found.append(m[2])
    frames(found[::-1])

def stack_of_crash(since):
    """From the report that macOS writes, a moment later."""
    if sys.platform != "darwin":
        return
    for _ in range(20):
        new = [f for f in glob.glob(os.path.expanduser("~/Library/Logs/DiagnosticReports/WEDQtTest*.ips")) if os.path.getmtime(f) >= since]
        if new:
            break
        time.sleep(0.5)
    else:
        say("HANG: no crash report")
        return
    with open(max(new, key=os.path.getmtime), encoding="utf-8", errors="replace") as f:
        report = json.loads(f.read().split("\n", 1)[1])             # the first line is JSON of its own
    say("HANG: %s %s" % (report.get("exception"), report.get("asi", "")))
    frames([f.get("symbol", "?") for f in report["threads"][report["faultingThread"]]["frames"]])

def run(program, tests, end):
    """Returns the test that ended the program, None if it came to its end, and its exit code."""
    since = time.time()
    p = subprocess.Popen([program] + tests + OPTIONS, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, preexec_fn=os.setpgrp)
    lines = queue.Queue()
    def read():
        for line in p.stdout:
            lines.put(line.decode("utf-8", "replace").rstrip("\r\n"))
        lines.put(None)
    threading.Thread(target=read, daemon=True).start()
    current, finished, stopped, looked, last = None, False, False, False, time.monotonic()
    while True:
        try:
            line = lines.get(timeout=1)
        except queue.Empty:
            silent = time.monotonic() - last
            if silent > LOOK and not looked:
                looked = True
                say("HANG: %s has said nothing for %d s. The main thread:" % (current, silent))
                look(stack_of_running)
            if silent > STOP or time.monotonic() > end:
                stopped = True
                break
            continue
        if line is None:
            break
        say(line)
        last, looked = time.monotonic(), False
        m = re.match(r"^INFO   : \w+::(\w+)\(.*\) entering", line)
        if m:
            current = m[1]
        finished |= line.startswith("********* Finished testing")
        if time.monotonic() > end:
            stopped = True
            break
    if stopped:
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    code = p.wait()
    if finished and not stopped:
        return None, code
    if time.monotonic() > end:
        say("FAIL!  : the time limit has come in %s()" % current)
    elif stopped:
        say("FAIL!  : %s() %s" % (current, "is over, but the program doesn't end" if finished else "blocks the main thread"))
    else:
        say("FAIL!  : %s() ended the program, exit code %d" % (current, code))
        look(stack_of_crash, since)
    return current, code or 1

def main():
    program, wanted = os.path.abspath(sys.argv[1]), sys.argv[2:]
    end = time.monotonic() + float(os.environ.get("TIME_LIMIT", 3000)) - 60
    all_tests = subprocess.run([program, "--list"], capture_output=True, text=True, check=True).stdout.split()
    unknown = [t for t in wanted if t not in [a.split("::")[1] for a in all_tests]]
    if unknown:
        sys.exit("FAIL!  : no test has the name " + ", ".join(unknown))
    bad, starts = False, 0
    for tests in ("WEDTests", "RunningWEDTests"):                   # in processes of their own
        todo = [t.split("::")[1] for t in all_tests if t.startswith(tests + "::")]
        todo = [t for t in todo if not wanted or t in wanted]
        while todo:
            starts += 1
            culprit, code = run(program, todo, end)
            bad |= code != 0
            if culprit in (None, "cleanupTestCase", todo[-1]):      # it ran them all
                break
            stuck = culprit not in todo                             # in initTestCase, so it would be again
            if not stuck:
                todo = todo[todo.index(culprit) + 1:]
            if stuck or time.monotonic() > end or starts > RESTARTS:
                say("FAIL!  : NOT RUN: the %d tests after %s()" % (len(todo), culprit))
                break
    return 1 if bad else 0

if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.exit(main())
