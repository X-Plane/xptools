/*
 * Copyright (c) 2004, Laminar Research.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

/*
	TODO - efficient short circuiting of various reads based on passes param to make DSFLib fast for
	special cases like reading properties only!
 */


#include "DSFLib.h"
#include "XChunkyFileUtils.h"
#include <stdio.h>
#include <math.h>
#include "md5.h"
#include "DSFDefs.h"
#include "DSFPointPool.h"

#if USE_7Z
	#include "7z.h"
	#include "7zAlloc.h"
	#include "7zCrc.h"
	#include "7zFile.h"
	#define kInputBufSize ((size_t)1 << 18)   // 256kB read buffer
#endif

const char *	dsfErrorMessages[] = {
	"dsf_ErrOK",
	"dsf_ErrCouldNotOpenFile",
	"dsf_ErrOutOfMemory",
	"dsf_ErrCouldNotReadFile",
	"dsf_ErrNoAtoms",
	"dsf_ErrBadCookie",
	"dsf_ErrBadVersion",
	"dsf_ErrMissingAtom",
	"dsf_ErrBadProperties",
	"dsf_ErrMisformattedCommandAtom",
	"dsf_ErrMisformattedScalingAtom",
	"dsf_ErrBadCommand",
	"dsf_ErrUserCancel",
	"dsf_ErrPoolOutOfRange",
	"dsf_ErrBadChecksum",
	"dsf_ErrCanceled",
	"dsf_ErrBadAtom",
	"dsf_ErrTooLarge"
};

// Define this to 1 to have the reader print atoms sizes as it reads for diagnostics
#define PRINT_ATOM_SIZES 0
// Define this to 1 to have the reader print detailed error messages before it returns an error code.
#define DEBUG_MESSAGES 1

#ifdef LOG_MSG
	#define printf LOG_MSG
#endif

// These debug macros are used to swap the headers around.
#if BIG
	#if APL
		#include <libkern/OSByteOrder.h>
		#define SWAP32(x) (OSSwapConstInt32(x))
		#define SWAP16(x) (OSSwapConstInt16(x))
	#else
		#error we do not have big endian support on non-Mac platforms
	#endif
#elif LIL
	#define SWAP32(x) (x)
	#define SWAP16(x) (x)
#else
	#error BIG or LIL are not defined - what endian are we?
#endif

// A few kB can stand for any amount of points or memory: ranges can name the same points again and again, and a run stands for 127 numbers. The largest of
// 7210 real files has 3.6 million points in its commands.
const unsigned long long	max_points = 1 << 28;		// in all commands
const unsigned long long	max_numbers = 1 << 28;		// in all pools
const unsigned long long	max_unpacked = 1 << 30;		// bytes, from a 7z archive

const double recip_65535 = 1.0 / 65535.0;
const double recip_4294967295 = 1.0 / 4294967295.0;


/*double	R_DECODE_SCALED(
						unsigned int index, unsigned int pool, unsigned int plane,
						const vector<vector<unsigned short> >& points, const vector<int>& depths,
						const vector<vector<float> >& scale, const vector<vector<float> >& delta)
{
	double sc = scale[pool][plane];
	double dl = delta[pool][plane];
	double	lon_raw = points[pool][index * depths[pool] + plane];
	if (sc)
		lon_raw = lon_raw * sc * recip_65535 + dl;
	return lon_raw;
}

double	R_DECODE_SCALED32(
						unsigned int index, unsigned int pool, unsigned int plane,
						const vector<vector<unsigned int> >& points, const vector<int>& depths,
						const vector<vector<float> >& scale, const vector<vector<float> >& delta)
{
	double sc = scale[pool][plane];
	double dl = delta[pool][plane];
	double	lon_raw = points[pool][index * depths[pool] + plane];
	if (sc)
		lon_raw = lon_raw * sc * recip_4294967295 + dl;
	return lon_raw;
}*/

#define	DECODE_SCALED(__index, __pool, __points, __depths) 	((__points[__pool].data())+(size_t) (__index) * __depths[__pool])

#define	DECODE_SCALED_CURRENT(__index) 									(currentPoolPtr+(size_t) (__index) * currentDepth)

#define	DECODE_SCALED32_CURRENT(__index)					 			(currentPoolPtr32 +(size_t) (__index) * currentDepth32)


#if USE_7Z
static void *	LimitedAlloc(ISzAllocPtr p, size_t size)		// the header of an archive can be packed too
{
	return size > max_unpacked ? nullptr : SzAlloc(p, size);
}
#endif

int		DSFReadFile(
			const char *		inPath,  
			void * (*			malloc_func)(size_t s), 
			void (*				free_func)(void * ptr), 
			DSFCallbacks_t *	inCallbacks, 
			const int *			inPasses, 
			void *				inRef)
{
	char *		mem = nullptr;
	size_t		uncomp_size = 0;
	int			result = dsf_ErrOK;
	FILE * 		fi = nullptr;
		
#if USE_7Z
	size_t 		mem_offset = 0;
	size_t		mem_size = 0;
	UInt32		blockIndex = 0;
	bool 		dsf_compressed = true;
		
	CrcGenerateTable();

	CSzArEx 	db;
	SzArEx_Init(&db);

	ISzAlloc allocImp = { LimitedAlloc, SzFree };           // this is not useing malloc_func and free_func ...
	ISzAlloc allocTempImp = { LimitedAlloc, SzFree };

	CFileInStream archiveStream;
	CLookToRead2 lookStream;
	
	if (InFile_Open(&archiveStream.file, inPath))
		result = dsf_ErrCouldNotOpenFile;
	else
	{
		FileInStream_CreateVTable(&archiveStream);
		LookToRead2_CreateVTable(&lookStream, False);
		lookStream.buf = (Byte *)ISzAlloc_Alloc(&allocImp, kInputBufSize);
		lookStream.bufSize = kInputBufSize;
		lookStream.realStream = &archiveStream.vt;
		LookToRead2_Init(&lookStream);

		if (SzArEx_Open(&db, &lookStream.vt, &allocImp, &allocTempImp))
			dsf_compressed = false;
		else
		{
			// no need to skip over directory-only entries. New api keeps directories vs files separate. So fileIndex = 0 is always the first real file
			const bool too_large = db.NumFiles != 0 && db.FileToFolder[0] != (UInt32) -1 && SzAr_GetFolderUnpackSize(&db.db, db.FileToFolder[0]) > max_unpacked;
			const SRes extracted = too_large ? SZ_ERROR_MEM : db.NumFiles == 0 ? SZ_ERROR_NO_ARCHIVE : SzArEx_Extract(&db, &lookStream.vt, 0 , &blockIndex, (Byte **) &mem, &mem_size, &mem_offset, &uncomp_size, &allocImp, &allocTempImp);
			if (extracted == SZ_OK)
				result = DSFReadMem(mem + mem_offset, mem + mem_offset + uncomp_size, inCallbacks, inPasses, inRef);
			else
				result = too_large ? dsf_ErrTooLarge : extracted == SZ_ERROR_MEM ? dsf_ErrOutOfMemory : dsf_ErrCouldNotReadFile;
			ISzAlloc_Free(&allocImp, mem);
			SzArEx_Free(&db, &allocImp);
		}
		ISzAlloc_Free(&allocImp, lookStream.buf);
		File_Close(&archiveStream.file);
	}
	if(dsf_compressed) return result;
#endif
	fi = fopen(inPath, "rb");
	if (!fi) { result = dsf_ErrCouldNotOpenFile; goto bail; }

	fseek(fi, 0L, SEEK_END);
	uncomp_size = ftell(fi);
	fseek(fi, 0L, SEEK_SET);

	mem = (char *) malloc_func(uncomp_size);
	if (!mem) { result = dsf_ErrOutOfMemory; goto bail; }

	if (fread(mem, 1, uncomp_size, fi) != uncomp_size)
		{ result = dsf_ErrCouldNotReadFile; goto bail; }

	result = DSFReadMem(mem + mem_offset, mem + uncomp_size, inCallbacks, inPasses, inRef);

bail:
	if (fi) fclose(fi);
	if (mem) free_func(mem);	
	return result;
}

