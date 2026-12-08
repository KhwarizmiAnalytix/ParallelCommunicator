// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "request.h"

#include <chrono>
#include <thread>

namespace parallel_communicator
{

bool request::wait_for(std::chrono::milliseconds timeout)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!this->test())
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

namespace
{

/**
 * Request that completed before it was handed out. test() is always true
 * and wait() replays the stored outcome.
 */
class immediate_request final : public request
{
public:
    explicit immediate_request(status outcome) : outcome_(outcome) {}

    bool   test() override { return true; }
    status wait() override { return outcome_; }
    status cancel() override { return status::FAILURE; }

private:
    status outcome_;
};

}  // namespace

std::unique_ptr<request> make_immediate_request(status outcome)
{
    return std::make_unique<immediate_request>(outcome);
}

}  // namespace parallel_communicator
