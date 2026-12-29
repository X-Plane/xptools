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

#ifndef WED_DOCUMENT_H
#define WED_DOCUMENT_H

#include "WED_XMLReader.h"
#include "GUI_Destroyable.h"
//#include "MeshDefs.h"
#include "AptDefs.h"
#include "ILibrarian.h"
#include "IDocPrefs.h"
//#include "MapDefs.h"
//#include "DEMDefs.h"
#include "PlatformUtils.h"
#include "WED_Archive.h"
#include "WED_UndoMgr.h"


class	WED_Thing;
class	WED_TexMgr;
class	WED_LibraryMgr;
class	WED_ResourceMgr;
#if WITHNWLINK
class	WED_Server;
class	WED_NWLinkAdapter;
#endif

#include "GUI_Broadcaster.h"
#include "IResolver.h"

/*
	WED_Document - THEORY OF OPERATION

	UI-DATAMODEL

	Because the data model is made of persistent objects (whose pointer memory addresses may vary), we can't just pass pointers to the UI.  Instead the UI
	finds abstract interfaces into the data model using the IResolver interface.

	In the case of the document, each component uses the IDirectory, and each array index uses the IArray interface.  In turn, WED_Thing actually implements
	both of these, so we can index into the hierarchial datamodel by index or "thing name".

	Object with ID 1 is by definition "the document root" - that is, it is used as a starting point for all resolutions.

*/


class	WED_Document : public GUI_Broadcaster, public GUI_Destroyable, public virtual IResolver, public virtual ILibrarian, public IDocPrefs, public WED_XMLHandler, public WED_UndoFatalErrorHandler {
public:

						WED_Document(
								const string& 		package,
								double				inBounds[4]);
						~WED_Document();

	static		void	ReadGlobalPrefs(void);
	static		void	WriteGlobalPrefs(void);

	// Management
	string				GetFilePath(void) const;

	void				GetBounds(double bounds[4]);

	WED_Archive *		GetArchive(void);
	WED_Thing *			GetRoot(void);
	WED_UndoMgr *		GetUndoMgr(void);
#if WITHNWLINK
	WED_Server *		GetServer(void);
	WED_NWLinkAdapter *	GetNWLink(void);
#endif
//	virtual void *		QueryInterface(const char * class_id);
	virtual	IBase *		Resolver_Find(const char * path);
	virtual void		LookupPath(string& io_path);		// Input: a relative or library path
	virtual void		ReducePath(string& io_path);		// Output: actual disk location
	virtual	int			ReadIntPref(const char * in_key, int in_default, unsigned type = pref_type_doc | pref_type_global);
	virtual	void		WriteIntPref(const char * in_key, int in_value, unsigned type = pref_type_doc | pref_type_global);
	virtual	double		ReadDoublePref(const char * in_key, double in_default, unsigned type = pref_type_doc | pref_type_global);
	virtual	void		WriteDoublePref(const char * in_key, double in_value, unsigned type = pref_type_doc | pref_type_global);
	virtual	string		ReadStringPref(const char * in_key, const string& in_default, unsigned type = pref_type_doc | pref_type_global);
	virtual	void		WriteStringPref(const char * in_key, const string& in_value, unsigned type = pref_type_doc | pref_type_global);
	virtual	void		ReadIntSetPref(const char * in_key, set<int>& out_value);
	virtual	void		WriteIntSetPref(const char * in_key, const set<int>& in_value);

	WED_LibraryMgr *	GetLibrary(void) { return mLibraryMgr; }
	WED_ResourceMgr *	GetResourceMgr(void) { return mResourceMgr; }

	virtual void		StartElement(
								WED_XMLReader * reader,
								const XML_Char *	name,
								const XML_Char **	atts);
	virtual	void		EndElement(void);
	virtual	void		PopHandler(void);

	virtual	void		Panic(void);

	bool				TryClose(void);

	//Saves the file, returns true if successful, false if not.
	//If not, the user has been told or has cancelled, and the files are those of before. Unless the user let us write over earth.wed.xml in a folder
	//where we can't make files, and that failed: then it's cut off.
	bool				Save(void);
	void				Revert(void);						// Throws if the file can't be read (wed_cancelled_exception: it was the user who
															// didn't want the backup). The document then stays as it was.
	bool				IsDirty(void);
	void				SetDirty();
	bool				IsOnDisk(void);

	static	bool	TryCloseAll(void);

private:
	bool				ReadPrefInternal(const char * in_key, unsigned type, string &out_value) const;

	enum main_file_t {								// what is in earth.wed.xml, or was if there is none
		main_good,
		main_unreadable,							// can be the newest work, so it's never deleted
		main_cut,									// writing over it has failed and left this
		main_other									// it's not the one that we have read or written last. Only LookAtMainFile says so.
	};
	void				SetMainFile(main_file_t what);
	main_file_t			LookAtMainFile(const string& xml, const string& backup);	// what is there now, for this save

	// The parts of Save. They return the message for the user, "" if all is well.
	string				WriteContent(FILE * file, const string& path, string& left_out);
	string				WriteNewFile(string& path, string& left_out, int& cant_open);	// makes a complete file and its name. cant_open: errno
	// other: the name of a file that another program has put there, and that we have kept
	string				PutInPlace(const string& new_file, const string& xml, const string& backup, bool& no_backup, bool& no_right, string& other);
	string				WriteOverMainFile(const string& xml, const string& backup, const char * why, string& left_out, bool& cancelled);		// asks first
	string				LeftFile(const string& backup, bool question);	// About a complete file that a save has left, "" if there is none. backup: if good.
															// question: the user can click "Cancel"
	string				WriteXML(FILE * fi);					// Returns the properties that it had to leave out, a line for each
	string				ReadXML(const string& fname, bool keep);		// Replaces the content, as one command. Returns the error,
															// "" if none. After an error, and if !keep, all is as before.

	//Member Variables

	double				mBounds[4];

	string				mFilePath;
	string				mPackage;
	bool				mOnDisk;
	bool				mPrefsChanged;
	main_file_t			mMainFile;
	long long			mMainFileSize;			// Size (-1 if unknown) and checksum (0 if it couldn't be read) of the file that mMainFile is
	unsigned long long	mMainFileSum;			// about. If it has others now, it's another file, or our cut one of unknown size. See Save.

	bool				mToldNoBackup;			// the user knows that the backup couldn't be renewed
	string				mLeftOut;				// What the user has been told about: the last one from WriteXML
	set<pair<int, const char *> >	mNotRead;	// Sets that lost a member while reading, by the object's ID, until the user is told

	WED_Archive			mArchive;
	WED_UndoMgr			mUndo;

	WED_TexMgr *		mTexMgr;
	WED_LibraryMgr *	mLibraryMgr;
	WED_ResourceMgr *	mResourceMgr;
#if WITHNWLINK
	WED_Server *		mServer;
	WED_NWLinkAdapter *	mNWLink;
#endif

	string						mDocPrefsActName;		// Temporary for tracking the current int-set on read-i.
	map<string,string>			mDocPrefs;				// All string, int and double (non-set) prefs
	map<string,set<int> >		mDocPrefsItems;			// The int-set prefs, separated out.
};

#endif