int		DSFCheckSignature(const char * inPath)
{
	FILE *			fi = NULL;
	char *			mem = NULL;
	char * d, * s; 
	unsigned int	file_size = 0;
	int				result = dsf_ErrOK;

	fi = fopen(inPath, "rb");
	if (!fi) { result = dsf_ErrCouldNotOpenFile; goto bail; }

	fseek(fi, 0L, SEEK_END);
	file_size = ftell(fi);
	fseek(fi, 0L, SEEK_SET);

	mem = (char *) malloc(file_size);
	if (!mem) { result = dsf_ErrOutOfMemory; goto bail; }

	if (file_size < 16) { result = dsf_ErrBadChecksum; goto bail; }
	if (fread(mem, 1, file_size, fi) != file_size)
		{ result = dsf_ErrCouldNotReadFile; goto bail; }

	MD5_CTX ctx;
	MD5Init(&ctx);

	s = mem;
	d = mem + file_size - 16;

	while(s < d)
	{
		int l = d - s;
		if (l > 1024) l = 1024;
		MD5Update(&ctx, (unsigned char *) s, l);
		s += l;
	}
	MD5Final(&ctx);

	if(memcmp(ctx.digest, d, 16) != 0) result = dsf_ErrBadChecksum;

bail:
	if (fi) fclose(fi);
	if (mem) free(mem);
	return result;
}

static void GuessGoodHeights(double min_all_pools, double max_all_pools, double min_rng_all_pools, double& hgt_scale, double& hgt_offs)
{
	hgt_offs = floor(min_all_pools);  // to allow for some small rounding errors - make lower end a bit conservative
								    // also make height ranges choosen better readable for humans

	double max_rng_all_pools = max_all_pools - hgt_offs;

	hgt_scale = 65535.0;          // min resolution 1.0m, as there are 16bit unsigned ints in the pools
	for (int i = 0; i < 5; i++)   // max resolution ever suggested 2^-5 = 1/32 = ~3 cm
	{
		if (max_rng_all_pools > hgt_scale * 0.5)
			break;  // can't go smaller as range might not cover all pools any more, risking "can't sink vertex"
					// would really have to analyze all actually used heights by all vertices to know better
		if (min_rng_all_pools * 0.7 >= hgt_scale)
			break;  // go smaller, but less than one full resolution step smaller than original height range/resolution.
					// avoids continually increasing resolution with iterated round trips through DSFtool.
					// having extra range left is also good if the data is modified to include new vertices
					// outside the previous point pool ranges.

		hgt_scale *= 0.5;  //     1.0      0.5      0.25  0.125  0.0625  0.03125   exact stepsizes
	}                      // 65535.0  32767.5  16383.75  ~8192   ~4096    ~2048   total scale/range

	if (max_all_pools <= hgt_scale && hgt_offs > 0.0)  // just make it 'nice for humans' if there is no need for non-zero offsets
		hgt_offs = 0.0;
}

static set<int> GetAllPools(XAtomPackedData& cmdsAtom, bool overlay)
{
	unsigned short		pool, currentPool = 0xFFFF;
	set<int> ptPools;

	cmdsAtom.Reset();
	while (!cmdsAtom.Done())
	{
		unsigned int	commentLen;
		unsigned int	count, counter;
		unsigned char	cmdID = cmdsAtom.ReadUInt8();
		switch (cmdID)
		{
		case dsf_Cmd_PoolSelect:
			currentPool = cmdsAtom.ReadUInt16();
			break;
		case dsf_Cmd_ObjectRange:
			if (!overlay && currentPool != 0xFFFF) ptPools.insert(currentPool);
			cmdsAtom.Advance(4);
			break;
		case dsf_Cmd_NetworkChainRange:
		case dsf_Cmd_JunctionOffsetSelect:
		case dsf_Cmd_SetDefinition32:
			cmdsAtom.Advance(4);
			break;
		case dsf_Cmd_SetDefinition8:
		case dsf_Cmd_SetRoadSubtype8:
			cmdsAtom.Advance(1);
			break;
		case dsf_Cmd_SetDefinition16:
			cmdsAtom.Advance(2);
			break;
		case dsf_Cmd_Object:
			cmdsAtom.Advance(2);
			if (!overlay && currentPool != 0xFFFF) ptPools.insert(currentPool);
			break;
		case dsf_Cmd_NetworkChain:
			count = cmdsAtom.ReadUInt8();
			cmdsAtom.Advance(2 * count);
			break;
		case dsf_Cmd_NetworkChain32:
			count = cmdsAtom.ReadUInt8();
			cmdsAtom.Advance(4 * count);
			break;
		case dsf_Cmd_Polygon:
			cmdsAtom.ReadUInt16();
			count = cmdsAtom.ReadUInt8();
			cmdsAtom.Advance(2 * count);
			break;
		case dsf_Cmd_PolygonRange:
			cmdsAtom.Advance(6);
			break;
		case dsf_Cmd_NestedPolygon:
			cmdsAtom.ReadUInt16();
			count = cmdsAtom.ReadUInt8();
			while (count--)
			{
				counter = cmdsAtom.ReadUInt8();
				cmdsAtom.Advance(2 * counter);
			}
			break;
		case dsf_Cmd_NestedPolygonRange:
			cmdsAtom.ReadUInt16();
			count = cmdsAtom.ReadUInt8();
			cmdsAtom.ReadUInt16();
			cmdsAtom.Advance(2 * count);
			break;

			/**************************************************************************************************************
			 * TERRAIN COMMANDS
			 **************************************************************************************************************/
		case dsf_Cmd_TerrainPatchFlagsLOD:
			cmdsAtom.Advance(8);
		case dsf_Cmd_TerrainPatchFlags:
			cmdsAtom.Advance(1);
		case dsf_Cmd_TerrainPatch:
			if(overlay && currentPool != 0xFFFF) ptPools.insert(currentPool);
			break;
		case dsf_Cmd_Triangle:
		case dsf_Cmd_TriangleStrip:
		case dsf_Cmd_TriangleFan:
			count = cmdsAtom.ReadUInt8();
			cmdsAtom.Advance(2 * count);
			break;
		case dsf_Cmd_TriangleCrossPool:
		case dsf_Cmd_TriangleStripCrossPool:
		case dsf_Cmd_TriangleFanCrossPool:
			count = cmdsAtom.ReadUInt8();
			for (counter = 0; counter < count; ++counter)
			{
				pool = cmdsAtom.ReadUInt16();
				if(overlay) ptPools.insert(pool);
				cmdsAtom.Advance(2);
			}
			break;
		case dsf_Cmd_TriangleRange:
		case dsf_Cmd_TriangleStripRange:
		case dsf_Cmd_TriangleFanRange:
			cmdsAtom.Advance(4);
			break;

		case dsf_Cmd_Comment8:
			commentLen = cmdsAtom.ReadUInt8();
			cmdsAtom.Advance(commentLen);
			break;
		case dsf_Cmd_Comment16:
			commentLen = cmdsAtom.ReadUInt16();
			cmdsAtom.Advance(commentLen);
			break;
		case dsf_Cmd_Comment32:
			commentLen = cmdsAtom.ReadUInt32();
			cmdsAtom.Advance(commentLen);
			break;
		default:
			return ptPools;
		}
	}
	return ptPools;
}

static bool	AtomsOfID(XAtomContainer& container, uint32_t id, vector<XAtom>& atoms)		// GetNthAtomOfID for each would take minutes with very many small ones
{
	XAtom atom, next;
	for (bool more = container.GetFirst(atom); more; atom = next)
	{
		if (atom.GetID() == id)
			atoms.push_back(atom);
		more = atom.GetNext(container, next);
	}
	return !atoms.empty();
}

typedef int (XAtomPlanerNumericTable::* DecompressPool_f)(int, int, double *, double *, double, double *);

