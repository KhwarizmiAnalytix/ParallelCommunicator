// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "system_directory.h"

#include <filesystem>
#include <sys/stat.h>
#include <system_error>

#include "exception.h"

namespace parallel_communicator
{
system_directory::system_directory() : Path(nullptr)
{
    this->Files = new std::vector<std::string>();
}

void system_directory::CleanUpFilesAndPath()
{
    this->Files->clear();
    delete[] this->Path;
    this->Path = nullptr;
}

system_directory::~system_directory()
{
    if (this->reference_count_ == 1)
    {
        this->reference_count_ = 0;
    }

    this->CleanUpFilesAndPath();
    delete this->Files;
    this->Files = nullptr;
}

// First microsoft and borland compilers

#if defined(_MSC_VER) || defined(__BORLANDC__) || defined(__MINGW32__)
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <sys/types.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core_windows.h"

int system_directory::Open(const char* name)
{
    // clean up from any previous open
    this->CleanUpFilesAndPath();

    char* buf = 0;
    int   n   = static_cast<int>(strlen(name));
    if (name[n - 1] == '/')
    {
        buf = new char[n + 1 + 1];
        snprintf(buf, n + 1 + 1, "%s*", name);
    }
    else
    {
        buf = new char[n + 2 + 1];
        snprintf(buf, n + 2 + 1, "%s/*", name);
    }
    struct _finddata_t data;  // data of current file

    // First count the number of files in the directory
    intptr_t srchHandle;

    srchHandle = _findfirst(buf, &data);

    if (srchHandle == -1)
    {
        _findclose(srchHandle);
        delete[] buf;
        return 0;
    }

    delete[] buf;

    // Loop through names
    do
    {
        this->Files->push_back(data.name);
    } while (_findnext(srchHandle, &data) != -1);

    this->Path = strcpy(new char[strlen(name) + 1], name);

    return _findclose(srchHandle) != -1;
}

const char* system_directory::GetCurrentWorkingDirectory(char* buf, unsigned int len)
{
    return _getcwd(buf, len);
}

#else

// Now the POSIX style directory access

#include <dirent.h>
#include <sys/types.h>
#include <unistd.h>

// PGI with glibc has trouble with dirent and large file support:
//  http://www.pgroup.com/userforum/viewtopic.php?
//  p=1992&sid=f16167f51964f1a68fe5041b8eb213b6
// Work around the problem by mapping dirent the same way as readdir.
#if defined(__PGI) && defined(__GLIBC__)
#define directory_dirent_readdir dirent
#define directory_dirent_readdir64 dirent64
#define directory_dirent directory_dirent_lookup(readdir)
#define directory_dirent_lookup(x) directory_dirent_lookup_delay(x)
#define directory_dirent_lookup_delay(x) directory_dirent_##x
#else
#define directory_dirent dirent
#endif

int system_directory::Open(const char* name)
{
    // clean up from any previous open
    this->CleanUpFilesAndPath();

    DIR* dir = opendir(name);

    if (!dir)
    {
        return 0;
    }

    directory_dirent* d = nullptr;

    for (d = readdir(dir); d; d = readdir(dir))
    {
        this->Files->push_back(d->d_name);
    }
    this->Path = strcpy(new char[strlen(name) + 1], name);

    closedir(dir);

    return 1;
}

const char* system_directory::GetCurrentWorkingDirectory(char* buf, unsigned int len)
{
    return getcwd(buf, len);
}

#endif

//----------------------------------------------------------------------------
int system_directory::MakeDirectory(const char* dir)
{
    std::error_code error;
    std::filesystem::create_directories(dir, error);
    return error ? 0 : 1;
}

const char* system_directory::GetFile(int64_t index)
{
    if (static_cast<size_t>(index) >= Files->size() || index < 0)
    {
        MACRO_THROW("Bad index for GetFile on system_directory\n");
        return nullptr;
    }

    return this->Files->at(index).c_str();
}

int64_t system_directory::GetNumberOfFiles()
{
    return this->Files->size();
}

//----------------------------------------------------------------------------
int system_directory::FileIsDirectory(const char* name)
{
    // The std::filesystem::FileIsDirectory()
    // does not equal the following code (it probably should),
    // and it will broke KWWidgets. Reverse back to 1.30
    // return std::filesystem::FileIsDirectory(name);

    if (name == nullptr)
    {
        return 0;
    }

    int absolutePath = 0;
#if defined(_WIN32)
    if (name[0] == '/' || name[0] == '\\')
    {
        absolutePath = 1;
    }
    else
    {
        for (int i = 0; name[i] != '\0'; i++)
        {
            if (name[i] == ':')
            {
                absolutePath = 1;
                break;
            }
            else if (name[i] == '/' || name[i] == '\\')
            {
                break;
            }
        }
    }
#else
    if (name[0] == '/')
    {
        absolutePath = 1;
    }
#endif

    char* fullPath;

    int n = 0;
    if (!absolutePath && this->Path)
    {
        n = static_cast<int>(strlen(this->Path));
    }

    int m = static_cast<int>(strlen(name));

    fullPath = new char[n + m + 2];

    if (!absolutePath && this->Path)
    {
        strcpy(fullPath, this->Path);
#if defined(_WIN32)
        if (fullPath[n - 1] != '/' && fullPath[n - 1] != '\\')
        {
#if !defined(__CYGWIN__)
            fullPath[n++] = '\\';
#else
            fullPath[n++] = '/';
#endif
        }
#else
        if (fullPath[n - 1] != '/')
        {
            fullPath[n++] = '/';
        }
#endif
    }

    strcpy(&fullPath[n], name);

    int         result = 0;
    struct stat fs;
    if (stat(fullPath, &fs) == 0)
    {
#if defined(_WIN32)
        result = ((fs.st_mode & _S_IFDIR) != 0);
#else
        result = S_ISDIR(fs.st_mode);
#endif
    }

    delete[] fullPath;

    return result;
}

int system_directory::DeleteDirectory(const char* dir)
{
    std::error_code error;
    std::filesystem::remove_all(dir, error);
    return error ? 0 : 1;
}

int system_directory::Rename(const char* oldname, const char* newname)
{
    return 0 == rename(oldname, newname);
}
}  // namespace parallel_communicator
