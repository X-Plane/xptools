// Linked into builds with ThreadSanitizer on Linux, see "Sanitizers" in docs/knowledge/gui-framework.md. Qt isn't built with ThreadSanitizer, and
// this keeps that apart from faults of WED. Needs -Wl,--wrap=pthread_create,--wrap=longjmp.

#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <setjmp.h>
#include <time.h>

// Qt waits for its threads with pthread_clockjoin_np, which clang's ThreadSanitizer (23) doesn't know. It takes each such thread for a leaked one, and
// ends the program with exit code 66 as soon as a new thread gets the same pthread_t. It knows pthread_timedjoin_np, so this does the same with that.
int	pthread_clockjoin_np(pthread_t thread, void ** result, clockid_t clock, const struct timespec * until)
{
	if (!until) return pthread_timedjoin_np(thread, result, NULL);

	struct timespec now, real;
	if (clock_gettime(clock, &now) || clock_gettime(CLOCK_REALTIME, &real)) return EINVAL;
	real.tv_sec += until->tv_sec - now.tv_sec;
	real.tv_nsec += until->tv_nsec - now.tv_nsec;
	if (real.tv_nsec < 0)					{ real.tv_nsec += 1000000000; --real.tv_sec; }
	else if (real.tv_nsec >= 1000000000)	{ real.tv_nsec -= 1000000000; ++real.tv_sec; }
	return pthread_timedjoin_np(thread, result, &real);
}

// With the C library of Fedora 45, clang's ThreadSanitizer (23) finds no jmp_buf and ends each program that calls longjmp ("CHECK failed"), as libpng and libjpeg
// do for a damaged picture. So this takes the C library's own.
// ThreadSanitizer isn't told what was skipped, so the stacks in later reports of that thread may name functions that have ended.
void	__wrap_longjmp(jmp_buf buf, int value)
{
	void (* real)(jmp_buf, int) = (void (*)(jmp_buf, int)) dlsym(RTLD_NEXT, "longjmp");
	real(buf, value);
	__builtin_unreachable();
}

// The threads that Qt starts for itself: events of Wayland and X11, D-Bus, the file dialog, the watchdog of QTest. ThreadSanitizer sees what they read
// and write in memcpy, malloc and free, but not the atomics and futexes of Qt that order it, so each event from such a thread would be a race.
// What they do is ignored. WED makes no QThread and runs nothing in one (only
// otherThreadGetsNoDialog of XWinQtTest does): its own threads are std::thread and pthread_create, and all of them count.
void	__tsan_ignore_thread_begin(void);
void	__tsan_ignore_thread_end(void);
void *	qt_thread(void *) __asm__("_ZN14QThreadPrivate5startEPv") __attribute__((weak));		// DDSTool and DSFTool have no Qt
int		__real_pthread_create(pthread_t *, const pthread_attr_t *, void * (*)(void *), void *);

static void	end_ignoring(void * unused) { __tsan_ignore_thread_end(); }		// ThreadSanitizer wants this before the thread ends

static void *	ignored_thread(void * param)
{
	void * result;
	__tsan_ignore_thread_begin();
	pthread_cleanup_push(end_ignoring, NULL);
	result = qt_thread(param);
	pthread_cleanup_pop(1);
	return result;
}

int	__wrap_pthread_create(pthread_t * thread, const pthread_attr_t * attr, void * (* start)(void *), void * param)
{
	return __real_pthread_create(thread, attr, start == qt_thread ? ignored_thread : start, param);
}