static int	ReadPools(XAtomContainer& geod, uint32_t pool_id, uint32_t scale_id, DecompressPool_f decompress, size_t number_size, double reduce, unsigned long long& numbers,
				vector<vector<double> >& data, vector<int>& depths, vector<int>& sizes, vector<vector<double> >& scales, vector<vector<double> >& offsets)
{
	vector<XAtom> pools, scale_atoms;
	AtomsOfID(geod, pool_id, pools);
	AtomsOfID(geod, scale_id, scale_atoms);

	for (auto& a : scale_atoms)
	{
		XAtomPackedData scalAtom;
		(XAtom&) scalAtom = a;
		scales.push_back(vector<double>());
		offsets.push_back(vector<double>());
		scalAtom.Reset();
		while (!scalAtom.Done())
		{
			scales.back().push_back(scalAtom.ReadFloat32());
			offsets.back().push_back(scalAtom.ReadFloat32());
		}
		if (scalAtom.Overrun())
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: We overran a scaling atom for %d-bit pools.\n", (int) number_size * 8);
#endif
			return dsf_ErrMisformattedScalingAtom;
		}
	}

	for (size_t n = 0; n < pools.size(); ++n)
	{
		XAtomPlanerNumericTable poolAtom;
		(XAtom&) poolAtom = pools[n];
		const size_t content = poolAtom.GetContentLength();
		const int aSize = content > sizeof(int) ? poolAtom.GetArraySize() : -1;
		const int pCount = content > sizeof(int) ? poolAtom.GetPlaneCount() : 0;
		// Before we ask for memory: each plane has a byte for its encoding, and 127 equal numbers are the most that one byte and one number can stand for
		const unsigned long long least = pCount * (1 + (aSize + 126ULL) / 127 * (1 + number_size));
		if (aSize < 0 || content - sizeof(int) - 1 < least || (long long) aSize * pCount > 0x7FFFFFFF)
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: %d-bit pool %zd can't have %d points with %d planes.\n", (int) number_size * 8, n, aSize, pCount);
#endif
			return dsf_ErrBadAtom;
		}
		if (n >= scales.size() || scales[n].size() < pCount)
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: %d-bit pool %zd has no scales for all of its planes.\n", (int) number_size * 8, n);
#endif
			return dsf_ErrMisformattedScalingAtom;
		}
		numbers += (unsigned long long) aSize * pCount;
		if (numbers > max_numbers)
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: the pools have more than %llu numbers.\n", max_numbers);
#endif
			return dsf_ErrTooLarge;
		}
		depths.push_back(pCount);
		sizes.push_back(aSize);
		data.push_back(vector<double>());
		try {
			data.back().resize((size_t) aSize * pCount);
		} catch (const std::bad_alloc&) {
			return dsf_ErrOutOfMemory;
		}
		if ((poolAtom.*decompress)(pCount, aSize, data.back().data(), scales[n].data(), reduce, offsets[n].data()) != pCount)
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: %d-bit pool %zd is cut off or badly encoded.\n", (int) number_size * 8, n);
#endif
			return dsf_ErrBadAtom;
		}
	}
	return dsf_ErrOK;
}

static int	ReadRasters(XAtomContainer& dems, vector<DSFRasterHeader_t>& headers, vector<char *>& data)
{
	vector<XAtom> infos, contents;
	if (!dems.IsWhole())
		return dsf_ErrBadAtom;
	AtomsOfID(dems, dsf_RasterInfoAtom, infos);
	AtomsOfID(dems, dsf_RasterDataAtom, contents);
	for (size_t r = 0; r < infos.size() && r < contents.size(); ++r)
	{
		XAtomPackedData raster_header;
		(XAtom&) raster_header = infos[r];
		DSFRasterHeader_t	h;

		raster_header.Reset();
		h.version			= raster_header.ReadUInt8  ();
		h.bytes_per_pixel	= raster_header.ReadUInt8  ();
		h.flags				= raster_header.ReadUInt16 ();
		h.width				= raster_header.ReadUInt32 ();
		h.height			= raster_header.ReadUInt32 ();
		h.scale				= raster_header.ReadFloat32();
		h.offset			= raster_header.ReadFloat32();

		// The callbacks count with int, and read all of it
		const unsigned long long pixels = (unsigned long long) h.width * h.height, bytes = contents[r].GetContentLength();
		if (raster_header.Overrun() || h.bytes_per_pixel == 0 || pixels > 0x7FFFFFFF || pixels * h.bytes_per_pixel > bytes)
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: raster %zd can't have %u x %u pixels.\n", r, h.width, h.height);
#endif
			return dsf_ErrBadAtom;
		}
		XSpan the_data;
		contents[r].GetContents(the_data);
		headers.push_back(h);
		data.push_back(the_data.begin);
	}
	return dsf_ErrOK;
}

/* Walks all commands before any callback gets one, so that the code behind it need not check anything: each command is whole, and each of its points is
   in its pool and has as many planes as the callbacks read for that kind of command. A new command must also be added here. */
static int	CheckCommands(XAtomPackedData cmds, const vector<int>& depths, const vector<int>& sizes, const vector<int>& depths32, const vector<int>& sizes32)
{
	unsigned int	pool = 0xFFFF, junction = 0xFFFFFFFF;
	int				patch_depth = -1;			// no patch is open
	int				error = dsf_ErrOK;
	unsigned long long	used = 0;			// points that the callbacks will get

	// Whether the pool has at least that many planes, and the points from first to before stop
	auto points = [&](unsigned int from_pool, int planes, unsigned int first, unsigned int stop)
	{
		if (from_pool >= depths.size() || depths[from_pool] < planes || (first < stop && stop > (unsigned int) sizes[from_pool]))
			error = dsf_ErrPoolOutOfRange;
		if (first < stop) used += stop - first;
	};
	auto nodes = [&](unsigned int first, unsigned int stop)
	{
		if (pool >= depths32.size() || depths32[pool] < 4 || (first < stop && stop > (unsigned int) sizes32[pool]))
			error = dsf_ErrPoolOutOfRange;
		if (first < stop) used += stop - first;
	};
	auto node = [&](unsigned int index)			// it can wrap around, see junctionOffset
	{
		nodes(0, 0);
		++used;
		if (error == dsf_ErrOK && index >= (unsigned int) sizes32[pool])
			error = dsf_ErrPoolOutOfRange;
	};
	auto vertices = [&](unsigned int from_pool, unsigned int first, unsigned int stop)
	{
		if (patch_depth < 0) error = dsf_ErrBadCommand;
		else points(from_pool, patch_depth, first, stop);
	};

	cmds.Reset();
	while (!cmds.Done())
	{
		const char * at = cmds.position;
		unsigned int count, counter, index, index1, index2, len;
		const unsigned char cmdID = cmds.ReadUInt8();
		switch (cmdID) {
		case dsf_Cmd_PoolSelect:
			pool = cmds.ReadUInt16();
			if (pool >= depths.size() && pool >= depths32.size()) error = dsf_ErrPoolOutOfRange;
			break;
		case dsf_Cmd_JunctionOffsetSelect:	junction = cmds.ReadUInt32();	break;
		case dsf_Cmd_SetDefinition8:
		case dsf_Cmd_SetRoadSubtype8:		cmds.Advance(1);				break;
		case dsf_Cmd_SetDefinition16:		cmds.Advance(2);				break;
		case dsf_Cmd_SetDefinition32:		cmds.Advance(4);				break;

		case dsf_Cmd_Object:
			index = cmds.ReadUInt16();
			points(pool, 3, index, index + 1);
			break;
		case dsf_Cmd_ObjectRange:
			index1 = cmds.ReadUInt16();
			index2 = cmds.ReadUInt16();
			points(pool, 3, index1, index2);
			break;

		case dsf_Cmd_NetworkChain:
		case dsf_Cmd_NetworkChain32:
			nodes(0, 0);
			for (count = cmds.ReadUInt8(); count > 0 && !cmds.Overrun(); --count)
				node(cmdID == dsf_Cmd_NetworkChain ? junction + cmds.ReadUInt16() : cmds.ReadUInt32());
			break;
		case dsf_Cmd_NetworkChainRange:
			index1 = junction + cmds.ReadUInt16();
			index2 = junction + cmds.ReadUInt16();
			nodes(index1, index2);
			break;

		case dsf_Cmd_Polygon:
			cmds.Advance(2);
			points(pool, 2, 0, 0);
			for (count = cmds.ReadUInt8(); count > 0 && !cmds.Overrun(); --count)
			{
				index = cmds.ReadUInt16();
				points(pool, 2, index, index + 1);
			}
			break;
		case dsf_Cmd_PolygonRange:
			cmds.Advance(2);
			index1 = cmds.ReadUInt16();
			index2 = cmds.ReadUInt16();
			points(pool, 2, index1, index2);
			break;
		case dsf_Cmd_NestedPolygon:
			cmds.Advance(2);
			points(pool, 2, 0, 0);
			for (count = cmds.ReadUInt8(); count > 0; --count)
				for (counter = cmds.ReadUInt8(); counter > 0 && !cmds.Overrun(); --counter)
				{
					index = cmds.ReadUInt16();
					points(pool, 2, index, index + 1);
				}
			break;
		case dsf_Cmd_NestedPolygonRange:
			cmds.Advance(2);
			count = cmds.ReadUInt8();
			points(pool, 2, 0, 0);
			for (index1 = cmds.ReadUInt16(); count > 0 && !cmds.Overrun(); --count)
			{
				index2 = cmds.ReadUInt16();
				points(pool, 2, index1, index2);
				index1 = index2;
			}
			break;

		case dsf_Cmd_TerrainPatchFlagsLOD:
			cmds.Advance(8);
			// fall through
		case dsf_Cmd_TerrainPatchFlags:
			cmds.Advance(1);
			// fall through
		case dsf_Cmd_TerrainPatch:
			points(pool, 2, 0, 0);
			if (error == dsf_ErrOK) patch_depth = depths[pool];
			break;
		case dsf_Cmd_Triangle:
		case dsf_Cmd_TriangleStrip:
		case dsf_Cmd_TriangleFan:
			for (count = cmds.ReadUInt8(); count > 0 && !cmds.Overrun(); --count)
			{
				index = cmds.ReadUInt16();
				vertices(pool, index, index + 1);
			}
			break;
		case dsf_Cmd_TriangleCrossPool:
		case dsf_Cmd_TriangleStripCrossPool:
		case dsf_Cmd_TriangleFanCrossPool:
			for (count = cmds.ReadUInt8(); count > 0 && !cmds.Overrun(); --count)
			{
				const unsigned int from_pool = cmds.ReadUInt16();
				index = cmds.ReadUInt16();
				vertices(from_pool, index, index + 1);
			}
			break;
		case dsf_Cmd_TriangleRange:
		case dsf_Cmd_TriangleStripRange:
		case dsf_Cmd_TriangleFanRange:
			index1 = cmds.ReadUInt16();
			index2 = cmds.ReadUInt16();
			vertices(pool, index1, index2);
			break;

		case dsf_Cmd_Comment8:
		case dsf_Cmd_Comment16:
		case dsf_Cmd_Comment32:
			len = cmdID == dsf_Cmd_Comment8 ? cmds.ReadUInt8() : cmdID == dsf_Cmd_Comment16 ? cmds.ReadUInt16() : cmds.ReadUInt32();
			cmds.Advance(len);
			break;
		default:
			error = dsf_ErrBadCommand;
		}
		if (cmds.Overrun())						// then the numbers of this command are no real ones
			error = dsf_ErrMisformattedCommandAtom;
		if (error == dsf_ErrOK && used > max_points)
			error = dsf_ErrTooLarge;
		if (error != dsf_ErrOK)
		{
#if DEBUG_MESSAGES
			printf("DSF ERROR: %s at command 0x%02X, byte %zd of the commands.\n", dsfErrorMessages[error], cmdID, at - cmds.begin - sizeof(XAtomHeader_t));
#endif
			return error;
		}
	}
	return dsf_ErrOK;
}

