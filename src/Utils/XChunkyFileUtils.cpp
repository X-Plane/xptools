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
#include "XChunkyFileUtils.h"
#include <vector>
#include <string.h>


using std::vector;

inline int16_t	SwapValueTyped(int16_t v ) { return (int16_t ) SWAP16(v); }
inline uint16_t	SwapValueTyped(uint16_t v) { return (uint16_t) SWAP16(v); }
inline int32_t	SwapValueTyped(int32_t v ) { return (int32_t ) SWAP32(v); }
inline uint32_t	SwapValueTyped(uint32_t v) { return (uint32_t) SWAP32(v); }
inline float	SwapValueTyped(float v	 ) { return (float   ) SWAP32(v); }
inline double	SwapValueTyped(double v	 ) { return (double  ) SWAP64(v); }

// Both decoders return 0 behind the end of the atom, and are not ok any more.

#pragma mark class FlatDecoder

template <class T>
class	FlatDecoder {
public:

	uint8_t *	p;
	uint8_t *	end;
	bool		ok;

	FlatDecoder(uint8_t * mem, uint8_t * inEnd) : p(mem), end(inEnd), ok(true)
	{
	}

	T	Fetch(void)
	{
		T retval = 0;
		if ((size_t) (end - p) < sizeof(T))
		{
			ok = false;
			return retval;
		}
		memcpy(&retval, p, sizeof(T));
		p += sizeof(T);
		return retval;
	}

	uint8_t * EndPos(void)
	{
		return p;
	}
};

#pragma mark class RLEDecoder
template <class T>
class	RLEDecoder {
public:

	uint8_t *	p;
	uint8_t *	end;
	bool	ok;
	bool	is_run;
	bool	is_individual;
	int		run_length;

	RLEDecoder(uint8_t * mem, uint8_t * inEnd)
	{
		p = mem;
		end = inEnd;
		ok = true;
		is_run = is_individual = false;
		run_length = 0;
	}

	T	Fetch(void)
	{
		T	retVal = 0;
		if (!is_run && !is_individual)
		{
			if (p >= end || (*p & 0x7F) == 0)
			{
				ok = false;
				return retVal;
			}
			uint8_t code = *p++;
			if (code & 0x80)
			{
				is_run = true;
			} else {
				is_individual = true;
			}
			run_length = code & 0x7F;
		}
		if ((size_t) (end - p) < sizeof(T))
		{
			ok = false;
			return retVal;
		}
		memcpy(&retVal, p, sizeof(T));
		if (is_individual || run_length == 1)
			p += sizeof(T);
		if (run_length == 1)
			is_run = is_individual = false;
		else
			--run_length;
		return retVal;
	}

	uint8_t *	EndPos(void)
	{
		return p;
	}
};


#pragma mark class FlatEncoder
template <class T>
class	FlatEncoder {
public:

		FILE *		file;

	FlatEncoder(FILE * inFile) : file(inFile)
	{
	}

	void Accum(T value)
	{
		fwrite(&value, sizeof(value), 1, file);
	}

	void Done(void)
	{
	}
};

#pragma mark class RLEEncoder
template <class T>
class	RLEEncoder {
public:

	// A note on how this encoder works: it can be in one of four states:
	// having no data and neutral, having one item and neutral, or having
	// two or more items and being in a heterogenous or homogenous run.

		FILE *		file;
		vector<T>	run;
		bool		is_run;
		bool		is_individual;
		int			run_length;

	RLEEncoder(FILE * inFile)
	{
		file = inFile;
		run_length = 0;
		is_run = false;
		is_individual = false;
	}

