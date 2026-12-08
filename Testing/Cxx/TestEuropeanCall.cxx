// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "EuropeanCallCheck.h"
#include "local_runtime.h"

#include <cmath>
#include <iostream>

namespace
{

int Check(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << message << '\n';
        return 1;
    }
    return 0;
}

}  // namespace

int TestEuropeanCall(int, char*[])
{
    int failures = 0;

    const parallel_communicator::european_call_terms terms;
    failures +=
        Check(std::abs(parallel_communicator::black_scholes_call(terms) - 10.450583572186) < 1e-9,
            "at-the-money one-year call must match the closed form");

    parallel_communicator::european_call_terms expired = terms;
    expired.maturity                                   = 0.0;
    expired.spot                                       = 120.0;
    failures += Check(parallel_communicator::black_scholes_call(expired) == 20.0,
        "a zero maturity call is the intrinsic value");

    parallel_communicator::european_call_terms certain = terms;
    certain.volatility                                 = 0.0;
    const double forward                               = 100.0 * std::exp(0.05);
    const double discounted                            = std::exp(-0.05) * (forward - 100.0);
    failures +=
        Check(std::abs(parallel_communicator::black_scholes_call(certain) - discounted) < 1e-12,
            "a zero volatility call is the discounted forward intrinsic value");

    parallel_communicator::moment_summary summary;
    summary.observe(1.0);
    summary.observe(2.0);
    summary.observe(3.0);
    failures += Check(summary.count() == 3, "Welford count must equal the sample size");
    failures += Check(std::abs(summary.mean() - 2.0) < 1e-12, "Welford mean of 1, 2, 3 is 2");
    failures += Check(std::abs(summary.m2() - 2.0) < 1e-12, "Welford M2 of 1, 2, 3 is 2");

    parallel_communicator::moment_summary left;
    left.observe(1.0);
    left.observe(2.0);
    parallel_communicator::moment_summary right;
    right.observe(3.0);
    left.merge(right);
    failures +=
        Check(left.count() == summary.count() && std::abs(left.mean() - summary.mean()) < 1e-12 &&
                  std::abs(left.m2() - summary.m2()) < 1e-12,
            "Chan merge must match the single-pass summary");

    failures +=
        Check(parallel_communicator::paths_on_rank(5, 0, 2) == 3, "rank 0 takes the extra path");
    failures +=
        Check(parallel_communicator::paths_on_rank(5, 1, 2) == 2, "rank 1 takes the base block");

    parallel_communicator::local_runtime       runtime;
    parallel_communicator::european_call_price price;
    const parallel_communicator::status        rejected =
        parallel_communicator::price_european_call(runtime.world(), terms, 0, 1, price);
    failures += Check(rejected == parallel_communicator::status::FAILURE,
        "a zero path count must fail on every rank");

    failures += CheckEuropeanCallPrice(runtime.world());
    return failures;
}
