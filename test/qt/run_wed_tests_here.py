#!/usr/bin/env python3
"""Runs WEDQtTest on the display that is there, for CI and on Windows. By hand on Linux use run_wed_tests.py, which has displays of its own.

usage: run_wed_tests_here.py <program> [tests]

A test that hangs, blocks the main thread or crashes ends only itself: this says where it was and starts the program again with the rows and the
tests after it. A test in which three rows do that loses its other rows.
Prints what the program prints except for its SPENT lines, with one FAIL! line for each of these, so run_test.sh can read and count them. TIME_LIMIT is for all together, in seconds. This
stops a minute earlier, so that run_test.sh doesn't stop it first where there is a timeout.

On Windows the tests run in parts (TakePart in WEDQtTest.cpp), JOBS of PARTS at the same time, each on a desktop of its own that nobody sees. What a part prints
comes when it is over. All desktops have the same clipboard, so the tests that use it are all in the first part; the user's is overwritten. The part "alone" comes last.
"""
import collections, concurrent.futures, glob, json, os, queue, re, shutil, signal, subprocess, sys, tempfile, threading, time

WINDOWS = sys.platform == "win32"
if WINDOWS:
    import windows_desktop

LOOK, STOP = [int(s) for s in os.environ.get("SILENCE", "105,135").split(",")]      # seconds without a line. The program's own limit is 120, and it says more.
RESTARTS = 15
OPTIONS = ["-v1"]               # says which test begins. Behind the tests: the program takes a word behind an option for its value.
if sys.platform == "darwin":
    OPTIONS.append("-nocrashhandler")       # Qt's own calls lldb, which may ask for a password. The program says itself where it was.

interrupted = threading.Event()     # Ctrl+C, for the threads of the parts
here = threading.local()        # for the thread of a part: its desktop, and what it has said

def say(text):
    if hasattr(here, "said"):
        here.said.append(text)
        return
    sys.stdout.write(text + "\n")
    sys.stdout.flush()

class Sums:
    """Seconds and how often, by name, of all starts of the program and all parts"""
    def __init__(self):
        self.all, self.lock = collections.defaultdict(lambda: [0.0, 0]), threading.Lock()
    def add(self, name, seconds, times):
        with self.lock:
            self.all[name][0] += seconds
            self.all[name][1] += times
    def show(self, what, count=None):
        for name, (seconds, times) in sorted(self.all.items(), key=lambda s: -s[1][0])[:count]:
            say("SUM    : %7.1f s in %4d %s %s" % (seconds, times, what, name))

tests_took, helpers_took = Sums(), Sums()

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
    """Of the newest process of the program, as WED runs in one of its own. With sample, which only the Mac has."""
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

def stack_of_crash(since, said):
    """What the program has said itself, else from the report that macOS writes for some crashes, a moment later."""
    if sys.platform != "darwin":
        return
    if said:
        frames(subprocess.run(["c++filt"], input="\n".join(said), capture_output=True, text=True, timeout=60).stdout.splitlines())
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

def ask(program, *args, part=None):
    """The lines that the program answers. It runs no test for this."""
    try:
        limit = 20 if "-datatags" in args else 120          # that is asked in the last minute too, so less than that. --list is the first start of the program, and the Mac checks it then
        p, kill = start([program] + list(args), part)
        timer = threading.Timer(limit, kill)
        timer.start()
        answer = p.stdout.read()
        code = p.wait()
        timer.cancel()
        if code:
            raise subprocess.CalledProcessError(code, args)
        return answer.decode("utf-8", "surrogateescape").splitlines()
    except (OSError, subprocess.SubprocessError) as e:
        say("FAIL!  : the program doesn't answer %s: %s" % (" ".join(args), e))
        return []

def tests_of(program, part=None):
    """As [class, name]"""
    return [line.split("::") for line in ask(program, "--list", part=part) if re.fullmatch(r"\w+::\w+", line)]