	void Accum(T value)
	{
		uint8_t			token;
		T				item;

		if (is_run)
		{
			if (value == run.back())
			{
				if (run_length == 127)
				{
					// Run is max length - emit the run and go to neutral
					// with this one item.
					token = 0x80 | run_length;
					fwrite(&token, sizeof(token), 1, file);
					item = run[0];
					fwrite(&item, sizeof(item), 1, file);
					is_run = false;
					run.clear();
					run.push_back(value);
				} else {
					// Accum onto run
					++run_length;
				}
			} else {
				// Emit the run, accum this one, but stay neutral
				token = 0x80 | run_length;
				fwrite(&token, sizeof(token), 1, file);
				item = run[0];
				fwrite(&item, sizeof(item), 1, file);
				is_run = false;
				run.clear();
				run.push_back(value);
			}

		} else if (is_individual)
		{
			if (value != run.back())
			{
				if (run.size() == 127)
				{
					// The run is too long.  Emit,
					// go to neutral with this one item.
					token = run.size();
					fwrite(&token, sizeof(token), 1, file);
					fwrite(&*run.begin(), sizeof(T), run.size(), file);
					is_individual = false;
					run.clear();
					run.push_back(value);
				} else {
					// Accum this onto the run
					run.push_back(value);
				}
			} else {
				// This case is funky: we have a set of individual
				// items and the last matches this new one.  We are
				// going to use that last item from the individual run
				// as the start of a homogenous run.  Why?  Well, first
				// of all we know we can.  Any defined individual run has
				// at least two items.  And since virtually all of the items
				// we store are bigger than a char, it's always cheaper to
				// make a homogenous run even if it's only two items, AND
				// even if it orphans a one-item individual run too.
				// In other words, for 32-bit and larger items, this is good:
				// 1 A 2' B 1 C 2' D for ABBCDD (28 bytes compressed into 20).

				// Pop one off of the run
				// Emit the run
				// Set up a new run with these two items

				run.pop_back();
				token = run.size();
				fwrite(&token, sizeof(token), 1, file);
				fwrite(&*run.begin(), sizeof(T), run.size(), file);
				is_individual = false;
				is_run = true;
				run.clear();
				run.push_back(value);
				run_length = 2;

			}
		} else {
			if (!run.empty())
			{
				if (run.back() == value)
				{
					// start a homgenous run from neutural
					is_run = true;
					run_length = 2;
				} else {
					// start a heterogeneous run neutral
					run.push_back(value);
					is_individual = true;
				}
			} else {
				// Accum this one, stay neutral
				run.push_back(value);
			}
		}

	}

	void Done(void)
	{
		uint8_t			token;
		T				item;

		if (is_run)
		{
			// dump the run
			token = 0x80 | run_length;
			fwrite(&token, sizeof(token), 1, file);
			item = run[0];
			fwrite(&item, sizeof(item), 1, file);

		} else if (is_individual) {
			// dump the run
			token = run.size();
			fwrite(&token, sizeof(token), 1, file);
			fwrite(&*run.begin(), sizeof(T), run.size(), file);
		} else if (!run.empty()) {
			// make a one-item individual run
			token = run.size();
			fwrite(&token, sizeof(token), 1, file);
			fwrite(&*run.begin(), sizeof(T), run.size(), file);
		}
	}

};






#pragma mark -

XSpan::XSpan() :
	begin(NULL), end(NULL)
{
}


static XAtomHeader_t	GetHeader(const char * atom)
{
	XAtomHeader_t	header;
	memcpy(&header, atom, sizeof(header));		// it can be at an odd address
	return header;
}

uint32_t	XAtom::GetID(void)
{
	if (begin == NULL) return 0;
	return SWAP32(GetHeader(begin).id);
}

uint32_t	XAtom::GetContentLength(void)
{
	if (begin == NULL) return 0;
	return SWAP32(GetHeader(begin).length) - sizeof(XAtomHeader_t);
}

uint32_t	XAtom::GetContentLengthWithHeader(void)
{
	if (begin == NULL) return 0;
	return SWAP32(GetHeader(begin).length);
}

void			XAtom::GetContents(XSpan& outContents)
{
	outContents.begin = begin + sizeof(XAtomHeader_t);
	outContents.end = end;
}

// Whether there is a whole atom at this place of the container
static bool		GetAtomAt(char * at, const XSpan& inContainer, XAtom& outAtom)
{
	if (at >= inContainer.end || (size_t) (inContainer.end - at) < sizeof(XAtomHeader_t))
		return false;
	const uint32_t length = SWAP32(GetHeader(at).length);
	if (length < sizeof(XAtomHeader_t) || length > (size_t) (inContainer.end - at))
		return false;
	outAtom.begin = at;
	outAtom.end = at + length;
	return true;
}

bool			XAtom::GetNext(const XSpan& inContainer, XAtom& outNext)
{
	return GetAtomAt(end, inContainer, outNext);
}

bool	XAtomContainer::GetFirst(XAtom& outAtom)
{
	// I don't have a header - I'm a a span, dude!
	return GetAtomAt(begin, *this, outAtom);
}

