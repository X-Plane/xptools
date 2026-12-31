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
#include "ISelection.h"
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
	mMainFileSum(0),
	mToldNoBackup(false),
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
			string apt_problem;
			const bool imported = WED_SceneryImport(scn_path, WED_GetWorld(this), true, left_out, apt_problem);
			if (imported)
			{
				mUndo.CommitCommand();
				SetDirty();							// nothing of this is in a file of ours yet
			}
            else
				mUndo.AbortCommand();
			if (!apt_problem.empty()) DoUserAlert(apt_problem.c_str());
			if (imported) WED_TellLeftOut(left_out);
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

// The first free one of <file><name><end>, <file><name>2<end> and so on. If WED can't tell whether one is free, it's that one: whatever is done with it
// must not replace.
static string	free_path(const string& file_path, const char * name, const char * end)
{
	string path = file_path + name + end;
	for (int n = 2; FILE_look(path.c_str()) == 1; ++n)
		path = file_path + name + to_string(n) + end;
	return path;
}

// Where a main file goes that WED can't read. Never over another one: any of them can be the newest work.
static string	free_damaged_path(const string& file_path)	{ return free_path(file_path, ".damaged", ".xml"); }

// Files that are only there while we save: the new one, and an old one on its way to the backup. Never one that is there already: another WED can
// be using it. Both names are as long as that of the main file: Windows has a limit, and the main file fits. And nobody calls a copy of his own so.
static const char * const	kNewFile = ".~wn";
static const char * const	kOldFile = ".~wo";
static const char * const	kUnsaved = ".unsaved";				// with .xml: complete, but it couldn't be put in place. It stays.

// All <file><name><end>, <file><name>2<end> and so on that are there
static vector<string>	numbered_files(const string& file_path, const string& name, const string& end)
{
	const string dir = FILE_get_dir_name(file_path), begin = FILE_get_file_name(file_path) + name;
	vector<string> files, found;
	FILE_get_directory(dir, &files, NULL);
	for (const string& f : files)
		if (f.size() >= begin.size() + end.size() && f.compare(0, begin.size(), begin) == 0 && f.compare(f.size() - end.size(), end.size(), end) == 0 &&
				f.substr(begin.size(), f.size() - begin.size() - end.size()).find_first_not_of("0123456789") == string::npos)
			found.push_back(dir + f);
	return found;
}

// NULL: errno says why
static FILE *	open_new_file(const string& file_path, string& path)
{
	int err = EEXIST;
	for (int n = 1, refused = 0; n < 1000 && refused < 3; ++n)
	{
		path = file_path + kNewFile + (n > 1 ? to_string(n) : "");
		if (FILE_look(path.c_str()) == 1) continue;
		if (FILE * file = fopen(path.c_str(), "wx")) return file;
		err = errno;
		if (err == EACCES)	++refused;							// Windows also says so of a name whose file is just being deleted
		else if (err != EEXIST) break;
	}
	errno = err;
	return NULL;
}

// Whether the end of our XML is missing. Not so if WED can't read the file.
static bool	is_cut(const string& path)
{
	FILE * file = fopen(path.c_str(), "rb");
	if (!file) return false;
	char buf[64];
	if (fseek(file, -(long) sizeof(buf), SEEK_END) != 0) rewind(file);		// it's shorter
	const string end(buf, fread(buf, 1, sizeof(buf), file));
	const bool failed = ferror(file) != 0;
	fclose(file);
	return !failed && end.find("</doc>") == string::npos;
}

// New ones that a WED has left when it died. One of today can belong to another WED that is saving now.
// A complete one stays: it can be the newest work, and LeftFile may have told the user of it, perhaps in another session.
// Not the old ones: they have the time of the last save, so nobody can tell whether another WED needs one now.
static void	delete_left_new_files(const string& file_path)
{
	for (const string& f : numbered_files(file_path, kNewFile, ""))
	{
		struct stat s;
		if (FILE_get_file_meta_data(f, s) == 0 && s.st_mtime < time(NULL) - 24 * 3600 && is_cut(f))
			FILE_delete_file(f.c_str(), false);
	}
}