def start(args, part=None):
    """The program and what ends it with all that it has started. part: only for --list, as else the names say what runs."""
    env = dict(os.environ, WEDQTTEST_SAY_ROWS="1")
    env.pop("WEDQTTEST_PART", None)
    if part:
        env["WEDQTTEST_PART"] = part
    if WINDOWS:
        p = windows_desktop.Program(args, env, getattr(here, "desktop", None))
        return p, p.kill
    p = subprocess.Popen(args, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, preexec_fn=os.setpgrp, env=env)
    def kill():
        try:
            os.killpg(p.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    return p, kill

def run(program, tests, end):
    """Returns the test and the row that ended the program, None if it came to its end, and its exit code."""
    since = time.time()
    p, kill = start([program] + tests + OPTIONS)
    lines = queue.Queue()
    def read():
        for line in p.stdout:
            lines.put(line.decode("utf-8", "surrogateescape").rstrip("\r\n"))
        lines.put(None)
    threading.Thread(target=read, daemon=True).start()
    entered, crashed_at = set(), []
    test, row, finished, crashed, failed, told, stopped, looked, last = None, "", False, False, False, False, False, False, time.monotonic()
    whole, began, rows = "", last, 0
    def add_up():
        """What came since the last call belongs to this test, also if it ended the program."""
        nonlocal began, rows
        now = time.monotonic()
        if test:
            tests_took.add(whole, now - began, rows)
        began, rows = now, 0
    current = lambda: "%s(%s)" % (test, row) if test else "the start of the program, before the first test,"
    while True:
        try:
            line = lines.get(timeout=1)
        except queue.Empty:
            silent = time.monotonic() - last
            if silent > LOOK and not looked:
                looked = True
                can_look = shutil.which("sample")
                say("HANG: %s has said nothing for %d s.%s" % (current(), silent, " The main thread:" if can_look else ""))
                if can_look:
                    look(stack_of_running)
            if silent > STOP or time.monotonic() > end or interrupted.is_set():
                stopped = True
                break
            continue
        if line is None:
            break
        last, looked = time.monotonic(), False
        m = re.fullmatch(r"SPENT  : (\w+) (\d+) (\d+\.\d+)", line)
        if m:
            helpers_took.add(m[1], float(m[3]) / 1000, int(m[2]))
            continue
        say(line)
        m = re.match(r"^INFO   : \w+::(\w+)\(.*\) entering", line)
        if m:
            add_up()
            test, row, whole = m[1], "", line[9:].split("(")[0]
            entered.add(test)
        elif line.startswith("ROW    : "):
            add_up()
            row, rows = line[9:], 1
        finished |= line.startswith("********* Finished testing")
        crashed |= line.startswith("CRASHED: ")
        m = re.match(r"\d+ +\S+ +0x[0-9a-f]+ (.*) \+ \d+$", line)
        if m and crashed:
            crashed_at.append(m[1])
        failed |= line.startswith("FAIL!")
        told |= line.startswith("FAIL!") and " takes longer than " in line      # the program's own limit, which ends it
        if time.monotonic() > end or interrupted.is_set():
            stopped = True
            break
    if stopped:
        kill()
    code = p.wait()
    add_up()
    if finished and not stopped:
        if crashed or code < 0 or code > 255 or code and not failed:
            say("FAIL!  : the program crashed after its last test, exit code %d" % code)
            look(stack_of_crash, since, crashed_at)
        missing = [t for t in tests if t.split(":")[0] not in entered]
        if missing:
            say("FAIL!  : NOT RUN, and the program doesn't say so: " + ", ".join(missing))
            code = code or 1
        return None, code
    if interrupted.is_set():
        say("FAIL!  : interrupted in %s" % current())
    elif time.monotonic() > end:
        say("FAIL!  : the time limit has come in %s" % current())
    elif stopped:
        say("FAIL!  : %s %s" % (current(), "is over, but the program doesn't end" if finished else "blocks the main thread"))
    else:
        say("%s%s ended the program, exit code %d" % ("HANG: " if told else "FAIL!  : ", current(), code))
        if not told:
            look(stack_of_crash, since, crashed_at)
    return (test, row), code or 1

def rows_after(program, tests, test, row):
    """The other rows as names for QTest. None if they aren't known."""
    start = "%s %s " % (tests, test)
    rows = [line[len(start):] for line in ask(program, test, "-datatags") if line.startswith(start)]
    return ["%s:%s" % (test, r) for r in rows[rows.index(row) + 1:]] if row in rows else None

def run_all(program, all_tests, end):
    """These tests, as [class, name], and whether all is well."""
    bad, starts = False, 0
    for tests in ("WEDTests", "RunningWEDTests"):                   # in processes of their own
        todo = [name for c, name in all_tests if c == tests]
        ended_by = []
        while todo:
            starts += 1
            culprit, code = run(program, todo, end)
            bad |= code != 0
            if not culprit or culprit[0] == "cleanupTestCase":      # it ran them all
                break
            test, row = culprit
            at = next((n for n, name in enumerate(todo) if name == test or name == "%s:%s" % (test, row)), None)
            if at is None:                                          # before the first test, or in initTestCase, so it would be there again
                say("FAIL!  : NOT RUN: all %d tests" % len(todo))
                break
            ended_by.append(test)
            rows = None if not row else [] if ":" in todo[at] else rows_after(program, tests, test, row)
            if row and rows is None:
                say("FAIL!  : NOT RUN: the other rows of %s(), as they aren't known" % test)
            todo = (rows or []) + todo[at + 1:]
            if ended_by.count(test) == 3:
                rows = [name for name in todo if name.startswith(test + ":")]
                if rows:
                    say("FAIL!  : NOT RUN: %d more rows of %s()" % (len(rows), test))
                todo = todo[len(rows):]
            if todo and (time.monotonic() > end or starts > RESTARTS or interrupted.is_set()):
                say("FAIL!  : NOT RUN: %s and what is after it, %d in all" % (todo[0], len(todo)))
                break
    return not bad

def run_part(program, name, tests, end):
    """In a thread of its own. Returns whether all is well, and prints what the part has said."""
    began, here.said, good = time.monotonic(), [], False
    try:
        here.desktop = windows_desktop.Desktop("WEDQtTest-" + name)
        folder = tempfile.mkdtemp(prefix="WEDQtTest-", dir=os.path.dirname(program))        # WED writes its log beside itself
        try:
            for f in [program] + glob.glob(os.path.join(glob.escape(os.path.dirname(program)), "*.dll")):
                os.link(f, os.path.join(folder, os.path.basename(f)))
            good = run_all(os.path.join(folder, os.path.basename(program)), tests, end)
        finally:
            for _ in range(50):                                     # a program that was killed is still there for a moment
                shutil.rmtree(folder, ignore_errors=True)
                if not os.path.exists(folder):
                    break
                time.sleep(0.1)
        here.desktop.close()
    except Exception as e:
        say("FAIL!  : part %s: %r" % (name, e))
        good = False
    with printing:
        said = here.__dict__.pop("said")
        say("\n".join(said + ["PART   : %s with %d tests took %d s%s" % (name, len(tests), time.monotonic() - began, "" if good else ", and not all is well")]))
    return good

printing = threading.Lock()

def run_parts(program, all_tests, wanted, end):
    jobs = int(os.environ.get("JOBS", os.cpu_count() or 1))
    count = int(os.environ.get("PARTS", 4 * jobs))                  # more than run at the same time, so that none of the places is empty for long at the end
    os.environ.setdefault("LP_NUM_THREADS", "0")                    # else Mesa starts a thread for each core in each program
    names = ["%d/%d" % (n, count) for n in range(1, count + 1)] + ["alone"]
    parts = {n: [t for t in tests_of(program, part=n) if not wanted or t[1] in wanted] for n in names}
    if sorted(t for p in parts.values() for t in p) != sorted(t for t in all_tests if not wanted or t[1] in wanted):
        say("FAIL!  : the parts together don't have each test once")
        return False
    good = []
    for at_once, some in ((jobs, names[:-1]), (1, names[-1:])):
        with concurrent.futures.ThreadPoolExecutor(at_once) as pool:
            done = [pool.submit(run_part, program, n.replace("/", "of"), parts[n], end) for n in some if parts[n]]
            try:
                while concurrent.futures.wait(done, timeout=1).not_done:        # without a limit Windows doesn't let Ctrl+C through
                    pass
            except KeyboardInterrupt:
                interrupted.set()
                pool.shutdown(cancel_futures=True)
                return False
            good += [d.result() for d in done]
    return all(good)

def main():
    program, wanted = os.path.abspath(sys.argv[1]), sys.argv[2:]
    end = time.monotonic() + float(os.environ.get("TIME_LIMIT", 3000)) - 60
    all_tests = tests_of(program)
    if not all_tests:
        return 1
    unknown = [t for t in wanted if t not in [name for _, name in all_tests]]
    if unknown:
        sys.exit("FAIL!  : no test has the name " + ", ".join(unknown))
    if WINDOWS:
        good = run_parts(program, all_tests, wanted, end)
    else:
        good = run_all(program, [t for t in all_tests if not wanted or t[1] in wanted], end)
    tests_took.show("rows of", 25)
    helpers_took.show("calls of")
    return 0 if good else 1

if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    sys.stdout.reconfigure(encoding="utf-8", errors="surrogateescape")      # what isn't UTF-8 goes through as it is
    sys.exit(main())
