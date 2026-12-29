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

#ifndef FILEUTILS_H
#define FILEUTILS_H

#include <sys/stat.h>
#include <utility>

class	FILE_case_correct_path {
public: 
	FILE_case_correct_path(const char * in_path);
	~FILE_case_correct_path();
	
	operator const char * (void) const;
private:
	char * path;
	FILE_case_correct_path(const FILE_case_correct_path& rhs);
	FILE_case_correct_path();
	FILE_case_correct_path& operator=(const FILE_case_correct_path& rhs);
};

/* Tests and corrects path as needed for file/folder case correctness 
   on LIN it
   returns 1 if file exists using case-sensitive filename matching
   returns 1 if file exists, but path is not case-correct, aka file-insensitive match. In this case the path is corrected to case-match the actual file name.
   returns 0 is file can not be found at all with case-insensitive match

   On APL or IBM its does nothing and always returns 1, as these file systems are always case insensitive.
*/

int FILE_case_correct(char * buf);

/* FILE API Overview
	Method Name                 |                    Purpose                    | Trailing Seperator? | Returns (Sucess, fail)
	exists                      | Does file exist?                              | N/A                 | True/false
	get_file_extension          | Gets the chars from the last dot to the end   | N/A                 | non-empty (".txt",".jpeg". No case change), empty string
	get_file_meta_data          | Get file info like creation time and date     | No                  | 0, -1
	get_dir_name                | Get directory part of filename                | N/A                 | non-empty, empty string
	get_file_name               | Get file name w/o directory, can use / or \   | N/A                 | non-empty, empty string
	get_file_name_wo_extensions | Get file name w/o directory or any extensions | N/A                 | non-empty, empty string
	delete_file                 | rm 1 file or folder                           | No                  | 0, last_error
	delete_dir_recursive        | rm folder and subcontents                     | Yes                 | 0, last_error
	read_file_to_string         | read a (non-binary) file to a string          | N/A                 | 0, last_error
	rename_file                 | rename 1 file. POSIX replaces new_name, Windows fails | N/A         | 0, last_error
	compress_dir                | zip compress folder, save zip to disk         | No                  | 0, not zero (see zlib)
	get_directory               | get dir's content's paths*                    | No                  | num files found?**, -1 or last_error
	get_directory_recursive     | get dir and sub dir's files and folders       | No                  | num files found?**, -1 or last_error 
	make_dir                    | make directory, assumes parent folders exist  | No                  | 0, last_error
	make_dir_exist              | make directory, parent folders created on fly | No                  | 0, last_error
	date_cmpr                   | compares which of two files is newer          | N/A                 | (1,0,-1), -2

	*get_directory can do 1 to 4 things at the same time. It can implicitly tell you if the directory exists, how many files are contained in it,
	and, optionally, the relative paths of file or folders non-rescursively

	get_directory's return value is possibly bugged or is not being interpreted correctly. Use out_files->size() for a better count. -2016/05/16

	get_directory_recursive's vectors of strings contain fully qualified names, unlike get_directory.
/*/

//Returns true if the file (or directory) exists, returns false if it doesn't
bool FILE_exists(const char * path);

// returns file extension, NOT including the dot, always as lower case
string FILE_get_file_extension(const string& path);

int FILE_get_file_meta_data(const string& path, struct stat& meta_data);

string FILE_get_file_name(const string& path);

// returns directory name, i.e. path to file w/o filename, including the final directory separator
string FILE_get_dir_name(const string& path);

string FILE_get_file_name_wo_extensions(const string& path);

// WARNING: these do not take trailing / for directories!
// Returns 0 for success, else last_error
int FILE_delete_file(const char * nuke_path, bool is_dir);

// What is left of a file that we have opened, but couldn't write. Leaves a device such as /dev/full alone, and links to one.
void FILE_delete_broken(const char * path);

// Path should end in a /. Links are removed, not what they point to.
// Returns 0 for success, else -1 or last_error
int FILE_delete_dir_recursive(const string& path);

//Reads the contents of a non-binary file into a string, does not close the file handle for you
int FILE_read_file_to_string(FILE* file, string& content);
int FILE_read_file_to_string(const string& path, string& content);

// Returns 0 for success, else last_error
int FILE_rename_file(const char * old_name, const char * new_name);

/* For replacing a user's file without ever leaving half a one: write a new file, FILE_sync, fclose, then FILE_replace_file.
   All return 0 for success, else last_error. After an error the files are those of before. On a network folder a step can be done and report an
   error all the same. Then they look whether it's done, and return 0. If they can't tell, the old name is gone after an error: delete nothing then. */

