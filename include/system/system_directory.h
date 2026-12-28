// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

/**
 * @class   system_directory
 * @brief   OS independent class for access and manipulation of system directories
 *
 * system_directory provides a portable way of finding the names of the files
 * in a system directory.  It also provides methods of manipulating directories.
 *
 * @warning
 * system_directory works with windows and unix only.
 */

#ifndef system_directory_h
#define system_directory_h

#include <vector>

#include "macros.h"

namespace parallel_communicator
{

#define PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_SYSTEM

class PARALLEL_COMMUNICATOR_API system_directory
{
public:
    MACRO_OBJECT_LIFETIME(system_directory);
    /**
     * Open the specified directory and load the names of the files
     * in that directory. 0 is returned if the directory can not be
     * opened, 1 if it is opened.
     */
    int Open(const char* dir);

    /**
     * Return the number of files in the current directory.
     */
    int64_t GetNumberOfFiles();

    /**
     * Return the file at the given index, the indexing is 0 based
     */
    const char* GetFile(int64_t index);

    /**
     * Return true if the file is a directory.  If the file is not an
     * absolute path, it is assumed to be relative to the opened
     * directory. If no directory has been opened, it is assumed to
     * be relative to the current working directory.
     */
    int FileIsDirectory(const char* name);

    //@{
    /**
     * Get an array that contains all the file names.
     */
    // MACRO_CORE_GET_OBJECT(Files, std::vector<std::string>);
    //@}

    /**
     * Get the current working directory.
     */
    static const char* GetCurrentWorkingDirectory(char* buf, unsigned int len);

    /**
     * Create directory.
     */
    static int MakeDirectory(const char* dir);

    /**
     * Remove a directory.
     */
    static int DeleteDirectory(const char* dir);

    /**
     * Rename a file or directory.
     */
    static int Rename(const char* oldname, const char* newname);

    system_directory();
    virtual ~system_directory();

protected:
    // delete the Files and Path ivars and set
    // NumberOfFiles to 0
    void CleanUpFilesAndPath();

private:
    char*                     Path;   // Path to Open'ed directory
    std::vector<std::string>* Files;  // file names

    static int CreateDirectoryInternal(const char* dir);

private:
    system_directory(const system_directory&) = delete;
    void operator=(const system_directory&)   = delete;
};
}  // namespace parallel_communicator
#endif