// Puts the new backup in the place of the older one, if there is one. If that fails, it's deleted, but not if the older one has gone too.
static int	renew_backup(const string& file_path, const string& from, const string& backup)
{
	const bool had_one = FILE_exists_or_link(backup.c_str());
	const bool read_only = FILE_set_read_only(backup.c_str(), false);
	int err = FILE_replace_file(from.c_str(), backup.c_str());
	if (FILE_cant_replace(err) && FILE_look(from.c_str()) == 1)
	{
		const string older = free_path(file_path, kOldFile, "");
		err = had_one ? FILE_rename_no_replace(backup.c_str(), older.c_str()) : 0;
		if (err == 0)
		{
			err = FILE_rename_no_replace(from.c_str(), backup.c_str());
			if (had_one && err == 0)	FILE_delete_file(older.c_str(), false);
			else if (had_one)			FILE_rename_no_replace(older.c_str(), backup.c_str());
		}
	}
	if (err != 0)
	{
		LOG_MSG("E/Doc can't renew %s, error %d\n", backup.c_str(), err);
		if (read_only) FILE_set_read_only(backup.c_str(), true);
		if (!had_one || FILE_look(backup.c_str()) == 1) FILE_delete_file(from.c_str(), false);
	}
	return err;
}

static const char * const	kNotSaved = "Nothing was saved, but your work is still open in WED.\n";

static string	write_error(const string& path, int err = 0)
{
	const string number = err ? " (" + to_string(err) + ")" : "";
	LOG_MSG("E/Doc error while writing %s%s\n", path.c_str(), number.c_str());
	return kNotSaved + ("Error" + number + " while writing '" + path + "'. Check that there is enough room on the disk, then save again.");
}

static string	cant_move_unreadable(const string& xml)
{
	return kNotSaved + ("WED can't read '" + xml + "' and can't move it. Close other programs that use it, "
		"check that the folder isn't read-only, or move the file away yourself. Then save again.");
}

static string	cant_replace(const string& xml, int err)
{
#if IBM
	const string error = "error (" + to_string(err) + ")";
#else
	const string error = string(strerror(err)) + " (" + to_string(err) + ")";
#endif
	return kNotSaved + ("WED can't replace '" + xml + "': " + error + ". Close other programs that use it, check the permissions of the file and its folder, then save again.");
}

void	WED_Document::SetMainFile(main_file_t what)
{
	mMainFile = what;
	const string xml((const char *) FILE_case_correct_path((mFilePath + ".xml").c_str()));
	struct stat s;
	if (!FILE_checksum(xml.c_str(), mMainFileSize, mMainFileSum) && FILE_get_file_meta_data(xml, s) == 0)
		mMainFileSize = s.st_size;
}

WED_Document::main_file_t	WED_Document::LookAtMainFile(const string& xml, const string& backup)
{
	// Is the main file still the one that mMainFile is about? If not, somebody has put another one there, or it's our cut file after all, if the
	// disk went away before we could read it. We can't tell. So with a backup beside it that one stays, and the file is kept as well.
	// Without one it can be the backup, put there by hand.
	// If the last one was good, it's from another WED or program, and good or not. It's kept too, and the backup stays the last one that we know.
	// Only the content counts: a sync program or a network folder can give our file another time.
	struct stat now;
	const bool found = FILE_get_file_meta_data(xml, now) == 0;
	if (!found && FILE_is_link(xml.c_str())) return main_unreadable;					// a link to nothing, or to a disk that is away
	if (found && !mOnDisk && mMainFile == main_unreadable) return main_other;		// we have started empty, as there was none
	bool same = found ? now.st_size == mMainFileSize : mMainFileSum != 0;
	if (same && mMainFileSum != 0)													// else it couldn't be read, so the size is all we know
	{
		long long size;
		unsigned long long sum;
		same = FILE_checksum(xml.c_str(), size, sum) && size == mMainFileSize && sum == mMainFileSum;
	}
	if (mMainFile == main_good) return (same && mMainFileSum != 0) || FILE_look(xml.c_str()) == 0 ? main_good : main_other;		// also if it can't be read
	if (same) return mMainFile;
	return found && !FILE_exists(backup.c_str()) ? main_good : main_unreadable;
}

string	WED_Document::WriteContent(FILE * file, const string& path, string& left_out)
{
	string error;
	try {
		left_out = WriteXML(file);
	} catch (const std::exception& e) {
		error = e.what();
	} catch (...) {
		error = "unknown";
	}
	if (!error.empty())
	{
		LOG_MSG("E/Doc can't write the content: %s\n", error.c_str());
		return kNotSaved + ("There was an error in WED: " + error);
	}
	return ferror(file) || fflush(file) != 0 ? write_error(path) : "";
}

