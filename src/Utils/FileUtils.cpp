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

#include "FileUtils.h"
#include "PlatformUtils.h"
#include <sys/types.h>
#include <time.h>

#include <errno.h>
#include <filesystem>
#if LIN || APL
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#if LIN
#include <sys/xattr.h>
#elif APL
#include <copyfile.h>
#endif

#include "zip.h"

#if IBM
#include "GUI_Unicode.h"
#include <io.h>
#include <fcntl.h>
#include <aclapi.h>

char * mkdtemp(char *dirname)
{
	string_utf16 path = convert_str_to_utf16(dirname);
	if(!_wmktemp(&path[0]))
		return NULL;
	size_t len = strlen(dirname);
	for(int n = 1; n <= 6; ++n)				// it only changes the six X at the end, to ASCII
		dirname[len - n] = (char) path[path.size() - n];
	return FILE_make_dir(dirname) == 0 ? dirname : NULL;
}
#endif


//--XDefs fopen trick----------------------------------------------------------

#if IBM && SUPPORT_UNICODE
FILE * x_fopen(const char * _Filename, const char * _Mode)
{	
	return _wfopen(convert_str_to_utf16(_Filename).c_str(), convert_str_to_utf16(_Mode).c_str());
}

void x_ofstream::open(const char *_Filename, ios_base::openmode _Mode, int _Prot)
{
	if (_Filebuffer.open(convert_str_to_utf16(_Filename).c_str(), _Mode | ios_base::out, _Prot) == 0)
		_Myios::setstate(ios_base::failbit);
	else
		_Myios::clear();
}

void x_ofstream::open(const wchar_t *_Filename, ios_base::openmode _Mode, int _Prot)
{
	if (_Filebuffer.open(_Filename, _Mode | ios_base::out, _Prot) == 0)
		_Myios::setstate(ios_base::failbit);
	else
		_Myios::clear();	// added with C++0X
}

void x_ofstream::close()
{
	if (_Filebuffer.close() == 0)
		_Myios::setstate(ios_base::failbit);
}
#endif

#if LIN || APL
FILE * x_fopen(const char * _Filename, const char * _Mode)
{
	FILE_case_correct_path Filename(_Filename);
	return (fopen)(Filename, _Mode);       // the brackets are to prevent macro expansion of this fopen
}

#define LOG_CASE_DESENS 0

#if !LOG_CASE_DESENS
	#undef  LOG_MSG
	#define	LOG_MSG(...)
#endif

static int desens_partial(DIR * dir, char * io_file)
{
 struct dirent* de;
 while (de = readdir(dir))
 {
  if (!strcasecmp(io_file, de->d_name))
  {
   strcpy(io_file, de->d_name);
   return 1;
  }
 }
 return 0;
}
#endif
//-----------------------------------------------------------------------------

int FILE_case_correct(char * buf)
{
	#if LIN || APL
	LOG_MSG("Case desens for: '%s'\n", buf);

	// Fast match?  Try that first - MOST content in x-plane is case-correct, and any file path derived from dir scanning will be.

	struct stat sta;
	if (stat(buf, &sta) == 0) 
	{
		LOG_MSG("  Fast match.  Done.\n");
		return 1;
	}
	
	char * p = buf;
	
	while (*p != 0)
	{
		DIR * dir;
		if (*p == '/')
		{
			dir = opendir("/");
			LOG_MSG("  Open-dir '%s': 0x%16p\n","/", dir);
			++p;
		}
		else if (p == buf)
		{
			dir = opendir(".");
			LOG_MSG("  Open-dir '%s': 0x%16p\n",".", dir);
		}
		else
		{
			*(p-1) = 0;
			dir = opendir(buf);
			LOG_MSG("  Open-dir '%s': 0x%16p\n", buf, dir);
			*(p-1) = '/';
		}
		if (dir == NULL)
		{
			return 0;
		}	
		char * q = p;// Ptr past EOF
		while (*q != 0 && *q != '/') ++q;
		
		int last_time = *q == 0;
		*q = 0;		// Fake null term
		
		int worked = desens_partial(dir, p);
		closedir(dir);
		
		if (!last_time)
		{
			*q = '/';
			p = q+1;
			if (!worked)			{
				LOG_MSG("  Partial-desens failed.  Done at '%s'\n",buf);
				return 0;
			}
		} else {
			LOG_MSG("  Finished all parts.  Done at '%s'\n",buf);
			return 1;
		}		
	}
	return 0;	// we hit here if our file name was empty.
#else 
	return 1;
#endif
}
#ifdef _MSC_VER
FILE_case_correct_path::FILE_case_correct_path(const char * in_path) : path(_strdup(in_path)) { FILE_case_correct(path); }
#else
FILE_case_correct_path::FILE_case_correct_path(const char * in_path) : path(strdup(in_path)) { FILE_case_correct(path); }
#endif
FILE_case_correct_path::~FILE_case_correct_path() { free(path); }
FILE_case_correct_path::operator const char * (void) const { return path; }