bool	XAtomContainer::IsWhole(void)
{
	XAtom	atom, next;
	if (!GetFirst(atom))
		return begin == end;
	while (atom.GetNext(*this, next))
		atom = next;
	return atom.end == end;
}

int		XAtomContainer::CountAtoms(void)
{
	int n = 0;
	XAtom	atom, next;
	if (!GetFirst(atom))
		return 0;
	do {
		++n;
		if (!atom.GetNext(*this, next))
			break;
		atom = next;
	} while (1);

	return n;
}

int 	XAtomContainer::CountAtomsOfID(uint32_t inID)
{
	int n = 0;
	XAtom	atom, next;
	if (!GetFirst(atom))
		return 0;
	do {
		if (atom.GetID() == inID)
			++n;
		if (!atom.GetNext(*this, next))
			break;
		atom = next;
	} while (1);

	return n;
}

bool	XAtomContainer::GetNthAtom(int inIndex, XAtom& outAtom)
{
	XAtom	next;
	if (!GetFirst(outAtom))
		return false;
	do {
		if (inIndex == 0)
			return true;
		--inIndex;
		if (!outAtom.GetNext(*this, next))
			break;
		outAtom = next;
	} while (1);

	return false;
}

bool	XAtomContainer::GetNthAtomOfID(uint32_t inID, int inIndex, XAtom& outAtom)
{
	XAtom	next;
	if (!GetFirst(outAtom))
		return false;
	do {
		if (outAtom.GetID() == inID)
		{
			if (inIndex == 0)
				return true;
			--inIndex;
		}
		if (!outAtom.GetNext(*this, next))
			break;
		outAtom = next;
	} while (1);

	return false;
}

bool	XAtomStringTable::IsWhole(void)
{
	return end - begin == sizeof(XAtomHeader_t) || end[-1] == 0;
}

const char *	XAtomStringTable::GetFirstString(void)
{
	char * str = begin + sizeof(XAtomHeader_t);
	if (str == end)
		return NULL;
	return str;
}

const char *	XAtomStringTable::GetNextString(const char * inString)
{
	if (inString == NULL) return NULL;
	int len = strlen(inString);
	const char * str = inString + len + 1;
	if (str == end)
		return NULL;
	return str;
}

const char *	XAtomStringTable::GetNthString(int inIndex)
{
	const char * iter = GetFirstString();
	while (iter)
	{
		if (inIndex == 0)
			break;
		inIndex--;
		iter = GetNextString(iter);
	}
	return iter;
}


int	XAtomPlanerNumericTable::GetArraySize(void)
{
	char *	contents = begin + sizeof(XAtomHeader_t);
	int size;
	memcpy(&size, contents, sizeof(size));
	return SWAP32(size);
}

int	XAtomPlanerNumericTable::GetPlaneCount(void)
{
	char *	contents = begin + sizeof(XAtomHeader_t) + sizeof(int);
	return *((uint8_t *) contents);
}

template<class T>
static int DecodeNumericPlane(
						int 					inPlaneCount,
						int						inPlaneSize,
						uint8_t		*			inAtomData,
						uint8_t		*			inAtomDataEnd,
						T *						ioPlane)