string	WED_Document::WriteNewFile(string& path, string& left_out, int& cant_open)
{
	FILE * file = open_new_file(mFilePath, path);
	cant_open = file ? 0 : errno;
	if (!file)
		return kNotSaved + ("WED can't make a new file in '" + FILE_get_dir_name(path) + "': " + strerror(cant_open) + ".");

	if (mMainFile == main_good)										// before there is anything to read in it
		FILE_copy_permissions(FILE_case_correct_path((mFilePath + ".xml").c_str()), path.c_str());
	string msg = WriteContent(file, path, left_out);
	if (msg.empty())
		if (const int err = FILE_sync(file)) msg = write_error(path, err);
	if (FILE_is_other(file, path.c_str()))						// then it isn't ours, so it stays
	{
		fclose(file);
		return kNotSaved + ("Another program has changed '" + path + "' while WED wrote it. Save again.");
	}
	if (fclose(file) != 0 && msg.empty()) msg = write_error(path);	// some network folders only say it now
	if (!msg.empty()) FILE_delete_file(path.c_str(), false);
	return msg;
}

string	WED_Document::PutInPlace(const string& new_file, const string& xml, const string& backup, bool& no_backup, bool& no_right, string& other)
{
	if (!FILE_exists_or_link(xml.c_str()))							// if there is one now, WED hasn't seen it
	{
		int err = FILE_rename_no_replace(new_file.c_str(), xml.c_str());
		if (err != 0 && (err = FILE_copy_file(new_file.c_str(), xml.c_str())) == 0)		// in some folders we may make files, but not rename them
			FILE_delete_file(new_file.c_str(), false);
		if (err == 0) return "";
		LOG_MSG("E/Doc can't make %s, error %d\n", xml.c_str(), err);
		return kNotSaved + ("WED can't make '" + xml + "'. Check that you may write to its folder and that there is enough room on the disk, then save again.");
	}

	const main_file_t main_file = LookAtMainFile(xml, backup);
	const bool good = main_file == main_good, is_other = main_file == main_other, stays = main_file == main_unreadable || is_other;
	// The name for the old file
	auto free_old_path = [&] { return is_other ? free_path(mFilePath, ".other", ".xml") : stays ? free_damaged_path(mFilePath) : free_path(mFilePath, kOldFile, ""); };

	// The old file gets a second name, so that it's still there when the new one has taken its place
	string kept;
	if (stays || good)
	{
		kept = free_old_path();
		if (FILE_hard_link(xml.c_str(), kept.c_str()) != 0 && (main_file == main_unreadable || FILE_copy_file(xml.c_str(), kept.c_str()) != 0)) kept.clear();
	}

	const bool read_only = FILE_set_read_only(xml.c_str(), false);
	const bool in_one_step = !stays || !kept.empty();
	bool backup_failed = false, backup_done = false;
	int err = in_one_step ? FILE_replace_file(new_file.c_str(), xml.c_str()) : 0;
	if (!in_one_step || (FILE_cant_replace(err) && (!good || !kept.empty()) && FILE_look(new_file.c_str()) == 1))
	{
		// There is no main file for a moment. So the backup must be the last good one before that.
		err = good ? renew_backup(mFilePath, kept, backup) : 0;
		backup_failed = err != 0;
		backup_done = !backup_failed;
		if (stays && !kept.empty()) FILE_delete_file(kept.c_str(), false);
		kept.clear();
		const string aside = free_old_path();
		if (err == 0 && (err = FILE_rename_no_replace(xml.c_str(), aside.c_str())) == 0)
		{
			err = FILE_rename_no_replace(new_file.c_str(), xml.c_str());
			if (err != 0 && FILE_rename_no_replace(aside.c_str(), xml.c_str()) != 0)
			{
				LOG_MSG("E/Doc can't put %s back, error %d\n", xml.c_str(), err);
				SetDirty();											// no undo leads back to a file that is there
				return cant_replace(xml, err) + (good ? "\nThe last good state is in '" + backup : "\nThe file of before is now '" + aside) + "'.";
			}
			if (err == 0 && !stays) FILE_delete_file(aside.c_str(), false);
			if (err == 0 && stays) kept = aside;
		}
	}
	if (err != 0)
	{
		LOG_MSG("E/Doc can't replace %s, error %d\n", xml.c_str(), err);
		if (FILE_look(new_file.c_str()) != 1)						// perhaps it's done all the same. Then the old file has no other name.
		{
			SetDirty();
			return cant_replace(xml, err) + (kept.empty() ? "" : "\nThe file of before is also in '" + kept + "'.");
		}
		if (!kept.empty()) FILE_delete_file(kept.c_str(), false);
		if (FILE_look(xml.c_str()) != 1) SetDirty();				// it was moved away after all, so no undo leads back to it
		if (read_only) FILE_set_read_only(xml.c_str(), true);
		no_right = !backup_failed && (FILE_is_refused(err, xml.c_str()) || FILE_is_refused(err, new_file.c_str()));
		return main_file == main_unreadable ? cant_move_unreadable(xml) : cant_replace(backup_failed ? backup : xml, err);
	}

	// From here on the save has worked
	if ((good || is_other) && read_only) FILE_set_read_only(xml.c_str(), true);
	if (good && !backup_done)
		no_backup = kept.empty() || renew_backup(mFilePath, kept, backup) != 0;
	if (is_other)
	{
		other = kept;
		if (!FILE_exists_or_link(backup.c_str()))						// it can be the backup, put there by hand. Better than none in any case.
			no_backup = FILE_hard_link(kept.c_str(), backup.c_str()) != 0 && FILE_copy_file(kept.c_str(), backup.c_str()) != 0;
	}
	return "";
}

