// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "parallel_dummy_controller.h"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{

struct release_controller
{
    void operator()(parallel_communicator::parallel_dummy_controller* controller) const
    {
        if (controller != nullptr)
        {
            controller->Delete();
        }
    }
};

using controller_ptr =
    std::unique_ptr<parallel_communicator::parallel_dummy_controller, release_controller>;

template <typename Fn> bool throws_runtime_error(Fn&& fn)
{
    try
    {
        std::forward<Fn>(fn)();
    }
    catch (const std::runtime_error&)
    {
        return true;
    }
    return false;
}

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

int fail(const char* message)
{
    std::cerr << message << '\n';
    return 1;
}

}  // namespace

int TestGrpcRmi(int, char*[])
{
    using parallel_communicator::parallel_dummy_controller;
    using parallel_communicator::parallel_multi_process_controller;

    controller_ptr idle(parallel_dummy_controller::New());
    if (!throws_runtime_error([&] { idle->TriggerRMI(1, 300); }))
    {
        return fail("TriggerRMI before connect_rmi must throw");
    }
    if (idle->ProcessRMIs(/*reportErrors*/ 0, /*dont_loop*/ 1) !=
        parallel_multi_process_controller::RMI_TAG_ERROR)
    {
        return fail("ProcessRMIs before connect_rmi must report RMI_TAG_ERROR");
    }
    if (!throws_runtime_error([&] { idle->ProcessRMIs(1, 1); }))
    {
        return fail("ProcessRMIs with reportErrors must throw when disconnected");
    }

    int self_hits = 0;
    idle->AddRMI(
        [](void* local, void*, int, int) { *static_cast<int*>(local) += 1; }, &self_hits, 301);
    idle->TriggerRMI(0, 301);
    if (self_hits != 1)
    {
        return fail("TriggerRMI to the local rank must run the callback inline");
    }

    controller_ptr                 sender(parallel_dummy_controller::New());
    controller_ptr                 receiver(parallel_dummy_controller::New());
    const std::string              sender_endpoint   = sender->listen_rmi("127.0.0.1");
    const std::string              receiver_endpoint = receiver->listen_rmi("127.0.0.1");
    const std::vector<std::string> endpoints{sender_endpoint, receiver_endpoint};
    sender->connect_rmi(endpoints, 0);
    receiver->connect_rmi(endpoints, 1);

    if (!throws_runtime_error(
            [&]
            {
                unsigned char byte = 1;
                sender->TriggerRMI(1, &byte, -1, 300);
            }))
    {
        return fail("a negative RMI argument length must throw");
    }
    if (!throws_runtime_error([&] { sender->TriggerRMI(9, 300); }))
    {
        return fail("an unknown RMI rank must throw");
    }

    captured state;
    receiver->AddRMI(on_work, &state, 300);

    std::vector<unsigned char> payload(4096);
    for (std::size_t i = 0; i < payload.size(); ++i)
    {
        payload[i] = static_cast<unsigned char>(i % 251);
    }

    int         first = -1;
    std::thread once([&] { first = receiver->ProcessRMIs(1, 1); });
    sender->TriggerRMI(1, payload.data(), static_cast<int>(payload.size()), 300);
    once.join();
    if (first != parallel_multi_process_controller::RMI_NO_ERROR || state.hits != 1 ||
        state.source != 0 || state.length != static_cast<int>(payload.size()) ||
        state.bytes != payload)
    {
        return fail("gRPC RMI did not deliver the payload to the receiver callback");
    }

    std::exception_ptr receiver_error;
    std::thread        missing(
        [&]
        {
            try
            {
                receiver->ProcessRMIs(1, 1);
            }
            catch (...)
            {
                receiver_error = std::current_exception();
            }
        });
    bool sender_rejected = false;
    try
    {
        sender->TriggerRMI(1, 999);
    }
    catch (const std::runtime_error&)
    {
        sender_rejected = true;
    }
    missing.join();
    if (!sender_rejected || !receiver_error)
    {
        return fail("an unregistered RMI tag must fail on both ranks");
    }

    std::thread loop([&] { receiver->ProcessRMIs(); });
    bool        empty_ok = false;
    try
    {
        sender->TriggerRMI(1, 300);
        empty_ok = state.hits == 2 && state.length == 0;
        sender->TriggerRMI(1, parallel_multi_process_controller::GetBreakRMITag());
    }
    catch (...)
    {
        try
        {
            sender->TriggerRMI(1, parallel_multi_process_controller::GetBreakRMITag());
        }
        catch (...)  // NOLINT(bugprone-empty-catch) -- the receiver thread still has to stop
        {
        }
        loop.join();
        return fail("a zero-length RMI must reach the callback");
    }
    loop.join();
    if (!empty_ok || state.hits != 2)
    {
        return fail("a zero-length RMI must reach the callback and the break tag must not");
    }
    return EXIT_SUCCESS;
}