bool FILE_exists(const char * path)
{
#if IBM
	if (_waccess(convert_str_to_utf16(path).c_str(),0) == -1) return false;
#else
	FILE_case_correct_path path2(path);
	struct stat ss;
	if (stat(path2,&ss) < 0) return false;
#endif
	return true;
//	return (S_ISDIR(ss.st_mode))? 1 : 0;
}

string FILE_get_file_extension(const string& path)
{
	string name;

	// cutting off the pathname prevents confusion in cases of suffix-less file names, e.g. /dir/dir.fake/filename
	name = FILE_get_file_name(path);
	
	size_t dot_start = name.find_last_of('.');
	if(dot_start == string::npos)
		return "";
	else
	{
		name = name.substr(dot_start+1);
		for (string::iterator i = name.begin(); i != name.end(); ++i)
		    (*i) = tolower(*i);
		return name;
	}
}

int FILE_get_file_meta_data(const string& path, struct stat& meta_data)
{
#if IBM
	struct _stat my_stat = { 0 };
	int res = _wstat(convert_str_to_utf16(path).c_str(), &my_stat);
	meta_data.st_dev   = my_stat.st_dev;
	meta_data.st_ino   = my_stat.st_ino;
	meta_data.st_mode  = my_stat.st_mode;
	meta_data.st_nlink = my_stat.st_nlink;
	meta_data.st_uid   = my_stat.st_uid;
	meta_data.st_gid   = my_stat.st_gid;
	meta_data.st_rdev  = my_stat.st_rdev;
	meta_data.st_size  = my_stat.st_size;
	meta_data.st_atime = my_stat.st_atime;
	meta_data.st_mtime = my_stat.st_mtime;
	meta_data.st_ctime = my_stat.st_ctime;
#else
	int res = stat(path.c_str(), &meta_data);
#endif
	return res;

}

string FILE_get_file_name(const string& path)
{
	size_t last_sep = path.find_last_of("\\:/");
	if(last_sep == path.npos)
		return path;                        // path was either empty string or just a filename, without directory separators
	else
		return path.substr(last_sep + 1);
}

string FILE_get_dir_name(const string& path)
{
	size_t last_sep = path.find_last_of("\\:/");
	if(last_sep == path.npos)
		return "";                          // path was either empty string or just a filename, without directory separators
	else
		return path.substr(0,last_sep + 1);
}

string FILE_get_file_name_wo_extensions(const string& path)
{
	size_t dot_pos = path.find_last_of('.');
	if(dot_pos == path.npos || dot_pos == 0)
		return path;
	else
		return path.substr(0, dot_pos);
}

int FILE_delete_file(const char * nuke_path, bool is_dir)
{
	// NOTE: if the path is to a dir, it will end in a dir-char.
	// We must clip off this char and also call the right routine on Windows.
#if IBM
	string_utf16 output = convert_str_to_utf16(nuke_path);
	
	if (is_dir)	{
		if (!RemoveDirectoryW(output.c_str()))	return GetLastError();
	} else {
		if (!DeleteFileW(output.c_str()))		return GetLastError();
	}
#endif

#if LIN || APL
	if (is_dir)	{
		if (rmdir(nuke_path) != 0)	return errno;
	}	else 	{
		if (unlink(nuke_path) != 0)	return errno;
	}
#endif
	return 0;
}

int FILE_read_file_to_string(FILE* file, string& content)
{
	content = "";
	if(file != NULL)
	{
#if LIN || APL
		errno = 0;
#else
		SetLastError(0);
#endif
		fseek(file, 0, SEEK_END);
		content.resize(ftell(file));
		rewind(file);
		if( !fread(&content[0], sizeof(char), content.size(), file)) content = "";
	}
#if LIN ||APL
	return errno;
#else
	return GetLastError();
#endif
}

int FILE_read_file_to_string(const string& path, string& content)
{
	int res = -1;

	FILE* file = fopen(path.c_str(),"r");
	
	if(file != NULL)
	{
		res = FILE_read_file_to_string(file, content);
		fclose(file);
	}

	return res;
}

int FILE_rename_file(const char * old_name, const char * new_name)
{
#if IBM
	if(!MoveFileW(convert_str_to_utf16(old_name).c_str(), convert_str_to_utf16(new_name).c_str())) return GetLastError();
#endif
#if LIN || APL
	if(rename(old_name,new_name)<0)	return errno;
#endif
	return 0;
}

