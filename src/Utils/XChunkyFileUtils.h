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
#ifndef XCHUNKYFILEUTILS_H
#define XCHUNKYFILEUTILS_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#if BIG
	#if APL
		#include <libkern/OSByteOrder.h>
		#define SWAP16(x) (OSSwapConstInt16(x))
		#define SWAP32(x) (OSSwapConstInt32(x))
		#define SWAP64(x) (OSSwapConstInt64(x))
	#else
		#error we do not have non-apple big endian swapping routines.
	#endif
#elif LIL
	#define SWAP16(x) (x)
	#define SWAP32(x) (x)
	#define SWAP64(x) (x)
#else
	#error endian not defined
#endif

struct	XAtomHeader_t {
	uint32_t	id;
	uint32_t	length;
};


enum {
	xpna_Mode_Raw = 0,
	xpna_Mode_Differenced = 1,
	xpna_Mode_RLE = 2,
	xpna_Mode_RLE_Differenced = 3
};


/********************************************************************************
 * CHUNKY FILE READING UTILITIES
 ********************************************************************************
 * All of our reading utilities work on memory - we just use XMappedFile to memory-
 * map the file and away we go.
 *
 */

/*
 * XSpan - this is just a range of memory.  'begin' points to the first byte,
 * and 'end' points to one byte AFTER the last byte in the span.  Its length is
 * end - begin.
 *
 */
struct	XSpan {

	XSpan();

	char *	begin;
	char *	end;
};

/*
 * An atom is a span...the first 8 bytes are the header, and the rest
 * are the contents.  The contents can be returned as a span, which
 * can be handy...
 *
 */
struct	XAtom : public XSpan {

	uint32_t	GetID(void);
	uint32_t	GetContentLength(void);
	uint32_t	GetContentLengthWithHeader(void);
	void		GetContents(XSpan& outContents);

	bool		GetNext(const XSpan& inContainer, XAtom& outNext);		// false also if the next one doesn't fit into the container

};

/*
 * An atom container is a span as well...it is simply the memory for
 * all of the atoms in a row.
 * From this we can extract individual atoms.
 *
 */
struct	XAtomContainer : public XSpan {

	bool	GetFirst(XAtom& outAtom);
	bool	IsWhole(void);					// Whether it has nothing but atoms, and all of the last one

	int		CountAtoms(void);
	int 	CountAtomsOfID(uint32_t inID);

	bool	GetNthAtom(int inIndex, XAtom& outAtom);
	bool	GetNthAtomOfID(uint32_t inID, int inIndex, XAtom& outAtom);

};

/*
 * An atom of null-terminated C strings.
 *
 */
struct	XAtomStringTable : public XAtom {

	bool			IsWhole(void);			// Whether the last string has an end. Without it the others read past the atom.
	const char *	GetFirstString(void);
	const char *	GetNextString(const char * inString);
	const char *	GetNthString(int inIndex);

};


/*
 * An atom of compressed numeric data.
 *
 */
struct	XAtomPlanerNumericTable : public XAtom {

	int		GetArraySize(void);
	int		GetPlaneCount(void);

	// doc this!!
	int 	DecompressShortToDoubleInterleaved(
					int		numberOfPlanes,
					int		planeSize,
					double *ioPlaneBuffer,
					double *ioScales,
					double inReduce,
					double *ioOffsets);

	int 	DecompressIntToDoubleInterleaved(
					int		numberOfPlanes,
					int		planeSize,
					double *ioPlaneBuffer,
					double *ioScales,
					double inReduce,
					double *ioOffsets);

	
	/* These routines decompress the data into a set of planes.
	 * They return the number of planes filled, but will never
	 * exceed numberOfPlanes. */
	int		DecompressShort(
						int		numberOfPlanes,
						int		planeSize,
						int		interleaved,
						int16_t * ioPlaneBuffer);
	int		DecompressInt(
						int		numberOfPlanes,
						int		planeSize,
						int		interleaved,
						int32_t * ioPlaneBuffer);
	int		DecompressFloat(
						int		numberOfPlanes,
						int		planeSize,
						int		interleaved,
						float * ioPlaneBuffer);
	int		DecompressDouble(
						int		numberOfPlanes,
						int		planeSize,
						int		interleaved,
						double * ioPlaneBuffer);

};

