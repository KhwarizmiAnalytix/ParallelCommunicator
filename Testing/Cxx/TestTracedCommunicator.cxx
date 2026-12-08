// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "buffer_view.h"
#include "communicator.h"
#include "local_runtime.h"
#include "macros.h"
#include "status.h"
#include "traced_communicator.h"
#include "types.h"

#include <cstring>
#include <iostream>
#include <sstream>
#include <vector>

namespace
{
int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Traced-communicator failure: " << message);
        return 1;
    }
    return 0;
}

bool operation_is(const parallel_communicator::trace_event& event, const char* name)
{
    return std::strcmp(event.operation, name) == 0;
}
}  // namespace

// The decorator records every completed operation on the sink: blocking
// calls when they return, non-blocking calls when their request completes,
// and split() results share the sink.
int TestTracedCommunicator(int, char*[])
{
    using parallel_communicator::buffer_view;
    using parallel_communicator::reduction;
    using parallel_communicator::scalar_type;
    using parallel_communicator::status;
    using parallel_communicator::trace_event;

    std::vector<trace_event>                   events;
    parallel_communicator::local_runtime       runtime;
    parallel_communicator::traced_communicator comm(
        runtime.world(), [&events](const trace_event& event) { events.push_back(event); });

    int failures = 0;

    int values[2] = {1, 2};
    failures += Check(comm.broadcast(buffer_view<int>{values, 2}, 0) == status::SUCCESS,
        "broadcast must succeed");

    const double input  = 1.0;
    double       output = 0.0;
    failures += Check(comm.all_reduce(buffer_view<const double>{&input, 1},
                          buffer_view<double>{&output, 1},
                          reduction::SUM) == status::SUCCESS,
        "all_reduce must succeed");

    auto req = comm.iall_reduce(
        buffer_view<const double>{&input, 1}, buffer_view<double>{&output, 1}, reduction::SUM);
    failures += Check(req->wait() == status::SUCCESS, "iall_reduce wait must succeed");

    // The local backend has no peer: the send fails, and the event must
    // record that failure rather than hide it.
    failures += Check(comm.send(buffer_view<const int>{values, 2}, 1, 100) == status::FAILURE,
        "send on the local backend must fail");

    auto sub = comm.split(0, 0);
    failures += Check(sub != nullptr, "split must return a subgroup");
    if (sub)
    {
        failures += Check(sub->all_reduce(buffer_view<const double>{&input, 1},
                              buffer_view<double>{&output, 1},
                              reduction::SUM) == status::SUCCESS,
            "subgroup all_reduce must succeed");
    }
    comm.barrier();
    auto barrier_req = comm.ibarrier();
    failures += Check(barrier_req->wait() == status::SUCCESS, "ibarrier wait must succeed");

    failures += Check(events.size() == 7, "every operation must be traced exactly once");
    if (events.size() == 7)
    {
        failures +=
            Check(operation_is(events[0], "broadcast") && events[0].count == 2 &&
                      events[0].type == scalar_type::INT && events[0].result == status::SUCCESS,
                "broadcast event mismatch");
        failures +=
            Check(operation_is(events[1], "all_reduce") && events[1].count == 1 &&
                      events[1].type == scalar_type::DOUBLE && events[1].result == status::SUCCESS,
                "all_reduce event mismatch");
        failures +=
            Check(operation_is(events[2], "iall_reduce") && events[2].result == status::SUCCESS,
                "iall_reduce event must be emitted at wait");
        failures += Check(operation_is(events[3], "send") && events[3].result == status::FAILURE,
            "send event must record the failure");
        failures +=
            Check(operation_is(events[4], "all_reduce") && events[4].result == status::SUCCESS,
                "subgroup operation must share the sink");
        failures +=
            Check(operation_is(events[5], "barrier") && events[5].type == scalar_type::VOID &&
                      events[5].result == status::SUCCESS,
                "barrier event mismatch");
        failures +=
            Check(operation_is(events[6], "ibarrier") && events[6].result == status::SUCCESS,
                "ibarrier event mismatch");
        for (const trace_event& event : events)
        {
            failures += Check(event.elapsed_ms >= 0.0, "elapsed time must be non-negative");
        }
    }
    return failures;
}