static bool	IsMD5At(const char * inStart, const char * inMD5)			// Whether that is the MD5 of all before it
{
	MD5_CTX ctx;
	MD5Init(&ctx);

	const char *	s = inStart;
	while(s < inMD5)
	{
		int l = inMD5 - s > 1024 ? 1024 : inMD5 - s;
		MD5Update(&ctx, (unsigned char *) s, l);
		s += l;
	}
	MD5Final(&ctx);
	return memcmp(ctx.digest, inMD5, 16) == 0;
}

// Whether there is a right MD5: behind the last atom, or behind the old one, if a tool has signed the file again. Anywhere else it proves nothing: a tool can sign a file with a broken atom. Only ask if it matters: for small files it would be a quarter of the time.
static bool	IsSigned(const char * inStart, const char * inAtomsEnd, const char * inStop)
{
	const ptrdiff_t rest = inStop - inAtomsEnd, one = sizeof(DSFFooter_t);
	return (rest >= one && IsMD5At(inStart, inAtomsEnd)) || (rest == 2 * one && IsMD5At(inStart, inAtomsEnd + one));
}

/* Sets the end of the container behind the last whole atom. The MD5 should follow, and isn't checked. All other files are read that have lost nothing as far as can be
   seen: with a right MD5 and anything behind it, with two MD5s, with a part of an MD5 or none, and with zeros or line ends before and behind it. False if an atom is cut off, or if there is
   something else. */
static bool	FindEndOfAtoms(const char * inStart, const char * inStop, XAtomContainer& container)
{
	container.end = (char *) (inStop - sizeof(DSFFooter_t));
	if (!container.IsWhole())
	{
		container.end = (char *) inStop;
		XAtom atom, next;
		if (!container.GetFirst(atom))
			return false;
		while (atom.GetNext(container, next))
			atom = next;
		container.end = atom.end;
	}
	const char *	from = container.end;
	const char *	to = inStop;
	bool			is_atom = false;
	uint32_t		id = 0;
	if (to - from >= sizeof(id))
	{
		memcpy(&id, from, sizeof(id));
		for (uint32_t known : { dsf_MetaDataAtom, dsf_DefinitionsAtom, dsf_GeoDataAtom, dsf_CommandsAtom, dsf_RasterContainerAtom })
			if (SWAP32(id) == known)
				is_atom = true;
	}
	if (is_atom)									// a broken one, unless this is an MD5 that looks like it
		return to - from >= sizeof(DSFFooter_t) && IsMD5At(inStart, from);
	if (to - from == sizeof(DSFFooter_t) || IsSigned(inStart, from, to))
		return true;

	auto is_filler = [](char c) { return c == 0 || c == '\r' || c == '\n'; };
	while (from < to && is_filler(*from)) ++from;
	while (from < to && is_filler(to[-1])) --to;
	if (to - from > sizeof(DSFFooter_t))
		return false;
#if DEBUG_MESSAGES
	printf("DSF WARNING: this file has no right MD5 behind its last atom, but %zd other bytes. It is read all the same.\n", inStop - container.end);
#endif
	return true;
}

int		DSFReadMem(const char * inStart, const char * inStop, DSFCallbacks_t * inCallbacks, const int * inPasses, void * ref)
{
	if ((size_t) (inStop - inStart) < sizeof(DSFHeader_t) + sizeof(DSFFooter_t))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: this file appears to not be atomic.\n");
#endif
		return dsf_ErrNoAtoms;
	}

	/* MD5 checksum...*/
	if(inPasses && (inPasses[0] & dsf_CmdSign))
		if(!IsMD5At(inStart, inStop - 16)) return dsf_ErrBadChecksum;

	/* Do basic file analysis and check all headers and other basic requirements. */
	DSFHeader_t the_header;							// from a 7z archive it can be at an odd address
	memcpy(&the_header, inStart, sizeof(the_header));
	const DSFHeader_t * header = &the_header;
//	const DSFFooter_t * footer = (const DSFFooter_t *) (inStop - sizeof(DSFFooter_t));
#if BENTODO
someday check footer when in sloooow mode
#endif
	XAtomContainer		dsf_container;
	dsf_container.begin = (char *) (inStart + sizeof(DSFHeader_t));
	dsf_container.end = (char *) (inStop - sizeof(DSFFooter_t));
	if (dsf_container.begin >= dsf_container.end)
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: this file appears to not to have any atoms.\n");
#endif
		return dsf_ErrNoAtoms;
	}
	if (strncmp(header->cookie, DSF_COOKIE, strlen(DSF_COOKIE)) != 0)
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We hit a bad cookie.  Expected: '%s', got: '%c%c%c%c%c%c%c%c'\n",
			DSF_COOKIE,
			header->cookie[0],header->cookie[1],header->cookie[2],header->cookie[3],
			header->cookie[4],header->cookie[5],header->cookie[6],header->cookie[7]);
#endif
		return dsf_ErrBadCookie;
	}
	if (SWAP32(header->version) != DSF_MASTER_VERSION)
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We hit a bad version.  Expected: %d, got: %d\n", DSF_MASTER_VERSION, header->version);
#endif
		return dsf_ErrBadVersion;
	}

	/* Fetch all atoms. */

	if (!FindEndOfAtoms(inStart, inStop, dsf_container))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: an atom of the file is cut off or has a wrong length.\n");