{
	int i, plane;
	T last, val;
	for (plane = 0; plane < inPlaneCount; ++plane)
	{
		if (inAtomData >= inAtomDataEnd) return plane;
		uint8_t	encodeMode = *inAtomData++;
		if (encodeMode > xpna_Mode_RLE_Differenced) return plane;
		if (encodeMode == xpna_Mode_Raw)
		{
			FlatDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			for (i = 0; i < inPlaneSize; ++i)
				ioPlane[plane * inPlaneSize + i] = SwapValueTyped(decoder.Fetch());
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_Differenced)
			{
			FlatDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			last = 0;
			for (i = 0; i < inPlaneSize; ++i)
			{
				ioPlane[plane * inPlaneSize + i] = val = last + SwapValueTyped(decoder.Fetch());
				last = val;
			}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_RLE)
		{
			RLEDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			for (i = 0; i < inPlaneSize; ++i)
					ioPlane[plane * inPlaneSize + i] = SwapValueTyped(decoder.Fetch());
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
			}
		if (encodeMode == xpna_Mode_RLE_Differenced)
		{
			RLEDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			last = 0;
			for (i = 0; i < inPlaneSize; ++i)
			{
				ioPlane[plane * inPlaneSize + i] = val = last + SwapValueTyped(decoder.Fetch());
				last = val;
			}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
	}
	return inPlaneCount;
}	


template<class T>
static int DecodeNumericPlaneInterleaved(
						int 					inPlaneCount,
						int						inPlaneSize,
						uint8_t		*			inAtomData,
						uint8_t		*			inAtomDataEnd,
						T *						ioPlane)

{
	int i, plane;
	T last, val;
	for (plane = 0; plane < inPlaneCount; ++plane)
	{
		if (inAtomData >= inAtomDataEnd) return plane;
		uint8_t	encodeMode = *inAtomData++;
		if (encodeMode > xpna_Mode_RLE_Differenced) return plane;
		if (encodeMode == xpna_Mode_Raw)
		{
			FlatDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			for (i = 0; i < inPlaneSize; ++i)
				ioPlane[i * inPlaneCount + plane] = SwapValueTyped(decoder.Fetch());
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_Differenced)
		{
			FlatDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			last = 0;
			for (i = 0; i < inPlaneSize; ++i)
			{
					ioPlane[i * inPlaneCount + plane] = val = last + SwapValueTyped(decoder.Fetch());
				last = val;
			}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_RLE)
		{
			RLEDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			for (i = 0; i < inPlaneSize; ++i)
				ioPlane[i * inPlaneCount + plane] = SwapValueTyped(decoder.Fetch());
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_RLE_Differenced)
			{
			RLEDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			last = 0;
			for (i = 0; i < inPlaneSize; ++i)
			{
				ioPlane[i * inPlaneCount + plane] = val = last + SwapValueTyped(decoder.Fetch());
				last = val;
			}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
	}
	return inPlaneCount;
}	

template<class T, class F>
static F DecodeNumericPlaneInterleavedScaled(
						int 					inPlaneCount,
						int						inPlaneSize,
						uint8_t		*			inAtomData,
						uint8_t		*			inAtomDataEnd,
						F *						ioPlane,
						F *						ioScales,
						F						inReduce,
						F *						ioOffsets)

{
	int plane, i;
	T last, val;
	for (plane = 0; plane < inPlaneCount; ++plane)
	{
		if (inAtomData >= inAtomDataEnd) return plane;
		F sc = *ioScales++;
		F of = *ioOffsets++;
		
		uint8_t	encodeMode = *inAtomData++;
		if (encodeMode > xpna_Mode_RLE_Differenced) return plane;
		if (encodeMode == xpna_Mode_Raw)
		{
			FlatDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			if (sc)
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i*inPlaneCount+plane] = ((F)SwapValueTyped(decoder.Fetch())) * sc * inReduce + of;					
				}
			else
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i * inPlaneCount + plane] = SwapValueTyped(decoder.Fetch());
				}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_Differenced)
		{
			FlatDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			last = 0;
			if (sc)
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i*inPlaneCount+plane] = ((F)(val = last + SwapValueTyped(decoder.Fetch()))) * sc * inReduce + of;
					last = val;
				}
				else
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i*inPlaneCount+plane] = val = last + SwapValueTyped(decoder.Fetch());
					last = val;
			}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_RLE)
		{
			RLEDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			if (sc)			
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i*inPlaneCount+plane] = ((F)SwapValueTyped(decoder.Fetch())) * sc * inReduce + of;
				}
			else
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i*inPlaneCount+plane] = SwapValueTyped(decoder.Fetch());			
				}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
		if (encodeMode == xpna_Mode_RLE_Differenced)
		{
			RLEDecoder<T>	decoder(inAtomData, inAtomDataEnd);
			last = 0;
			if (sc)
			for (i = 0; i < inPlaneSize; ++i)
			{
					ioPlane[i*inPlaneCount+plane] = ((F)(val = last + SwapValueTyped(decoder.Fetch()))) * sc * inReduce + of;
					last = val;					
				}
			else
				for (i = 0; i < inPlaneSize; ++i)
				{
					ioPlane[i * inPlaneCount + plane] = val = last + SwapValueTyped(decoder.Fetch());
				last = val;
					
			}
			if (!decoder.ok) return plane;
			inAtomData = decoder.EndPos();
		}
	}
	return inPlaneCount;
}