// 1: there, also if it's a link to nothing. 0: not there. -1: can't tell. Only for exactly this name.
int FILE_look(const char * path);
inline bool FILE_exists_or_link(const char * path) { return FILE_look(path) != 0; }		// "can't tell" counts as there
bool FILE_is_link(const char * path);
// Whether both are names of the same file. False if that can't be told.
bool FILE_is_same(const char * a, const char * b);
// The numbers of the disk and of the file on it: the same for all names of a file. second is 0 if there is none, or if it can't be told.
typedef std::pair<unsigned long long, unsigned long long> file_id_t;
// Of the file that fopen would open: through links, and also if upper and lower case differ.
file_id_t FILE_get_id(const char * path);
// Whether this name now belongs to another file than the open one. Never on Windows, where nobody can take the name away.
bool FILE_is_other(FILE * file, const char * path);

// Everything written so far is on the disk after it, not only in the system's memory. Slow.
int FILE_sync(FILE * file);
// The same for new names in a folder. Does nothing on Windows, where the functions below wait for that.
int FILE_sync_folder(const char * path);

// On Windows both try for a second if another program holds a file: virus scanners and sync programs do that for a moment.
int FILE_rename_no_replace(const char * old_name, const char * new_name);
int FILE_replace_file(const char * old_name, const char * new_name);		// new_name is one of both files at any time, and never missing
// Whether an error of FILE_replace_file says that this disk can't do it at all
bool FILE_cant_replace(int error);
// Whether we have the right to replace, move or delete this file, as far as that can be seen before. True if another program holds it.
bool FILE_may_replace(const char * path);
// Whether FILE_replace_file or FILE_rename_no_replace failed with this error as we have no right to do that with this file
bool FILE_is_refused(int error, const char * path);

// A second name for the same file, not for a link or a folder. Many disks can't do it: FAT, some network folders.
int FILE_hard_link(const char * path, const char * new_name);
// Only to a new file. It has the permissions of the first one, and is on the disk.
int FILE_copy_file(const char * path, const char * new_path);

// Mac and Linux: mode, access list, group, and owner if we may; on the Mac the extended attributes too. Windows: the file's own access list, if it has one.
// What can't be copied is left as it is, but then the group gets no more than everybody.
void FILE_copy_permissions(const char * from, const char * to);
// The attribute of Windows, which keeps a file from being replaced. Returns whether it was set. Does nothing on other systems.
bool FILE_set_read_only(const char * path, bool read_only);

// Size and a checksum of what is in the file, to tell versions of it apart while the program runs. If it can't be read: false, -1 and 0.
bool FILE_checksum(const char * path, long long& size, unsigned long long& sum);

// A file without a name for text, open for writing as by fopen(.., "w"). fclose deletes it.
FILE * FILE_open_temp(void);
// Writes such a file, which has to be XML, over another one, which keeps its links and permissions. For folders where no new file can be made.
// Until all of it is there, the other file begins with a 0 byte, so nothing reads it as XML. If it fails with started set, it stays so.
int FILE_write_over(FILE * temp, const char * path, bool& started);
// To a new file, as FILE_copy_file. permissions: a file to take them from, or NULL
int FILE_copy_temp(FILE * temp, const char * new_path, const char * permissions);
// Of the system, with a separator at the end. "" if there is none.
string FILE_temp_folder(void);

// For tests: called with each step of the functions above before it's done. If the result isn't 0, the step isn't done and fails with that error.
// A hook that does the step itself and then returns an error is a network folder that has lost the answer.
inline std::function<int (const char * step, const char * path)> gFileStepHook;

// Create in_dir in its parent directory
// Returns 0 for success, else last_error
int FILE_make_dir(const char * in_dir);

// Recursively create all dirs needed for in_dir to exist - handles trailing / ok.
int FILE_make_dir_exist(const char * in_dir);

// Get a directory listing.  Returns number of files found, or -1 on error. Both arrays are optional.
int FILE_get_directory(const string& path, vector<string> * out_files, vector<string> * out_dirs);

// Gets a complete listing of every file and every folder under a given directory
int FILE_get_directory_recursive(const string& path, vector<string>& out_files, vector<string>& out_dirs);

int FILE_compress_dir(const string& src_path, const string& dst_path, const string& prefix);

// find all plausible DSF files, searches all surdirectories
set<string> FILE_find_dsfs(const string& path);

enum date_cmpr_result_t
{
	dcr_firstIsNew = -1,
	dcr_secondIsNew = 1,
	dcr_same = 0,
	dcr_error = -2
};

/* Pass in a file path for the first and second file
* Return 1: The second file is more updated that the first
* Return 0: Both files have the same timestamp
* Return -1: The first file is more current than the second or the second does not exist
* Return -2: There's been an error
*/
date_cmpr_result_t FILE_date_cmpr(const char * first, const char * second);

#if IBM
char * mkdtemp(char *dirname);
#endif

#endif
