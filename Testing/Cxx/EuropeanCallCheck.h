// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "european_call.h"

#include <cmath>
#include <iostream>

// Shared by the local and MPI tests. Every rank checks the broadcast
// result, so a bad merge on rank 0 fails the whole launch.
inline int CheckEuropeanCallPrice(parallel_communicator::communicator& comm)
{
    parallel_communicator::european_call_price price;
    const parallel_communicator::status        st = parallel_communicator::price_european_call(
        comm, parallel_communicator::european_call_terms{}, 200000, 11, price);
    if (st != parallel_communicator::status::SUCCESS)
    {
        std::cerr << "price_european_call failed\n";
        return 1;
    }
    const double closed =
        parallel_communicator::black_scholes_call(parallel_communicator::european_call_terms{});
    if (std::abs(price.closed_form - closed) > 1e-9)
    {
        std::cerr << "closed form was not broadcast with the contract\n";
        return 1;
    }
    if (!(price.standard_error > 0.0) ||
        std::abs(price.price - closed) > 5.0 * price.standard_error)
    {
        std::cerr << "monte carlo " << price.price << " closed form " << closed << " se "
                  << price.standard_error << '\n';
        return 1;
    }
    return 0;
}