/*
 * An atom of packed data...useful for reading by type
 * and dealing with endian swaps.
 *
 */
struct	XAtomPackedData : public XAtom {

	void	Reset(void)			{ position = begin + sizeof(XAtomHeader_t); }
	bool	Done(void)			{ return position >= end;					}
	bool	Overrun(void)		{ return position > end;					}

	// These return 0 if the atom has not that many bytes left. Then it is overrun, and done.
	uint8_t				ReadUInt8 (void)	{ return Read<uint8_t >(); }
	int8_t				ReadSInt8 (void)	{ return Read<int8_t  >(); }
	uint16_t			ReadUInt16(void)	{ uint16_t v = Read<uint16_t>(); return SWAP16(v); }
	int16_t				ReadSInt16(void)	{ int16_t  v = Read<int16_t >(); return SWAP16(v); }
	uint32_t			ReadUInt32(void)	{ uint32_t v = Read<uint32_t>(); return SWAP32(v); }
	int32_t				ReadSInt32(void)	{ int32_t  v = Read<int32_t >(); return SWAP32(v); }
	float				ReadFloat32(void)	{ uint32_t i = ReadUInt32(); float v; memcpy(&v, &i, sizeof(v)); return v; }
	double				ReadFloat64(void) 	{ uint64_t i = Read<uint64_t>(); i = SWAP64(i); double v; memcpy(&v, &i, sizeof(v)); return v; }

	void				Advance(size_t bytes)	{ if (Has(bytes)) position += bytes; else position = end + 1; }
	bool				Has(size_t bytes)		{ return position <= end && (size_t) (end - position) >= bytes; }

	char *		position;

private:
	template <class T>
	T					Read(void)
	{
		T v = 0;
		if (Has(sizeof(v)))
			memcpy(&v, position, sizeof(v));		// it can be at an odd address
		Advance(sizeof(v));
		return v;
	}

};


/********************************************************************************
 * CHUNKY FILE WRITING UTILITIES
 ********************************************************************************
 *
 *
 */

struct StFileSizeDebugger {
	StFileSizeDebugger(FILE * inFile, const char * label);
	~StFileSizeDebugger();

	FILE *			mFile;
	int32_t			mAtomStart;
	const char *	mLabel;
};

struct	StAtomWriter {
	StAtomWriter(FILE * inFile, uint32_t inID, bool no_show_size_debug=false);
	~StAtomWriter();

	bool			mNoSize;
	FILE *			mFile;
	int32_t			mAtomStart;
	uint32_t		mID;
};

void	WritePlanarNumericAtomShort(
							FILE *		file,
							int			numberOfPlanes,
							int			planeSize,
							int			encodeMode,
							int			interleaved,
							int16_t *	ioData);

void	WritePlanarNumericAtomInt(
							FILE *		file,
							int			numberOfPlanes,
							int			planeSize,
							int			encodeMode,
							int			interleaved,
							int32_t *	ioData);

void	WritePlanarNumericAtomFloat(
							FILE *		file,
							int			numberOfPlanes,
							int			planeSize,
							int			encodeMode,
							int			interleaved,
							float *		ioData);

void	WritePlanarNumericAtomDouble(
							FILE *		file,
							int			numberOfPlanes,
							int			planeSize,
							int			encodeMode,
							int			interleaved,
							double *	ioData);

void			WriteUInt8  (FILE * fi,			uint8_t	 v);
void			WriteSInt8  (FILE * fi, 		 int8_t	 v);
void			WriteUInt16 (FILE * fi,			uint16_t v);
void			WriteSInt16 (FILE * fi, 		 int16_t v);
void			WriteUInt32 (FILE * fi,			uint32_t v);
void			WriteSInt32 (FILE * fi, 		 int32_t v);
void			WriteFloat32(FILE * fi,			 float   v);
void			WriteFloat64(FILE * fi,			 double  v);


#endif
