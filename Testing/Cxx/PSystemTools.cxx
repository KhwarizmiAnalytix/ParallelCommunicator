
#include <mpi.h>

#include "mpi_controller.h"
#include "parallel_system_tools.h"
#include <memory>
#define OBJECT_CREATE(type, name)                                                                  \
    std::shared_ptr<type> name(type::New(), parallel_communicator::detail::release<type>)

int PSystemTools(int argc, char* argv[])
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

    std::string str;
    if (controller->GetLocalProcessId() == 0)
    {
        str = "test";
    }
    parallel_communicator::parallel_system_tools::BroadcastString(str, 0);
    if (str != "test")
    {
        MACRO_LOG_WARNING(
            "BroadcastString failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    str                = parallel_communicator::parallel_system_tools::GetCurrentWorkingDirectory();
    std::string substr = str.substr(str.size() - 24, str.size());
    if (substr != "Parallel/MPI/Testing/Cxx")
    {
        MACRO_LOG_WARNING(
            "GetCurrentWorkingDirectory failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    if (!parallel_communicator::parallel_system_tools::FileIsDirectory(str))
    {
        MACRO_LOG_WARNING(
            "FileIsDirectory failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    str += "/cmake_install.cmake";
    if (!parallel_communicator::parallel_system_tools::FileExists(str))
    {
        MACRO_LOG_WARNING("FileExists failed for process " << controller->GetLocalProcessId());
        retVal++;
    }

    controller->SetGlobalController(nullptr);
    controller->Finalize();

    return retVal;
}
