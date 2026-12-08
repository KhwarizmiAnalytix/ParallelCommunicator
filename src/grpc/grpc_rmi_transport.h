// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   grpc_rmi_transport.h
 * @brief  gRPC transport for legacy remote method invocation.
 *
 * Each rank listens on one insecure server. Triggering an RMI is a unary
 * call that blocks until the destination rank has run the callback.
 * Collective Send and Receive never share this channel.
 */

#ifndef PARALLEL_COMMUNICATOR_SRC_GRPC_GRPC_RMI_TRANSPORT_H
#define PARALLEL_COMMUNICATOR_SRC_GRPC_GRPC_RMI_TRANSPORT_H

#include <memory>
#include <string>
#include <vector>

namespace parallel_communicator
{

class grpc_rmi_transport
{
public:
    struct invocation
    {
        int                        tag         = 0;
        int                        source_rank = 0;
        bool                       propagate   = false;
        std::vector<unsigned char> argument;
    };

    class ticket
    {
    public:
        ticket();
        ~ticket();

        ticket(ticket&&) noexcept;
        ticket& operator=(ticket&&) noexcept;

        ticket(const ticket&)            = delete;
        ticket& operator=(const ticket&) = delete;

        void finish(int status_code);

    private:
        friend class grpc_rmi_transport;
        struct state;
        explicit ticket(std::shared_ptr<state> held);

        std::shared_ptr<state> state_;
    };

    grpc_rmi_transport();
    ~grpc_rmi_transport();

    grpc_rmi_transport(const grpc_rmi_transport&)            = delete;
    grpc_rmi_transport& operator=(const grpc_rmi_transport&) = delete;

    /**
     * Listens on all interfaces and returns advertise_host:port.
     * The channel has no TLS.
     */
    std::string listen(const std::string& advertise_host);

    /**
     * Opens a stub for every rank. endpoints is indexed by rank.
     */
    void connect(const std::vector<std::string>& endpoints, int local_rank);

    /**
     * Delivers one invocation and waits until the peer finishes the callback.
     */
    void invoke(int remote_rank,
        int         tag,
        const void* argument,
        int         argument_length,
        bool        propagate,
        int         source_rank);

    /**
     * Blocks until an invocation is queued. Returns false when the service
     * has shut down and the queue is empty.
     */
    bool wait(invocation& out, ticket& done);

    void shutdown();

private:
    struct service_state;
    std::unique_ptr<service_state> state_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_SRC_GRPC_GRPC_RMI_TRANSPORT_H
