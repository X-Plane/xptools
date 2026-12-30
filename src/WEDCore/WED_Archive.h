/*
 * Copyright (c) 2007, Laminar Research.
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

#ifndef WED_ARCHIVE_H
#define WED_ARCHIVE_H

/*

	A quick note on the concept of "dirtiness"

	Objects are saved to and from databases.
	An object is dirty if and only if its in-memory setup has CHANGED from the database.

	Therefore the rules for dirtiness are these:
	1. Any NEW objects are "born" dirty - that is, if we make a new obj in mem, it clearly doesn't come from the DB.		[persistent]
	2. Any time we LOAD an obj from the DB, we clear the dirty flag, because we know at that instant that we're clean.		[archive]
	3. Any time we save, if save IF AND ONLY IF we're dirty, and we then get to clear the dirty flag.						[archive]

	This saves us database I/O - even though we have to touch the whole DB for read when we load our file (for now), we don't have
	to touch the whole DB for right and blast the hell out of all indices.

	Also note that undo DOESN'T restore dirtiness yet - if we delete an obj and undo, the same data WILL be written out to the archive
	because the undo system isn't smart enough to see what happened.

*/

#include "WED_XMLReader.h"

class	WED_Persistent;
class	WED_UndoLayer;
class	WED_UndoMgr;
class	WED_XMLElement;
class	IResolver;
#if WITHNWLINK
class	WED_NWLinkAdapter;
#endif

#include "GUI_Broadcaster.h"

enum {
	wed_Change_Any			 = -1,
	wed_Change_CreateDestroy =  1
};

class	WED_Archive : public GUI_Broadcaster, public WED_XMLHandler {
public:

					WED_Archive(IResolver * resolver);
					~WED_Archive();

	// Find an object in the archive by ID
	WED_Persistent *	Fetch(int in_id) const;

	// Attach an undo layer - must be attached and detached with NULL in sequence.
	void			DisableUndo(void);
	void			SetUndo(WED_UndoLayer * inUndo);

	void			ClearAll(void);
	void			SaveToXML(WED_XMLElement * parent);
	void			SetSaved(void);	// what we have now is what is on disk
#if WITHNWLINK
	void			SetNWLinkAdapter(WED_NWLinkAdapter * inAdapter);
#endif
	// Undo convenience API.
	void			SetUndoManager(WED_UndoMgr * mgr);
	void			__StartCommand(const string& inName, const char * file, int line);		// pass-throughs
	void			CommitCommand(void);
	void			AbortCommand(void);
	void			JoinWalk(void);					// see WED_UndoMgr
	bool			IsCommandOpen(void) const;		// no longer when the messages of its end come

	int				NewID(void);
	int				IsDirty(void);	// returns the count of undo steps since the save (a walk is one, see JoinWalk), 0 if we're saved, or positive if new changes, or negative if saved changes were undone.
									// Never 0 again until the next save if no undo or redo leads back to what was saved.

	long long		CacheKey(void);

	void			Validate(void);

	IResolver *		GetResolver(void) { return mResolver; }

	virtual void		StartElement(
								WED_XMLReader * reader,
								const XML_Char *	name,
								const XML_Char **	atts);
	virtual	void		EndElement(void);
	virtual	void		PopHandler(void);


private:

	void			ChangedObject	(WED_Persistent * inObject, int change_kind);
	void			AddObject		(WED_Persistent * inObject);
	void			RemoveObject	(WED_Persistent * inObject);

	friend class	WED_Persistent;
	friend	class	WED_UndoMgr;
	typedef hash_map<int, WED_Persistent *>	ObjectMap;

	ObjectMap		mObjects;		// Our objects!
	bool			mDying;			// Flag to self - WE are killing ourselves - ignore objects.
	WED_UndoLayer *	mUndo;
	WED_UndoMgr *	mUndoMgr;
#if WITHNWLINK
	WED_NWLinkAdapter *	mNWAdapter;
#endif
// Not allowed yet

	WED_Archive(const WED_Archive& rhs);
	WED_Archive& operator=(const WED_Archive& rhs);

	int				mID;
	int				mOpCount;
	bool			mSavedGone;

	long long		mCacheKey;

	IResolver *		mResolver;

};

#endif
