// Reads binary DSFs with DSFLib, as DSFTool and WED do, for a build with sanitizers. fuzz_reader.py builds and runs it.
//   read_dsf hash <list>             for each file named in <list>: result, and a hash of all that the callbacks get, to compare two versions of DSFLib
//   read_dsf fuzz <file> <from> <to> changes the file in a way that only depends on the number, and reads it. Says each number before it starts.
//   read_dsf fuzzfile <file> <from> <to> <scratch>  the same by way of a file, which can be a 7z archive. The checksums of its headers are made right again.
//   read_dsf one <file> <number> <out>   writes that changed file
#include "DSFLib.h"
#include "AssertUtils.h"
#include <algorithm>
#include <math.h>
#include <random>
#include <stdlib.h>
#include <string.h>
#if IBM
#include <crtdbg.h>
#endif

FILE * gLogFile = nullptr;

#if !IBM
#undef fopen
FILE * x_fopen(const char * path, const char * mode)	{ return fopen(path, mode); }		// XDefs.h makes this of each fopen. The real one is in FileUtils.cpp, which needs half of the rest.
#endif

struct Reader {
	unsigned long long	hash = 14695981039346656037ULL, info = 14695981039346656037ULL;
	unsigned long long	calls = 0;
	int					patch = 0, polygon = 0;				// numbers in each point

	void bytes(const void * at, size_t n, bool of_info = false)
	{
		unsigned long long& h = of_info ? info : hash;
		for (size_t i = 0; i < n; ++i) h = (h ^ ((const unsigned char *) at)[i]) * 1099511628211ULL;
	}
	void say(int what, unsigned long long a = 0, unsigned long long b = 0)
	{
		const unsigned long long all[] = { (unsigned long long) what, a, b };
		bytes(all, sizeof(all));
		++calls;
	}
	void text(int what, const char * a, const char * b = "")
	{
		say(what);
		bytes(a, strlen(a) + 1);
		bytes(b, strlen(b) + 1);
	}
};
#define ME Reader * me = (Reader *) ref

static bool next_pass(int, void *)												{ return true; }
static int	terrain(const char * n, void * ref)									{ ME; me->text(1, n); return 1; }
static int	object(const char * n, void * ref)									{ ME; me->text(2, n); return 1; }
static int	polygon(const char * n, void * ref)									{ ME; me->text(3, n); return 1; }
static int	network(const char * n, void * ref)									{ ME; me->text(4, n); return 1; }
static int	raster(const char * n, void * ref)									{ ME; me->text(5, n); return 1; }
static void	property(const char * n, const char * v, void * ref)				{ ME; me->text(6, n, v); }
static void	begin_patch(unsigned int t, double n, double f, unsigned char flags, int depth, void * ref)
{
	ME;
	me->say(7, t, flags * 256 + depth);
	me->bytes(&n, 8);
	me->bytes(&f, 8);
	me->patch = depth;
}
static void	begin_primitive(int t, void * ref)									{ ME; me->say(8, t); }
static void	patch_vertex(double * c, void * ref)								{ ME; me->say(9); me->bytes(c, me->patch * 8); }
static void	end_primitive(void * ref)											{ ME; me->say(10); }
static void	end_patch(void * ref)												{ ME; me->say(11); me->patch = 0; }
static void	add_object(unsigned int t, double * c, obj_elev_mode m, void * ref)	{ ME; me->say(12, t, m); me->bytes(c, m == obj_ModeDraped ? 24 : 32); }
static void	begin_segment(unsigned int t, unsigned int s, double * c, bool curved, void * ref)	{ ME; me->say(13, t, s); me->bytes(c, curved ? 56 : 32); }
static void	shape_point(double * c, bool curved, void * ref)					{ ME; me->say(14, curved); me->bytes(c, curved ? 56 : 32); }
static void	end_segment(double * c, bool curved, void * ref)					{ ME; me->say(15, curved); me->bytes(c, curved ? 56 : 32); }
static void	begin_polygon(unsigned int t, unsigned short p, int depth, void * ref)	{ ME; me->say(16, t, p * 256 + depth); me->polygon = depth; }
static void	begin_winding(void * ref)											{ ME; me->say(17); }
static void	polygon_point(double * c, void * ref)								{ ME; me->say(18); me->bytes(c, me->polygon * 8); }
static void	end_winding(void * ref)												{ ME; me->say(19); }
static void	end_polygon(void * ref)												{ ME; me->say(20); }
static void	raster_data(DSFRasterHeader_t * h, void * data, void * ref)
{
	ME;
	me->say(21, h->width, h->height);
	me->say(h->version, h->bytes_per_pixel, h->flags);
	me->bytes(&h->scale, 4);
	me->bytes(&h->offset, 4);
	me->bytes(data, (size_t) h->width * h->height * h->bytes_per_pixel);
}
static void	filter(int n, void * ref)											{ ME; me->say(22, n); }
static void	pool_info(int divisions, double, double, vector<string>& info, void * ref)		// the heights were random before 2026-12-29
{
	ME;
	me->bytes(&divisions, sizeof(divisions), true);
	for (auto& i : info) me->bytes(i.c_str(), i.size() + 1, true);
}

static DSFCallbacks_t	callbacks(bool with_info)
{
	return { next_pass, terrain, object, polygon, network, raster, property, begin_patch, begin_primitive, patch_vertex, end_primitive, end_patch, add_object,
		begin_segment, shape_point, end_segment, begin_polygon, begin_winding, polygon_point, end_winding, end_polygon, raster_data, filter, with_info ? pool_info : nullptr };
}