string	WED_Document::WriteOverMainFile(const string& xml, const string& backup, const char * why, string& left_out, bool& cancelled)
{
	const main_file_t main_file = LookAtMainFile(xml, backup);
	if (ConfirmMessage((string(why) + " It can only write over '" + xml + "', without a backup.\n" +
			(main_file == main_other ? "And that file isn't the one that WED opened or saved last: another program has changed it. That version is lost then.\n" : "") +
			"If WED or the computer crashes while that is written, the file is lost.\n\nWrite over it?").c_str(), "Write over it", "Cancel", NULL, true) != 1)
	{
		cancelled = true;
		return "";
	}
	// All of it goes into another file first, so an error in WED or a full disk is seen before anything is lost
	FILE * temp = FILE_open_temp();
	if (!temp)
		return string(kNotSaved) + "WED can't make a temporary file.";
	string msg = WriteContent(temp, "a temporary file", left_out);
	bool started = false;
	const int err = msg.empty() ? FILE_write_over(temp, xml.c_str(), started) : 0;
	if (err != 0)
	{
		LOG_MSG("E/Doc can't write over %s, error %d\n", xml.c_str(), err);
		if (started)
		{
			SetDirty();												// no undo leads back to what is in the file now
			SetMainFile(main_cut);
			msg = "'" + xml + "' is damaged now, as there was an error (" + to_string(err) + ") while writing it. But your work is still open in WED.\n"
				"Don't close it. Check that there is enough room on the disk and that the folder isn't read-only, then save again.";
			// All of it is in the temporary file. That goes away now, so it gets a name, beside the damaged file if that's possible.
			string copy = free_path(mFilePath, kUnsaved, ".xml");
			bool kept = FILE_copy_temp(temp, copy.c_str(), NULL) == 0;
			if (!kept)
			{
				copy = free_path(FILE_temp_folder() + mPackage, kUnsaved, ".xml");
				kept = FILE_copy_temp(temp, copy.c_str(), xml.c_str()) == 0;		// others can look into that folder
			}
			LOG_MSG("E/Doc %s %s\n", kept ? "a complete copy is in" : "can't make the copy", copy.c_str());
			if (kept) msg += "\nA complete copy is in '" + copy + "'.";
		}
		else
			msg = write_error(xml, err);
	}
	fclose(temp);
	return msg;
}

// A line for the user, and one for the log
static string	left_out_line(WED_Thing * t, const char * prop)
{
	if (*prop == '.') ++prop;								// hidden in the UI
	string name;
	t->GetName(name);
	LOG_MSG("E/Doc not in the file, no valid value: %s of object %d, %s '%s'\n", prop, t->GetID(), t->HumanReadableType(), name.c_str());
	return string(t->HumanReadableType()) + " '" + name + "': " + prop + "\n";
}

