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

#include <stdint.h>

#if WITHNWLINK
#include "WED_Server.h"
#include "WED_NWLinkAdapter.h"
#endif
#include "WED_Document.h"
#include "WED_PackageMgr.h"
#include "FileUtils.h"
#include "MathUtils.h"
#include "PlatformUtils.h"
#include "WED_ToolUtils.h"
#include "WED_Thing.h"
#include "WED_Group.h"
#include "WED_Airport.h"
#include "WED_KeyObjects.h"
#include "WED_Select.h"
#include "WED_Root.h"
#include "WED_Messages.h"
#include "WED_EnumSystem.h"
#include "WED_XMLWriter.h"
#include "WED_Errors.h"
#include "WED_TexMgr.h"
#include "WED_LibraryMgr.h"
#include "WED_ResourceMgr.h"
#include "WED_SceneryImport.h"
#include "WED_DSFImport.h"
#include "WED_GroupCommands.h"
#include "WED_Version.h"

#include "GUI_Fonts.h"
#include "GUI_Resources.h"
#include "GUI_Prefs.h"

#if IBM
#include "GUI_Unicode.h"
#endif

#include "WED_Globals.h"
int gIsFeet;
int gInfoDMS;
int gModeratorMode;
int gFontSize;
string gCustomSlippyMap;
int gOrthoExport;

static set<WED_Document *> sDocuments;
static map<string,string>	sGlobalPrefs;

WED_Document::WED_Document(
	const string& package,
	double				inBounds[4]) :
	mPackage(package),
	mFilePath(gPackageMgr->ComputePath(package, "earth.wed")),
#if WITHNWLINK
	mServer(NULL),
	mNWLink(NULL),
#endif
	mOnDisk(false),
	mPrefsChanged(false),
	mMainFile(main_unreadable),				// until it has been read
	mMainFileSize(-1),
	mMainFileTime(0),
	mUndo(&mArchive, this),
	mArchive(this)
{

	mTexMgr = new WED_TexMgr(package);
	mLibraryMgr = new WED_LibraryMgr(package);
	mResourceMgr = new WED_ResourceMgr(mLibraryMgr);
	mArchive.SetUndoManager(&mUndo);

	string buf;

	mBounds[0] = inBounds[0];
	mBounds[1] = inBounds[1];
	mBounds[2] = inBounds[2];
	mBounds[3] = inBounds[3];

	Revert();

	// Help WED novices with the frustrating "opened scenery, WED just shows empty screen" by looking for importable stuff
	if (!mOnDisk)
	{
		int this_pkg;
		for (this_pkg = gPackageMgr->CountCustomPackages() - 1; this_pkg >= 0; this_pkg--)
		{
			string tmp;
			gPackageMgr->GetNthPackageName(this_pkg, tmp);
			if (tmp == package)
				break;
		}
		if (this_pkg >= 0 && gPackageMgr->HasAPT(this_pkg))
		{
			if (ConfirmMessage((string(FILE_exists((mFilePath + ".bak.xml").c_str()) ? "" : "This scenery package does not include the WED design files.\n") +
				               "This package includes already exported X-Plane scenery.\n"
				               "WED can import these, but some loss of functionality or features may inccurr.\n"
							   "For best results, always start editing with the original WED design files\n"
							   "\n"
							   "YES - try recovering scenery\n"
							   "NO  - start with new, empty scenery\n").c_str(), "Yes", "No") == 1)
			{
			string scn_path = gPackageMgr->ComputePath(package, "Earth nav data");

			mUndo.__StartCommand("Revert from Saved.", __FILE__, __LINE__);
			DSF_LeftOut left_out;
			if (WED_SceneryImport(scn_path, WED_GetWorld(this), true, left_out))
			{
				mUndo.CommitCommand();
				SetDirty();							// nothing of this is in a file of ours yet
				WED_TellLeftOut(left_out);
			}
            else
				mUndo.AbortCommand();
			}
		}
	}

	mUndo.PurgeUndo();
	mUndo.PurgeRedo();

	sDocuments.insert(this);			// not before: if this throws there is no destructor that takes it out again

#if WITHNWLINK
	if(sDocuments.size()==1)// only first document
	{
		mServer = new WED_Server(mPackage,ReadIntPref("network/port",10300));
		mNWLink	= new WED_NWLinkAdapter(mServer,&mArchive);
		mServer->AddListener(mNWLink);
		AddListener(mNWLink);
		mArchive.SetNWLinkAdapter(mNWLink);
	}
#endif
}

