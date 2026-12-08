// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <mpi.h>

#include "buffer_view.h"
#include "communicator.h"
#include "macros.h"
#include "mpi/mpi_runtime.h"
#include "request.h"
#include "status.h"
#include "types.h"

#include <iostream>
#include <memory>
#include <sstream>

namespace
{
constexpr int kTagLifecycle = 310;

int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Lifecycle failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

// Lifecycle of an owned mpi_runtime: multiple communicators coexist, a
// completed request may be alive at destruction, destroying a facade does
// not finalize MPI, and destroying the runtime finalizes it exactly once.
int TestMpiRuntimeLifecycle(int argc, char* argv[])
{
    using parallel_communicator::buffer_view;
    using parallel_communicator::reduction;
    using parallel_communicator::status;

    int failures = 0;

    std::unique_ptr<parallel_communicator::request> pending;
    {
        auto runtime = parallel_communicator::mpi_runtime::create(&argc, &argv);
        failures += Check(runtime != nullptr, "runtime creation must succeed");
        parallel_communicator::communicator& comm = runtime->world();

        // Multiple communicators coexist: a same-color split duplicates the
        // world, and both reduce independently.
        auto sub = comm.split(0, comm.rank());
        failures += Check(sub != nullptr, "same-color split must return a subgroup");
        if (sub)
        {
            const double input  = 1.0;
            double       output = 0.0;
            failures += Check(sub->all_reduce(buffer_view<const double>{&input, 1},
                                  buffer_view<double>{&output, 1},
                                  reduction::SUM) == status::SUCCESS,
                "duplicate-world all_reduce must succeed");
            failures += Check(output == static_cast<double>(comm.size()),
                "duplicate-world all_reduce result mismatch");
        }

        // A completed request stays alive across runtime destruction. Its
        // destruction afterwards is safe: ~Request makes no MPI calls.
        if (comm.size() >= 2)
        {
            if (comm.rank() == 0)
            {
                const int value = 7;
                pending         = comm.isend(buffer_view<const int>{&value, 1}, 1, kTagLifecycle);
            }
            else if (comm.rank() == 1)
            {
                int value = 0;
                failures += Check(
                    comm.receive(buffer_view<int>{&value, 1}, 0, kTagLifecycle) == status::SUCCESS,
                    "lifecycle receive must succeed");
                failures += Check(value == 7, "lifecycle payload mismatch");
            }
        }
        comm.barrier();
        if (pending)
        {
            failures += Check(pending->wait() == status::SUCCESS,
                "pending request must complete before destruction");
        }

        // Destroying the split facade does not finalize MPI.
        sub.reset();
        int finalized = 0;
        MPI_Finalized(&finalized);
        failures += Check(!finalized, "facade destruction must not finalize MPI");

        // Destroying the owned runtime finalizes MPI exactly once.
        runtime.reset();
        MPI_Finalized(&finalized);
        failures += Check(finalized != 0, "runtime destruction must finalize MPI");
    }

    // Destroying the request handle after finalize is safe.
    pending.reset();
    return failures;
}