bool	WED_Document::Save(void)
{
	BroadcastMessage(msg_DocWillSave, reinterpret_cast<uintptr_t>(static_cast<IDocPrefs *>(this)));

	//earth.wed.xml,
	//earth.wed.bak.xml, the last good state at any time
	//earth.wed.~wn, .~wn2 and so on, earth.wed.~wo, .~wo2 and so on: only there while we save
	//earth.wed.damaged.xml, a main file that we couldn't read. It stays.
	//earth.wed.other.xml, a main file that another program has put there since we have read or written it. It stays.
	//earth.wed.unsaved.xml, what we wanted to save when writing over the main file failed. It stays.
	//The new file is complete before anything else is touched.

	// On Linux a file with other upper and lower case is found too. So all has to go by its real name.
	const string xml((const char *) FILE_case_correct_path((mFilePath + ".xml").c_str())), bakXML((const char *) FILE_case_correct_path((mFilePath + ".bak.xml").c_str()));

	auto t0 = std::chrono::high_resolution_clock::now();

	string new_file, left_out, other;
	int cant_open = 0;
	bool no_backup = false, cancelled = false, written_over = false;
	// Without the right to replace the file we don't even start: we might not have the right to delete the new files again
	bool no_right = !FILE_may_replace(xml.c_str());
	string msg = !no_right ? WriteNewFile(new_file, left_out, cant_open) : LookAtMainFile(xml, bakXML) == main_unreadable ? cant_move_unreadable(xml) :
		kNotSaved + ("WED may not replace '" + xml + "'. Check the permissions of the file and of its folder, then save again.");

	auto t1 = std::chrono::high_resolution_clock::now();
	chrono::duration<double> elapsed = t1 - t0;
	LOG_MSG("\nxml write %.3lf s\n", elapsed.count());
	t0 = t1;

	long long size = -1;
	unsigned long long sum = 0;
	if (msg.empty())
	{
		FILE_checksum(new_file.c_str(), size, sum);				// not later: another WED can replace it again at any moment
		const bool had_file = FILE_exists_or_link(xml.c_str());
		msg = PutInPlace(new_file, xml, bakXML, no_backup, no_right, other);
		if (!msg.empty() && had_file && FILE_look(xml.c_str()) != 1 && FILE_look(new_file.c_str()) == 1)		// it was moved away and can't be put back
			msg += "\nWhat you wanted to save is in '" + new_file + "'.";
		else if (!msg.empty())
			FILE_delete_file(new_file.c_str(), false);
	}
	const bool no_new_files = cant_open == EACCES || cant_open == EPERM || cant_open == EROFS || cant_open == ENOENT;		// ENOENT: the path is too long
	if ((no_new_files || no_right) && FILE_exists(xml.c_str()) && LookAtMainFile(xml, bakXML) != main_unreadable &&
			!FILE_is_same(xml.c_str(), bakXML.c_str()))				// if the backup is the same file, writing over it can cost both
	{
		if (FILE * file = fopen(xml.c_str(), "r+b"))				// only to see if we may
		{
			fclose(file);
			msg = WriteOverMainFile(xml, bakXML, no_right ? "WED may not replace or move the file of this scenery." : "WED can't make new files in the folder of this scenery.",
				left_out, cancelled);
			written_over = true;
			if (msg.empty() && !cancelled) FILE_checksum(xml.c_str(), size, sum);
		}
	}

	const bool saved = msg.empty() && !cancelled;
	if (saved)
	{
		mArchive.SetSaved();
		mOnDisk=true;
		mPrefsChanged=false;
		mMainFile = main_good;
		mMainFileSize = size;
		mMainFileSum = sum;
		if (!written_over)
		{
			if (const int err = FILE_sync_folder(FILE_get_dir_name(xml).c_str()))		// the files are good, so that's no reason to say "not saved"
				LOG_MSG("E/Doc can't sync the folder of %s, error %d\n", xml.c_str(), err);
			FILE_delete_file((mFilePath + ".bak.bak.xml").c_str(), false);		// from an older WED that ended while saving
			delete_left_new_files(mFilePath);
		}
	}
	t1 = std::chrono::high_resolution_clock::now();
	elapsed = t1 - t0;
	LOG_MSG("put in place %.3lf s\n", elapsed.count());

	BroadcastMessage(msg_DocSaveDone, 0);
	if (!msg.empty())
		DoUserAlert(msg.c_str());
	if (!saved)
		return false;

	if (!other.empty())
		DoUserAlert(("Saved. But '" + xml + "' wasn't the file that WED opened or saved last: another program has changed it.\nThat version is now in '" + other +
			"'. Check whether you need something of it. If the scenery is open in another WED too, close it in one of them.").c_str());
	if (no_backup && !mToldNoBackup)						// once, until there is a new one again
		DoUserAlert((string("Saved. But WED can't renew the backup '") + bakXML + "'" + (FILE_exists(bakXML.c_str()) ? ", so it's still an older version." : ".") +
			"\nClose other programs that use it, and check that there is enough room on the disk and that the path isn't too long.").c_str());
	if (!written_over) mToldNoBackup = no_backup;
	string not_read;
	for (auto& n : mNotRead)
		if (WED_Thing * t = dynamic_cast<WED_Thing *>(mArchive.Fetch(n.first)))
			not_read += left_out_line(t, n.second);
	mNotRead.clear();
	if (left_out != mLeftOut || !not_read.empty())			// once, not at each save
	{
		if (left_out == mLeftOut) left_out.clear();
		else mLeftOut = left_out;
		left_out += not_read;
		if (!left_out.empty())
		{
			const int count = std::count(left_out.begin(), left_out.end(), '\n');
			size_t end = 0;
			for (int n = 0; n < min(count, 5); ++n) end = left_out.find('\n', end) + 1;
			DoUserAlert(("Saved. But these settings have no valid value, so they are not in the file:\n" + left_out.substr(0, end) +
				(count > 5 ? "and " + to_string(count - 5) + " more. WED_Log.txt has all of them.\n" : "") +
				"When you open the scenery again, they have their default values, or are without that choice.").c_str());
		}
	}
	return true;
}

