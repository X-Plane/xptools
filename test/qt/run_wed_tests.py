#!/usr/bin/env python3
"""Runs WEDQtTest in parts, side by side, each on a virtual display of its own (headless.sh), and prints one result for all.

usage: run_wed_tests.py [options] [wayland] [x11] [-- tests]        both systems and all tests if none are named

Exit code 0: each test has run exactly once on each system, and none failed. 1: something failed, or the program is older than its sources.
2: nothing has run.

- No part can use the graphics card: several programs at once have hung its driver. headless.sh hides the card and checks KWin; this checks the
  program, and stops everything if it draws with anything else than Mesa's llvmpipe.
- The program divides the tests itself (TakePart in WEDQtTest.cpp), so a new test needs nothing here. Those that measure time run last, with
  nothing beside them but the other system. There are more parts than run at the same time, so that none of the places is empty for long at the
  end, and WED, which keeps more memory with each document, starts afresh more often.
- A failed test alone, with the graphics card as before: headless.sh wayland build_Release/WEDQtTest nameOfTheTest
"""
import argparse, collections, fcntl, os, re, shutil, signal, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SYSTEMS = ("wayland", "x11")
MEMORY = 1.5        # GB that must be free for each part
RESULT = re.compile(r"^(PASS|FAIL!|XPASS|XFAIL|SKIP|BPASS|BFAIL|QFATAL) *: (\w+::(\w+)\(.*?\))(?=$| )")
AROUND = ("initTestCase", "cleanupTestCase")

class Part:
    def __init__(self, args, system, part):
        self.name, self.system, self.part = system + "-" + part.split("/")[0], system, part
        folder = os.path.join(args.out, self.name)
        os.makedirs(folder)
        self.path = os.path.join(folder, "output.txt")
        program = os.path.join(folder, os.path.basename(args.program))      # WED writes its log beside itself
        try:
            os.link(args.program, program)
        except OSError:                                             # another disk
            shutil.copy2(args.program, program)
        env = dict(os.environ, SOFTWARE="1", TIMEOUT=str(args.timeout), WEDQTTEST_PART=part)
        env.setdefault("LP_NUM_THREADS", str(args.threads))         # else each program and each KWin starts one for each core
        self.start = time.monotonic()
        with open(self.path, "wb") as out:
            self.process = subprocess.Popen([os.path.join(HERE, "headless.sh"), system, program] + args.tests, stdin=subprocess.DEVNULL, stdout=out,
                                            stderr=subprocess.STDOUT, env=env, preexec_fn=lambda: os.nice(10))

    def text(self):
        with open(self.path, encoding="utf-8", errors="replace") as f:
            return f.read()

    def draws_with(self):
        """A line for each class of tests that has begun."""
        return re.findall(r"^(?:I/Qt OpenGL|OPENGL :) .*(?=\n)", self.text(), re.M)

    def read(self):
        """What has run, and in problems what is wrong with this part as a whole."""
        text = self.text()
        self.took = time.monotonic() - self.start
        self.results = []                                           # (kind, name with its row, function)
        self.problems = []
        lines = 0
        for line in text.splitlines():
            m = RESULT.match(line)
            lines += bool(m) and m[1] not in ("XFAIL", "QFATAL")    # those that Qt counts
            if m and not (m[3] in AROUND and m[1] == "PASS"):
                name = line.split(": ", 1)[1] if m[1] == "PASS" else m[2]       # the name of a row can have a ) too
                self.results.append((m[1], name, name.split("(")[0]))
        code = self.process.returncode
        if code == 124:
            self.problems.append("stopped at the time limit")
        elif code:
            self.problems.append("exit code %d" % code)
        part = re.search(r"^PART   : \S+ runs (\d+) of (\d+) tests$", text, re.M)
        self.functions, self.of = (int(part[1]), int(part[2])) if part else (0, None)
        ran = len({f for _, _, f in self.results if f.split("::")[1] not in AROUND})
        if not part:
            self.problems.append("has not started")
        elif ran != self.functions:
            self.problems.append("%d of its %d tests have a result" % (ran, self.functions))
        begun, ended = (len(re.findall(r"^\*+ %s testing of" % w, text, re.M)) for w in ("Start", "Finished"))
        if begun != ended:
            self.problems.append("ended in the middle")
        else:
            totals = sum(int(n) for t in re.findall(r"^Totals: (.*)", text, re.M) for n in re.findall(r"(\d+) (?:passed|failed|skipped|blacklisted)", t))
            if lines != totals:
                self.problems.append("%d results, but Qt counts %d" % (lines, totals))
        passed = collections.Counter(name for kind, name, _ in self.results if kind == "PASS")
        self.problems += ["%s has run %d times" % (name, n) for name, n in passed.items() if n > 1]
        if len(self.draws_with()) < begun:
            self.problems.append("doesn't say what it draws with")

def stop(parts):
    for p in parts:
        if p.process.poll() is None:
            p.process.terminate()                                   # headless.sh then ends what it has started
    for p in parts:
        p.process.wait()

def free_memory():
    with open("/proc/meminfo") as f:
        return int(re.search(r"MemAvailable: *(\d+)", f.read())[1]) / 1e6

def run(args):
    parts = [(s, "%d/%d" % (n, args.parts)) for n in range(1, args.parts + 1) for s in args.systems]
    return run_parts(args, parts, args.jobs) + run_parts(args, [(s, "alone") for s in args.systems], len(args.systems))

