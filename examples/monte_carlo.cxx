// Each rank prices its own Black-Scholes paths. AllReduce sums the payoffs
// so every rank holds the same Monte Carlo price. Rank 0 owns the contract
// terms and broadcasts them before anyone samples.

#include <algorithm>
#include <cmath>
#include <iostream>
#include <memory>
#include <random>

#if defined(MONTE_CARLO_USE_MPI)
#include "mpi_controller.h"
#else
#include "parallel_dummy_controller.h"
#endif

namespace
{
double normal_cdf(double value)
{
    return 0.5 * std::erfc(-value / std::sqrt(2.0));
}

double black_scholes_call(
    double spot, double strike, double rate, double volatility, double maturity)
{
    const double vol_sqrt_t = volatility * std::sqrt(maturity);
    const double d1 =
        (std::log(spot / strike) + (rate + 0.5 * volatility * volatility) * maturity) / vol_sqrt_t;
    const double d2 = d1 - vol_sqrt_t;
    return spot * normal_cdf(d1) - strike * std::exp(-rate * maturity) * normal_cdf(d2);
}

void sample_call_payoffs(int rank,
    long long                paths,
    double                   spot,
    double                   strike,
    double                   rate,
    double                   volatility,
    double                   maturity,
    double&                  sum,
    double&                  sum_squares)
{
    std::mt19937_64                  generator(0xC0FFEEULL + static_cast<unsigned long long>(rank));
    std::normal_distribution<double> normal(0.0, 1.0);
    const double                     discount  = std::exp(-rate * maturity);
    const double                     drift     = (rate - 0.5 * volatility * volatility) * maturity;
    const double                     diffusion = volatility * std::sqrt(maturity);

    sum         = 0.0;
    sum_squares = 0.0;
    for (long long path = 0; path < paths; ++path)
    {
        const double terminal = spot * std::exp(drift + diffusion * normal(generator));
        const double payoff   = discount * std::max(terminal - strike, 0.0);
        sum += payoff;
        sum_squares += payoff * payoff;
    }
}

void run_monte_carlo(
    parallel_communicator::parallel_multi_process_controller* controller, void* data)
{
    auto*     status = static_cast<int*>(data);
    auto*     comm   = controller->GetCommunicator();
    const int rank   = controller->GetLocalProcessId();

    double    terms[5] = {};
    long long paths    = 0;
    if (rank == 0)
    {
        terms[0] = 100.0;  // spot
        terms[1] = 100.0;  // strike
        terms[2] = 0.05;   // rate
        terms[3] = 0.20;   // volatility
        terms[4] = 1.0;    // maturity
        paths    = 100000;
    }
    if (comm->Broadcast(terms, 5, 0) == 0 || comm->Broadcast(&paths, 1, 0) == 0)
    {
        *status = 1;
        return;
    }

    double local_sum         = 0.0;
    double local_sum_squares = 0.0;
    sample_call_payoffs(rank,
        paths,
        terms[0],
        terms[1],
        terms[2],
        terms[3],
        terms[4],
        local_sum,
        local_sum_squares);

    double    local_moments[2] = {local_sum, local_sum_squares};
    double    total_moments[2] = {};
    long long total_paths      = 0;
    const int sum_op           = parallel_communicator::parallel_communicator::SUM_OP;
    if (comm->AllReduce(local_moments, total_moments, 2, sum_op) == 0 ||
        comm->AllReduce(&paths, &total_paths, 1, sum_op) == 0 || total_paths <= 0)
    {
        *status = 1;
        return;
    }

    const double price          = total_moments[0] / static_cast<double>(total_paths);
    const double second_moment  = total_moments[1] / static_cast<double>(total_paths);
    const double variance       = std::max(0.0, second_moment - price * price);
    const double standard_error = std::sqrt(variance / static_cast<double>(total_paths));
    const double analytic = black_scholes_call(terms[0], terms[1], terms[2], terms[3], terms[4]);

    if (rank == 0)
    {
        std::cout << "paths " << total_paths << " price " << price << " analytic " << analytic
                  << " standard_error " << standard_error << '\n';
    }
    *status = std::abs(price - analytic) < 0.5 ? 0 : 1;
}
}  // namespace

int main(int argc, char** argv)
{
#if defined(MONTE_CARLO_USE_MPI)
    using controller_type = parallel_communicator::mpi_controller;
#else
    using controller_type = parallel_communicator::parallel_dummy_controller;
#endif
    auto controller = std::shared_ptr<controller_type>(
        controller_type::New(), parallel_communicator::detail::release<controller_type>);
    controller->Initialize(&argc, &argv);

    int status = 1;
    controller->SetSingleMethod(run_monte_carlo, &status);
    controller->SingleMethodExecute();
    controller->Finalize();
    return status;
}
