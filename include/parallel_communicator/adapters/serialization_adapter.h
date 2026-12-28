// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   serialization_adapter.h
 * @brief  Object transfer over the typed API via the Serialization project.
 *
 * One-directional adapter: this header includes Serialization headers;
 * Serialization never includes ParallelCommunicator headers. The payload is
 * encoded with the structured binary adapter (SRL1) and sent as two
 * messages on the same tag — an 8-byte big-endian length prefix, then the
 * payload — carried by send_bytes / receive_bytes. The communication layer
 * never learns what the bytes mean.
 *
 * Build: configure with PARALLEL_COMMUNICATOR_ENABLE_ADAPTERS=ON and
 * PARALLEL_COMMUNICATOR_SERIALIZATION_ROOT pointing at the Serialization
 * repository. Encoding and decoding throw serialization::serialization_error
 * on malformed input, as documented by that project.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_ADAPTERS_SERIALIZATION_ADAPTER_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_ADAPTERS_SERIALIZATION_ADAPTER_H

#include "communicator.h"
#include "status.h"

#include <adapters/binary.h>
#include <serializer.h>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace parallel_communicator
{

namespace adapters_detail
{
inline std::uint64_t take_u64(const std::uint8_t* at)
{
    std::uint64_t value = 0;
    for (int i = 0; i < 8; ++i)
    {
        value = (value << 8U) | at[i];
    }
    return value;
}
}  // namespace adapters_detail

/**
 * Encodes obj with the Serialization binary adapter and sends it to
 * destination, matched by tag on the receiver. The 8-byte length prefix
 * travels as its own message immediately before the payload: the
 * communication layer matches whole messages, so the two halves are sent
 * separately to keep every receive an exact fit.
 */
template <typename T> status send_object(communicator& comm, const T& obj, int destination, int tag)
{
    std::vector<std::byte>                 payload;
    serialization::adapters::binary_writer writer{payload};
    serialization::serializer              codec;
    codec.save(writer, obj);

    std::uint8_t header[8] = {};
    for (unsigned int i = 0; i < 8U; ++i)
    {
        header[i] = static_cast<std::uint8_t>(
            static_cast<std::uint64_t>(payload.size()) >> ((7U - i) * 8U));
    }
    if (comm.send_bytes(header, sizeof(header), destination, tag) != status::SUCCESS)
    {
        return status::FAILURE;
    }
    if (payload.empty())
    {
        return status::SUCCESS;
    }
    return comm.send_bytes(payload.data(), payload.size(), destination, tag);
}

/**
 * Receives an object sent with send_object and decodes it into obj.
 * max_bytes caps the accepted payload size.
 */
template <typename T>
status receive_object(
    communicator& comm, T& obj, int source, int tag, std::size_t max_bytes = 16777216)
{
    std::uint8_t header[8] = {};
    if (comm.receive_bytes(header, sizeof(header), source, tag) != status::SUCCESS)
    {
        return status::FAILURE;
    }
    const std::uint64_t length = adapters_detail::take_u64(header);
    if (length > max_bytes)
    {
        return status::FAILURE;
    }
    std::vector<std::uint8_t> frame(static_cast<std::size_t>(length));
    if (length > 0 &&
        comm.receive_bytes(frame.data(), frame.size(), source, tag) != status::SUCCESS)
    {
        return status::FAILURE;
    }
    serialization::adapters::binary_reader reader{
        std::span<const std::byte>(reinterpret_cast<const std::byte*>(frame.data()), frame.size())};
    serialization::serializer codec;
    codec.load(reader, obj);
    return status::SUCCESS;
}

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_ADAPTERS_SERIALIZATION_ADAPTER_H
