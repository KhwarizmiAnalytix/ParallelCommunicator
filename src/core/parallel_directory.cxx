
#include "parallel_directory.h"

#include <parallel_multi_process_controller.h>

#include <filesystem>
#include <string>
#include <sys/stat.h>

#include "parallel_system_tools.h"

namespace parallel_communicator
{
MACRO_CORE_STANDARD_NEW(parallel_directory);

//----------------------------------------------------------------------------
parallel_directory::parallel_directory()
{
    this->Files = new std::vector<std::string>();
}

//----------------------------------------------------------------------------
parallel_directory::~parallel_directory()
{
    delete this->Files;
    this->Files = nullptr;
}

//----------------------------------------------------------------------------
bool parallel_directory::Load(const std::string& name)
{
    this->Clear();

    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();

    long numFiles = 0;
    if (controller->GetLocalProcessId() == 0)
    {
        std::error_code error;
        if (!std::filesystem::is_directory(name, error))
        {
            numFiles = -1;  // failure
            controller->Broadcast(&numFiles, 1, 0);
            return false;
        }

        this->Files->push_back(".");
        this->Files->push_back("..");
        for (const std::filesystem::directory_entry& entry :
            std::filesystem::directory_iterator(name, error))
        {
            this->Files->push_back(entry.path().filename().string());
        }
        if (error)
        {
            numFiles = -1;
            controller->Broadcast(&numFiles, 1, 0);
            return false;
        }
        numFiles = static_cast<long>(this->Files->size());
        controller->Broadcast(&numFiles, 1, 0);
        for (long i = 0; i < numFiles; i++)
        {
            parallel_system_tools::BroadcastString(this->Files->at(i), 0);
        }
    }
    else
    {
        controller->Broadcast(&numFiles, 1, 0);
        if (numFiles == -1)
        {
            return false;
        }
        for (long i = 0; i < numFiles; i++)
        {
            std::string str;
            parallel_system_tools::BroadcastString(str, 0);
            this->Files->push_back(str);
        }
    }

    this->Path = name;
    return true;
}

//----------------------------------------------------------------------------
int parallel_directory::Open(const char* name)
{
    return static_cast<int>(this->Load(name));
}

//----------------------------------------------------------------------------
int64_t parallel_directory::GetNumberOfFiles() const
{
    return this->Files->size();
}

//----------------------------------------------------------------------------
const char* parallel_directory::GetFile(int64_t index) const
{
    if (static_cast<size_t>(index) >= this->Files->size())
    {
        return nullptr;
    }
    return this->Files->at(index).c_str();
}

//----------------------------------------------------------------------------
int parallel_directory::FileIsDirectory(const char* name)
{
    // The std::filesystem::FileIsDirectory()
    // does not equal the following code (it probably should),
    // and it will broke KWWidgets. Reverse back to 1.30
    // return std::filesystem::FileIsDirectory(name);

    if (name == nullptr)
    {
        return 0;
    }

    int                                result = 0;
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();

    if (controller->GetLocalProcessId() == 0)
    {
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
        if (!absolutePath && !this->Path.empty())
        {
            n = static_cast<int>(this->Path.size());
        }

        int m = static_cast<int>(strlen(name));

        fullPath = new char[n + m + 2];

        if (!absolutePath && !this->Path.empty())
        {
            strcpy(fullPath, this->Path.c_str());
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
    }

    controller->Broadcast(&result, 1, 0);

    return result;
}

//----------------------------------------------------------------------------
const char* parallel_directory::GetPath() const
{
    return this->Path.c_str();
}

//----------------------------------------------------------------------------
void parallel_directory::Clear()
{
    this->Path.clear();
    this->Files->clear();
}
}  // namespace parallel_communicator