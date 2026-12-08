// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <mpi.h>

#include "buffer_view.h"
#include "communicator.h"
#include "macros.h"
#include "mpi/mpi_runtime.h"
#include "status.h"
#include "types.h"

#include <iostream>
#include <sstream>

namespace
{
int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("External-lifecycle failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

// External lifecycle: the process owns MPI_Init and MPI_Finalize. A
// create_external runtime must work on the existing world and must not
// finalize MPI when it is destroyed.
int TestMpiRuntimeExternal(int argc, char* argv[])
{
    using parallel_communicator::buffer_view;
    using parallel_communicator::reduction;
    using parallel_communicator::status;

    MPI_Init(&argc, &argv);

    int failures = 0;
    int size     = 0;
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    {
        auto runtime = parallel_communicator::mpi_runtime::create_external(&argc, &argv);
        failures += Check(runtime != nullptr, "external runtime creation must succeed");

        const double input  = 1.0;
        double       output = 0.0;
        failures += Check(runtime->world().all_reduce(buffer_view<const double>{&input, 1},
                              buffer_view<double>{&output, 1},
                              reduction::SUM) == status::SUCCESS,
            "all_reduce on an external runtime must succeed");
        failures +=
            Check(output == static_cast<double>(size), "external runtime all_reduce mismatch");

        runtime.reset();
    }

    int finalized = 0;
    MPI_Finalized(&finalized);
    failures += Check(!finalized, "external runtime destruction must not finalize MPI");

    MPI_Finalize();
    MPI_Finalized(&finalized);
    failures += Check(finalized != 0, "the process finalizes MPI itself");
    return failures;
}