static std::filesystem::path	fs_path(const string& path)
{
#if IBM
	return std::filesystem::path(convert_str_to_utf16(path));
#else
	return std::filesystem::path(path);
#endif
}

static int	file_step(const char * step, const char * path) { return gFileStepHook ? gFileStepHook(step, path) : 0; }

int FILE_look(const char * path)
{
	if (file_step("look", path)) return -1;
	std::error_code err;
	const std::filesystem::file_type type = std::filesystem::symlink_status(fs_path(path), err).type();
	return type == std::filesystem::file_type::not_found ? 0 : type == std::filesystem::file_type::none ? -1 : 1;
}

void FILE_delete_broken(const char * path)
{
	std::error_code err;
	const std::filesystem::path opened = fs_path((const char *) FILE_case_correct_path(path));		// by fopen
	std::filesystem::path real = std::filesystem::canonical(opened, err);							// a link stays
	if (err)															// Windows can't tell it on some RAM disks and network drives
	{
		if (std::filesystem::is_symlink(opened, err)) return;
		real = opened;
	}
	if (std::filesystem::is_regular_file(real, err)) std::filesystem::remove(real, err);
}

bool FILE_checksum(const char * path, long long& size, unsigned long long& sum)
{
	size = -1;
	sum = 0;
	if (file_step("read", path)) return false;
	FILE * file = fopen(path, "rb");
#if IBM
	for (int n = 0; !file && _doserrno == ERROR_SHARING_VIOLATION && n < 20; ++n)		// for a moment, as in move_file
	{
		Sleep(50);
		file = fopen(path, "rb");
	}
#endif
	if (!file) return false;
	vector<unsigned char> buf(1 << 16);
	long long all = 0;
	unsigned long long hash = 14695981039346656037ULL;				// FNV-1a
	while (const size_t got = fread(buf.data(), 1, buf.size(), file))
	{
		all += got;
		for (size_t n = 0; n < got; ++n) hash = (hash ^ buf[n]) * 1099511628211ULL;
	}
	const bool good = !ferror(file);
	fclose(file);
	if (good)
	{
		size = all;
		sum = hash;
	}
	return good;
}

// They stay when the file is renamed
static file_id_t	file_id(const char * path, bool through_links = false)
{
	file_id_t id(0, 0);
#if IBM
	const HANDLE file = CreateFileW(convert_str_to_utf16(path).c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS | (through_links ? 0 : FILE_FLAG_OPEN_REPARSE_POINT), NULL);
	if (file == INVALID_HANDLE_VALUE) return id;
	BY_HANDLE_FILE_INFORMATION info;
	if (GetFileInformationByHandle(file, &info))
		id = file_id_t(info.dwVolumeSerialNumber, ((unsigned long long) info.nFileIndexHigh << 32) | info.nFileIndexLow);
	CloseHandle(file);
#else
	struct stat s;
	if ((through_links ? stat(path, &s) : lstat(path, &s)) == 0) id = file_id_t(s.st_dev, s.st_ino);
#endif
	return id;
}

bool FILE_is_same(const char * a, const char * b)
{
	const file_id_t id = file_id(a);
	return id.second != 0 && id == file_id(b);
}

file_id_t FILE_get_id(const char * path)
{
	file_id_t id = file_id(FILE_case_correct_path(path), true);
	if (id.second && file_step("id", path)) id.second = 0;		// what a drive without such numbers gives
	return id;
}

// Whether a rename that reported an error is done all the same. id: of the file, from before
static bool	was_moved(const file_id_t& id, const char * old_name, const char * new_name)
{
	return id.second != 0 && FILE_look(old_name) == 0 && file_id(new_name) == id;
}

bool FILE_is_link(const char * path)
{
	std::error_code err;
	return std::filesystem::is_symlink(std::filesystem::symlink_status(fs_path(path), err));
}

bool FILE_is_other(FILE * file, const char * path)
{
#if IBM
	return false;
#else
	struct stat a, b;
	return fstat(fileno(file), &a) == 0 && lstat(path, &b) == 0 && (a.st_dev != b.st_dev || a.st_ino != b.st_ino);
#endif
}

#if !IBM
static int	sync_open_file(int file)
{
	#if APL
	if (fcntl(file, F_FULLFSYNC) == 0) return 0;						// there fsync leaves it in the memory of the disk
	if (errno != ENOTSUP && errno != EINVAL && errno != ENOTTY && errno != ENOSYS) return errno;		// a real error, which fsync might not see. Else the disk can't do that.
	#endif
	return fsync(file) == 0 ? 0 : errno;
}
#endif