WED_Document::~WED_Document()
{
	delete mTexMgr;
	delete mResourceMgr;
	delete mLibraryMgr;
#if WITHNWLINK
	delete mNWLink;
	delete mServer;
#endif
	sDocuments.erase(this);
	BroadcastMessage(msg_DocumentDestroyed, 0);
}

string				WED_Document::GetFilePath(void) const
{
	return mFilePath + ".xml";
}

void		WED_Document::GetBounds(double bounds[4])
{
	for (int n = 0; n < 4; ++n)
		bounds[n] = mBounds[n];
}

WED_Archive *		WED_Document::GetArchive(void)
{
	return &mArchive;
}

WED_Thing *		WED_Document::GetRoot(void)
{
	return SAFE_CAST(WED_Thing,mArchive.Fetch(1));
}

WED_UndoMgr *	WED_Document::GetUndoMgr(void)
{
	return &mUndo;
}
#if WITHNWLINK
WED_Server *	WED_Document::GetServer(void)
{
	return mServer;
}
WED_NWLinkAdapter *	WED_Document::GetNWLink(void)
{
	return mNWLink;
}
#endif

#include <chrono>

// Where a main file goes that WED can't read. Never over another one: any of them can be the newest work.
static string	free_damaged_path(const string& file_path)
{
	string path = file_path + ".damaged.xml";
	for (int n = 2; FILE_exists(path.c_str()); ++n)
		path = file_path + ".damaged" + to_string(n) + ".xml";
	return path;
}

void	WED_Document::SetMainFile(main_file_t what)
{
	struct stat s;
	const bool known = FILE_get_file_meta_data(mFilePath + ".xml", s) == 0;
	mMainFile = what;
	mMainFileSize = known ? s.st_size : -1;
	mMainFileTime = known ? s.st_mtime : 0;
}

