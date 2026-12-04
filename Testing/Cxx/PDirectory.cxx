
#include <mpi.h>

#include "mpi_controller.h"
#include "parallel_directory.h"
#include "parallel_system_tools.h"
#include <memory>
#define OBJECT_CREATE(type, name)                                                                  \
    std::shared_ptr<type> name(type::New(), parallel_communicator::detail::release<type>)

int PDirectory(int argc, char* argv[])
{
    // This is here to avoid false leak messages from debug_leaks when
    // using mpich. It appears that the root process which spawns all the
    // main processes waits in MPI_Init() and calls exit() when
    // the others are done, causing apparent memory leaks for any objects
    // created before MPI_Init().
    MPI_Init(&argc, &argv);

    OBJECT_CREATE(parallel_communicator::mpi_controller, controller);

    controller->Initialize(&argc, &argv, 1);
    controller->SetGlobalController(controller.get());

    int retVal = 0;  // success

    std::string str = parallel_communicator::parallel_system_tools::GetCurrentWorkingDirectory();

    OBJECT_CREATE(parallel_communicator::parallel_directory, directory);

    if (!directory->Load(str))
    {
        MACRO_LOG_WARNING("Could not load directory");
        retVal++;
    }

    if (directory->GetNumberOfFiles() < 3)
    {
        MACRO_LOG_WARNING("Missing files");
        retVal++;
    }

    bool hasFile = false;
    for (int64_t i = 0; i < directory->GetNumberOfFiles(); i++)
    {
        hasFile = hasFile || (strcmp(directory->GetFile(i), "cmake_install.cmake") == 0);
    }
    if (!hasFile)
    {
        MACRO_LOG_WARNING("Missing cmake_install.cmake");
        retVal++;
    }

    controller->SetGlobalController(nullptr);
    controller->Finalize();

    return retVal;
}