static bool	load(const char * path, vector<char>& all)
{
	FILE * f = fopen(path, "rb");
	if (!f) return false;
	char buf[65536];
	while (size_t got = fread(buf, 1, sizeof(buf), f)) all.insert(all.end(), buf, buf + got);
	fclose(f);
	return true;
}

static void	change(vector<char>& all, unsigned int number)
{
	std::mt19937 random(number);
	auto below = [&](size_t n) { return n ? random() % n : 0; };
	for (int n = 1 + below(3); n > 0 && all.size() > 8; --n)
	{
		const size_t at = below(all.size());
		static const unsigned int odd[] = { 0, 1, 2, 7, 8, 9, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, 0xFFFFFFF0, 0xFFFFFFFF, 0x7F800000, 0x7FC00000 };
		switch (below(8))
		{
		case 0: case 1: case 2:
			all[at] = (char) random();
			break;
		case 3:
			all[at] ^= 1 << below(8);
			break;
		case 4: case 5:
		{
			const unsigned int v = below(3) ? odd[below(sizeof(odd) / 4)] : random();
			memcpy(&all[at], &v, std::min<size_t>(below(2) ? 4 : 2, all.size() - at));
			break;
		}
		case 6:
			if (below(2)) all.resize(at);
			else all.erase(all.begin() + at, all.begin() + at + std::min<size_t>(1 + below(16), all.size() - at));
			break;
		case 7:
		{
			const vector<char> part(all.begin() + at, all.begin() + at + std::min<size_t>(1 + below(16), all.size() - at));
			all.insert(all.begin() + below(all.size()), part.begin(), part.end());
			break;
		}
		}
	}
}

static void	mend_7z(vector<char>& all)						// else each change would only try the checksums
{
	if (all.size() < 32 || memcmp(all.data(), "7z\xBC\xAF\x27\x1C", 6)) return;
	auto crc = [&](size_t from, size_t to)
	{
		unsigned int sum = ~0u;
		for (; from < to; ++from)
		{
			sum ^= (unsigned char) all[from];
			for (int bit = 0; bit < 8; ++bit) sum = sum >> 1 ^ (sum & 1 ? 0xEDB88320 : 0);
		}
		return ~sum;
	};
	unsigned long long offset, size;
	memcpy(&offset, &all[12], 8);
	memcpy(&size, &all[20], 8);
	unsigned int sum;
	if (offset <= all.size() - 32 && size <= all.size() - 32 - offset)
	{
		sum = crc(32 + offset, 32 + offset + size);
		memcpy(&all[28], &sum, 4);
	}
	sum = crc(12, 32);
	memcpy(&all[8], &sum, 4);
}

static bool	save(const char * path, const vector<char>& all)
{
	FILE * f = fopen(path, "wb");
	if (!f) return false;
	const bool written = fwrite(all.data(), 1, all.size(), f) == all.size();
	return fclose(f) == 0 && written;
}

static int	read(const vector<char>& all, bool with_info, Reader& r)
{
	char * mem = (char *) malloc(all.size());			// of exactly this size, for the address sanitizer
	if (!all.empty()) memcpy(mem, all.data(), all.size());
	DSFCallbacks_t cb = callbacks(with_info);
	const int result = DSFReadMem(mem, mem + all.size(), &cb, NULL, &r);
	free(mem);
	return result;
}

static void	fail(const char * what, const char * file, int line)
{
	fprintf(stderr, "ASSERT %s (%s:%d)\n", what, file, line);
	abort();
}

int main(int argc, char * argv[])
{
	InstallDebugAssertHandler(fail);
	InstallAssertHandler(fail);
#if IBM
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#endif
	if (argc == 3 && !strcmp(argv[1], "hash"))
	{
		vector<char> list;
		if (!load(argv[2], list)) return 1;
		list.push_back('\n');
		for (char * at = list.data(), * end = at + list.size(); at < end; )
		{
			char * nl = (char *) memchr(at, '\n', end - at);
			*nl = 0;
			if (nl > at && nl[-1] == '\r') nl[-1] = 0;
			if (*at)
			{
				Reader r;
				DSFCallbacks_t cb = callbacks(true);
				const int result = DSFReadFile(at, malloc, free, &cb, NULL, &r);
				fprintf(stderr, "%d %016llx %016llx %llu %s\n", result, r.hash, r.info, r.calls, at);
			}
			at = nl + 1;
		}
		return 0;
	}
	vector<char> file;
	const bool by_file = argc == 6 && !strcmp(argv[1], "fuzzfile");
	if ((argc != 5 && !by_file) || !load(argv[2], file)) return 1;
	if (!strcmp(argv[1], "one"))
	{
		change(file, atoi(argv[3]));
		mend_7z(file);
		return save(argv[4], file) ? 0 : 1;
	}
	int counts[64] = { };
	for (int n = atoi(argv[3]); n < atoi(argv[4]); ++n)
	{
		fprintf(stderr, "%d\n", n);
		vector<char> now = file;
		change(now, n);
		Reader r;
		int result;
		if (by_file)
		{
			mend_7z(now);
			if (!save(argv[5], now)) return 1;
			DSFCallbacks_t cb = callbacks(n & 1);
			result = DSFReadFile(argv[5], malloc, free, &cb, NULL, &r);
		}
		else
			result = read(now, n & 1, r);
		if (result < 0 || result > 63) return 1;
		++counts[result];
	}
	for (int n = 0; n < 64; ++n) if (counts[n]) fprintf(stderr, "result %d %d\n", n, counts[n]);
	return 0;
}