bool	WED_Document::Save(void)
{
	BroadcastMessage(msg_DocWillSave, reinterpret_cast<uintptr_t>(static_cast<IDocPrefs *>(this)));

	//earth.wed.xml,
	//earth.wed.bak.xml, the last good state at any time
	//earth.wed.bak.bak.xml, the backup of before, only there while we save
	//earth.wed.damaged.xml, a main file that we couldn't read. It stays.
	//A save that fails puts back what it has moved.

	const string xml(mFilePath + ".xml"), bakXML(mFilePath + ".bak.xml"), tempBakBak(mFilePath + ".bak.bak.xml");

	auto t0 = std::chrono::high_resolution_clock::now();

	// Is the main file still the one that mMainFile is about? If not, somebody has put another one there, or it's our cut file after all, if the
	// disk went away before we knew its size and time. We can't tell. So with a backup beside it that one stays, and the file is kept as well.
	// Without one it can be the backup, put there by hand.
	main_file_t main_file = mMainFile;							// of this save only: one that puts the files back changes nothing for the next
	struct stat now;
	const bool found = FILE_get_file_meta_data(xml, now) == 0;
	if (main_file != main_good && !(found && now.st_size == mMainFileSize && now.st_mtime == mMainFileTime))
		main_file = found && !FILE_exists(bakXML.c_str()) ? main_good : main_unreadable;

	// On Windows FILE_rename_file fails if the new name is taken, so nothing here relies on replacing a file.
	FILE_delete_file(tempBakBak.c_str(), false);				// from a WED that ended while saving
	if (main_file == main_cut)
		FILE_delete_file(xml.c_str(), false);
	const bool had_file = FILE_exists(xml.c_str());
	const string moved_to = main_file == main_unreadable ? free_damaged_path(mFilePath) : bakXML;
	bool has_moved = false, has_old_backup = false;
	if (had_file && main_file != main_cut)
	{
		if (main_file == main_good)
			has_old_backup = FILE_rename_file(bakXML.c_str(), tempBakBak.c_str()) == 0;
		has_moved = FILE_rename_file(xml.c_str(), moved_to.c_str()) == 0;
		if (!has_moved && has_old_backup)						// then the old backup stays the backup
		{
			FILE_rename_file(tempBakBak.c_str(), bakXML.c_str());
			has_old_backup = false;
		}
	}

	auto t1 = std::chrono::high_resolution_clock::now();
	chrono::duration<double> elapsed = t1 - t0;
	LOG_MSG("\nrename b4 save %.3lf s\n", elapsed.count());
	t0 = t1;

	//Create an xml file by opening the file located on the hard drive (windows)
	//open a file for writing creating/nukeing if neccessary

	string msg, left_out;
	const bool in_the_way = had_file && main_file == main_unreadable && !has_moved;
	// "wx": never over a file that we didn't see
	FILE * xml_file = in_the_way ? NULL : fopen(xml.c_str(), had_file && !has_moved ? "w" : "wx");

	if(in_the_way)
		msg = "Nothing was saved, but your work is still open in WED.\nWED can't read '" + xml + "' and can't move it. Close other programs that use it, "
				"check that the folder isn't read-only, or move the file away yourself. Then save again.";
	else if(xml_file == NULL)
		msg = "Can not open '" + xml + "' for writing.";
	else
	{
		left_out = WriteXML(xml_file);
		const bool write_failed = ferror(xml_file) != 0;		// fclose only tells about the last piece
		if (fclose(xml_file) != 0 || write_failed)
			msg = "Error while writing '" + xml + "'.";
	}

	t1 = std::chrono::high_resolution_clock::now();
	elapsed = t1 - t0;
	LOG_MSG("xml write %.3lf s\n", elapsed.count());
	t0 = t1;

	if(!msg.empty())
	{
		// Put back the files that we have moved, and only those: an older backup must not become the main file.
		bool file_is_back = true;
		if (has_moved)
		{
			file_is_back = FILE_rename_file(moved_to.c_str(), xml.c_str()) == 0;
			if (!file_is_back)									// on Windows the new file is in the way
			{
				FILE_delete_file(xml.c_str(), false);
				file_is_back = FILE_rename_file(moved_to.c_str(), xml.c_str()) == 0;
			}
			if (file_is_back && has_old_backup)
				FILE_rename_file(tempBakBak.c_str(), bakXML.c_str());
		}
		else if (xml_file)										// there was none, or we have written over it
			file_is_back = !had_file && FILE_delete_file(xml.c_str(), false) == 0;
		if (!file_is_back)
		{
			SetDirty();											// no undo leads back to what is in the file now
			if (has_moved)
				msg += (main_file == main_good ? "\nThe last good state is in '" : "\nThe damaged file of before is now '") + moved_to + "'.";
			SetMainFile(main_cut);
		}
	}
	else
	{
		// This is the save-was-okay case.
		mArchive.SetSaved();
		mOnDisk=true;
		mPrefsChanged=false;
		mMainFile=main_good;
		if (has_old_backup)
			FILE_delete_file(tempBakBak.c_str(), false);
	}
	t1 = std::chrono::high_resolution_clock::now();
	elapsed = t1 - t0;
	LOG_MSG("delete aft save %.3lf s\n", elapsed.count());

	BroadcastMessage(msg_DocSaveDone, 0);
	if (!msg.empty())
		DoUserAlert(msg.c_str());
	else if (left_out != mLeftOut)							// once, not at each save
	{
		mLeftOut = left_out;
		if (!left_out.empty())
		{
			const int count = std::count(left_out.begin(), left_out.end(), '\n');
			size_t end = 0;
			for (int n = 0; n < min(count, 5); ++n) end = left_out.find('\n', end) + 1;
			DoUserAlert(("Saved. But these settings have no valid value, so they are not in the file:\n" + left_out.substr(0, end) +
				(count > 5 ? "and " + to_string(count - 5) + " more. WED_Log.txt has all of them.\n" : "") +
				"When you open the scenery again, they have their default values.").c_str());
		}
	}
	return msg.empty();
}

