// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#ifndef mpi_handles_h
#define mpi_handles_h
#ifndef __PARALLEL_COMMUNICATOR_WRAP__

#include <mpi.h>

namespace parallel_communicator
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
}  // namespace parallel_communicator
#endif
#endif  // mpi_handles_h