// Some network folders can't do it. That's no error.
static int	sync_error(int err)
{
#if IBM
	return err == ERROR_INVALID_FUNCTION || err == ERROR_NOT_SUPPORTED || err == ERROR_CALL_NOT_IMPLEMENTED ? 0 : err;
#else
	return err == EINVAL || err == ENOSYS || err == ENOTSUP || err == EOPNOTSUPP ? 0 : err;
#endif
}

int FILE_sync(FILE * file)
{
	if (fflush(file) != 0) return errno ? errno : EIO;
	int err = file_step("sync", "");
#if IBM
	if (!err && !FlushFileBuffers((HANDLE) _get_osfhandle(_fileno(file)))) err = GetLastError();
#else
	if (!err) err = sync_open_file(fileno(file));
#endif
	return sync_error(err);
}

int FILE_sync_folder(const char * path)
{
	int err = file_step("sync folder", path);
#if !IBM
	if (err) return err;
	const int folder = open(path, O_RDONLY);
	if (folder < 0) return errno;
	err = sync_error(sync_open_file(folder));
	close(folder);
#endif
	return err;
}

#if IBM
static int	move_file(const char * old_name, const char * new_name, DWORD flags)
{
	const string_utf16 from = convert_str_to_utf16(old_name), to = convert_str_to_utf16(new_name);
	int err = 0;
	for (int n = 0; n < 20; ++n)
	{
		if (n) Sleep(50);
		if (MoveFileExW(from.c_str(), to.c_str(), flags | MOVEFILE_WRITE_THROUGH)) return 0;
		err = GetLastError();
		if (err != ERROR_ACCESS_DENIED && err != ERROR_SHARING_VIOLATION && err != ERROR_LOCK_VIOLATION) break;
	}
	return err;
}
#endif

static int	rename_no_replace(const char * old_name, const char * new_name)
{
#if IBM
	return move_file(old_name, new_name, 0);
#else
	// rename() replaces, so first a second name. link() follows links on the Mac, and folders can't have one.
	std::error_code err;
	if (std::filesystem::is_regular_file(std::filesystem::symlink_status(old_name, err)))
	{
		const bool was_free = FILE_look(new_name) == 0;
		std::filesystem::create_hard_link(old_name, new_name, err);
		if (!err || (was_free && FILE_is_same(old_name, new_name)))
		{
			int res = file_step("unlink", old_name);
			if (!res && unlink(old_name) != 0) res = errno;
			if (res == ENOENT) res = 0;							// done, but the first answer got lost
			if (res && FILE_is_same(old_name, new_name)) unlink(new_name);		// never the last name of the file
			return res;
		}
	}
	if (FILE_exists_or_link(new_name)) return EEXIST;
	std::filesystem::rename(old_name, new_name, err);
	return err.value();
#endif
}

int FILE_rename_no_replace(const char * old_name, const char * new_name)
{
	const file_id_t id = file_id(old_name);
	int err = file_step("rename", new_name);
	if (!err) err = rename_no_replace(old_name, new_name);
	return err && was_moved(id, old_name, new_name) ? 0 : err;
}

static int	replace_file(const char * old_name, const char * new_name)
{
#if IBM
	return move_file(old_name, new_name, MOVEFILE_REPLACE_EXISTING);
#else
	std::error_code err, ignored;
	std::filesystem::rename(old_name, new_name, err);
	if (err) return err.value();
	// If both were names of the same file, rename() does nothing and is content
	if (FILE_exists_or_link(old_name) && std::filesystem::equivalent(old_name, new_name, ignored)) unlink(old_name);
	return 0;
#endif
}

int FILE_replace_file(const char * old_name, const char * new_name)
{
	const file_id_t id = file_id(old_name);
	int err = file_step("replace", new_name);
	if (!err) err = replace_file(old_name, new_name);
	return err && was_moved(id, old_name, new_name) ? 0 : err;
}