#endif
		return dsf_ErrBadAtom;
	}


		XAtom			headAtom, 		defnAtom, 		geodAtom,		demsAtom	;
		XAtomContainer	headContainer, 	defnContainer,	geodContainer,	demsContainer;
		XAtomPackedData					cmdsAtom;
		XAtomStringTable				propAtom, tertAtom, objtAtom, polyAtom, netwAtom, demnAtom;

	if (!dsf_container.GetNthAtomOfID(dsf_MetaDataAtom, 0, headAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the metadata atom.\n");
#endif
		return	dsf_ErrMissingAtom;
	}
	if (!dsf_container.GetNthAtomOfID(dsf_DefinitionsAtom, 0, defnAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the definitions atom.\n");
#endif
		return	dsf_ErrMissingAtom;
	}
	if (!dsf_container.GetNthAtomOfID(dsf_GeoDataAtom, 0, geodAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the geodata atom.\n");
#endif
		return	dsf_ErrMissingAtom;
	}
	if (!dsf_container.GetNthAtomOfID(dsf_CommandsAtom, 0, cmdsAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the commands atom.\n");
#endif
		return	dsf_ErrMissingAtom;
	}

	headAtom.GetContents(headContainer);
	defnAtom.GetContents(defnContainer);
	geodAtom.GetContents(geodContainer);
	if (!headContainer.IsWhole() || !defnContainer.IsWhole() || !geodContainer.IsWhole())
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: an atom in the metadata, definitions or geodata has a wrong length.\n");
#endif
		return dsf_ErrBadAtom;
	}

	if (!headContainer.GetNthAtomOfID(dsf_PropertyAtom, 0, propAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the properties atom.\n");
#endif
		return dsf_ErrMissingAtom;
	}
	if (!defnContainer.GetNthAtomOfID(dsf_TerrainTypesAtom, 0, tertAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the terrain types atom.\n");
#endif
		return dsf_ErrMissingAtom;
	}
	if (!defnContainer.GetNthAtomOfID(dsf_ObjectsAtom, 0, objtAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the object defs atom.\n");
#endif
		return dsf_ErrMissingAtom;
	}
	if (!defnContainer.GetNthAtomOfID(dsf_PolygonAtom, 0, polyAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the polygon defs atom.\n");
#endif
		return dsf_ErrMissingAtom;
	}
	if (!defnContainer.GetNthAtomOfID(dsf_NetworkAtom, 0, netwAtom))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We are missing the networks atom.\n");
#endif
		return dsf_ErrMissingAtom;
	}
	
	bool has_demn = defnContainer.GetNthAtomOfID(dsf_RasterNameAtom, 0, demnAtom);

	if (!propAtom.IsWhole() || !tertAtom.IsWhole() || !objtAtom.IsWhole() || !polyAtom.IsWhole() || !netwAtom.IsWhole() || (has_demn && !demnAtom.IsWhole()))
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: the last string of a table has no end.\n");
#endif
		return dsf_ErrBadAtom;
	}

	int strings = 0;
	for (const char * p = propAtom.GetFirstString(); p != NULL; p = propAtom.GetNextString(p))
		++strings;
	if (strings % 2)
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We have an odd number of property strings.\n");
#endif
		return dsf_ErrBadProperties;
	}

	vector<DSFRasterHeader_t>	rasterHeaders;
	vector<char *>				rasterData;
	if (dsf_container.GetNthAtomOfID(dsf_RasterContainerAtom, 0, demsAtom))
	{
		demsAtom.GetContents(demsContainer);
		const int error = ReadRasters(demsContainer, rasterHeaders, rasterData);
		if (error != dsf_ErrOK)
			return error;
	}
	size_t raster_names = 0;
	if (has_demn)
		for (const char * p = demnAtom.GetFirstString(); p != NULL; p = demnAtom.GetNextString(p))
			++raster_names;
	if (rasterData.size() < raster_names && !IsSigned(inStart, dsf_container.end, inStop))		// the atom with the rasters is the last one, and the only one that may be missing
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: the file is cut off, %zd of %zd rasters are missing.\n", raster_names - rasterData.size(), raster_names);
#endif
		return dsf_ErrBadAtom;
	}

#if PRINT_ATOM_SIZES
	printf("Geo data is	%d bytes.\n", geodAtom.GetContentLength());
	printf("Geo cmd  is	%d bytes.\n", cmdsAtom.GetContentLength());
#endif

	/* Read raw geodata. */

//	vector<vector<unsigned short> >	planarDataRaw;	// Per plane array of shorts
	vector<vector<double> 		>	planarData;		// Per plane array of doubles
	vector<int>						planeDepths;	// Per plane plane count
	vector<int>						planeSizes;		// Per plane length of plane
	vector<vector<double> >			planeScales;	// Per plane scaling factor
	vector<vector<double> >			planeOffsets;	// Per plane offset

//	vector<vector<unsigned int> >	planarData32Raw;// Per plane array of shorts
	vector<vector<double> >			planarData32;	// Per plane array of shorts
	vector<int>						planeDepths32;	// Per plane plane count
	vector<int>						planeSizes32;	// Per plane length of plane
	vector<vector<double> >			planeScales32;	// Per plane scaling factor
	vector<vector<double> >			planeOffsets32;	// Per plane offset


	unsigned long long numbers = 0;
	int error = ReadPools(geodContainer, def_PointPoolAtom, def_PointScaleAtom, &XAtomPlanerNumericTable::DecompressShortToDoubleInterleaved, sizeof(uint16_t), recip_65535, numbers,
							planarData, planeDepths, planeSizes, planeScales, planeOffsets);
	if (error == dsf_ErrOK)
		error = ReadPools(geodContainer, def_PointPool32Atom, def_PointScale32Atom, &XAtomPlanerNumericTable::DecompressIntToDoubleInterleaved, sizeof(uint32_t), recip_4294967295, numbers,
							planarData32, planeDepths32, planeSizes32, planeScales32, planeOffsets32);
	if (error == dsf_ErrOK)
		error = CheckCommands(cmdsAtom, planeDepths, planeSizes, planeDepths32, planeSizes32);
	if (error != dsf_ErrOK)
		return error;

	if (inCallbacks->PointPoolInfo_f)
	{
		vector<string> pp_info;

		for (int pool = 0; pool < planeSizes.size(); pool++)
		{
			char buf[128];						// a number can have 45 characters

			snprintf(buf, sizeof(buf), "p=%d s=%5d", planeDepths[pool], planeSizes[pool]);

			pp_info.push_back(buf);
			for (int plane = 0; plane < planeDepths[pool]; plane++)
			{
				snprintf(buf, sizeof(buf), "  %.5lf %.5lf", planeScales[pool][plane], planeOffsets[pool][plane]);
				pp_info.back() += buf;
			}
		}
		int divisions = 2;
		for (int pool = 0; pool < planeSizes.size(); pool++)
		{
			if (planeDepths[pool] < 2)
				continue;
			if (1.0 / planeScales[pool][0] > 0.5 + divisions ||
				1.0 / planeScales[pool][1] > 0.5 + divisions)
				divisions = min(32.0, max(1.0 / planeScales[pool][0], 1.0 / planeScales[pool][1]) + 0.5);		// a scale can be 0
		}

		bool is_overlay = true;
		for (auto str = propAtom.GetFirstString(); str != nullptr; str = propAtom.GetNextString(str))
		{
			auto str2 = propAtom.GetNextString(str);
			if(str2 != nullptr)
			{
				if (strcmp(str, "sim/overlay") == 0 && atoi(str2) == 1)
				{
					is_overlay = false;
					break;
				}
			}
			str = str2;
		}

		double min_all_pools = 32767.0;
		double max_all_pools = -32768.0;
		double min_rng_all_pools = 65535.0;
		double hgt_scale = 0.0, hgt_offs = 0.0;

		auto ptPools = GetAllPools(cmdsAtom, is_overlay);

		if (is_overlay)
			pp_info.push_back(string("# ter_pools found: " + to_string(ptPools.size())));
		else
			pp_info.push_back(string("# obj_pools found: " + to_string(ptPools.size())));

		for (auto p : ptPools)
		{
			if (planeDepths[p] <= (is_overlay ? 2 : 3))		// draped objects have no height
				continue;
			double scal = planeScales[p][is_overlay ? 2 : 3];
			double pmin = planeOffsets[p][is_overlay ? 2 : 3];
			double pmax = pmin + scal;

			if (pmin < min_all_pools) min_all_pools = pmin;
			if (pmax > max_all_pools) max_all_pools = pmax;
			if (scal < min_rng_all_pools) min_rng_all_pools = scal;
		}
		if (min_all_pools > max_all_pools)				// no heights at all: the finest step, from 0
			min_all_pools = max_all_pools = min_rng_all_pools = 0.0;
		//		pp_info.push_back(string("# pp_min=" + to_string(min_all_pools) + " pp_max" + to_string(max_all_pools)));
		//		pp_info.push_back(string("# rn_min=" + to_string(min_rng_all_pools)));

		GuessGoodHeights(min_all_pools, max_all_pools, min_rng_all_pools, hgt_scale, hgt_offs);

		inCallbacks->PointPoolInfo_f(divisions, hgt_scale, hgt_offs, pp_info, ref);
	}

	/*
	for (n = 0; n < planarData.size(); ++n)
	for (p = 0; p < planeDepths[n]; ++p)
	{
		int skip = planeDepths[n];		
		double * dst = &*planarData[n].begin() + p;
		unsigned short * src = &*planarDataRaw[n].begin() + p;
		double sc = planeScales[n][p];
		double dl = planeOffsets[n][p];
		i = planeSizes[n];
		if (sc)
		{
			while (i--)
			{
				*dst = (((double) *src) * sc * recip_65535) + dl;
				dst += skip;
				src += skip;
			}
		} else {
			while (i--)
			{
				*dst = *src;
				dst += skip;
				src += skip;
			}
		}
	}
*/			
/*
	for (n = 0; n < planarData32.size(); ++n)
	for (p = 0; p < planeDepths32[n]; ++p)
	{
		int skip = planeDepths32[n];		
		double * dst = &*planarData32[n].begin() + p;
		unsigned int * src = &*planarData32Raw[n].begin() + p;
		double sc = planeScales32[n][p];
		double dl = planeOffsets32[n][p];
		i = planeSizes32[n];
		if (sc)
		{
			while (i--)
			{
				*dst = (((double) *src) * sc * recip_4294967295) + dl;
				dst += skip;
				src += skip;
			}
		} else {
			while (i--)
			{
				*dst = *src;
				dst += skip;
				src += skip;
			}
		}
	}
	*/
//	planarData32Raw.clear();
//	planarDataRaw.clear();


	const char * str;
	int	pass_number = 0;
	if (inPasses == NULL)
	{
		static int once[2] = { dsf_CmdAll, 0 };
		inPasses = once;
	}

	while (inPasses[pass_number])
	{
		int flags = inPasses[pass_number];
		obj_elev_mode curObjMode = obj_ModeMSL;

		if (flags & dsf_CmdProps)
		{
			/* Read Properties. */
			for (str = propAtom.GetFirstString(); str != NULL; str = propAtom.GetNextString(str))
			{
				const char * str2 = propAtom.GetNextString(str);
				if (str2 == NULL)
				{
		#if DEBUG_MESSAGES
					printf("DSF ERROR: We have an odd number of property strings.  The overhanging property is: %s\n", str);
		#endif
					return dsf_ErrBadProperties;
				}
				inCallbacks->AcceptProperty_f(str, str2, ref);
				str = str2;
			}
		}

		if (flags & dsf_CmdDefs)
		{
			/* Send definitions. */

			for (str = tertAtom.GetFirstString(); str != NULL; str = tertAtom.GetNextString(str))
				if(!inCallbacks->AcceptTerrainDef_f(str, ref))
					return dsf_ErrCanceled;

			for (str = objtAtom.GetFirstString(); str != NULL; str = objtAtom.GetNextString(str))
				if(!inCallbacks->AcceptObjectDef_f(str, ref))
					return dsf_ErrCanceled;				

			for (str = polyAtom.GetFirstString(); str != NULL; str = polyAtom.GetNextString(str))
				if(!inCallbacks->AcceptPolygonDef_f(str, ref))
					return dsf_ErrCanceled;				

			for (str = netwAtom.GetFirstString(); str != NULL; str = netwAtom.GetNextString(str))
				if(!inCallbacks->AcceptNetworkDef_f(str, ref))
					return dsf_ErrCanceled;				

			if(has_demn)
			for (str = demnAtom.GetFirstString(); str != NULL; str = demnAtom.GetNextString(str))
				if(!inCallbacks->AcceptRasterDef_f(str, ref))
				return dsf_ErrCanceled;
			
		}

		if(flags & dsf_CmdRaster)
		{
			for (size_t r = 0; r < rasterHeaders.size(); ++r)
			{
				DSFRasterHeader_t h = rasterHeaders[r];
				inCallbacks->AddRasterData_f(&h, rasterData[r], ref);
			}
		}


	/* Now we're ready to do the commands. */

		unsigned int		currentDefinition = 0xFFFFFFFF;
		unsigned int		roadSubtype = 0xFFFFFFFF;
		unsigned short		currentPool = 0xFFFF;
		unsigned int		junctionOffset = 0xFFFFFFFF;
		double				patchLODNear = -1.0;
		double				patchLODFar = -1.0;
		unsigned char		patchFlags = 0xFF;
		bool				patchOpen = false;
		double *			currentPoolPtr = NULL;
		double *			currentPoolPtr32 = NULL;
		int					currentDepth = -1;
		int					currentDepth32 = -1;

	cmdsAtom.Reset();
	while (!cmdsAtom.Done())
	{
		unsigned int	commentLen;
		unsigned int	index, index1, index2;
		unsigned int	count, counter;

		double*			segCoord;
		bool			hasCurve;

		unsigned short	polyParam;

//		vector<double>	triCoord;
		unsigned short	pool;

		unsigned char	cmdID = cmdsAtom.ReadUInt8();
		switch(cmdID) {


		/**************************************************************************************************************
		 * STATE COMMANDS
		 **************************************************************************************************************/
		case dsf_Cmd_Reserved					:
#if DEBUG_MESSAGES
			printf("DSF ERROR: We hit the reserved command.\n");
#endif
			return dsf_ErrBadCommand;
		case dsf_Cmd_PoolSelect					:
			currentPool = cmdsAtom.ReadUInt16();
			if (currentPool >= planarData.size() && currentPool >= planarData32.size())
			{
#if DEBUG_MESSAGES
				printf("DSF ERROR: Pool out of range at pool select.  Desired = %d.  Normal pools = %zd.  32-bit pools = %zd.\n", 
						currentPool, planarData.size(), planarData32.size());
#endif
				return dsf_ErrPoolOutOfRange;
			}
			
			if (currentPool < planarData.size())	{ currentPoolPtr   = planarData  [currentPool].data(); currentDepth   = planeDepths  [currentPool]; } else currentPoolPtr = NULL;
			if (currentPool < planarData32.size())	{ currentPoolPtr32 = planarData32[currentPool].data(); currentDepth32 = planeDepths32[currentPool]; } else currentPoolPtr32 = NULL;
			break;
		case dsf_Cmd_JunctionOffsetSelect		:
			junctionOffset = cmdsAtom.ReadUInt32();
			break;
		case dsf_Cmd_SetDefinition8				:
			currentDefinition = cmdsAtom.ReadUInt8();
			break;
		case dsf_Cmd_SetDefinition16			:
			currentDefinition = cmdsAtom.ReadUInt16();
			break;
		case dsf_Cmd_SetDefinition32			:
			currentDefinition = cmdsAtom.ReadUInt32();
			break;
		case dsf_Cmd_SetRoadSubtype8:
			roadSubtype = cmdsAtom.ReadUInt8();
			break;




		/**************************************************************************************************************
		 * OBJECT COMMANDS
		 **************************************************************************************************************/
		case dsf_Cmd_Object						:
			index = cmdsAtom.ReadUInt16();
			if (flags & dsf_CmdObjects)
			{
				inCallbacks->AddObjectWithMode_f(currentDefinition, DECODE_SCALED_CURRENT(index), planeDepths[currentPool] == 4 ? curObjMode : obj_ModeDraped, ref);
			}
			break;
		case dsf_Cmd_ObjectRange				:
			index1 = cmdsAtom.ReadUInt16();
			index2 = cmdsAtom.ReadUInt16();
				if (flags & dsf_CmdObjects)
			for (index = index1; index < index2; ++index)
			{
				inCallbacks->AddObjectWithMode_f(currentDefinition, DECODE_SCALED_CURRENT(index), planeDepths[currentPool] == 4 ? curObjMode : obj_ModeDraped, ref);
			}
			break;



		/**************************************************************************************************************
		 * NETWORK COMMANDS
		 **************************************************************************************************************/
		case dsf_Cmd_NetworkChain				:
			count = cmdsAtom.ReadUInt8();
			hasCurve = planeDepths32[currentPool] >= 7;
			for (counter = 0; counter < count; ++counter)
			{
				index = junctionOffset + cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdVectors)
					{
					segCoord = DECODE_SCALED32_CURRENT(index);
					if (segCoord[3]) {
					if (counter > 0)
							inCallbacks->EndSegment_f(segCoord, hasCurve, ref);
					if (counter < (count-1))
							inCallbacks->BeginSegment_f(currentDefinition, roadSubtype, segCoord, hasCurve, ref);
					} else {
#if DEBUG_MESSAGES
						if(counter == 0 || counter == count-1)
							printf("DSF ERROR: Road contains a shape point for one of it's ends.\n");
#endif			

						inCallbacks->AddSegmentShapePoint_f(segCoord, hasCurve, ref);
			}
				}
			}			
			break;
		case dsf_Cmd_NetworkChainRange			:
			index1 = junctionOffset + cmdsAtom.ReadUInt16();
			index2 = junctionOffset + cmdsAtom.ReadUInt16();
			hasCurve = planeDepths32[currentPool] >= 7;
				if (flags & dsf_CmdVectors)
			for (index = index1; index < index2; ++index)
			{
				segCoord = DECODE_SCALED32_CURRENT(index);
				if (segCoord[3])
				{
					if (index != index1)
						inCallbacks->EndSegment_f(segCoord, hasCurve, ref);
					if (index != (index2-1))
						inCallbacks->BeginSegment_f(currentDefinition, roadSubtype, segCoord, hasCurve, ref);					
				} else
					inCallbacks->AddSegmentShapePoint_f(segCoord, hasCurve, ref);
			}
			break;
		case dsf_Cmd_NetworkChain32		:
			count = cmdsAtom.ReadUInt8();
			hasCurve = planeDepths32[currentPool] >= 7;
			for (counter = 0; counter < count; ++counter)
			{
				index = cmdsAtom.ReadUInt32();
					if (flags & dsf_CmdVectors)
					{
					segCoord = DECODE_SCALED32_CURRENT(index);
					if (segCoord[3]) {
					if (counter > 0)
							inCallbacks->EndSegment_f(segCoord, hasCurve, ref);
					if (counter < (count-1))
							inCallbacks->BeginSegment_f(currentDefinition, roadSubtype, segCoord, hasCurve, ref);
				} else
						inCallbacks->AddSegmentShapePoint_f(segCoord, hasCurve, ref);
			}
				}
			break;


		/**************************************************************************************************************
		 * POLYGON COMMANDS
		 **************************************************************************************************************/
		case dsf_Cmd_Polygon:
			polyParam = cmdsAtom.ReadUInt16();
			count = cmdsAtom.ReadUInt8();
			if (flags & dsf_CmdPolys)
			{
//				print_scale(currentPool);
				inCallbacks->BeginPolygon_f(currentDefinition, polyParam, planeDepths[currentPool], ref);
				inCallbacks->BeginPolygonWinding_f(ref);
			}
			while(count--)
			{
				index = cmdsAtom.ReadUInt16();
				if (flags & dsf_CmdPolys)
				{
					inCallbacks->AddPolygonPoint_f(DECODE_SCALED_CURRENT(index), ref);
				}
			}
			if (flags & dsf_CmdPolys)
			{
				inCallbacks->EndPolygonWinding_f(ref);
				inCallbacks->EndPolygon_f(ref);
			}
			break;

		case dsf_Cmd_PolygonRange:
			polyParam = cmdsAtom.ReadUInt16();
			index1 = cmdsAtom.ReadUInt16();
			index2 = cmdsAtom.ReadUInt16();
			if (flags & dsf_CmdPolys)
			{
//				print_scale(currentPool);
				inCallbacks->BeginPolygon_f(currentDefinition, polyParam, planeDepths[currentPool], ref);
				inCallbacks->BeginPolygonWinding_f(ref);
				for (index = index1; index < index2; ++index)
				{
					inCallbacks->AddPolygonPoint_f(DECODE_SCALED_CURRENT(index), ref);
				}
				inCallbacks->EndPolygonWinding_f(ref);
				inCallbacks->EndPolygon_f(ref);
			}
			break;

		case dsf_Cmd_NestedPolygon:
			polyParam = cmdsAtom.ReadUInt16();
			count = cmdsAtom.ReadUInt8();
			if (flags & dsf_CmdPolys)
			{
//				print_scale(currentPool);
				inCallbacks->BeginPolygon_f(currentDefinition, polyParam, planeDepths[currentPool], ref);
			}
			while(count--)
			{
				if (flags & dsf_CmdPolys)
					inCallbacks->BeginPolygonWinding_f(ref);
				counter = cmdsAtom.ReadUInt8();
				while (counter--)
				{
					index = cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdPolys)
					{
						inCallbacks->AddPolygonPoint_f(DECODE_SCALED_CURRENT(index), ref);
					}
				}
				if (flags & dsf_CmdPolys)
					inCallbacks->EndPolygonWinding_f(ref);
			}
			if (flags & dsf_CmdPolys)
				inCallbacks->EndPolygon_f(ref);
			break;

		case dsf_Cmd_NestedPolygonRange:
			polyParam = cmdsAtom.ReadUInt16();
			count = cmdsAtom.ReadUInt8();
			index1 = cmdsAtom.ReadUInt16();
			if (flags & dsf_CmdPolys)
			{
//				print_scale(currentPool);
				inCallbacks->BeginPolygon_f(currentDefinition, polyParam, planeDepths[currentPool], ref);
			}
			while(count--)
			{
				if (flags & dsf_CmdPolys)
					inCallbacks->BeginPolygonWinding_f(ref);
				index2 = cmdsAtom.ReadUInt16();
				if (flags & dsf_CmdPolys)
				{
					for (index = index1; index < index2; ++index)
					{
						inCallbacks->AddPolygonPoint_f(DECODE_SCALED_CURRENT(index), ref);
					}
					inCallbacks->EndPolygonWinding_f(ref);
				}
				index1 = index2;
			}
			if (flags & dsf_CmdPolys)
				inCallbacks->EndPolygon_f(ref);
			break;


		/**************************************************************************************************************
		 * TERRAIN COMMANDS
		 **************************************************************************************************************/

		case dsf_Cmd_TerrainPatch				:
				if (flags & dsf_CmdPatches)
				{
			if (patchOpen) inCallbacks->EndPatch_f(ref);
//			print_scales(currentPool);
			inCallbacks->BeginPatch_f(currentDefinition, patchLODNear, patchLODFar, patchFlags, planeDepths[currentPool], ref);
				}
			patchOpen = true;
			break;
		case dsf_Cmd_TerrainPatchFlags			:
				if (flags & dsf_CmdPatches)
			if (patchOpen) inCallbacks->EndPatch_f(ref);
//			print_scales(currentPool);
			patchFlags = cmdsAtom.ReadUInt8();
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPatch_f(currentDefinition, patchLODNear, patchLODFar, patchFlags, planeDepths[currentPool], ref);
			patchOpen = true;
			break;
		case dsf_Cmd_TerrainPatchFlagsLOD		:
				if (flags & dsf_CmdPatches)
			if (patchOpen) inCallbacks->EndPatch_f(ref);
//			print_scales(currentPool);
			patchFlags = cmdsAtom.ReadUInt8();
			patchLODNear = cmdsAtom.ReadFloat32();
			patchLODFar = cmdsAtom.ReadFloat32();
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPatch_f(currentDefinition, patchLODNear, patchLODFar, patchFlags, planeDepths[currentPool], ref);
			patchOpen = true;
			break;


		case dsf_Cmd_Triangle					:
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPrimitive_f(dsf_Tri, ref);
			count = cmdsAtom.ReadUInt8();
			for (counter = 0; counter < count; ++counter)
			{
				index = cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdPatches)
					{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED_CURRENT(index), ref);
			}
				}
				if (flags & dsf_CmdPatches)
			inCallbacks->EndPrimitive_f(ref);
			break;
		case dsf_Cmd_TriangleCrossPool:
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPrimitive_f(dsf_Tri, ref);
			count = cmdsAtom.ReadUInt8();
			for (counter = 0; counter < count; ++counter)
			{
				pool = cmdsAtom.ReadUInt16();
				if (pool >= planarData.size())
				{
#if DEBUG_MESSAGES
					printf("DSF ERROR: Pool out of range at triange cross-pool.  Desired = %d.  Normal pools = %zd.\n", pool, planarData.size());
#endif
					return dsf_ErrPoolOutOfRange;
				}
				index = cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdPatches)
					{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED(index, pool, planarData, planeDepths), ref);
			}
				}
				if (flags & dsf_CmdPatches)
			inCallbacks->EndPrimitive_f(ref);
			break;

		case dsf_Cmd_TriangleRange				:
			index1 = cmdsAtom.ReadUInt16();
			index2 = cmdsAtom.ReadUInt16();
				if (flags & dsf_CmdPatches)
				{
			inCallbacks->BeginPrimitive_f(dsf_Tri, ref);
			for (index = index1; index < index2; ++index)
			{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED_CURRENT(index), ref);
			}
			inCallbacks->EndPrimitive_f(ref);
				}
			break;
		case dsf_Cmd_TriangleStrip					:
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPrimitive_f(dsf_TriStrip, ref);
			count = cmdsAtom.ReadUInt8();
			for (counter = 0; counter < count; ++counter)
			{
				index = cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdPatches)
					{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED_CURRENT(index), ref);
			}
				}
				if (flags & dsf_CmdPatches)
			inCallbacks->EndPrimitive_f(ref);
			break;
		case dsf_Cmd_TriangleStripCrossPool:
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPrimitive_f(dsf_TriStrip, ref);
			count = cmdsAtom.ReadUInt8();
			for (counter = 0; counter < count; ++counter)
			{
				pool = cmdsAtom.ReadUInt16();
				if (pool >= planarData.size())
				{
#if DEBUG_MESSAGES
					printf("DSF ERROR: Pool out of range at triange strip cross-pool.  Desired = %d.  Normal pools = %zd.\n", pool, planarData.size());
#endif
					return dsf_ErrPoolOutOfRange;
				}
				index = cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdPatches)
					{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED(index, pool, planarData, planeDepths), ref);
			}
				}
				if (flags & dsf_CmdPatches)
			inCallbacks->EndPrimitive_f(ref);
			break;

		case dsf_Cmd_TriangleStripRange				:
			index1 = cmdsAtom.ReadUInt16();
			index2 = cmdsAtom.ReadUInt16();
				if (flags & dsf_CmdPatches)
				{
			inCallbacks->BeginPrimitive_f(dsf_TriStrip, ref);
			for (index = index1; index < index2; ++index)
			{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED_CURRENT(index), ref);
			}
			inCallbacks->EndPrimitive_f(ref);
				}
			break;
		case dsf_Cmd_TriangleFan					:
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPrimitive_f(dsf_TriFan, ref);

			count = cmdsAtom.ReadUInt8();
			for (counter = 0; counter < count; ++counter)
			{
				index = cmdsAtom.ReadUInt16();
					if (flags & dsf_CmdPatches)
					{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED_CURRENT(index), ref);
			}
				}
				if (flags & dsf_CmdPatches)
			inCallbacks->EndPrimitive_f(ref);
			break;
		case dsf_Cmd_TriangleFanCrossPool:
				if (flags & dsf_CmdPatches)
			inCallbacks->BeginPrimitive_f(dsf_TriFan, ref);
			count = cmdsAtom.ReadUInt8();
			
			for (counter = 0; counter < count; ++counter)
			{
				pool = cmdsAtom.ReadUInt16();
				if (pool >= planarData.size())
				{
#if DEBUG_MESSAGES
					printf("DSF ERROR: Pool out of range at triange fan cross-pool.  Desired = %d.  Normal pools = %zd.\n", pool, planarData.size());
#endif
					return dsf_ErrPoolOutOfRange;
				}
				index = cmdsAtom.ReadUInt16();

					if (flags & dsf_CmdPatches)
					{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED(index, pool, planarData, planeDepths), ref);
			}
				}
				if (flags & dsf_CmdPatches)
			inCallbacks->EndPrimitive_f(ref);
			
			break;

		case dsf_Cmd_TriangleFanRange				:
			index1 = cmdsAtom.ReadUInt16();
			index2 = cmdsAtom.ReadUInt16();
				if (flags & dsf_CmdPatches)
				{
			inCallbacks->BeginPrimitive_f(dsf_TriFan, ref);
			for (index = index1; index < index2; ++index)
			{
					inCallbacks->AddPatchVertex_f(DECODE_SCALED_CURRENT(index), ref);
			}
			inCallbacks->EndPrimitive_f(ref);
				}
			break;



		/**************************************************************************************************************
		 * COMMENT COMMANDS
		 **************************************************************************************************************/
		case dsf_Cmd_Comment8					:
			commentLen = cmdsAtom.ReadUInt8();
			if(commentLen > 1)
			{
				uint16_t ctype = cmdsAtom.ReadUInt16();
				commentLen -= sizeof(ctype);
				if(ctype == dsf_Comment_Filter && commentLen == sizeof(int32_t))
				{
					int32_t filter_idx = cmdsAtom.ReadSInt32();
					commentLen -= sizeof(filter_idx);
					inCallbacks->SetFilter_f(filter_idx, ref);
				}
				if(ctype == dsf_Comment_AGL && commentLen == sizeof(int32_t))
				{
					int32_t want_agl = cmdsAtom.ReadSInt32();
					commentLen -= sizeof(want_agl);
					curObjMode = want_agl ? obj_ModeAGL : obj_ModeMSL;
				}
			}
			cmdsAtom.Advance(commentLen);
			break;
		case dsf_Cmd_Comment16					:
			commentLen = cmdsAtom.ReadUInt16();
			if(commentLen > 1)
			{
				uint16_t ctype = cmdsAtom.ReadUInt16();
				commentLen -= sizeof(ctype);
				if(ctype == dsf_Comment_Filter && commentLen == sizeof(int32_t))
				{
					int32_t filter_idx = cmdsAtom.ReadSInt32();
					commentLen -= sizeof(filter_idx);
					inCallbacks->SetFilter_f(filter_idx, ref);
				}
				if(ctype == dsf_Comment_AGL && commentLen == sizeof(int32_t))
				{
					int32_t want_agl = cmdsAtom.ReadSInt32();
					commentLen -= sizeof(want_agl);
					curObjMode = want_agl ? obj_ModeAGL : obj_ModeMSL;
				}
			}
			cmdsAtom.Advance(commentLen);
			break;
		case dsf_Cmd_Comment32					:
			commentLen = cmdsAtom.ReadUInt32();
			if(commentLen > 1)
			{
				uint16_t ctype = cmdsAtom.ReadUInt16();
				commentLen -= sizeof(ctype);
				if(ctype == dsf_Comment_Filter && commentLen == sizeof(int32_t))
				{
					int32_t filter_idx = cmdsAtom.ReadSInt32();
					commentLen -= sizeof(filter_idx);
					inCallbacks->SetFilter_f(filter_idx, ref);
				}
				if(ctype == dsf_Comment_AGL && commentLen == sizeof(int32_t))
				{
					int32_t want_agl = cmdsAtom.ReadSInt32();
					commentLen -= sizeof(want_agl);
					curObjMode = want_agl ? obj_ModeAGL : obj_ModeMSL;
				}
			}
			cmdsAtom.Advance(commentLen);
			break;
		default:
#if DEBUG_MESSAGES
		printf("DSF ERROR: We have an unknown command 0x%02X\n", cmdID);
#endif
			return dsf_ErrBadCommand;
		}
	}
	if (patchOpen) inCallbacks->EndPatch_f(ref);

	if (cmdsAtom.Overrun())
	{
#if DEBUG_MESSAGES
		printf("DSF ERROR: We overran the command atom.\n");
#endif
		return dsf_ErrMisformattedCommandAtom;
		}

		if (!inCallbacks->NextPass_f(pass_number, ref))
			return dsf_ErrUserCancel;

		++pass_number;

	}

	return dsf_ErrOK;
}

#pragma mark -