def run_parts(args, waiting, jobs):
    running, done = [], []
    try:
        while waiting or running:
            while waiting and len(running) < jobs and (not running or free_memory() > MEMORY + 1):
                running.append(Part(args, *waiting.pop(0)))
            time.sleep(0.3)
            for p in list(running):
                card = [s for s in p.draws_with() if "llvmpipe" not in s]
                if card:
                    stop(running)
                    sys.exit("%s draws with the graphics card, so all were stopped: %s" % (p.name, card[0]))
                if p.process.poll() is None:
                    continue
                running.remove(p)
                done.append(p)
                p.read()
                bad = [r for r in p.results if r[0] not in ("PASS", "SKIP", "XFAIL")]
                print("%-13s %4d s  %3d rows%s" % (p.name, p.took, len({r[1] for r in p.results}), "  FAILED" if bad or p.problems else ""), flush=True)
    finally:
        stop(running)
    return done

def report(args, system, parts):
    """Prints it, and returns whether all is well."""
    kinds = collections.defaultdict(set)                            # a test can fail more than once
    where = collections.defaultdict(set)
    problems = ["%s: %s, see %s" % (p.name, what, p.path) for p in parts for what in p.problems]
    for p in parts:
        for kind, row, function in p.results:
            kinds[row].add(kind)
            if function.split("::")[1] not in AROUND:
                where[function].add(p.name)
        for m in re.finditer(r"^(FAIL!|XPASS|QFATAL).*(\n   .*)*", p.text(), re.M):
            print("%s: %s" % (p.name, m[0]))
    problems += ["%s has run in %s" % (f, " and ".join(sorted(w))) for f, w in where.items() if len(w) > 1]
    all_of = {p.of for p in parts}
    if len(all_of) != 1 or sum(p.functions for p in parts) != next(iter(all_of)):
        problems.append("the parts of %s together don't have all tests" % system)
    if not where:
        problems.append("no test has run on " + system)
    failed = [r for r, k in kinds.items() if k - {"PASS", "SKIP", "XFAIL"}]
    skipped = [r for r, k in kinds.items() if k == {"SKIP"}]
    with open(os.path.join(args.out, system + ".rows"), "w") as f:  # to compare two runs
        f.writelines("%s %s\n" % (r, "failed" if r in failed else "skipped" if r in skipped else "passed") for r in sorted(kinds))
    untested = collections.defaultdict(list)                        # not only skipped, but nobody has looked: do it by hand
    for p in parts:
        for name, why in re.findall(r"^SKIP *: \w+::(\w+\(.*?\)) (NOT TESTED.*)", p.text(), re.M):
            untested[why].append(name)
    for why, names in untested.items():
        print("%s: %s\n    %s" % (system, why, ", ".join(names)))
    for what in problems:
        print("PROBLEM: " + what)
    print("%s: %d passed, %d failed, %d skipped, %d problems" % (system, len(kinds) - len(failed) - len(skipped), len(failed), len(skipped), len(problems)))
    return not failed and not problems

def is_old(program):
    """Whether ninja would build the program anew."""
    try:
        done = subprocess.run(["ninja", "-C", os.path.dirname(program), "-n", os.path.basename(program)], stdin=subprocess.DEVNULL, capture_output=True, text=True)
    except OSError:
        return False
    return done.returncode == 0 and "no work to do" not in done.stdout

def main():
    argv, tests = sys.argv[1:], []
    if "--" in argv:
        argv, tests = argv[:argv.index("--")], argv[argv.index("--") + 1:]
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, usage=argparse.SUPPRESS)
    a.add_argument("systems", nargs="*", metavar="system", help="wayland, x11")
    a.add_argument("--program", default=os.path.join(ROOT, "build_Release", "WEDQtTest"))
    a.add_argument("--parts", type=int, default=24, help="for each system (default %(default)s)")
    a.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 1) - 2), help="how many run at the same time, each uses about one core (default: all but two, %(default)s)")
    a.add_argument("--threads", type=int, default=0, help="that Mesa draws with beside its caller, in each program (default %(default)s)")
    a.add_argument("--timeout", type=int, default=600, help="seconds for each part (default %(default)s)")
    a.add_argument("--out", help="folder for the output (default: WEDQtTest-results beside the program)")
    args = a.parse_args(argv)
    args.tests = tests
    args.systems = list(dict.fromkeys(args.systems)) or list(SYSTEMS)
    args.program = os.path.abspath(args.program)
    if set(args.systems) - set(SYSTEMS) or args.parts < 1 or args.jobs < 1:
        a.error("systems are wayland and x11, and parts and jobs at least 1")
    if not os.access(args.program, os.X_OK):
        a.error("no program " + args.program)
    args.out = os.path.abspath(args.out or os.path.join(os.path.dirname(args.program), "WEDQtTest-results"))
    os.makedirs(args.out, exist_ok=True)

    lock = open("/tmp/run_wed_tests-%d.lock" % os.getuid(), "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        a.error("another run is going on")
    for name in os.listdir(args.out):
        path = os.path.join(args.out, name)
        if re.fullmatch(r"(wayland|x11)-(\d+|alone)", name):
            shutil.rmtree(path)
        elif re.fullmatch(r"(wayland|x11)\.rows", name):
            os.remove(path)
    for s in (signal.SIGTERM, signal.SIGINT):
        signal.signal(s, lambda *_: sys.exit("stopped"))
    old = is_old(args.program)

    start = time.monotonic()
    parts = run(args)
    print()
    good = [report(args, s, [p for p in parts if p.system == s]) for s in args.systems]
    if old:
        print("PROBLEM: a source is newer than the program, so this says nothing about it. Build it first: cmake --build %s --target %s" % os.path.split(args.program))
    good.append(not old)
    print("%s in %d s, %d parts for each system, %d at the same time. Output in %s" % ("All is well" if all(good) else "FAILED", time.monotonic() - start, args.parts,
          args.jobs, args.out))
    return 0 if all(good) else 1

if __name__ == "__main__":
    sys.exit(main())
