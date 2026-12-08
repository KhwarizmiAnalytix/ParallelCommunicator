// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   european_call.cxx
 * @brief  Price one European call and print it next to the closed form.
 *
 *   european_call [paths] [seed]
 *   mpiexec -n 4 european_call_mpi [paths] [seed]
 *
 * The default contract is spot 100, strike 100, rate 0.05, volatility 0.2,
 * and maturity 1. One process uses local_runtime. The MPI build uses
 * mpi_runtime and each rank prices its own block of paths.
 */

#include "european_call.h"

#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>

#if defined(EUROPEAN_CALL_WITH_MPI)
#include "mpi/mpi_runtime.h"
#else
#include "local_runtime.h"
#endif

namespace
{

int fail(const char* message)
{
    std::cerr << message << '\n';
    return 1;
}

}  // namespace

int main(int argc, char** argv)
{
    std::int64_t  paths = 200000;
    std::uint64_t seed  = 1;
    if (argc > 1)
    {
        paths = std::strtoll(argv[1], nullptr, 10);
    }
    if (argc > 2)
    {
        seed = std::strtoull(argv[2], nullptr, 10);
    }

#if defined(EUROPEAN_CALL_WITH_MPI)
    auto runtime = parallel_communicator::mpi_runtime::create(&argc, &argv);
    if (!runtime)
    {
        return fail("mpi_runtime::create failed");
    }
    parallel_communicator::communicator& comm = runtime->world();
#else
    parallel_communicator::local_runtime runtime;
    parallel_communicator::communicator& comm = runtime.world();
#endif

    parallel_communicator::european_call_price price;
    const parallel_communicator::status        st = parallel_communicator::price_european_call(
        comm, parallel_communicator::european_call_terms{}, paths, seed, price);
    if (comm.rank() != 0)
    {
        return st == parallel_communicator::status::SUCCESS ? 0 : 1;
    }
    if (st != parallel_communicator::status::SUCCESS)
    {
        return fail("pricing failed");
    }

    std::cout << std::setprecision(8) << std::fixed;
    std::cout << "paths           " << price.paths << '\n'
              << "monte_carlo     " << price.price << '\n'
              << "black_scholes   " << price.closed_form << '\n'
              << "standard_error  " << price.standard_error << '\n';
    return 0;
}