string	WED_Document::ReadXML(const string& fname, bool keep)
{
	const map<string,string> old_prefs(mDocPrefs);
	const map<string,set<int> > old_items(mDocPrefsItems);

	auto put_back = [&]
	{
		mUndo.AbortCommand();
		mDocPrefs = old_prefs;
		mDocPrefsItems = old_items;
		SetDirty();						// reading has reset the archive's count of changes. And the file isn't what we have.
		mArchive.BroadcastMessage(msg_ArchiveChanged, wed_Change_Any);		// the objects have moved in memory
	};

	string result;
	mUndo.__StartCommand("Revert from Saved.", __FILE__, __LINE__);
	try {
		WED_XMLReader	reader;
		reader.PushHandler(this);
		mDocPrefs.clear();
		mArchive.ClearAll();
		LOG_MSG("I/Doc reading XML from %s\n", fname.c_str());
		result = reader.ReadFile(fname.c_str(), NULL);
	} catch(...) {
		// don't bail out of the load loop without aborting the command - otherwise undo mgr goes ape.
		put_back();
		throw;
	}
	if (!result.empty())
		LOG_MSG("E/Doc Error reading XML %s\n", result.c_str());
	if (keep && result.empty())
		mUndo.CommitCommand();
	else
		put_back();
	return result;
}

