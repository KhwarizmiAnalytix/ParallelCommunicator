
#include <mpi.h>

#include "Core/memory/smart_ptr.h"
#include "parallel_system_tools.h"
#include "xsigmaMPIController.h"
#define XSIGMA_CREATE(type, name) xsigma::smart_ptr<type> name = xsigma::smart_ptr<type>::New()

int PSystemTools(int argc, char* argv[])
{
    // This is here to avoid false leak messages from xsigmaDebugLeaks when
    // using mpich. It appears that the root process which spawns all the
    // main processes waits in MPI_Init() and calls exit() when
    // the others are done, causing apparent memory leaks for any objects
    // created before MPI_Init().
    MPI_Init(&argc, &argv);

    XSIGMA_CREATE(xsigma::xsigmaMPIController, controller);

    controller->Initialize(&argc, &argv, 1);
    controller->SetGlobalController(controller);

    int retVal = 0;  // success

    std::string str;
    if (controller->GetLocalProcessId() == 0)
    {
        str = "test";
    }
    xsigma::parallel_system_tools::BroadcastString(str, 0);
    if (str != "test")
    {
        XSIGMA_LOG_WARNING(
            "BroadcastString failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    str                = xsigma::parallel_system_tools::GetCurrentWorkingDirectory();
    std::string substr = str.substr(str.size() - 24, str.size());
    if (substr != "Parallel/MPI/Testing/Cxx")
    {
        XSIGMA_LOG_WARNING(
            "GetCurrentWorkingDirectory failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    if (!xsigma::parallel_system_tools::FileIsDirectory(str))
    {
        XSIGMA_LOG_WARNING(
            "FileIsDirectory failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    str += "/cmake_install.cmake";
    if (!xsigma::parallel_system_tools::FileExists(str))
    {
        XSIGMA_LOG_WARNING("FileExists failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    controller->SetGlobalController(nullptr);
    controller->Finalize();

    return retVal;
}