bool FILE_may_replace(const char * path)
{
#if IBM
	const HANDLE file = CreateFileW(convert_str_to_utf16(path).c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
		FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
	if (file == INVALID_HANDLE_VALUE) return GetLastError() != ERROR_ACCESS_DENIED;		// a file that is held is a sharing violation
	CloseHandle(file);
	return true;
#else
	#if APL
	if (access(path, _DELETE_OK) != 0 && (errno == EACCES || errno == EPERM)) return false;		// also knows the access lists of the file and the folder
	#endif
	// In a folder with the sticky bit only the owner of the file or of the folder can do that. No test tries this, as it needs a file of another user:
	// noRightToReplace in WEDQtTest fails the steps after it with a hook.
	struct stat file, folder;
	if (lstat(path, &file) != 0 || stat(FILE_get_dir_name(path).c_str(), &folder) != 0 || !(folder.st_mode & S_ISVTX)) return true;
	const uid_t me = geteuid();
	return me == 0 || me == file.st_uid || me == folder.st_uid;
#endif
}

bool FILE_is_refused(int error, const char * path)
{
#if IBM
	return error == ERROR_ACCESS_DENIED && !FILE_may_replace(path);		// it's also the error for a file that is held
#else
	return error == EACCES || error == EPERM;
#endif
}

bool FILE_cant_replace(int error)
{
#if IBM
	return error == ERROR_ALREADY_EXISTS || error == ERROR_FILE_EXISTS || error == ERROR_NOT_SUPPORTED || error == ERROR_INVALID_FUNCTION;
#else
	return error == EEXIST || error == ENOSYS || error == ENOTSUP || error == EOPNOTSUPP;
#endif
}

int FILE_hard_link(const char * path, const char * new_name)
{
	const bool was_free = FILE_look(new_name) == 0;
	int res = file_step("link", new_name);
	if (!res)
	{
		std::error_code err;
		if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(fs_path(path), err))) return err ? err.value() : -1;
		std::filesystem::create_hard_link(fs_path(path), fs_path(new_name), err);
		res = err.value();
	}
	return res && was_free && FILE_is_same(path, new_name) ? 0 : res;
}

// From where the file is now to a new one. permissions: a file to take them from, or NULL
static int	copy_open_file(FILE * from, const char * new_path, const char * permissions)
{
	FILE * to = fopen(new_path, "wbx");
	if (!to) return errno;
	if (permissions) FILE_copy_permissions(permissions, new_path);
	vector<char> buf(1 << 16);
	int err = 0;
	while (const size_t got = fread(buf.data(), 1, buf.size(), from))
		if (fwrite(buf.data(), 1, got, to) != got)
		{
			err = errno ? errno : EIO;
			break;
		}
	if (ferror(from) && !err) err = EIO;
	if (!err) err = FILE_sync(to);
	if (fclose(to) != 0 && !err) err = errno ? errno : EIO;
	if (err) FILE_delete_file(new_path, false);
	return err;
}

int FILE_copy_file(const char * path, const char * new_path)
{
	if (int err = file_step("copy", new_path)) return err;
	FILE * from = fopen(path, "rb");
	if (!from) return errno;
	const int err = copy_open_file(from, new_path, path);
	fclose(from);
	return err;
}

#if LIN
// The list of a file with names of users or groups in it: a version (32 bits), then kind, rights (16 bits each) and number (32) for each entry.
static vector<uint16_t>	access_list(const char * path)
{
	vector<uint16_t> list(1 << 15);									// Linux allows no more
	const ssize_t size = getxattr(path, "system.posix_acl_access", list.data(), list.size() * 2);
	list.resize(size > 0 ? size / 2 : 0);
	return list;
}

// The file has another group than the one that the list is from. That one gets no more than everybody.
static void	limit_group(vector<uint16_t>& list)
{
	uint16_t * group = NULL, everybody = 0;
	for (size_t n = 2; n + 4 <= list.size(); n += 4)
	{
		if (list[n] == 0x04) group = &list[n + 1];					// ACL_GROUP_OBJ
		if (list[n] == 0x20) everybody = list[n + 1];				// ACL_OTHER
	}
	if (group) *group &= everybody;
}
#endif

void FILE_copy_permissions(const char * from, const char * to)
{
#if IBM
	const string_utf16 to_path = convert_str_to_utf16(to);
	PACL list = NULL;
	PSECURITY_DESCRIPTOR all = NULL;
	if (GetNamedSecurityInfoW(convert_str_to_utf16(from).c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, NULL, NULL, &list, NULL, &all) != ERROR_SUCCESS) return;
	SECURITY_DESCRIPTOR_CONTROL control = 0;
	DWORD revision;
	GetSecurityDescriptorControl(all, &control, &revision);
	const bool is_protected = control & SE_DACL_PROTECTED;
	bool own = is_protected;									// else all of it is from the folder, and the new file has that already
	void * entry;
	for (DWORD n = 0; list && !own && n < list->AceCount; ++n)
		own = GetAce(list, n, &entry) && !(static_cast<ACE_HEADER *>(entry)->AceFlags & INHERITED_ACE);
	if (list && own)
		SetNamedSecurityInfoW(const_cast<wchar_t *>(to_path.c_str()), SE_FILE_OBJECT,
			DACL_SECURITY_INFORMATION | (is_protected ? PROTECTED_DACL_SECURITY_INFORMATION : UNPROTECTED_DACL_SECURITY_INFORMATION), NULL, NULL, list, NULL);
	LocalFree(all);
#else
	struct stat s;
	if (stat(from, &s) != 0) return;
	mode_t mode = s.st_mode & 0777;
	const mode_t less = (mode & 0707) | ((mode & 07) << 3);		// the group gets no more than everybody
	const bool other_group = chown(to, s.st_uid, s.st_gid) != 0 && chown(to, (uid_t) -1, s.st_gid) != 0;
	if (other_group) mode = less;
	#if LIN
	vector<uint16_t> list = access_list(from);
	if (!list.empty()) mode = less;								// with a list, these bits are the most that any group or named user can have
	else removexattr(to, "system.posix_acl_access");			// one that the folder gives to new files
	#elif APL
	copyfile(from, to, NULL, COPYFILE_ACL | COPYFILE_XATTR);	// before chmod, as it has to open the file for writing
	#endif
	if (chmod(to, mode) != 0) return;
	#if LIN
	if (other_group) limit_group(list);
	if (!list.empty()) setxattr(to, "system.posix_acl_access", list.data(), list.size() * 2, 0);		// also sets the mode
	#endif
#endif
}