void	WED_Document::Revert(void)
{
	if(this->IsDirty())
	{
		string msg = "Are you sure you want to revert the document '" + mPackage + "' to the saved version on disk?";
		if(!ConfirmMessage(msg.c_str(), "Revert", "Cancel"))
			return;
	}
	auto t0 = std::chrono::high_resolution_clock::now();

	const string fname(mFilePath + ".xml"), bak(mFilePath + ".bak.xml");
	const bool opening = GetRoot() == NULL;
	bool from_backup = false, start_empty = false;
	const string result = ReadXML(fname, true);

	if(result.empty())
		mMainFile = main_good;
	else
	{
		const bool missing = !FILE_exists(fname.c_str());		// not so if it's there and we may not read it
		if(!missing)
			SetMainFile(main_unreadable);

		if(missing && !FILE_exists(bak.c_str()))
		{
			if(!opening || !FILE_exists(FILE_get_dir_name(fname).c_str()))		// someone has moved the files away, or the disk is away
				WED_ThrowMessage(result.c_str());
			start_empty = true;
		}
		else
		{
			string msg = missing ? "earth.wed.xml is missing" : "An error '" + result + "' occurred while opening the XML file.\n";
			const char * empty_btn = missing && opening ? "Start empty" : NULL;
			const char * empty_msg = "\nIf you start empty, the backup is replaced by later saves.";

			// The questions come with no command open and the old content in place, as their event loop draws our window
			const string bak_result = ReadXML(bak, false);
			if(bak_result.empty())
			{
				if(missing)
					msg += ", but there is a good backup.";
				else
					msg += "But a good backup file exists.\nWhen you save, the damaged file is kept as " +
							FILE_get_file_name(free_damaged_path(mFilePath)) + ".";
				if(empty_btn)
					msg += empty_msg;
				const int answer = ConfirmMessage(msg.c_str(), "Open backup", "Cancel", empty_btn);
				if(answer == 0)
					throw wed_cancelled_exception();
				start_empty = answer == 2;
				from_backup = !start_empty;
				if(from_backup)
				{
					const string error = ReadXML(bak, true);
					if(!error.empty())
						WED_ThrowPrintf("%s\nAnd the backup XML resulted in error: %s", msg.c_str(), error.c_str());
				}
			}
			else if(empty_btn)
			{
				msg += ", and the backup is damaged: " + bak_result + empty_msg;
				if(ConfirmMessage(msg.c_str(), empty_btn, "Cancel") == 0)
					throw wed_cancelled_exception();
				start_empty = true;
			}
			else
				WED_ThrowPrintf("%s\nAnd the backup XML resulted in error: %s", msg.c_str(), bak_result.c_str());
		}
	}

	if(start_empty)
	{
		// We have a brand new blank doc.

		// BASIC DOCUMENT STRUCTURE:
		// The first object ever made gets ID 1 and is the "root" - the one known object.  The WED doc goes
		// to "object 1" to get started.
		// THEN the root contains three well-known objects by name - so their order isn't super-important as
		// children or in the archive.  The "World" is the outer most spatial group, the "selection" is our one
		// and only selection object, and "choices" is our key-value dictionary for various random crap we'll
		// need.  (Currently only current airprt is set in the key-value lookup.)

		mDocPrefs.clear();
		mUndo.__StartCommand("Revert from Saved.", __FILE__, __LINE__);
		mArchive.ClearAll();
		// Root object anchors all WED things and supports named searches. With its number, as reading the backup has used up some.
		WED_Root * root = static_cast<WED_Root *>(WED_Persistent::CreateByClass(WED_Root::sClass, &mArchive, 1));
		WED_Select * sel = WED_Select::CreateTyped(&mArchive);			// Sel and key-choice objs are known by name in the root!
		WED_KeyObjects * key = WED_KeyObjects::CreateTyped(&mArchive);
		WED_Group * wrl = WED_Group::CreateTyped(&mArchive);			// The world is a group of name "world" inside the root.
		sel->SetParent(root,0);
		key->SetParent(root,1);
		wrl->SetParent(root,2);
		root->SetName("root");
		sel->SetName("selection");
		key->SetName("choices");
		wrl->SetName("world");
		mUndo.CommitCommand();
		LOG_MSG("I/Doc brand new empty doc\n");
	}
	else
	{
		for (auto sp : mDocPrefs)
			LOG_MSG("I/Doc prefs %s = %s\n", sp.first.c_str(), sp.second.c_str());
		mOnDisk=true;
	}
	mPrefsChanged = from_backup;			// then earth.wed.xml is still damaged or gone

	auto t1 = std::chrono::high_resolution_clock::now();
	chrono::duration<double> elapsed = t1 - t0;
	LOG_MSG("XML reading %.3lf s\n", elapsed.count());

	if(WED_Repair(this))
	{
		string msg = string("Warning: the package '") + mPackage + string("' has some corrupt contents."
					"They have been deleted so that the document can be opened.  If you have a better backup of the project, do not save these changes.");
		DoUserAlert(msg.c_str());
		mUndo.PurgeUndo();
	}

	BroadcastMessage(msg_DocLoaded, reinterpret_cast<uintptr_t>(static_cast<IDocPrefs *>(this)));
}

bool	WED_Document::IsDirty(void)
{
	return mArchive.IsDirty() != 0 || mPrefsChanged;
}

void	WED_Document::SetDirty(void)
{
	mPrefsChanged = true;
}

bool	WED_Document::IsOnDisk(void)
{
	return mOnDisk;
}

