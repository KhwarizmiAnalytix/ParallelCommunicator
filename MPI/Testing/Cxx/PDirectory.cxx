
#include <mpi.h>

#include "Core/memory/smart_ptr.h"
#include "parallel_directory.h"
#include "parallel_system_tools.h"
#include "xsigmaMPIController.h"
#define XSIGMA_CREATE(type, name) xsigma::smart_ptr<type> name = xsigma::smart_ptr<type>::New()

int PDirectory(int argc, char* argv[])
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

    std::string str = xsigma::parallel_system_tools::GetCurrentWorkingDirectory();

    XSIGMA_CREATE(xsigma::parallel_directory, directory);

    if (!directory->Load(str))
    {
        XSIGMA_LOG_WARNING("Could not load directory");
        retVal++;
    }

    if (directory->GetNumberOfFiles() < 3)
    {
        XSIGMA_LOG_WARNING("Missing files");
        retVal++;
    }

    bool hasFile = false;
    for (int64_t i = 0; i < directory->GetNumberOfFiles(); i++)
    {
        hasFile = hasFile || (strcmp(directory->GetFile(i), "cmake_install.cmake") == 0);
    }
    if (!hasFile)
    {
        XSIGMA_LOG_WARNING("Missing cmake_install.cmake");
        retVal++;
    }

    controller->SetGlobalController(nullptr);
    controller->Finalize();

    return retVal;
}
