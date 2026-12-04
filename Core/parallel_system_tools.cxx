
#include "parallel_system_tools.h"

#include <parallel_multi_process_controller.h>

#include <xsigmasys/SystemTools.hxx>

namespace xsigma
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
        returnString = xsigmasys::SystemTools::CollapseFullPath(in_relative, nullptr);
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
        returnString = xsigmasys::SystemTools::CollapseFullPath(in_path, in_base);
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
        exists = xsigmasys::SystemTools::FileExists(filename);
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
        exists = xsigmasys::SystemTools::FileExists(filename, isFile);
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
        isDirectory = xsigmasys::SystemTools::FileIsDirectory(inName);
    }
    controller->Broadcast(&isDirectory, 1, 0);
    return isDirectory != 0;
}

//----------------------------------------------------------------------------
bool parallel_system_tools::FindProgramPath(
    const char*  argv0,
    std::string& pathOut,
    std::string& errorMsg,
    const char*  exeName,
    const char*  buildDir,
    const char*  installPrefix)
{
    parallel_multi_process_controller* controller =
        parallel_multi_process_controller::GetGlobalController();
    int retVal = 1;
    if (controller->GetLocalProcessId() == 0)
    {
        retVal = static_cast<int>(xsigmasys::SystemTools::FindProgramPath(
            argv0, pathOut, errorMsg, exeName, buildDir, installPrefix));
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
        returnString = xsigmasys::SystemTools::GetCurrentWorkingDirectory();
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
        programPath = xsigmasys::SystemTools::GetProgramPath(path);
    }
    parallel_system_tools::BroadcastString(programPath, 0);

    return programPath;
}
}  // namespace xsigma