bool FILE_set_read_only(const char * path, bool read_only)
{
#if IBM
	const string_utf16 name = convert_str_to_utf16(path);
	const DWORD attr = GetFileAttributesW(name.c_str());
	if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) return false;
	const bool was = attr & FILE_ATTRIBUTE_READONLY;
	if (was != read_only) SetFileAttributesW(name.c_str(), attr ^ FILE_ATTRIBUTE_READONLY);
	return was;
#else
	return false;
#endif
}

FILE * FILE_open_temp(void)
{
	FILE * temp = tmpfile();
#if IBM
	if (temp) _setmode(_fileno(temp), _O_TEXT);					// it's binary
#endif
	return temp;
}

// To its start, with the ends of lines as they are in it
static void	rewind_temp(FILE * temp)
{
	rewind(temp);
#if IBM
	_setmode(_fileno(temp), _O_BINARY);
#endif
}

int FILE_write_over(FILE * temp, const char * path, bool& started)
{
	started = false;
	if (fflush(temp) != 0 || ferror(temp)) return EIO;
	rewind_temp(temp);
	vector<char> buf(1 << 16);
	size_t got = fread(buf.data(), 1, buf.size(), temp);
	if (got == 0 || buf[0] != '<') return EIO;
	FILE * to = fopen(path, "r+b");
	if (!to) return errno;
	const int old_first = fgetc(to);

	auto write = [&](long at, const char * what, size_t size)			// at: -1 to go on
	{
		if (at >= 0 && fseek(to, at, SEEK_SET) != 0) return errno ? errno : EIO;
		return fwrite(what, 1, size, to) == size && fflush(to) == 0 ? 0 : errno ? errno : EIO;
	};

	// New bytes with old ones behind them can be valid XML. So there's a 0 byte in the first place until all the rest is on the disk.
	int err = file_step("write over", path);
	if (!err)
	{
		started = true;
		err = write(0, "", 1);
		if (!err) err = FILE_sync(to);
		if (err && old_first != EOF)									// nothing else has changed yet
		{
			const char first = old_first;
			started = write(0, &first, 1) != 0;
			FILE_sync(to);
		}
	}
	long long size = 0;
	for (bool first = true; !err && got > 0; first = false)
	{
		err = file_step("write over", path);
		if (!err) err = first ? write(1, &buf[1], got - 1) : write(-1, buf.data(), got);
		size += got;
		if (!err) got = fread(buf.data(), 1, buf.size(), temp);
	}
	if (ferror(temp) && !err) err = EIO;
	if (!err) err = file_step("write over", path);
#if IBM
	if (!err && _chsize_s(_fileno(to), size) != 0) err = EIO;
#else
	if (!err && ftruncate(fileno(to), size) != 0) err = errno;
#endif
	if (!err) err = FILE_sync(to);
	if (!err) err = file_step("write over", path);
	if (!err) err = write(0, "<", 1);
	if (!err) err = FILE_sync(to);
	if (fclose(to) != 0 && !err) err = errno ? errno : EIO;
	return err;
}

int FILE_copy_temp(FILE * temp, const char * new_path, const char * permissions)
{
	if (int err = file_step("copy", new_path)) return err;
	rewind_temp(temp);
	return copy_open_file(temp, new_path, permissions);
}

string FILE_temp_folder(void)
{
	std::error_code err;
	const std::filesystem::path folder = std::filesystem::temp_directory_path(err);
	if (err) return "";
	const std::u8string name = (folder / "").u8string();
	return string(name.begin(), name.end());
}

