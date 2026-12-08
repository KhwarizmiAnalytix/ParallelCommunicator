// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// The Memory adapter: a data_ptr allocation drives the typed API through
// buffer_view_from, with the local backend copying it through all_reduce.

#include "adapters/memory_adapter.h"
#include "buffer_view.h"
#include "communicator.h"
#include "local_runtime.h"
#include "macros.h"
#include "status.h"
#include "types.h"

#include <memory.h>

#include <iostream>
#include <sstream>

namespace
{
int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Memory-adapter failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

int TestMemoryAdapter(int, char*[])
{
    int failures = 0;

    auto buffer = memory::allocate<double>(8);
    for (std::size_t i = 0; i < buffer.size(); ++i)
    {
        buffer.data()[i] = static_cast<double>(i + 1);
    }

    parallel_communicator::buffer_view<double> view =
        parallel_communicator::buffer_view_from(buffer);
    failures += Check(view.count == 8 && view.data == buffer.data(),
        "buffer_view_from must expose the allocation's data and size");

    parallel_communicator::local_runtime runtime;
    double                               output[8]    = {};
    const auto&                          const_buffer = buffer;
    failures +=
        Check(runtime.world().all_reduce(parallel_communicator::buffer_view_from(const_buffer),
                  parallel_communicator::buffer_view<double>{output, 8},
                  parallel_communicator::reduction::SUM) == parallel_communicator::status::SUCCESS,
            "all_reduce over the memory buffer must succeed");
    for (std::size_t i = 0; i < 8; ++i)
    {
        failures += Check(output[i] == static_cast<double>(i + 1),
            "all_reduce over the memory buffer must copy the payload");
    }

    parallel_communicator::buffer_view<const double> const_view =
        parallel_communicator::buffer_view_from(const_buffer);
    failures += Check(const_view.count == 8 && const_view.data == buffer.data(),
        "const buffer_view_from must match");
    return failures;
}
