// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "european_call.h"

#include "buffer_view.h"

#include <cmath>
#include <random>
#include <vector>

namespace parallel_communicator
{
namespace
{

bool finite_terms(const european_call_terms& terms)
{
    return std::isfinite(terms.spot) && std::isfinite(terms.strike) && std::isfinite(terms.rate) &&
           std::isfinite(terms.volatility) && std::isfinite(terms.maturity) && terms.spot > 0.0 &&
           terms.strike > 0.0 && terms.volatility >= 0.0 && terms.maturity >= 0.0;
}

double normal_cdf(double x)
{
    return 0.5 * std::erfc(-x / std::sqrt(2.0));
}

moment_summary simulate(
    const european_call_terms& terms, std::int64_t paths, std::uint64_t seed, int rank)
{
    moment_summary summary;
    if (paths <= 0)
    {
        return summary;
    }
    std::mt19937_64                  rng(seed + static_cast<std::uint64_t>(rank));
    std::normal_distribution<double> normal(0.0, 1.0);
    const double                     variance  = terms.volatility * terms.volatility;
    const double                     drift     = (terms.rate - 0.5 * variance) * terms.maturity;
    const double                     diffusion = terms.volatility * std::sqrt(terms.maturity);
    const double                     discount  = std::exp(-terms.rate * terms.maturity);
    for (std::int64_t i = 0; i < paths; ++i)
    {
        const double terminal = terms.spot * std::exp(drift + diffusion * normal(rng));
        const double payoff   = discount * std::max(terminal - terms.strike, 0.0);
        summary.observe(payoff);
    }
    return summary;
}

}  // namespace

moment_summary::moment_summary(std::int64_t count, double mean, double m2)
    : count_(count), mean_(mean), m2_(m2)
{
}

void moment_summary::observe(double value)
{
    count_ += 1;
    const double delta = value - mean_;
    mean_ += delta / static_cast<double>(count_);
    const double delta2 = value - mean_;
    m2_ += delta * delta2;
}

void moment_summary::merge(const moment_summary& other)
{
    if (other.count_ == 0)
    {
        return;
    }
    if (count_ == 0)
    {
        *this = other;
        return;
    }
    const double n_a   = static_cast<double>(count_);
    const double n_b   = static_cast<double>(other.count_);
    const double delta = other.mean_ - mean_;
    const double n     = n_a + n_b;
    mean_              = (n_a * mean_ + n_b * other.mean_) / n;
    m2_ += other.m2_ + delta * delta * n_a * n_b / n;
    count_ += other.count_;
}

double moment_summary::standard_error() const
{
    if (count_ < 2)
    {
        return 0.0;
    }
    const double n = static_cast<double>(count_);
    return std::sqrt(m2_ / (n * (n - 1.0)));
}

double black_scholes_call(const european_call_terms& terms)
{
    if (terms.maturity <= 0.0)
    {
        return std::max(terms.spot - terms.strike, 0.0);
    }
    const double discount = std::exp(-terms.rate * terms.maturity);
    const double forward  = terms.spot / discount;
    if (terms.volatility <= 0.0)
    {
        return discount * std::max(forward - terms.strike, 0.0);
    }
    const double vol_sqrt = terms.volatility * std::sqrt(terms.maturity);
    const double d1 =
        (std::log(terms.spot / terms.strike) +
            (terms.rate + 0.5 * terms.volatility * terms.volatility) * terms.maturity) /
        vol_sqrt;
    const double d2 = d1 - vol_sqrt;
    return terms.spot * normal_cdf(d1) - terms.strike * discount * normal_cdf(d2);
}

std::int64_t paths_on_rank(std::int64_t paths, int rank, int size)
{
    if (paths <= 0 || size <= 0 || rank < 0 || rank >= size)
    {
        return 0;
    }
    const std::int64_t base  = paths / size;
    const std::int64_t extra = paths % size;
    return base + (rank < extra ? 1 : 0);
}

status price_european_call(communicator& comm,
    const european_call_terms&           terms,
    std::int64_t                         paths,
    std::uint64_t                        seed,
    european_call_price&                 out)
{
    out = european_call_price{};
    if (comm.size() <= 0)
    {
        return status::FAILURE;
    }

    long long path_count = paths;
    status    st         = comm.broadcast(buffer_view<long long>{&path_count, 1}, 0);
    if (st != status::SUCCESS)
    {
        return st;
    }
    if (path_count < 1)
    {
        return status::FAILURE;
    }

    double packed[5] = {terms.spot, terms.strike, terms.rate, terms.volatility, terms.maturity};
    st               = comm.broadcast(buffer_view<double>{packed, 5}, 0);
    if (st != status::SUCCESS)
    {
        return st;
    }
    const european_call_terms local{packed[0], packed[1], packed[2], packed[3], packed[4]};
    if (!finite_terms(local))
    {
        return status::FAILURE;
    }

    const moment_summary summary =
        simulate(local, paths_on_rank(path_count, comm.rank(), comm.size()), seed, comm.rank());
    double triple[3] = {
        static_cast<double>(summary.count()),
        summary.mean(),
        summary.m2(),
    };
    std::vector<double> gathered(static_cast<std::size_t>(comm.size()) * 3);
    st = comm.gather(buffer_view<const double>{triple, 3},
        buffer_view<double>{gathered.data(), gathered.size()},
        0);
    if (st != status::SUCCESS)
    {
        return st;
    }

    double result[3] = {};
    if (comm.rank() == 0)
    {
        moment_summary merged;
        for (int rank = 0; rank < comm.size(); ++rank)
        {
            const std::size_t base  = static_cast<std::size_t>(rank) * 3;
            const auto        count = static_cast<std::int64_t>(gathered[base]);
            merged.merge(moment_summary(count, gathered[base + 1], gathered[base + 2]));
        }
        result[0] = merged.mean();
        result[1] = merged.standard_error();
        result[2] = static_cast<double>(merged.count());
    }
    st = comm.broadcast(buffer_view<double>{result, 3}, 0);
    if (st != status::SUCCESS)
    {
        return st;
    }
    if (static_cast<std::int64_t>(result[2]) != path_count)
    {
        return status::FAILURE;
    }

    out.price          = result[0];
    out.standard_error = result[1];
    out.paths          = path_count;
    out.closed_form    = black_scholes_call(local);
    return status::SUCCESS;
}

}  // namespace parallel_communicator