int FILE_get_directory(const string& path, vector<string> * out_files, vector<string> * out_dirs)
{
#if IBM
	string_utf16		searchPath = convert_str_to_utf16(path) + L"\\*.*";
	WIN32_FIND_DATAW	findData;
	HANDLE				hFind;
	int					total = 0;

	hFind = FindFirstFileW((LPCWSTR)searchPath.c_str(),&findData);
	if (hFind == INVALID_HANDLE_VALUE) return -1;

	do {

		if(wcscmp(findData.cFileName,L".") == 0 ||
			wcscmp(findData.cFileName,L"..") == 0)
		{
			continue;
		}

		if(findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if(out_dirs)
				out_dirs->push_back(convert_utf16_to_str(findData.cFileName));
		}
		else
		{
			if(out_files)
				out_files->push_back(convert_utf16_to_str(findData.cFileName));
		}

		++total;

	} while(FindNextFileW(hFind,&findData) != 0);


	FindClose(hFind);
	return total;

#elif LIN || APL

	int total=0;
	DIR* dir = opendir ( path.c_str() );
	if ( !dir ) return -1;
	struct dirent* ent;

	while ( ( ent = readdir ( dir ) ) )
	{
		struct stat ss;
		if ( ( strcmp ( ent->d_name, "." ) ==0 ) ||
		        ( strcmp ( ent->d_name, ".." ) ==0 ) )
			continue;

		string	fullPath ( path );
		fullPath += DIR_CHAR;
		fullPath += ent->d_name;

		if ( stat ( fullPath.c_str(), &ss ) < 0 )
			continue;
		total++;
		
		if(S_ISDIR ( ss.st_mode ))
		{
			if(out_dirs)
				out_dirs->push_back(ent->d_name);
		}
		else
		{
			if(out_files)
				out_files->push_back(ent->d_name);
		}
	}
	closedir ( dir );

	return total;

#else
#error not implemented
#endif
}

int FILE_get_directory_recursive(const string& path, vector<string>& out_files, vector<string>& out_dirs)
{
	//Save the previous last positions before we potentially add more to files and dirs
	int files_start_index = out_files.size();
	int start_index = out_dirs.size();
	
	//Gets this level of the directory's information
	int num_files = FILE_get_directory(path, &out_files, &out_dirs);

	for(int i = files_start_index; i < out_files.size(); i++)
	{
		out_files.at(i) = path + DIR_STR + out_files.at(i);
	}
	
	for(int i = start_index; i < out_dirs.size(); i++)
	{
		out_dirs.at(i) = path + DIR_STR + out_dirs.at(i);
	}
	
	//For all the directories added at this level, recurse into them
	int end_index = out_dirs.size();
	for (int i = start_index; i < end_index; ++i)
	{
		string path_copy(out_dirs[i]);  // Don't pass the _same_ vector TWICE by reference. If it grows, its data array may get re-allocated and 
		                                // location. The called function assumes no such interaction between two unrelated parameters ...
		num_files += FILE_get_directory_recursive(path_copy, out_files, out_dirs);
	}
	return num_files;
}

int FILE_make_dir(const char * in_dir)
{
	#if IBM
		if (!CreateDirectoryW(convert_str_to_utf16(in_dir).c_str() ,NULL))	return GetLastError();
	#endif
	#if LIN || APL
		if (mkdir(in_dir,0755) != 0)		return errno;
	#endif
	return 0;
}

int FILE_make_dir_exist(const char * in_dir)
{
	int result = 0;
	if (!FILE_exists(in_dir))
	{
		const char * dc = in_dir + strlen(in_dir) - 1;
		if(dc > in_dir && *dc == DIR_CHAR) --dc;			// Dir ends in trailing /?  Better pop it off.
		while(dc > in_dir && *dc != DIR_CHAR) --dc;
		if(dc > in_dir)
		{
			string parent(in_dir, dc);
			result = FILE_make_dir_exist(parent.c_str());
		}
		if (result == 0)	result = FILE_make_dir(in_dir);
	}
	return result;
}

date_cmpr_result_t FILE_date_cmpr(const char * first, const char * second)
{
//Inspired by http://msdn.microsoft.com/en-us/library/14h5k7ff.aspx
#if IBM 
	struct stat firstFile;
	struct stat secondFile;
	int error1;
	int error2;

	error1 = FILE_get_file_meta_data(first, firstFile);
	error2 = FILE_get_file_meta_data(second, secondFile);

	if(error1 != 0)
	{
		return dcr_error;
	}
	else
	{
		//If first is newer
		if(firstFile.st_mtime > secondFile.st_mtime || error2 !=0)
		{
			return dcr_firstIsNew;
		}
		if(firstFile.st_mtime < secondFile.st_mtime)
		{
			return dcr_secondIsNew;
		}
		if(firstFile.st_mtime == secondFile.st_mtime)
		{
			return dcr_same;
		}
		return dcr_error;
	}
#else
	struct stat firstFile;
	struct stat secondFile;
	int error1;
	int error2;

	error1 = stat(first,&firstFile);
	error2 = stat(second,&secondFile);

	if(error1 != 0)
	{
		return dcr_error;
	}
	else
	{
		//If first is newer
		if(firstFile.st_mtime > secondFile.st_mtime || error2 !=0)
		{
			return dcr_firstIsNew;
		}
		if(firstFile.st_mtime < secondFile.st_mtime)
		{
			return dcr_secondIsNew;
		}
		if(firstFile.st_mtime == secondFile.st_mtime)
		{
			return dcr_same;
		}
		return dcr_error;
	}

#endif
}

