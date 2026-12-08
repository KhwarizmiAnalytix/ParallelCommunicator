// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "CommunicatorConformance.h"
#include "macros.h"
#include "mpi/mpi_runtime.h"
#include "mpi_controller.h"
#include "parallel_communicator.h"

#include <iostream>
#include <memory>
#include <sstream>

#define OBJECT_CREATE(type, name)                                                                  \
    std::shared_ptr<type> name(type::New(), parallel_communicator::detail::release<type>)

// Runs the conformance sequence on the MPI facade, then repeats the
// broadcast and all-reduce through the legacy controller on the same ranks
// and requires identical values. The runtime owns MPI_Init and MPI_Finalize;
// the parity controller uses the external overloads so it does neither.
int TestCommunicatorConformanceMpi(int argc, char* argv[])
{
    auto runtime = parallel_communicator::mpi_runtime::create(&argc, &argv);
    if (!runtime)
    {
        MACRO_LOG_WARNING("Failed to create the MPI runtime.");
        return 1;
    }

    int failures = ExerciseCommunicatorConformance(runtime->world());

    // A controller created after the runtime picks up the existing ranks in
    // its constructor, so no Initialize call here. It must not call Finalize
    // either: Finalize releases the shared world communicators and clears
    // the initialized flag, which belongs to the runtime's controller.
    OBJECT_CREATE(parallel_communicator::mpi_controller, controller);
    parallel_communicator::parallel_communicator* legacy = controller->GetCommunicator();
    const int                                     rank   = controller->GetLocalProcessId();
    const int                                     size   = controller->GetNumberOfProcesses();

    int values[4] = {};
    if (rank == 0)
    {
        values[0] = 2;
        values[1] = 4;
        values[2] = 6;
        values[3] = 8;
    }
    if (legacy->Broadcast(values, 4, 0) != 1)
    {
        MACRO_LOG_WARNING("Legacy parity: broadcast failed.");
        failures = 1;
    }
    const int expected[4] = {2, 4, 6, 8};
    for (int i = 0; i < 4; ++i)
    {
        if (values[i] != expected[i])
        {
            MACRO_LOG_WARNING("Legacy parity: broadcast payload mismatch.");
            failures = 1;
        }
    }

    const double input  = static_cast<double>(rank + 1);
    double       output = 0.0;
    if (legacy->AllReduce(
            &input, &output, 1, parallel_communicator::parallel_communicator::SUM_OP) != 1)
    {
        MACRO_LOG_WARNING("Legacy parity: all-reduce failed.");
        failures = 1;
    }
    const double expected_sum = static_cast<double>(size) * (size + 1) / 2.0;
    if (output != expected_sum)
    {
        MACRO_LOG_WARNING("Legacy parity: all-reduce result mismatch.");
        failures = 1;
    }

    return failures;
}
