#ifndef mpi_handles_h
#define mpi_handles_h
#ifndef __XSIGMA_WRAP__

#ifndef USE_STDARG
#define USE_STDARG
#include "xsigma_mpi.h"
#undef USE_STDARG
#else
#include "xsigma_mpi.h"
#endif

namespace xsigma
{

#define PARALLEL_COMMUNICATOR_LIBRARY_MPI
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_MPI

class PARALLEL_COMMUNICATOR_API mpi_communicator_opaque_comm
{
public:
    mpi_communicator_opaque_comm(MPI_Comm* handle = 0);

    MPI_Comm* GetHandle();

    friend class mpi_communicator;
    friend class mpi_controller;

protected:
    MPI_Comm* Handle;
};

class PARALLEL_COMMUNICATOR_API mpi_communicator_receive_data_info
{
public:
    mpi_communicator_receive_data_info() { this->Handle = 0; }
    MPI_Datatype DataType;
    MPI_Status   Status;
    MPI_Comm*    Handle;
};

class PARALLEL_COMMUNICATOR_API mpi_opaque_file_handle
{
public:
    mpi_opaque_file_handle() : Handle(MPI_FILE_NULL) {}
    MPI_File Handle;
};

//-----------------------------------------------------------------------------
class mpi_communicator_opaque_request
{
public:
    MPI_Request Handle;
};
}  // namespace xsigma
#endif
#endif  // mpi_handles_h
// XSIGMA-HeaderTest-Exclude: mpi_handles.h
