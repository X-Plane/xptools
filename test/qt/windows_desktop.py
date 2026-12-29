"""Programs on Windows desktops of their own, for run_wed_tests_here.py. Python's subprocess can't choose the desktop.

Each desktop has its own windows, focus and mouse messages, and nobody sees it. The clipboard is the same for all desktops of a window station. A window station
of its own would have another one, but there no window is ever told to draw itself, and only administrators can make more than one.
"""
import ctypes, msvcrt, os, subprocess, threading
from ctypes import wintypes as w

GENERIC_ALL, STARTF_USESTDHANDLES = 0x10000000, 0x100
CREATE_SUSPENDED, CREATE_NO_WINDOW, CREATE_UNICODE_ENVIRONMENT = 0x4, 0x08000000, 0x400
KILL_ON_JOB_CLOSE, EXTENDED_LIMITS = 0x2000, 9

class STARTUPINFO(ctypes.Structure):
    _fields_ = [("cb", w.DWORD), ("reserved", w.LPWSTR), ("desktop", w.LPWSTR), ("title", w.LPWSTR)] + \
        [(n, w.DWORD) for n in ("x", "y", "width", "height", "columns", "rows", "fill", "flags")] + \
        [("show", w.WORD), ("size2", w.WORD), ("reserved2", w.LPVOID), ("stdin", w.HANDLE), ("stdout", w.HANDLE), ("stderr", w.HANDLE)]

class PROCESS_INFORMATION(ctypes.Structure):
    _fields_ = [("process", w.HANDLE), ("thread", w.HANDLE), ("pid", w.DWORD), ("tid", w.DWORD)]

class JOB_LIMITS(ctypes.Structure):
    _fields_ = [("times", ctypes.c_int64 * 2), ("flags", w.DWORD), ("sizes", ctypes.c_size_t * 2), ("processes", w.DWORD), ("affinity", ctypes.c_size_t),
        ("classes", w.DWORD * 2), ("io", ctypes.c_uint64 * 6), ("memory", ctypes.c_size_t * 4)]

def function(dll, name, result, *args):
    f = getattr(dll, name)
    f.restype, f.argtypes = result, args
    def call(*values):
        answer = f(*values)
        if not answer:
            raise ctypes.WinError(ctypes.get_last_error())
        return answer
    return call

user32, kernel32 = (ctypes.WinDLL(d, use_last_error=True) for d in ("user32", "kernel32"))
CreateDesktop = function(user32, "CreateDesktopW", w.HANDLE, w.LPCWSTR, w.LPVOID, w.LPVOID, w.DWORD, w.DWORD, w.LPVOID)
CloseDesktop = function(user32, "CloseDesktop", w.BOOL, w.HANDLE)
CreateJobObject = function(kernel32, "CreateJobObjectW", w.HANDLE, w.LPVOID, w.LPCWSTR)
SetInformationJobObject = function(kernel32, "SetInformationJobObject", w.BOOL, w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD)
AssignProcessToJobObject = function(kernel32, "AssignProcessToJobObject", w.BOOL, w.HANDLE, w.HANDLE)
TerminateJobObject = function(kernel32, "TerminateJobObject", w.BOOL, w.HANDLE, w.UINT)
TerminateProcess = function(kernel32, "TerminateProcess", w.BOOL, w.HANDLE, w.UINT)
CreateProcess = function(kernel32, "CreateProcessW", w.BOOL, w.LPCWSTR, w.LPWSTR, w.LPVOID, w.LPVOID, w.BOOL, w.DWORD, w.LPVOID, w.LPCWSTR, w.LPVOID, w.LPVOID)
CloseHandle = function(kernel32, "CloseHandle", w.BOOL, w.HANDLE)
GetExitCodeProcess = function(kernel32, "GetExitCodeProcess", w.BOOL, w.HANDLE, w.LPVOID)
kernel32.ResumeThread.argtypes = [w.HANDLE]
kernel32.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]

one_starts = threading.Lock()       # else a program that starts at the same time would inherit the pipe too, and keep it open

class Desktop:
    def __init__(self, name):
        self.name = "%s-%d" % (name, os.getpid())
        self.handle = CreateDesktop(self.name, None, None, 0, GENERIC_ALL, None)
    def close(self):
        CloseDesktop(self.handle)

class Program:
    """As subprocess.Popen, with stdout and stderr in one pipe. What it starts ends with it, and all end with this script, however that ends."""
    def __init__(self, args, env, desktop):
        self.job = CreateJobObject(None, None)
        limits = JOB_LIMITS(flags=KILL_ON_JOB_CLOSE)
        SetInformationJobObject(self.job, EXTENDED_LIMITS, ctypes.byref(limits), ctypes.sizeof(limits))
        info, started = STARTUPINFO(cb=ctypes.sizeof(STARTUPINFO), desktop=desktop.name if desktop else None, flags=STARTF_USESTDHANDLES), PROCESS_INFORMATION()
        block = ctypes.create_unicode_buffer("".join("%s=%s\0" % v for v in sorted(env.items(), key=lambda v: v[0].upper())) + "\0")
        command = ctypes.create_unicode_buffer(subprocess.list2cmdline(args))
        read, write = os.pipe()
        with one_starts, open(os.devnull) as nothing:
            for pipe in (write, nothing.fileno()):
                os.set_inheritable(pipe, True)
            info.stdin, info.stdout = msvcrt.get_osfhandle(nothing.fileno()), msvcrt.get_osfhandle(write)
            info.stderr = info.stdout
            try:
                CreateProcess(None, command, None, None, True, CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, block, None, ctypes.byref(info),
                    ctypes.byref(started))
            finally:
                os.close(write)
        self.stdout, self.process = os.fdopen(read, "rb"), started.process
        try:
            AssignProcessToJobObject(self.job, self.process)
        except OSError:
            TerminateProcess(self.process, 1)           # it hasn't begun, and nothing else would end it
            raise
        kernel32.ResumeThread(started.thread)
        CloseHandle(started.thread)

    def kill(self):
        TerminateJobObject(self.job, 1)

    def wait(self):
        """The exit code. What the program has left running ends too."""
        kernel32.WaitForSingleObject(self.process, 0xFFFFFFFF)
        code = w.DWORD()
        GetExitCodeProcess(self.process, ctypes.byref(code))
        CloseHandle(self.process)
        CloseHandle(self.job)
        return code.value
