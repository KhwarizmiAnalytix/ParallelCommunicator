// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "CommunicatorConformance.h"

#include "communicator.h"
#include "macros.h"
#include "status.h"
#include "types.h"

#include <chrono>
#include <climits>
#include <cstddef>
#include <iostream>
#include <sstream>
#include <vector>

namespace
{
// User tags must stay above 100; tags 1-4 and 10-16 belong to the
// controller's own traffic.
constexpr int kTagData   = 300;
constexpr int kTagReply  = 301;
constexpr int kTagAsync  = 302;
constexpr int kTagBytes  = 303;
constexpr int kTagUnused = 399;

int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Conformance failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

namespace parallel_communicator
{

int ExerciseCommunicatorConformance(communicator& comm)
{
    using parallel_communicator::backend;
    using parallel_communicator::buffer_view;
    using parallel_communicator::reduction;
    using parallel_communicator::status;

    int failures = 0;

    const int rank = comm.rank();
    const int size = comm.size();
    failures += Check(size >= 1, "size() must be at least 1");
    failures += Check(rank >= 0 && rank < size, "rank() must be in [0, size())");

    // Broadcast: the root fills the array, every rank must receive it.
    {
        int values[4] = {};
        if (rank == 0)
        {
            values[0] = 2;
            values[1] = 4;
            values[2] = 6;
            values[3] = 8;
        }
        failures += Check(comm.broadcast(buffer_view<int>{values, 4}, 0) == status::SUCCESS,
            "broadcast must succeed");
        const int expected[4] = {2, 4, 6, 8};
        for (int i = 0; i < 4; ++i)
        {
            failures += Check(values[i] == expected[i], "broadcast payload mismatch");
        }
    }

    // All-reduce: the sum of 1..size and the maximum rank are exact.
    {
        const double input  = static_cast<double>(rank + 1);
        double       output = 0.0;
        failures += Check(comm.all_reduce(buffer_view<const double>{&input, 1},
                              buffer_view<double>{&output, 1},
                              reduction::SUM) == status::SUCCESS,
            "all_reduce(SUM) must succeed");
        const double expected = static_cast<double>(size) * (size + 1) / 2.0;
        failures += Check(output == expected, "all_reduce(SUM) result mismatch");
    }
    {
        const unsigned int input  = static_cast<unsigned int>(rank);
        unsigned int       output = 0;
        failures += Check(comm.all_reduce(buffer_view<const unsigned int>{&input, 1},
                              buffer_view<unsigned int>{&output, 1},
                              reduction::MAX) == status::SUCCESS,
            "all_reduce(MAX) on unsigned int must succeed");
        failures += Check(output == static_cast<unsigned int>(size - 1),
            "all_reduce(MAX) on unsigned int result mismatch");
    }

    // Reduce to the root: only the root reads the result.
    {
        const double input  = static_cast<double>(rank + 1);
        double       output = -1.0;
        failures += Check(comm.reduce(buffer_view<const double>{&input, 1},
                              buffer_view<double>{&output, 1},
                              reduction::SUM,
                              0) == status::SUCCESS,
            "reduce(SUM) must succeed");
        if (rank == 0)
        {
            const double expected = static_cast<double>(size) * (size + 1) / 2.0;
            failures += Check(output == expected, "reduce(SUM) result mismatch on root");
        }
    }

    // Gather: the root receives every rank's value in rank order.
    {
        const int        input = rank;
        std::vector<int> output(rank == 0 ? static_cast<std::size_t>(size) : 0, -1);
        failures += Check(comm.gather(buffer_view<const int>{&input, 1},
                              buffer_view<int>{output.data(), output.size()},
                              0) == status::SUCCESS,
            "gather must succeed");
        if (rank == 0)
        {
            for (int source = 0; source < size; ++source)
            {
                failures += Check(output[static_cast<std::size_t>(source)] == source,
                    "gather payload mismatch on root");
            }
        }
    }

    // All-gather: every rank receives every rank's value in rank order.
    {
        const int        input = rank;
        std::vector<int> output(static_cast<std::size_t>(size), -1);
        failures += Check(comm.all_gather(buffer_view<const int>{&input, 1},
                              buffer_view<int>{output.data(), output.size()}) == status::SUCCESS,
            "all_gather must succeed");
        for (int source = 0; source < size; ++source)
        {
            failures += Check(
                output[static_cast<std::size_t>(source)] == source, "all_gather payload mismatch");
        }
    }

    // Scatter: rank i receives chunk i of the root's array.
    {
        std::vector<int> input;
        if (rank == 0)
        {
            input.resize(static_cast<std::size_t>(size));
            for (int i = 0; i < size; ++i)
            {
                input[static_cast<std::size_t>(i)] = 100 + i;
            }
        }
        int output = -1;
        failures += Check(comm.scatter(buffer_view<const int>{input.data(), input.size()},
                              buffer_view<int>{&output, 1},
                              0) == status::SUCCESS,
            "scatter must succeed");
        failures += Check(output == 100 + rank, "scatter payload mismatch");
    }

    // Reduce-scatter: every rank contributes size ints of value rank; the
    // reduced chunk for any rank sums every rank's contribution.
    if (comm.get_capabilities().reduce_scatter_all_to_all)
    {
        std::vector<int> input(static_cast<std::size_t>(size), rank);
        int              output = -1;
        failures += Check(comm.reduce_scatter(buffer_view<const int>{input.data(), input.size()},
                              buffer_view<int>{&output, 1},
                              reduction::SUM) == status::SUCCESS,
            "reduce_scatter must succeed");
        const int expected = size * (size - 1) / 2;
        failures += Check(output == expected, "reduce_scatter result mismatch");
    }

    // All-to-all: rank s sends chunk d of its input to rank d.
    if (comm.get_capabilities().reduce_scatter_all_to_all)
    {
        std::vector<int> input(static_cast<std::size_t>(size));
        std::vector<int> output(static_cast<std::size_t>(size), -1);
        for (int j = 0; j < size; ++j)
        {
            input[static_cast<std::size_t>(j)] = rank * 100 + j;
        }
        failures += Check(comm.all_to_all(buffer_view<const int>{input.data(), input.size()},
                              buffer_view<int>{output.data(), output.size()}) == status::SUCCESS,
            "all_to_all must succeed");
        for (int j = 0; j < size; ++j)
        {
            failures += Check(output[static_cast<std::size_t>(j)] == j * 100 + rank,
                "all_to_all payload mismatch");
        }
    }

    // Non-blocking collectives: ibroadcast, ireduce_scatter, and ibarrier
    // as a representative round of the async matrix.
    if (comm.get_capabilities().non_blocking_collectives)
    {
        int  broadcast_value = (rank == 0) ? 55 : 0;
        auto breq            = comm.ibroadcast(buffer_view<int>{&broadcast_value, 1}, 0);
        failures += Check(breq->wait() == status::SUCCESS, "ibroadcast wait must succeed");
        failures += Check(broadcast_value == 55, "ibroadcast payload mismatch");

        std::vector<int> rs_input(static_cast<std::size_t>(size), rank);
        int              rs_output = -1;
        auto rs_req = comm.ireduce_scatter(buffer_view<const int>{rs_input.data(), rs_input.size()},
            buffer_view<int>{&rs_output, 1},
            reduction::SUM);
        failures += Check(rs_req->wait() == status::SUCCESS, "ireduce_scatter wait must succeed");
        const int rs_expected = size * (size - 1) / 2;
        failures += Check(rs_output == rs_expected, "ireduce_scatter result mismatch");

        auto barrier_req = comm.ibarrier();
        failures += Check(barrier_req->wait() == status::SUCCESS, "ibarrier wait must succeed");
    }

    // Non-blocking all-reduce over the same analytic values.
    if (comm.get_capabilities().non_blocking_collectives)
    {
        const double input  = static_cast<double>(rank + 1);
        double       output = 0.0;
        auto         req    = comm.iall_reduce(
            buffer_view<const double>{&input, 1}, buffer_view<double>{&output, 1}, reduction::SUM);
        failures += Check(req->wait() == status::SUCCESS, "iall_reduce wait must succeed");
        failures += Check(req->is_completed(), "iall_reduce must be completed after wait");
        const double expected = static_cast<double>(size) * (size + 1) / 2.0;
        failures += Check(output == expected, "iall_reduce(SUM) result mismatch");
    }

    // Subgroups: even and odd ranks split apart; the subgroup reduction
    // must count only the subgroup, and the world stays usable afterwards.
    if (comm.get_capabilities().subgroups)
    {
        const int color = rank % 2;
        auto      sub   = comm.split(color, rank);
        failures += Check(sub != nullptr, "split must return a subgroup");
        if (sub)
        {
            const int expected_size = (color == 0) ? (size + 1) / 2 : size / 2;
            failures += Check(sub->size() == expected_size, "subgroup size mismatch");
            const double input  = 1.0;
            double       output = 0.0;
            failures += Check(sub->all_reduce(buffer_view<const double>{&input, 1},
                                  buffer_view<double>{&output, 1},
                                  reduction::SUM) == status::SUCCESS,
                "subgroup all_reduce must succeed");
            failures += Check(output == static_cast<double>(expected_size),
                "subgroup all_reduce(SUM) result mismatch");
        }
        const double input  = 1.0;
        double       output = 0.0;
        failures += Check(comm.all_reduce(buffer_view<const double>{&input, 1},
                              buffer_view<double>{&output, 1},
                              reduction::SUM) == status::SUCCESS,
            "world all_reduce after split must succeed");
        failures += Check(
            output == static_cast<double>(size), "world all_reduce after split result mismatch");
    }

    if (size >= 2 && comm.get_capabilities().point_to_point)
    {
        // Rank 0 sends doubles to rank 1; rank 1 answers with an int.
        if (rank == 0)
        {
            const double payload[3] = {1.5, 2.5, 3.5};
            failures += Check(
                comm.send(buffer_view<const double>{payload, 3}, 1, kTagData) == status::SUCCESS,
                "send of doubles must succeed");
        }
        else if (rank == 1)
        {
            double payload[3] = {};
            failures +=
                Check(comm.receive(buffer_view<double>{payload, 3}, 0, kTagData) == status::SUCCESS,
                    "receive of doubles must succeed");
            const double expected[3] = {1.5, 2.5, 3.5};
            for (int i = 0; i < 3; ++i)
            {
                failures += Check(payload[i] == expected[i], "send/receive payload mismatch");
            }
        }
        comm.barrier();
        if (rank == 1)
        {
            const int reply = 42;
            failures +=
                Check(comm.send(buffer_view<const int>{&reply, 1}, 0, kTagReply) == status::SUCCESS,
                    "send of int must succeed");
        }
        else if (rank == 0)
        {
            int reply = 0;
            failures +=
                Check(comm.receive(buffer_view<int>{&reply, 1}, 1, kTagReply) == status::SUCCESS,
                    "receive of int must succeed");
            failures += Check(reply == 42, "reply payload mismatch");
        }
        comm.barrier();

        // Serialized-payload contract: raw bytes through send_bytes /
        // receive_bytes, as the Serialisation adaptor uses them.
        const char payload[8] = {'S', 'R', 'L', '1', 5, 6, 7, 8};
        if (rank == 0)
        {
            failures +=
                Check(comm.send_bytes(payload, sizeof(payload), 1, kTagBytes) == status::SUCCESS,
                    "send_bytes must succeed");
        }
        else if (rank == 1)
        {
            char received[8] = {};
            failures += Check(
                comm.receive_bytes(received, sizeof(received), 0, kTagBytes) == status::SUCCESS,
                "receive_bytes must succeed");
            for (std::size_t i = 0; i < sizeof(payload); ++i)
            {
                failures += Check(received[i] == payload[i], "byte payload mismatch");
            }
        }
        comm.barrier();
    }

    if (size >= 2 && comm.get_capabilities().non_blocking)
    {
        if (rank == 0)
        {
            const int value = 42;
            auto      req   = comm.isend(buffer_view<const int>{&value, 1}, 1, kTagAsync);
            failures += Check(req->wait() == status::SUCCESS, "isend wait must succeed");
        }
        else if (rank == 1)
        {
            int  value = 0;
            auto req   = comm.ireceive(buffer_view<int>{&value, 1}, 0, kTagAsync);
            failures += Check(req->wait() == status::SUCCESS, "ireceive wait must succeed");
            failures += Check(value == 42, "async payload mismatch");
        }
        comm.barrier();

        // Timeout and cancel: rank 1 posts a receive that no send matches.
        // wait_for must report the timeout, and cancel must retire the
        // request so the runtime can finalize cleanly afterwards.
        if (rank == 1)
        {
            int  value = 0;
            auto req   = comm.ireceive(buffer_view<int>{&value, 1}, 0, kTagUnused);
            failures += Check(!req->wait_for(std::chrono::milliseconds(20)),
                "wait_for must report a timeout on an unmatched receive");
            failures += Check(req->cancel() == status::SUCCESS, "cancel must succeed");
            failures +=
                Check(req->wait() == status::FAILURE, "wait after cancel must report FAILURE");
        }
        comm.barrier();
    }

    // Large-count contract: the MPI backend rejects counts above INT_MAX
    // explicitly, before touching the buffer. Checked only there: the local
    // backend has no such contract and would copy the full range.
    if (comm.get_backend() == backend::MPI)
    {
        const std::size_t too_many = static_cast<std::size_t>(INT_MAX) + 1;
        const double      one      = 1.0;
        double            out      = 0.0;
        failures += Check(
            comm.send(buffer_view<const double>{&one, too_many}, 0, kTagData) == status::FAILURE,
            "send above INT_MAX must fail explicitly");
        failures += Check(comm.all_reduce(buffer_view<const double>{&one, too_many},
                              buffer_view<double>{&out, too_many},
                              reduction::SUM) == status::FAILURE,
            "all_reduce above INT_MAX must fail explicitly");
        auto req = comm.isend(buffer_view<const double>{&one, too_many}, 0, kTagData);
        failures +=
            Check(req->wait() == status::FAILURE, "isend above INT_MAX must fail explicitly");
    }

    comm.barrier();
    return failures == 0 ? 0 : 1;
}

}  // namespace parallel_communicator
