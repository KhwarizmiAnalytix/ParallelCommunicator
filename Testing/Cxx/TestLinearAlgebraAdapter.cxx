// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Distributed matrix norm: LinearAlgebra computes the per-shard Frobenius
// norm and the typed API reduces the shards, so the result matches the
// norm of the full matrix without assembling it on one rank.

#include "buffer_view.h"
#include "communicator.h"
#include "macros.h"
#include "mpi/mpi_runtime.h"
#include "status.h"
#include "types.h"

#include <include/matrix_operation/norm.h>

#include <cmath>
#include <iostream>
#include <sstream>
#include <vector>

namespace
{
int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("LinearAlgebra-adapter failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

int TestLinearAlgebraAdapter(int argc, char* argv[])
{
    auto runtime = parallel_communicator::mpi_runtime::create(&argc, &argv);
    if (!runtime)
    {
        MACRO_LOG_WARNING("Failed to create the MPI runtime.");
        return 1;
    }
    parallel_communicator::communicator& comm = runtime->world();
    if (comm.size() != 2)
    {
        MACRO_LOG_WARNING("TestLinearAlgebraAdapter needs exactly 2 ranks.");
        return 1;
    }
    const int rank = comm.rank();

    // The full 4x4 matrix; rank r owns rows 2r and 2r+1.
    const double        full[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    std::vector<double> shard(8);
    for (int row = 0; row < 2; ++row)
    {
        for (int column = 0; column < 4; ++column)
        {
            shard[static_cast<std::size_t>(row) * 4 + static_cast<std::size_t>(column)] =
                full[(2 * rank + row) * 4 + column];
        }
    }

    using norm_op                     = linalg::norm<double, linalg::linalg_backend::NATIVE>;
    const linalg_long workspace_bytes = norm_op::workspace_size(2, 4, linalg::norm_type::FROBENIUS);
    std::vector<char> workspace(
        workspace_bytes > 0 ? static_cast<std::size_t>(workspace_bytes) : 0);
    const double shard_norm = norm_op::apply(shard.data(),
        2,
        4,
        4,
        linalg::norm_type::FROBENIUS,
        workspace_bytes > 0 ? workspace.data() : nullptr,
        workspace_bytes);

    // Frobenius norm of the whole matrix is the square root of the sum of
    // the squared shard norms.
    double squared  = shard_norm * shard_norm;
    double total    = 0.0;
    int    failures = 0;
    failures +=
        Check(comm.all_reduce(parallel_communicator::buffer_view<const double>{&squared, 1},
                  parallel_communicator::buffer_view<double>{&total, 1},
                  parallel_communicator::reduction::SUM) == parallel_communicator::status::SUCCESS,
            "all_reduce of the shard norms must succeed");
    const double distributed = std::sqrt(total);

    const double reference = norm_op::apply(full,
        4,
        4,
        4,
        linalg::norm_type::FROBENIUS,
        workspace_bytes > 0 ? workspace.data() : nullptr,
        workspace_bytes);
    const double tolerance = 1e-9 * (reference > 1.0 ? reference : 1.0);
    failures += Check(std::abs(distributed - reference) <= tolerance,
        "distributed Frobenius norm must match the full-matrix norm");
    return failures;
}