struct unnamed_t : public vector<pair<WED_PropertyHelper *, const char *> > {
	unnamed_t()		{ gUnnamedValues = this; }
	~unnamed_t()	{ gUnnamedValues = nullptr; }
};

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

	unnamed_t unnamed;
	string result;
	mUndo.__StartCommand("Revert from Saved.", __FILE__, __LINE__);
	try {
		WED_XMLReader	reader;
		reader.PushHandler(this);
		mDocPrefs.clear();
		mArchive.ClearAll();
		LOG_MSG("I/Doc reading XML from %s\n", fname.c_str());
		result = reader.ReadFile(fname.c_str(), NULL);
		// All of WED finds these by their names, and nothing works without them
		if (result.empty())
		{
			if (!dynamic_cast<WED_Entity *>(Resolver_Find("world")))			result = "There is no 'world' in it.";
			else if (!dynamic_cast<ISelection *>(Resolver_Find("selection")))	result = "There is no 'selection' in it.";
			else if (!dynamic_cast<WED_KeyObjects *>(Resolver_Find("choices")))	result = "There is no 'choices' in it.";
		}
	} catch(...) {
		// don't bail out of the load loop without aborting the command - otherwise undo mgr goes ape.
		put_back();
		throw;
	}
	if (!result.empty())
		LOG_MSG("E/Doc Error reading XML %s\n", result.c_str());
	if (keep && result.empty())
	{
		mUndo.CommitCommand();
		mNotRead.clear();
		for (auto& u : unnamed)
			if (WED_Thing * t = dynamic_cast<WED_Thing *>(u.first))
				mNotRead.insert(make_pair(t->GetID(), u.second));
	}
	else
		put_back();
	return result;
}

