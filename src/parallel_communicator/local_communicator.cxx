// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "local_communicator.h"

#include <cstring>

namespace parallel_communicator
{

namespace
{

// One rank: every reduction, gather, scatter, or exchange reduces to
// copying input into output.
status copy_to_output(const void* input, void* output, std::size_t count, scalar_type type)
{
    if (input != output)
    {
        std::memcpy(output, input, count * scalar_size_of(type));
    }
    return status::SUCCESS;
}

}  // namespace

local_communicator::local_communicator()
{
    capabilities_.point_to_point            = false;
    capabilities_.non_blocking              = false;
    capabilities_.tagged_messages           = false;
    capabilities_.collectives               = true;
    capabilities_.non_blocking_collectives  = true;
    capabilities_.reduce_scatter_all_to_all = true;
    capabilities_.subgroups                 = true;
    capabilities_.device_memory             = false;
}

std::unique_ptr<communicator> local_communicator::split(int color, int key)
{
    // One rank: every color lands in a group of one.
    (void)color;
    (void)key;
    return std::make_unique<local_communicator>();
}

status local_communicator::send_impl(
    const void* data, std::size_t count, scalar_type type, int destination, int tag)
{
    (void)data;
    (void)count;
    (void)type;
    (void)destination;
    (void)tag;
    return status::FAILURE;
}

status local_communicator::receive_impl(
    void* data, std::size_t count, scalar_type type, int source, int tag)
{
    (void)data;
    (void)count;
    (void)type;
    (void)source;
    (void)tag;
    return status::FAILURE;
}

std::unique_ptr<request> local_communicator::isend_impl(
    const void* data, std::size_t count, scalar_type type, int destination, int tag)
{
    (void)data;
    (void)count;
    (void)type;
    (void)destination;
    (void)tag;
    return make_immediate_request(status::FAILURE);
}

std::unique_ptr<request> local_communicator::ireceive_impl(
    void* data, std::size_t count, scalar_type type, int source, int tag)
{
    (void)data;
    (void)count;
    (void)type;
    (void)source;
    (void)tag;
    return make_immediate_request(status::FAILURE);
}

status local_communicator::broadcast_impl(void* data, std::size_t count, scalar_type type, int root)
{
    (void)data;
    (void)count;
    (void)type;
    (void)root;
    return status::SUCCESS;
}

std::unique_ptr<request> local_communicator::ibroadcast_impl(
    void* data, std::size_t count, scalar_type type, int root)
{
    return make_immediate_request(this->broadcast_impl(data, count, type, root));
}

status local_communicator::reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
{
    (void)op;
    (void)root;
    return copy_to_output(input, output, count, type);
}

std::unique_ptr<request> local_communicator::ireduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
{
    return make_immediate_request(this->reduce_impl(input, output, count, type, op, root));
}

status local_communicator::gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    (void)root;
    return copy_to_output(input, output, count, type);
}

std::unique_ptr<request> local_communicator::igather_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    return make_immediate_request(this->gather_impl(input, output, count, type, root));
}

status local_communicator::all_gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type)
{
    return copy_to_output(input, output, count, type);
}

std::unique_ptr<request> local_communicator::iall_gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type)
{
    return make_immediate_request(this->all_gather_impl(input, output, count, type));
}

status local_communicator::scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    (void)root;
    return copy_to_output(input, output, count, type);
}

std::unique_ptr<request> local_communicator::iscatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    return make_immediate_request(this->scatter_impl(input, output, count, type, root));
}

status local_communicator::all_reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    (void)op;
    return copy_to_output(input, output, count, type);
}

std::unique_ptr<request> local_communicator::iall_reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    return make_immediate_request(this->all_reduce_impl(input, output, count, type, op));
}

status local_communicator::reduce_scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    (void)op;
    return copy_to_output(input, output, count, type);
}

std::unique_ptr<request> local_communicator::ireduce_scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    return make_immediate_request(this->reduce_scatter_impl(input, output, count, type, op));
}

status local_communicator::all_to_all_impl(
    const void* input, void* output, std::size_t chunk, scalar_type type)
{
    // One rank: the single chunk is the whole buffer.
    return copy_to_output(input, output, chunk, type);
}

std::unique_ptr<request> local_communicator::iall_to_all_impl(
    const void* input, void* output, std::size_t chunk, scalar_type type)
{
    return make_immediate_request(this->all_to_all_impl(input, output, chunk, type));
}

std::unique_ptr<request> local_communicator::ibarrier_impl()
{
    return make_immediate_request(status::SUCCESS);
}

}  // namespace parallel_communicator
