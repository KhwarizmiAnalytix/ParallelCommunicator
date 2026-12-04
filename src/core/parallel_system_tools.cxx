#include "parallel_system_tools.h"

#include <parallel_multi_process_controller.h>

#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <system_error>

namespace
{
std::string collapse_full_path(const std::string& relative, const char* base)
{
    std::filesystem::path path(relative);
    if (base != nullptr && base[0] != '\0' && path.is_relative())
    {
        path = std::filesystem::path(base) / path;
    }
    std::error_code       error;
    std::filesystem::path absolute = std::filesystem::absolute(path, error);
    if (error)
    {
        return path.lexically_normal().string();
    }
    return absolute.lexically_normal().string();
}

bool path_exists(const std::string& filename, bool regular_file)
{
    std::error_code error;
    if (regular_file)
    {
        return std::filesystem::is_regular_file(filename, error);
    }
    return std::filesystem::exists(filename, error);
}

bool find_program_path(const char* argv0,
    std::string&                   path_out,
    std::string&                   error_message,
    const char*                    exe_name,
    const char*                    build_dir,
    const char*                    install_prefix)
{
    auto is_file = [](const std::filesystem::path& candidate)
    {
        std::error_code error;
        return std::filesystem::is_regular_file(candidate, error);
    };
    const char* name = (exe_name != nullptr && exe_name[0] != '\0') ? exe_name : argv0;
    if (argv0 != nullptr && std::strpbrk(argv0, "/\\") != nullptr && is_file(argv0))
    {
        path_out = std::filesystem::absolute(argv0).lexically_normal().string();
        return true;
    }
    if (build_dir != nullptr && name != nullptr)
    {
        std::filesystem::path candidate = std::filesystem::path(build_dir) / name;
        if (is_file(candidate))
        {
            path_out = std::filesystem::absolute(candidate).lexically_normal().string();
            return true;
        }
    }
    if (install_prefix != nullptr && name != nullptr)
    {
        std::filesystem::path candidate = std::filesystem::path(install_prefix) / "bin" / name;
        if (is_file(candidate))
        {
            path_out = std::filesystem::absolute(candidate).lexically_normal().string();
            return true;
        }
    }
    const char* path_env = std::getenv("PATH");
    if (path_env != nullptr && name != nullptr)
    {
#if defined(_WIN32)
        const char separator = ';';
#else
        const char separator = ':';
#endif
        std::stringstream stream(path_env);
        std::string       directory;
        while (std::getline(stream, directory, separator))
        {
            if (directory.empty())
            {
                continue;
            }
            std::filesystem::path candidate = std::filesystem::path(directory) / name;
            if (is_file(candidate))
            {
                path_out = std::filesystem::absolute(candidate).lexically_normal().string();
                return true;
            }
        }
    }
    error_message = "Could not find program";
    return false;
}
}  // namespace

namespace parallel_communicator
{
//----------------------------------------------------------------------------
void parallel_system_tools::BroadcastString(std::string& str, int proc)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();

    int64_t size = static_cast<int64_t>(str.size());
    controller->Broadcast(&size, 1, proc);

    str.resize(size);
    if (size)
    {
        controller->Broadcast(&str[0], size, proc);
    }
}

//----------------------------------------------------------------------------
std::string parallel_system_tools::CollapseFullPath(const std::string& in_relative)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    std::string returnString;
    if (controller->GetLocalProcessId() == 0)
    {
        returnString = collapse_full_path(in_relative, nullptr);
    }
    parallel_system_tools::BroadcastString(returnString, 0);

    return returnString;
}

//----------------------------------------------------------------------------
std::string parallel_system_tools::CollapseFullPath(const std::string& in_path, const char* in_base)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    std::string returnString;
    if (controller->GetLocalProcessId() == 0)
    {
        returnString = collapse_full_path(in_path, in_base);
    }
    parallel_system_tools::BroadcastString(returnString, 0);

    return returnString;
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FileExists(const char* filename)
{
    if (!filename)
    {
        return false;
    }
    return parallel_system_tools::FileExists(std::string(filename));
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FileExists(const std::string& filename)
{
    if (filename.empty())
    {
        return false;
    }
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    int exists = 0;
    if (controller->GetLocalProcessId() == 0)
    {
        exists = path_exists(filename, false) ? 1 : 0;
    }
    controller->Broadcast(&exists, 1, 0);
    return exists != 0;
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FileExists(const char* filename, bool isFile)
{
    if (!filename)
    {
        return false;
    }
    return parallel_system_tools::FileExists(std::string(filename), isFile);
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FileExists(const std::string& filename, bool isFile)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    int exists = 0;
    if (controller->GetLocalProcessId() == 0)
    {
        exists = path_exists(filename, isFile) ? 1 : 0;
    }
    controller->Broadcast(&exists, 1, 0);
    return exists != 0;
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FileIsDirectory(const std::string& inName)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    int isDirectory = 0;
    if (controller->GetLocalProcessId() == 0)
    {
        std::error_code error;
        isDirectory = std::filesystem::is_directory(inName, error) ? 1 : 0;
    }
    controller->Broadcast(&isDirectory, 1, 0);
    return isDirectory != 0;
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FindProgramPath(const char* argv0,
    std::string&                                        pathOut,
    std::string&                                        errorMsg,
    const char*                                         exeName,
    const char*                                         buildDir,
    const char*                                         installPrefix)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    int retVal = 1;
    if (controller->GetLocalProcessId() == 0)
    {
        retVal =
            find_program_path(argv0, pathOut, errorMsg, exeName, buildDir, installPrefix) ? 1 : 0;
    }
    controller->Broadcast(&retVal, 1, 0);
    // if the retVal on proc 0 is non-zero then only information is
    // put in pathOut. Otherwise information is put in errorMsg.
    if (retVal)
    {
        parallel_system_tools::BroadcastString(pathOut, 0);
    }
    else
    {
        parallel_system_tools::BroadcastString(errorMsg, 0);
    }
    return retVal != 0;
}

//----------------------------------------------------------------------------
std::string parallel_system_tools::GetCurrentWorkingDirectory(bool /*collapse*/)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    std::string returnString;
    if (controller->GetLocalProcessId() == 0)
    {
        returnString = std::filesystem::current_path().string();
    }
    parallel_system_tools::BroadcastString(returnString, 0);
    return returnString;
}

//----------------------------------------------------------------------------
std::string parallel_system_tools::GetProgramPath(const std::string& path)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    std::string programPath;
    if (controller->GetLocalProcessId() == 0)
    {
        programPath = std::filesystem::path(path).parent_path().string();
    }
    parallel_system_tools::BroadcastString(programPath, 0);

    return programPath;
}
}  // namespace parallel_communicator