string	WED_Document::LeftFile(const string& backup, bool question)
{
	struct stat s, bak;
	const bool has_backup = !backup.empty() && FILE_get_file_meta_data(backup, bak) == 0;
	vector<pair<time_t, string> > files;
	for (auto& name : { make_pair(kNewFile, ""), make_pair(kOldFile, ""), make_pair(kUnsaved, ".xml") })
		for (const string& f : numbered_files(mFilePath, name.first, name.second))
			if (FILE_get_file_meta_data(f, s) == 0 && (!has_backup || s.st_mtime >= bak.st_mtime))
			{
				string content, of_backup;
				if (has_backup && s.st_size == bak.st_size && FILE_read_file_to_string(f, content) == 0 && FILE_read_file_to_string(backup, of_backup) == 0 && content == of_backup)
					continue;
				files.push_back(make_pair(s.st_mtime, f));
			}
	sort(files.rbegin(), files.rend());									// the newest first
	for (auto& f : files)
		if (ReadXML(f.second, false).empty())
			return "\n\nThere is also a complete file '" + FILE_get_file_name(f.second) + "' of a save that was stopped. It can be newer.\n" + (question ?
				"To use it, click Cancel and put it in the place of earth.wed.xml yourself. If you go on, WED doesn't use it, but it stays there." :
				"To use it, put it in the place of earth.wed.xml yourself.");
	return "";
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
	long long size;
	unsigned long long sum;
	FILE_checksum(FILE_case_correct_path(fname.c_str()), size, sum);		// before reading: what is written while we read is another version
	const string result = ReadXML(fname, true);

	if(result.empty())
	{
		mMainFile = main_good;
		mMainFileSize = size;
		mMainFileSum = sum;
	}
	else
	{
		const bool missing = !FILE_exists(fname.c_str());		// not so if it's there and we may not read it
		if(!missing)
			SetMainFile(main_unreadable);

		if(missing && !FILE_exists(bak.c_str()))
		{
			const bool gone = !opening || !FILE_exists(FILE_get_dir_name(fname).c_str());
			const string left = LeftFile("", !gone);
			if(gone)		// someone has moved the files away, or the disk is away
				WED_ThrowMessage((result + left).c_str());
			if(!left.empty() && ConfirmMessage(("earth.wed.xml is missing, and there is no backup." + left).c_str(), "Start empty", "Cancel", NULL, true) == 0)
				throw wed_cancelled_exception();
			start_empty = true;
		}
		else
		{
			string msg = missing ? "earth.wed.xml is missing" : "An error '" + result + "' occurred while opening the XML file.\n";
			const char * empty_btn = missing && opening ? "Start empty" : NULL;
			const char * empty_msg = "\nIf you start empty, the backup is replaced by later saves.";

			// The questions come with no command open and the old content in place, as their event loop draws our window
			const string bak_result = ReadXML(bak, false);
			const string left = LeftFile(bak_result.empty() ? bak : "", bak_result.empty() || empty_btn);
			if(bak_result.empty())
			{
				if(missing)
					msg += ", but there is a good backup.";
				else
					msg += "But a good backup file exists.\nWhen you save, the damaged file is kept as " +
							FILE_get_file_name(free_damaged_path(mFilePath)) + ".";
				if(empty_btn)
					msg += empty_msg;
				msg += left;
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
				msg += ", and the backup is damaged: " + bak_result + empty_msg + left;
				if(ConfirmMessage(msg.c_str(), empty_btn, "Cancel", NULL, !left.empty()) == 0)
					throw wed_cancelled_exception();
				start_empty = true;
			}
			else
				WED_ThrowPrintf("%s\nAnd the backup XML resulted in error: %s%s", msg.c_str(), bak_result.c_str(), left.c_str());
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
		mNotRead.clear();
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
	// Nothing may be shown: a command is open, and each event loop could start the next one.
	string xml = mFilePath + ".crash.xml";
	string new_file, left_out;
	int cant_open = 0;
	const string msg = WriteNewFile(new_file, left_out, cant_open);
	if (!msg.empty())
	{
		LOG_MSG("E/Doc no crash file: %s\n", msg.c_str());
		return;
	}
	if (FILE_replace_file(new_file.c_str(), xml.c_str()) != 0)			// then another name, as a later save deletes the new file one day
	{
		xml = free_path(mFilePath, ".crash", ".xml");
		if (FILE_rename_no_replace(new_file.c_str(), xml.c_str()) != 0) xml = new_file;
	}
	LOG_MSG("E/Doc the document is in %s\n", xml.c_str());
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
	unnamed_t unnamed;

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
		if (WED_Thing * t = dynamic_cast<WED_Thing *>(u.first))
			lines.push_back(left_out_line(t, u.second));
		else
			lines.push_back(string(u.second + (*u.second == '.')) + "\n");
	}
	sort(lines.begin(), lines.end());							// objects are in no fixed order, and Save compares this with the last one
	string left_out;
	for (const string& l : lines) left_out += l;
	return left_out;
}


