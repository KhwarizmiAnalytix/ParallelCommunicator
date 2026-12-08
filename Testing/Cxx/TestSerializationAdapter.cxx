// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

// Object transfer over the typed API through the Serialization adapter:
// a record with scalar and string members round-trips between two ranks,
// and a plain scalar round-trips in the reverse direction.

#include "adapters/serialization_adapter.h"
#include "macros.h"
#include "mpi/mpi_runtime.h"
#include "status.h"

#include <metadata/macro.h>

#include <iostream>
#include <sstream>
#include <string>
#include <utility>

namespace
{
constexpr int kTagTerms = 320;
constexpr int kTagReply = 321;

class pricing_terms
{
public:
    pricing_terms(double spot, double strike, int paths, std::string id)
        : spot_(spot), strike_(strike), paths_(paths), id_(std::move(id))
    {
    }

    double             spot() const { return spot_; }
    double             strike() const { return strike_; }
    int                paths() const { return paths_; }
    const std::string& id() const { return id_; }

private:
    pricing_terms() = default;  // required by the loader
    void initialize() {}        // required by the loader

    SERIALIZATION_MACRO(pricing_terms, spot_, strike_, paths_, id_);

    double      spot_   = 0.0;
    double      strike_ = 0.0;
    int         paths_  = 0;
    std::string id_;
};

int Check(bool condition, const char* message)
{
    if (!condition)
    {
        MACRO_LOG_WARNING("Serialization-adapter failure: " << message);
        return 1;
    }
    return 0;
}
}  // namespace

int TestSerializationAdapter(int argc, char* argv[])
{
    auto runtime = parallel_communicator::mpi_runtime::create(&argc, &argv);
    if (!runtime)
    {
        MACRO_LOG_WARNING("Failed to create the MPI runtime.");
        return 1;
    }
    parallel_communicator::communicator& comm = runtime->world();
    if (comm.size() != 2)
    {
        MACRO_LOG_WARNING("TestSerializationAdapter needs exactly 2 ranks.");
        return 1;
    }

    int failures = 0;
    if (comm.rank() == 0)
    {
        pricing_terms terms(100.0, 95.0, 100000, "CALL-1M");
        failures += Check(parallel_communicator::send_object(comm, terms, 1, kTagTerms) ==
                              parallel_communicator::status::SUCCESS,
            "send_object must succeed");
    }
    else
    {
        // The default constructor is private (loader-only), so the receive
        // target is built through the public constructor, as in the
        // Serialization project's own examples.
        pricing_terms received(0.0, 0.0, 0, "");
        failures += Check(parallel_communicator::receive_object(comm, received, 0, kTagTerms) ==
                              parallel_communicator::status::SUCCESS,
            "receive_object must succeed");
        failures += Check(received.spot() == 100.0 && received.strike() == 95.0 &&
                              received.paths() == 100000 && received.id() == "CALL-1M",
            "received record must match the sent one");
    }
    comm.barrier();

    // Reverse direction with a plain scalar payload.
    if (comm.rank() == 1)
    {
        failures += Check(parallel_communicator::send_object(comm, 7, 0, kTagReply) ==
                              parallel_communicator::status::SUCCESS,
            "scalar send_object must succeed");
    }
    else
    {
        int reply = 0;
        failures += Check(parallel_communicator::receive_object(comm, reply, 1, kTagReply) ==
                              parallel_communicator::status::SUCCESS,
            "scalar receive_object must succeed");
        failures += Check(reply == 7, "scalar payload mismatch");
    }
    comm.barrier();
    return failures;
}
