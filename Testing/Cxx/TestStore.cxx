// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "local_store.h"
#include "macros.h"
#include "tcp_store.h"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace
{
int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Store failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

// Exercises the store semantics on local_store, then the rendezvous across
// two processes on tcp_store: the client learns its rank from the store's
// rank counter, so identity comes from the store and not from which side
// listened.
int TestStore(int, char*[])
{
    int failures = 0;

    // local_store: set/get/add/check/wait, including a blocking get.
    {
        parallel_communicator::local_store store;
        store.set("alpha", {1, 2, 3});
        failures += Check(store.get("alpha") == std::vector<std::uint8_t>({1, 2, 3}),
            "local_store get must return the stored bytes");
        failures += Check(store.add("counter", 1) == 1, "local_store add must start at 0");
        failures += Check(store.add("counter", 2) == 3, "local_store add must accumulate");
        failures += Check(store.check({"alpha", "counter"}), "local_store check must pass");
        failures +=
            Check(!store.check({"missing"}), "local_store check must fail on a missing key");
        failures += Check(!store.wait({"missing"}, std::chrono::milliseconds(20)),
            "local_store wait must time out on a missing key");

        std::thread writer(
            [&store]
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(30));
                store.set("later", {9});
            });
        failures += Check(store.get("later") == std::vector<std::uint8_t>({9}),
            "local_store get must block until the key exists");
        writer.join();
    }

#if defined(__unix__) || defined(__APPLE__)
    // tcp_store: two processes, distinct ranks from the store counter.
    {
        auto server = parallel_communicator::tcp_store::create_server(0);
        failures += Check(server != nullptr, "tcp_store server creation must succeed");
        if (!server)
        {
            return failures;
        }
        const int port = server->port();
        failures += Check(port > 0, "tcp_store server must report an ephemeral port");

        const pid_t pid = fork();
        if (pid == 0)
        {
            // Child: attaches as a client and learns its rank from the
            // store's rank counter. The parent is rank 0 by convention.
            auto client = parallel_communicator::tcp_store::create_client("127.0.0.1", port);
            if (!client)
            {
                _exit(2);
            }
            const std::int64_t rank = client->add("pc/next_rank", 1);
            client->set("pc/child_ready", {1});
            _exit(rank == 1 ? 0 : 3);
        }

        failures += Check(server->wait({"pc/child_ready"}, std::chrono::milliseconds(10000)),
            "tcp_store server must observe the client's key");
        int wstatus = 0;
        failures += Check(waitpid(pid, &wstatus, 0) == pid, "waitpid must succeed");
        failures += Check(WIFEXITED(wstatus) && WEXITSTATUS(wstatus) == 0,
            "tcp_store client must receive rank 1 from the store");
    }
#endif

    return failures;
}