bool	WED_Document::TryClose(void)
{
	BroadcastMessage(msg_DocWillClose, 0);
	if (IsDirty())
	{
		string msg = string("Save changes to scenery package ") + mPackage + string(" before closing?");

		switch(DoSaveDiscardDialog("Save changes before closing...",msg.c_str())) {
		case close_Save:	if (!Save()) return false;	break;
		case close_Discard:			break;
		case close_Cancel:	return false;
		}
	}
#if WITHNWLINK
	if(mServer)
	{
		mServer->DoStop();
		WriteIntPref("network/port", mServer->GetPort());
	}
#endif
	AsyncDestroy();     // This prevents most class deconstructors from being executed.

	delete this;        // So we do that ... its needed by WED_ResourceMgr
	return true;
}


IBase *	WED_Document::Resolver_Find(const char * in_path)
{
	const char * sp = in_path;
	const char * ep;

	if (strcmp(in_path,"librarian")==0) return (ILibrarian *) this;
	if (strcmp(in_path,"texmgr")==0) return (ITexMgr *) mTexMgr;
	if (strcmp(in_path,"resmgr")==0) return (WED_ResourceMgr *) mResourceMgr;
	if (strcmp(in_path,"libmgr")==0) return (WED_LibraryMgr *) mLibraryMgr;
	if (strcmp(in_path,"docprefs")==0) return (IDocPrefs *) this;

	IBase * who = mArchive.Fetch(1);

	while(*sp != 0)
	{
		if(*sp == '[')
		{
			++sp;
			int idx = atoi(sp);
			while(*sp != 0 && *sp != ']') ++sp;
			if (*sp == 0) return NULL;
			++sp;

			IArray * arr = SAFE_CAST(IArray, who);
			if(arr == NULL) return NULL;
			who = arr->Array_GetNth(idx);
			if (who == NULL) return NULL;

			if (*sp == '.') ++sp;
		}
		else
		{
			ep = sp;
			while (*ep != 0 && *ep != '[' && *ep != '.') ++ep;
			string comp(sp,ep);

			IDirectory * dir = SAFE_CAST(IDirectory,who);
			if (dir == NULL) return NULL;
			who = dir->Directory_Find(comp.c_str());
			if (who == NULL) return NULL;
			sp = ep;

			if (*sp == '.') ++sp;
		}
	}
	return who;
}

/*
void *		WED_Document::QueryInterface(const char * class_id)
{
	if (strcmp(class_id,"IResolver")==0)
		return (IResolver *) this;
	return NULL;
}

*/

bool	WED_Document::TryCloseAll(void)
{
	set<WED_Document *>	documents(sDocuments);
	for (set<WED_Document *>::iterator p = documents.begin(); p != documents.end(); ++p)
	{
		if (!(*p)->TryClose()) return false;
	}
	return true;
}



void	WED_Document::LookupPath(string& io_path)
{
	io_path = gPackageMgr->ComputePath(mPackage, io_path);
}

void	WED_Document::ReducePath(string& io_path)
{
	io_path = gPackageMgr->ReducePath(mPackage, io_path);
}


int			WED_Document::ReadIntPref(const char * in_key, int in_default, unsigned type)
{
	std::string value;
	if ((type & pref_type_doc) && ReadPrefInternal(in_key, pref_type_doc, value))
	{
		return atoi(value.c_str());
	}
	else if ((type & pref_type_global) && ReadPrefInternal(in_key, pref_type_global, value))
	{
		if (strcmp(in_key, "doc/export_target") == 0)        // ignore a few things when creating new, empty docs. Too many users get confused by inheriting "unusual" settings
			return wet_latest_xplane;
		else if (strcmp(in_key, "map/obj_density") == 0)
			return in_default;
		else
			return atoi(value.c_str());
	}
	else
	{
		return in_default;
	}
}

void		WED_Document::WriteIntPref(const char * in_key, int in_value, unsigned type)
{
	char buf[256];
	sprintf(buf,"%d",in_value);
	WriteStringPref(in_key, buf, type);
}

double			WED_Document::ReadDoublePref(const char * in_key, double in_default, unsigned type)
{
	std::string value;
	if (ReadPrefInternal(in_key, type, value))
		return atof(value.c_str());
	else
		return in_default;
}