int XAtomPlanerNumericTable::DecompressShortToDoubleInterleaved(
					int		numberOfPlanes,
					int		planeSize,
					double *ioPlaneBuffer,
					double *ioScales,
					double	inReduce,
					double *ioOffsets)
{
	return DecodeNumericPlaneInterleavedScaled<uint16_t, double>(numberOfPlanes, planeSize,
							(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
							ioPlaneBuffer,
							ioScales,
							inReduce,
							ioOffsets);
}


int XAtomPlanerNumericTable::DecompressIntToDoubleInterleaved(
					int		numberOfPlanes,
					int		planeSize,
					double *ioPlaneBuffer,
					double *ioScales,
					double	inReduce,
					double *ioOffsets)
{
	return DecodeNumericPlaneInterleavedScaled<unsigned int, double>(numberOfPlanes, planeSize,
							(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
							ioPlaneBuffer,
							ioScales,
							inReduce,
							ioOffsets);
}


int	XAtomPlanerNumericTable::DecompressShort(
					int		numberOfPlanes,
					int		planeSize,
					int		interleaved,
					int16_t * ioPlaneBuffer)
{
	if (interleaved)
	return DecodeNumericPlaneInterleaved(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
	else
	return DecodeNumericPlane(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
}


int	XAtomPlanerNumericTable::DecompressInt(
					int		numberOfPlanes,
					int		planeSize,
					int		interleaved,
					int * ioPlaneBuffer)
{
	if (interleaved)
	return DecodeNumericPlaneInterleaved(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
	else
	return DecodeNumericPlane(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
}

int	XAtomPlanerNumericTable::DecompressFloat(
					int		numberOfPlanes,
					int		planeSize,
					int		interleaved,
					float * ioPlaneBuffer)
{
	if (interleaved)
	return DecodeNumericPlaneInterleaved(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
	else
	return DecodeNumericPlane(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
}
int	XAtomPlanerNumericTable::DecompressDouble(
					int		numberOfPlanes,
					int		planeSize,
					int		interleaved,
					double * ioPlaneBuffer)
{
	if (interleaved)
	return DecodeNumericPlaneInterleaved(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
	else
	return DecodeNumericPlane(numberOfPlanes, planeSize, 
						(uint8_t *) begin + sizeof(XAtomHeader_t) + sizeof(int) + sizeof(char), (uint8_t *) end,
						ioPlaneBuffer);
}



#pragma mark -

StAtomWriter::StAtomWriter(FILE * inFile, uint32_t inID, bool no_size)
{
	mNoSize = no_size;
	mID = inID;
	mFile = inFile;
//	fflush(mFile);
	mAtomStart = ftell(inFile);
	XAtomHeader_t	header;
	header.id = SWAP32(inID);
	header.length = SWAP32(8);
	fwrite(&header, sizeof(header), 1, inFile);
}

StAtomWriter::~StAtomWriter()
{
//	fflush(mFile);
	int end_of_atom = ftell(mFile);
	int len = end_of_atom - mAtomStart;
	#if DSF_WRITE_STATS
	if(!mNoSize)
	{
		char id[5] = { 0 };
		memcpy(id, &mID, 4);
		swap(id[0],id[3]);
		swap(id[1],id[2]);
		printf("DSF atom %s: %d\n", id, len);
	}
	#endif
	fseek(mFile, mAtomStart, SEEK_SET);
	XAtomHeader_t	header;
	header.id = SWAP32(mID);
	header.length = SWAP32(len);
	fwrite(&header, sizeof(header), 1, mFile);
	fseek(mFile, end_of_atom, SEEK_SET);
}

StFileSizeDebugger::StFileSizeDebugger(FILE * inFile, const char * label)
{
	mLabel = label;
	mFile = inFile;
	mAtomStart = ftell(inFile);
}

StFileSizeDebugger::~StFileSizeDebugger()
{
//	fflush(mFile);
	int end_of_atom = ftell(mFile);
	#if DSF_WRITE_STATS
		int len = end_of_atom - mAtomStart;
		char id[5] = { 0 };
		printf("DSF atom %s: %d\n", mLabel, len);
	#endif
}



template <class T>
void	WritePlanarNumericAtom(
							FILE *	file,
							int		numberOfPlanes,
							int		planeSize,
							int		encodeMode,
							int		interleaved,
							T *		ioData)
{
	T	value, diff, last;

	int	psize = SWAP32(planeSize);
	uint8_t nplanes = numberOfPlanes;
	fwrite(&psize, sizeof(psize), 1, file);
	fwrite(&nplanes, sizeof(nplanes), 1, file);

	for (int pln = 0; pln < numberOfPlanes; ++pln)
	{
		uint8_t encode = encodeMode;
		fwrite(&encode, sizeof(encode), 1, file);
		if (encodeMode == xpna_Mode_Raw)
		{
			FlatEncoder<T>	encoder(file);
			for (int i = 0; i < planeSize; ++i)
			{
				value = SwapValueTyped(interleaved ?
								(ioData[i * numberOfPlanes + pln]) :
								(ioData[pln * planeSize + i]));
				encoder.Accum(value);
			}
			encoder.Done();
		}
		if (encodeMode == xpna_Mode_Differenced)
		{
			FlatEncoder<T>	encoder(file);
			last = 0;
			for (int i = 0; i < planeSize; ++i)
			{
				value = (interleaved ?
								(ioData[i * numberOfPlanes + pln]) :
								(ioData[pln * planeSize + i]));

				diff = SwapValueTyped((T)(value - last));
				encoder.Accum(diff);
				last = value;
			}
			encoder.Done();
		}
		if (encodeMode == xpna_Mode_RLE)
		{
			RLEEncoder<T>	encoder(file);
			for (int i = 0; i < planeSize; ++i)
			{
				value = SwapValueTyped(interleaved ?
								(ioData[i * numberOfPlanes + pln]) :
								(ioData[pln * planeSize + i]));
				encoder.Accum(value);
			}
			encoder.Done();
		}
		if (encodeMode == xpna_Mode_RLE_Differenced)
		{
			RLEEncoder<T>	encoder(file);
			last = 0;
			for (int i = 0; i < planeSize; ++i)
			{
				value = (interleaved ?
								(ioData[i * numberOfPlanes + pln]) :
								(ioData[pln * planeSize + i]));

				diff = SwapValueTyped((T)(value - last));
				encoder.Accum(diff);
				last = value;
			}
			encoder.Done();
		}
	}
}

void	WritePlanarNumericAtomShort(
							FILE *	file,
							int		numberOfPlanes,
							int		planeSize,
							int		encodeMode,
							int		interleaved,
							int16_t *	ioData)
{
	WritePlanarNumericAtom(file, numberOfPlanes, planeSize, encodeMode, interleaved, ioData);
}

void	WritePlanarNumericAtomInt(
							FILE *	file,
							int		numberOfPlanes,
							int		planeSize,
							int		encodeMode,
							int		interleaved,
							int32_t *	ioData)
{
	WritePlanarNumericAtom(file, numberOfPlanes, planeSize, encodeMode, interleaved, (uint32_t *) ioData);		// differences wrap around, as in the decoder
}

void	WritePlanarNumericAtomFloat(
							FILE *	file,
							int		numberOfPlanes,
							int		planeSize,
							int		encodeMode,
							int		interleaved,
							float *	ioData)
{
	WritePlanarNumericAtom(file, numberOfPlanes, planeSize, encodeMode, interleaved, ioData);
}

void	WritePlanarNumericAtomDouble(
							FILE *	file,
							int		numberOfPlanes,
							int		planeSize,
							int		encodeMode,
							int		interleaved,
							double *	ioData)
{
	WritePlanarNumericAtom(file, numberOfPlanes, planeSize, encodeMode, interleaved, ioData);
}


//#erro TODO: rewrite decoder to take interleaved param and do swapping, always work one at a time!

void			WriteUInt8  (FILE * fi, uint8_t	v)
{
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteSInt8  (FILE * fi, 		 int8_t	v)
{
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteUInt16 (FILE * fi, uint16_t	v)
{
	v = SWAP16(v);
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteSInt16 (FILE * fi, 		int16_t	v)
{
	v = SWAP16(v);
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteUInt32 (FILE * fi, uint32_t	v)
{
	v = SWAP32(v);
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteSInt32 (FILE * fi, 		 int32_t	v)
{
	v = SWAP32(v);
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteFloat32(FILE * fi, float			v)
{
	*((int *) &v) = SWAP32(*((int32_t *) &v));
	fwrite(&v, 1, sizeof(v), fi);
}

void			WriteFloat64(FILE * fi, double			v)
{
	*((long long *) &v) = SWAP64(*((int64_t *) &v));
	fwrite(&v, 1, sizeof(v), fi);
}
