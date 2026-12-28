// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#ifndef mpi_utilities_h
#define mpi_utilities_h

namespace parallel_communicator
{
// Forward declarations
class mpi_controller;

namespace mpi_utilities
{
// Description:
// Rank 0 prints the user-supplied formatted message to stdout.
// This method works just like printf, but, requires an additional
// argument to specify the MPI controller for the application.
// NOTE: This is a collective operation, all ranks in the given parallel_communicator
// must call this method.

#define PARALLEL_COMMUNICATOR_LIBRARY_MPI
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_MPI

PARALLEL_COMMUNICATOR_API void print(mpi_controller* comm, const char* format, ...);

// Description:
// Each rank, r_0 to r_{N-1}, prints the formatted message to stdout in
// rank order. That is, r_i prints the supplied message right after r_{i-1}.
// NOTE: This is a collective operation, all ranks in the given parallel_communicator
// must call this method.
PARALLEL_COMMUNICATOR_API void synchronized_print(mpi_controller* comm, const char* format, ...);

}  // END namespace mpi_utilities
}  // namespace parallel_communicator
#endif  // mpi_utilities_h