void		WED_Document::WriteDoublePref(const char * in_key, double in_value, unsigned type)
{
	char buf[256];
	sprintf(buf,"%lf",in_value);
	WriteStringPref(in_key, buf, type);
}

string			WED_Document::ReadStringPref(const char * in_key, const string& in_default, unsigned type)
{
	std::string value;
	if (ReadPrefInternal(in_key, type, value))
		return value;
	else
		return in_default;
}

void		WED_Document::WriteStringPref(const char * in_key, const string& in_value, unsigned type)
{
	if (type & pref_type_doc)
		mDocPrefs[in_key] = in_value;
	if (type & pref_type_global)
		sGlobalPrefs[in_key] = in_value;
}

void		WED_Document::ReadIntSetPref(const char * in_key, set<int>& out_value)
{
	string key(in_key);
	map<string,set<int> >::iterator i = mDocPrefsItems.find(key);
	if (i == mDocPrefsItems.end()) return;
	out_value = i->second;
}

void		WED_Document::WriteIntSetPref(const char * in_key, const set<int>& in_value)
{
	mDocPrefsItems[in_key] = in_value;
}

static void PrefCB(const char * key, const char * value, void * ref)
{
	sGlobalPrefs[key] = value;
}


void	WED_Document::ReadGlobalPrefs(void)
{
	GUI_EnumSection("doc_prefs", PrefCB, NULL);

	gIsFeet  = atoi(GUI_GetPrefString("preferences","use_feet","0"));
	gInfoDMS = atoi(GUI_GetPrefString("preferences","InfoDMS","0"));
	gCustomSlippyMap = GUI_GetPrefString("preferences","CustomSlippyMap","");
	int FontSize = atoi(GUI_GetPrefString("preferences","FontSize","12"));
	gFontSize = intlim(FontSize, 10, 18);
	GUI_SetFontSizes(gFontSize);
	gOrthoExport = atoi(GUI_GetPrefString("preferences","OrthoExport","1"));
}

void	WED_Document::WriteGlobalPrefs(void)
{
	GUI_SetPrefString("preferences","use_feet",gIsFeet ? "1" : "0");
	GUI_SetPrefString("preferences","InfoDMS",gInfoDMS ? "1" : "0");
	GUI_SetPrefString("preferences","CustomSlippyMap",gCustomSlippyMap.c_str());
	string FontSize(to_string(gFontSize));
	GUI_SetPrefString("preferences","FontSize",FontSize.c_str());
	GUI_SetPrefString("preferences","OrthoExport",gOrthoExport ? "1" : "0");

	for (map<string,string>::iterator i = sGlobalPrefs.begin(); i != sGlobalPrefs.end(); ++i)
		if(i->first != "doc/xml_compatibility")          // why NOT write that ? Cuz WED 2.0 ... 2.2 read that and if an PRE wed-2.0 document
			                                             // is opened - it uses this instead, resulting in false warnings
			GUI_SetPrefString("doc_prefs", i->first.c_str(), i->second.c_str());
}

void		WED_Document::StartElement(
								WED_XMLReader * reader,
								const XML_Char *	name,
								const XML_Char **	atts)
{
	const char * n = NULL, * v = NULL;

	if(strcmp(name,"objects")==0)
	{
		reader->PushHandler(&mArchive);
	}
	if(strcmp(name,"prefs")==0)
	{
		mDocPrefs.clear();
		mDocPrefsItems.clear();
		mDocPrefsActName = "";
	}
	else if(strcmp(name,"pref")==0)
	{
		while(*atts)
		{
			if(strcmp(*atts, "name")==0)
			{
				++atts;
				n = *atts;
				++atts;
			}
			else if(strcmp(*atts,"value")==0)
			{
				++atts;
				v = *atts;
				++atts;
			}
			else
			{
				++atts;
				++atts;
			}
		}
		if(n && v)
		{
				mDocPrefs[n] = v;
		}
		else if(n)
		{
			mDocPrefsActName = n;
		}
		else
			reader->FailWithError("Invalid pref: missing key or value.");
	}
	else if(strcmp(name,"item")==0)
	{
        while(*atts)
		{
			if(strcmp(*atts,"value")==0)
			{
				++atts;
				v = *atts;
				++atts;
			}
			else
			{
				++atts;
				++atts;
			}
		}
		if(v)
		{
			set<int>& ip(mDocPrefsItems[mDocPrefsActName]);
			ip.insert(atoi(v));
		}
		else
			reader->FailWithError("Invalid item: missing  value.");
	}
}

