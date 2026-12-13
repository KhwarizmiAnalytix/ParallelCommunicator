// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "CommunicatorConformance.h"

#include "gloo/gloo_runtime.h"
#include "local_store.h"
#include "macros.h"
#include "tcp_store.h"

#include <memory>
#include <string>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace
{
int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Gloo conformance failure: " << message);
        return 1;
    }
    return 0;
}

int RunRank(const std::shared_ptr<parallel_communicator::store>& rendezvous, int rank, int size)
{
    auto runtime = parallel_communicator::gloo_runtime::create(rendezvous, rank, size, "127.0.0.1");
    return parallel_communicator::ExerciseCommunicatorConformance(runtime->world());
}
}  // namespace

// One-rank mesh on local_store, then a two-rank TCP mesh. The parent hosts
// the store and is not a rank; each child learns its rank from add().
int TestCommunicatorConformanceGloo(int, char*[])
{
    int failures = 0;
    {
        auto store = std::make_shared<parallel_communicator::local_store>();
        failures += Check(RunRank(store, 0, 1) == 0, "one-rank Gloo conformance must pass");
    }

#if !defined(__unix__) && !defined(__APPLE__)
    MACRO_LOG_WARNING("Two-rank Gloo conformance needs fork");
    return failures == 0 ? 0 : 1;
#else
    auto server = parallel_communicator::tcp_store::create_server(0);
    failures += Check(server != nullptr, "tcp store server must be created");
    if (!server)
    {
        return 1;
    }
    const int port        = server->port();
    pid_t     children[2] = {-1, -1};
    for (int index = 0; index < 2; ++index)
    {
        const pid_t pid = fork();
        if (pid < 0)
        {
            return 1;
        }
        if (pid == 0)
        {
            int code = 1;
            try
            {
                auto client = parallel_communicator::tcp_store::create_client("127.0.0.1", port);
                if (client)
                {
                    const int rank = static_cast<int>(client->add("gloo-rank", 1)) - 1;
                    std::shared_ptr<parallel_communicator::store> rendezvous(std::move(client));
                    code = RunRank(rendezvous, rank, 2) == 0 ? 0 : 1;
                }
            }
            catch (...)
            {
                code = 1;
            }
            _exit(code);
        }
        children[index] = pid;
    }

    for (pid_t pid : children)
    {
        int status = 0;
        if (waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
        {
            failures += 1;
        }
    }
    return failures == 0 ? 0 : 1;
#endif
}
