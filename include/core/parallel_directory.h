
/**
 * @class   parallel_directory
 *
 * parallel_directory provides a portable way of finding the names of the files
 * in a system directory where process 0 finds the information and
 * broadcasts it to other processes. It tries to replicate the API for both
 * Directory and system_directory though there are slight mismatches between the
 * two. This is a blocking collective operation.
 */

#ifndef parallel_directory_h
#define parallel_directory_h

#include <string>  // for string functions in Directory
#include <vector>

#include "Core/memory/base_object.h"
#include "Core/util/time_stamp.h"
#include "parallel_macros.h"

namespace xsigma
{

#define PARALLEL_COMMUNICATOR_LIBRARY_CORE
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_CORE

class PARALLEL_COMMUNICATOR_API parallel_directory : public base_object
{
public:
    MACRO_CORE_TYPE_BASE(parallel_directory, base_object);
    static parallel_directory* New();
    void                       Modified() { time_.Modified(); }
    //@{
    /**
     * Open/Load the specified directory and load the names of the files
     * in that directory. false/0 is returned if the directory can not be
     * opened, true/1 if it is opened. The reason that there are two versions
     * of this is that Directory uses Load() and system_directory uses Open()
     * for this functionality.
     */
    bool Load(const std::string&);
    int  Open(const char* dir);
    //@}

    /**
     * Return the number of files in the current directory.
     */
    int64_t GetNumberOfFiles() const;

    /**
     * Return the file at the given index, the indexing is 0 based
     */
    const char* GetFile(int64_t index) const;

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
    std::vector<std::string>& GetFiles() { return *this->Files; };
    //@}

    /**
     * Return the path to Open'ed directory
     */
    const char* GetPath() const;

    /**
     * Clear the internal structure. Used internally at beginning of Load(...)
     * to clear the cache.
     */
    void Clear();

protected:
    parallel_directory();
    ~parallel_directory();

private:
    // Array of Files
    std::vector<std::string>* Files;  // XSIGMA array of files

    // Path to Open'ed directory
    std::string Path;

    time_stamp time_;
    parallel_directory(const parallel_directory&) = delete;
    void operator=(const parallel_directory&)     = delete;
};  // End Class: parallel_directory
}  // namespace xsigma
#endif