void		WED_Document::EndElement(void)
{
}
void		WED_Document::PopHandler(void)
{
}

void WED_Document::Panic(void)
{
	// Panic case: means undo system blew up.  Try to save off the current project with a special "crash" extension - if we get lucky,
	// we save the user's work.
	string xml = mFilePath;
	xml += ".crash.xml";

	FILE * xml_file = fopen(xml.c_str(),"w");
	if(xml_file)
	{
		WriteXML(xml_file);
		fclose(xml_file);
	}
}

bool		WED_Document::ReadPrefInternal(const char * in_key, unsigned type, string &out_value) const
{
	string key(in_key);
	map<string, string>::const_iterator i;
	bool found = false;
	if (type & pref_type_doc)
	{
		i = mDocPrefs.find(key);
		found = (i != mDocPrefs.end());
	}
	if (!found && (type & pref_type_global))
	{
		i = sGlobalPrefs.find(key);
		found = (i != sGlobalPrefs.end());
	}
	if (found)
		out_value = i->second;
	return found;
}

string		WED_Document::WriteXML(FILE * xml_file)
{
	struct unnamed_t : public vector<pair<WED_PropertyHelper *, const char *> > {
		unnamed_t()		{ gUnnamedValues = this; }
		~unnamed_t()	{ gUnnamedValues = nullptr; }
	} unnamed;

	//print to file the xml file passed in with the following encoding
	fprintf(xml_file,"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
	fprintf(xml_file,"<!-- written by WED " WED_VERSION_STRING " -->\n");
	{
		WED_XMLElement	top_level("doc",0,xml_file);
		mArchive.SaveToXML(&top_level);
		WED_XMLElement * pref;
		WED_XMLElement * prefs = top_level.add_sub_element("prefs");
		for(map<string,set<int> >::iterator pi = mDocPrefsItems.begin(); pi != mDocPrefsItems.end(); ++pi)
		{
			pref = prefs->add_sub_element("pref");
			pref->add_attr_stl_str("name",pi->first);
			for(set<int>::iterator i = pi->second.begin(); i != pi->second.end(); ++i)
			{
				WED_XMLElement *item = pref->add_sub_element("item");
				item->add_attr_int("value",*i);
			}
		}
		for(map<string,string>::iterator p = mDocPrefs.begin(); p != mDocPrefs.end(); ++p)
		{
			pref = prefs->add_sub_element("pref");
			pref->add_attr_stl_str("name",p->first);
			pref->add_attr_stl_str("value",p->second);
		}
	}

	vector<string> lines;
	for (auto& u : unnamed)
	{
		const char * prop = u.second + (*u.second == '.');		// hidden in the UI
		if (WED_Thing * t = dynamic_cast<WED_Thing *>(u.first))
		{
			string name;
			t->GetName(name);
			lines.push_back(string(t->HumanReadableType()) + " '" + name + "': " + prop + "\n");
			LOG_MSG("E/Doc not in the file, no valid value: %s of object %d, %s '%s'\n", prop, t->GetID(), t->HumanReadableType(), name.c_str());
		}
		else
			lines.push_back(string(prop) + "\n");
	}
	sort(lines.begin(), lines.end());							// objects are in no fixed order, and Save compares this with the last one
	string left_out;
	for (const string& l : lines) left_out += l;
	return left_out;
}