int FILE_delete_dir_recursive(const string& path)
{
	string name(path);
	while(name.size() > 1 && (name.back() == '/' || name.back() == DIR_CHAR))		// else a link would be the folder that it points to
		name.pop_back();
	const std::filesystem::path dir = fs_path(name);
	std::error_code err;
	const std::filesystem::file_status what = std::filesystem::symlink_status(dir, err);
	if(!std::filesystem::is_directory(what) && !std::filesystem::is_symlink(what))
		return -1;
	std::filesystem::remove_all(dir, err);						// removes links, and never follows them
	return err.value();
}

#if WED	
static int compress_one_file(zipFile archive, const string& src, const string& dst)
{
	FILE * srcf = fopen(src.c_str(),"rb");
	if(!srcf)
		return errno;

	zip_fileinfo	fi = { 0 };
	//http://unix.stackexchange.com/questions/14705/the-zip-formats-external-file-attribute
	fi.external_fa = 0100777 << 16;

	time_t		t;			
	time(&t);
	struct tm * our_time = localtime(&t);
	if(our_time)
	{
		fi.tmz_date.tm_sec  = our_time->tm_sec ;
		fi.tmz_date.tm_min  = our_time->tm_min ;
		fi.tmz_date.tm_hour = our_time->tm_hour;
		fi.tmz_date.tm_mday = our_time->tm_mday;
		fi.tmz_date.tm_mon  = our_time->tm_mon ;
		fi.tmz_date.tm_year = our_time->tm_year + 1900;
	}

	int r = zipOpenNewFileInZip (archive,dst.c_str(),
		&fi,		// mod dates, etc??
		NULL,0,
		NULL,0,
		NULL,		// comment
		Z_DEFLATED,
		Z_DEFAULT_COMPRESSION);
		
	if(r != 0) 
	{
		fclose(srcf);
		return r;
	}
	
	char buf[1024];
	while(!feof(srcf))
	{
		int rd = fread(buf,1,sizeof(buf),srcf);

		if(rd)
		{
			r = zipWriteInFileInZip(archive,buf,rd);
			if(r != 0)
			{
				fclose(srcf);
				return r;
			}
		}
		else
			break;
	}
	
	fclose(srcf);
	

	r = zipCloseFileInZip(archive);
	return r;
}
				
static int compress_recursive(zipFile archive, const string& dir, const string& prefix)
{	
	vector<string> files ,dirs;
	int r = FILE_get_directory(dir, &files,&dirs);
	if(r < 0) return r;
	
	for(vector<string>::iterator f = files.begin(); f != files.end(); ++f)
	{
		string sf = dir + *f;
		string df = prefix + *f;
		r = compress_one_file(archive, sf, df);
		if (r != 0)
			return r;
	}
	
	for(vector<string>::iterator d = dirs.begin(); d != dirs.end(); ++d)
	{
		string sd = dir + *d + DIR_STR;
		string dd = prefix + *d + "/";			// FORCE unix / or Mac loses its mind on decompress.
		r = compress_recursive(archive, sd, dd);
		if (r != 0)
			return r;
	}
	return 0;
}

int FILE_compress_dir(const string& src_path, const string& dst_path, const string& prefix)
{
	zipFile archive = zipOpen(dst_path.c_str(), 0);
	if(archive == NULL)
		return -1;

	int r = compress_recursive(archive, src_path,prefix);
	
	int c = zipClose(archive, NULL);		// writes what is still in buffers, so this can fail too
	
	return r != 0 ? r : c;
}

set<string> FILE_find_dsfs(const string& path)
{
	set<string> dsf_paths;
	vector<string> out_files, out_dirs;
	FILE_get_directory_recursive(path, out_files, out_dirs);
	for (auto& d : out_files)
	{
		auto f_nam = FILE_get_file_name(d);
		if (f_nam.size() == 11)
			if (f_nam[0] == '+' || f_nam[0] == '-')
				if (f_nam[3] == '+' || f_nam[3] == '-')
					if (FILE_get_file_extension(d) == "dsf")
					{
						dsf_paths.insert(d);
					}
	}
	return dsf_paths;
}

#endif // WED
