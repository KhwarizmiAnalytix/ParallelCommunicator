// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   european_call.h
 * @brief  European-call price: Black-Scholes, and Monte Carlo over a communicator.
 *
 * Rank 0 broadcasts the contract and the path count. Every rank prices its
 * own block, keeps Welford statistics, and rank 0 merges those triples with
 * Chan's update. The price, standard error, and path count are then
 * broadcast so every rank sees the same result.
 */

#ifndef PARALLEL_COMMUNICATOR_EXAMPLES_EUROPEAN_CALL_H
#define PARALLEL_COMMUNICATOR_EXAMPLES_EUROPEAN_CALL_H

#include "communicator.h"

#include <cstdint>

namespace parallel_communicator
{

/**
 * Spot, strike, continuous risk-free rate, volatility, and year fraction.
 */
struct european_call_terms
{
    double spot       = 100.0;
    double strike     = 100.0;
    double rate       = 0.05;
    double volatility = 0.2;
    double maturity   = 1.0;
};

/**
 * Count, mean, and sum of squared deviations from the mean.
 */
struct moment_summary
{
    moment_summary() = default;
    moment_summary(std::int64_t count, double mean, double m2);

    void   observe(double value);
    void   merge(const moment_summary& other);
    double standard_error() const;

    std::int64_t count() const { return count_; }
    double       mean() const { return mean_; }
    double       m2() const { return m2_; }

private:
    std::int64_t count_ = 0;
    double       mean_  = 0.0;
    double       m2_    = 0.0;
};

/**
 * Monte Carlo price next to the Black-Scholes closed form.
 */
struct european_call_price
{
    double       price          = 0.0;
    double       closed_form    = 0.0;
    double       standard_error = 0.0;
    std::int64_t paths          = 0;
};

/**
 * Closed form of a European call. Non-positive maturity returns the
 * intrinsic value. Non-positive volatility returns the discounted
 * intrinsic value of the forward.
 */
double black_scholes_call(const european_call_terms& terms);

/**
 * How many paths this rank draws. The first paths % size ranks draw one
 * extra path so the blocks sum to paths.
 */
std::int64_t paths_on_rank(std::int64_t paths, int rank, int size);

/**
 * Prices a European call on comm. Rank 0's terms and path count are the
 * ones that are broadcast. Every rank should pass the same seed; the
 * stream for a rank is seed + rank. A non-positive path count, or terms
 * that are not finite and positive in spot and strike, returns FAILURE
 * on every rank.
 */
status price_european_call(communicator& comm,
    const european_call_terms&           terms,
    std::int64_t                         paths,
    std::uint64_t                        seed,
    european_call_price&                 out);

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_EXAMPLES_EUROPEAN_CALL_H
