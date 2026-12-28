// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Smoke test for an installed ParallelCommunicator package: the typed API
// must work from a consumer that only sees the installed headers and
// libraries. Exercises the local backend and a full tcp_store round trip.

#include "buffer_view.h"
#include "communicator.h"
#include "local_runtime.h"
#include "status.h"
#include "tcp_store.h"
#include "types.h"

#include <cstdint>
#include <exception>
#include <iostream>
#include <vector>

int main()
try
{
    parallel_communicator::local_runtime runtime;
    parallel_communicator::communicator& comm = runtime.world();

    const double input  = 2.0;
    double       output = 0.0;
    if (comm.all_reduce(parallel_communicator::buffer_view<const double>{&input, 1},
            parallel_communicator::buffer_view<double>{&output, 1},
            parallel_communicator::reduction::SUM) != parallel_communicator::status::SUCCESS ||
        output != 2.0)
    {
        std::cerr << "consumer smoke: all_reduce failed\n";
        return 1;
    }

    auto server = parallel_communicator::tcp_store::create_server(0);
    if (!server)
    {
        std::cerr << "consumer smoke: tcp_store server failed\n";
        return 1;
    }
    auto client = parallel_communicator::tcp_store::create_client("127.0.0.1", server->port());
    if (!client)
    {
        std::cerr << "consumer smoke: tcp_store client failed\n";
        return 1;
    }
    client->set("key", {4, 2});
    if (server->get("key") != std::vector<std::uint8_t>({4, 2}))
    {
        std::cerr << "consumer smoke: tcp_store round trip failed\n";
        return 1;
    }

    std::cout << "consumer smoke: ok\n";
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << "consumer smoke: " << error.what() << '\n';
    return 1;
}
