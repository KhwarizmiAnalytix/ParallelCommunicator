// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "mpi_controller.h"

#include <mpi.h>

#include <exception>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

namespace
{

struct captured
{
    int                        hits   = 0;
    int                        source = -1;
    int                        length = -1;
    std::vector<unsigned char> bytes;
};

void on_work(void* local, void* remote, int length, int source)
{
    auto* state = static_cast<captured*>(local);
    state->hits += 1;
    state->source = source;
    state->length = length;
    state->bytes.clear();
    if (remote != nullptr && length > 0)
    {
        const auto* bytes = static_cast<const unsigned char*>(remote);
        state->bytes.assign(bytes, bytes + length);
    }
}

void note(int& local, int rank, bool ok, const char* message)
{
    if (!ok && local == 0)
    {
        std::cerr << "rank " << rank << ": " << message << '\n';
        local = 1;
    }
}

// Rank 0 runs send, which must end by breaking the other ranks out of
// ProcessRMIs. Those ranks are already blocked in that loop.
template <typename Send>
int exchange(parallel_communicator::mpi_controller* controller, int rank, Send&& send)
{
    std::exception_ptr receiver_error;
    std::thread        receiver;
    if (rank != 0)
    {
        receiver = std::thread(
            [&]
            {
                try
                {
                    controller->ProcessRMIs();
                }
                catch (...)
                {
                    receiver_error = std::current_exception();
                }
            });
    }

    MPI_Barrier(MPI_COMM_WORLD);

    int local = 0;
    if (rank == 0)
    {
        try
        {
            send();
            controller->TriggerBreakRMIs();
        }
        catch (const std::exception& error)
        {
            std::cerr << "rank 0: " << error.what() << '\n';
            local = 1;
            try
            {
                controller->TriggerBreakRMIs();
            }
            catch (const std::exception& break_error)
            {
                std::cerr << "rank 0: " << break_error.what() << '\n';
            }
        }
    }
    if (local != 0)
    {
        MPI_Abort(MPI_COMM_WORLD, 1);
    }
    if (receiver.joinable())
    {
        receiver.join();
    }
    if (receiver_error)
    {
        try
        {
            std::rethrow_exception(receiver_error);
        }
        catch (const std::exception& error)
        {
            std::cerr << "rank " << rank << ": " << error.what() << '\n';
            local = 1;
        }
    }

    MPI_Barrier(MPI_COMM_WORLD);
    return local;
}

}  // namespace

int TestGrpcRmiMpi(int argc, char* argv[])
{
    MPI_Init(&argc, &argv);

    int rank = 0;
    int size = 0;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    std::shared_ptr<parallel_communicator::mpi_controller> controller(
        parallel_communicator::mpi_controller::New(),
        parallel_communicator::detail::release<parallel_communicator::mpi_controller>);
    try
    {
        controller->Initialize(&argc, &argv, 1);
    }
    catch (const std::exception& error)
    {
        std::cerr << "rank " << rank << ": " << error.what() << '\n';
        MPI_Abort(MPI_COMM_WORLD, 1);
        return 1;
    }

    int local = 0;
    note(local,
        rank,
        controller->GetNumberOfProcesses() == size && controller->GetLocalProcessId() == rank,
        "controller rank or size does not match MPI");

    constexpr int kDirect    = 410;
    constexpr int kTree      = 411;
    constexpr int kBroadcast = 412;
    constexpr int kSelf      = 413;

    captured self;
    controller->AddRMI(on_work, &self, kSelf);
    controller->TriggerRMI(rank, kSelf);
    note(local,
        rank,
        self.hits == 1 && self.source == rank && self.length == 0,
        "a trigger to the local rank did not run inline");

    captured direct;
    controller->AddRMI(on_work, &direct, kDirect);
    std::vector<unsigned char> payload(4096);
    for (std::size_t i = 0; i < payload.size(); ++i)
    {
        payload[i] = static_cast<unsigned char>(i % 251);
    }
    local |= exchange(controller.get(),
        rank,
        [&]
        { controller->TriggerRMI(1, payload.data(), static_cast<int>(payload.size()), kDirect); });
    const bool direct_expected = rank == 1;
    note(local,
        rank,
        direct.hits == (direct_expected ? 1 : 0) &&
            (!direct_expected ||
                (direct.source == 0 && direct.length == static_cast<int>(payload.size()) &&
                    direct.bytes == payload)),
        "the direct trigger did not deliver the payload to rank 1");

    captured                   tree;
    std::vector<unsigned char> tree_payload{'t', 'r', 'e', 'e'};
    controller->AddRMI(on_work, &tree, kTree);
    local |= exchange(controller.get(),
        rank,
        [&]
        {
            controller->TriggerRMIOnAllChildren(
                tree_payload.data(), static_cast<int>(tree_payload.size()), kTree);
        });
    const bool tree_expected = rank > 0;
    const int  tree_source   = rank > 0 ? (rank - 1) / 2 : -1;
    note(local,
        rank,
        tree.hits == (tree_expected ? 1 : 0) &&
            (!tree_expected || (tree.source == tree_source &&
                                   tree.length == static_cast<int>(tree_payload.size()) &&
                                   tree.bytes == tree_payload)),
        "the binary-tree trigger did not reach this rank from its parent");

    captured                   broadcast;
    std::vector<unsigned char> broadcast_payload{'a', 'l', 'l'};
    controller->AddRMI(on_work, &broadcast, kBroadcast);
    controller->SetBroadcastTriggerRMI(true);
    local |= exchange(controller.get(),
        rank,
        [&]
        {
            controller->BroadcastTriggerRMIOnAllChildren(
                broadcast_payload.data(), static_cast<int>(broadcast_payload.size()), kBroadcast);
        });
    const bool broadcast_expected = rank > 0;
    note(local,
        rank,
        broadcast.hits == (broadcast_expected ? 1 : 0) &&
            (!broadcast_expected ||
                (broadcast.source == 0 &&
                    broadcast.length == static_cast<int>(broadcast_payload.size()) &&
                    broadcast.bytes == broadcast_payload)),
        "the broadcast trigger did not reach this rank from rank 0");

    int failed = 0;
    MPI_Allreduce(&local, &failed, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    controller->Finalize();
    return failed == 0 ? 0 : 1;
}
