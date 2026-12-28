// SPDX-FileCopyrightText: Copyright (c) Ken Martin, Will Schroeder, Bill Lorensen
// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: BSD-3-Clause

#include "macros.h"
#include "parallel_communicator.h"

#include <cstdint>
#include <iostream>
#include <sstream>

namespace
{

// Records the scalar tag that a convenience overload forwards to the
// void-array entry points. Only the two pure virtuals need an
// implementation; the collective base implementations are not exercised.
class recording_communicator : public parallel_communicator::parallel_communicator
{
public:
    recording_communicator()           = default;
    ~recording_communicator() override = default;

    int SendVoidArray(
        const void* data, std::int64_t length, int type, int remoteHandle, int tag) override
    {
        (void)data;
        (void)length;
        (void)remoteHandle;
        (void)tag;
        last_send_type_ = type;
        return 1;
    }

    int ReceiveVoidArray(
        void* data, std::int64_t maxlength, int type, int remoteHandle, int tag) override
    {
        (void)data;
        (void)maxlength;
        (void)remoteHandle;
        (void)tag;
        last_receive_type_ = type;
        return 1;
    }

    int last_send_type_    = -1;
    int last_receive_type_ = -1;
};

}  // namespace

// Regression test: the unsigned-int Send and Receive overloads forwarded
// SCALAR_INT instead of SCALAR_UNSIGNED_INT. The signed overloads must keep
// their signed tag.
int TestUnsignedIntScalarTag(int, char*[])
{
    recording_communicator comm;
    unsigned int           unsigned_values[2] = {7u, 9u};
    int                    signed_values[2]   = {7, 9};
    int                    failures           = 0;

    comm.Send(unsigned_values, 2, 1, 100);
    if (comm.last_send_type_ != SCALAR_UNSIGNED_INT)
    {
        MACRO_LOG_WARNING("Send(const unsigned int*) forwarded tag "
                          << comm.last_send_type_ << ", expected " << SCALAR_UNSIGNED_INT);
        failures = 1;
    }

    comm.Receive(unsigned_values, 2, 0, 100);
    if (comm.last_receive_type_ != SCALAR_UNSIGNED_INT)
    {
        MACRO_LOG_WARNING("Receive(unsigned int*) forwarded tag "
                          << comm.last_receive_type_ << ", expected " << SCALAR_UNSIGNED_INT);
        failures = 1;
    }

    comm.Send(signed_values, 2, 1, 100);
    if (comm.last_send_type_ != SCALAR_INT)
    {
        MACRO_LOG_WARNING("Send(const int*) forwarded tag " << comm.last_send_type_ << ", expected "
                                                            << SCALAR_INT);
        failures = 1;
    }

    comm.Receive(signed_values, 2, 0, 100);
    if (comm.last_receive_type_ != SCALAR_INT)
    {
        MACRO_LOG_WARNING("Receive(int*) forwarded tag " << comm.last_receive_type_ << ", expected "
                                                         << SCALAR_INT);
        failures = 1;
    }

    return failures;
}
