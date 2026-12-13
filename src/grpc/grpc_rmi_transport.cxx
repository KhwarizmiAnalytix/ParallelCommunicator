// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "grpc_rmi_transport.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <future>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <utility>

#include <grpcpp/grpcpp.h>

#include "rmi.grpc.pb.h"

namespace parallel_communicator
{
namespace
{

struct pending
{
    grpc_rmi_transport::invocation invocation;
    std::promise<int>              done;
    std::atomic<bool>              finished{false};
};

}  // namespace

struct grpc_rmi_transport::ticket::state
{
    std::shared_ptr<pending> call;
};

struct grpc_rmi_transport::service_state
{
    class service final : public parallel_communicator_rpc::remote_method::Service
    {
    public:
        explicit service(service_state* owner) : owner_(owner) {}

        grpc::Status invoke(grpc::ServerContext* /*context*/,
            const parallel_communicator_rpc::invoke_request* request,
            parallel_communicator_rpc::invoke_response* /*response*/) override
        {
            auto call                    = std::make_shared<pending>();
            call->invocation.tag         = request->tag();
            call->invocation.source_rank = request->source_rank();
            call->invocation.propagate   = request->propagate();
            const std::string& bytes     = request->argument();
            call->invocation.argument.assign(bytes.begin(), bytes.end());

            {
                std::lock_guard<std::mutex> lock(owner_->mutex);
                if (owner_->stopped)
                {
                    return grpc::Status(grpc::StatusCode::UNAVAILABLE, "RMI service is shut down");
                }
                owner_->queue.push(call);
                owner_->ready.notify_one();
            }

            const int status_code = call->done.get_future().get();
            if (status_code != 0)
            {
                return grpc::Status(grpc::StatusCode::INTERNAL, "RMI callback failed");
            }
            return grpc::Status::OK;
        }

        service_state* owner_;
    };

    std::mutex                                                                   mutex;
    std::condition_variable                                                      ready;
    std::queue<std::shared_ptr<pending>>                                         queue;
    bool                                                                         stopped = false;
    std::unique_ptr<service>                                                     service_impl;
    std::unique_ptr<grpc::Server>                                                server;
    std::vector<std::unique_ptr<parallel_communicator_rpc::remote_method::Stub>> stubs;
};

grpc_rmi_transport::ticket::ticket() = default;

grpc_rmi_transport::ticket::~ticket() = default;

grpc_rmi_transport::ticket::ticket(ticket&&) noexcept = default;

grpc_rmi_transport::ticket& grpc_rmi_transport::ticket::operator=(ticket&&) noexcept = default;

grpc_rmi_transport::ticket::ticket(std::shared_ptr<state> held) : state_(std::move(held)) {}

void grpc_rmi_transport::ticket::finish(int status_code)
{
    if (!state_ || !state_->call)
    {
        return;
    }
    bool expected = false;
    if (!state_->call->finished.compare_exchange_strong(expected, true))
    {
        return;
    }
    state_->call->done.set_value(status_code);
}

grpc_rmi_transport::grpc_rmi_transport() : state_(std::make_unique<service_state>()) {}

grpc_rmi_transport::~grpc_rmi_transport()
{
    try
    {
        this->shutdown();
    }
    catch (...)  // NOLINT(bugprone-empty-catch) -- a destructor must not throw
    {
    }
}

std::string grpc_rmi_transport::listen(const std::string& advertise_host)
{
    if (state_->server)
    {
        throw std::runtime_error("RMI service is already listening.");
    }
    if (advertise_host.empty() || advertise_host.find(':') != std::string::npos)
    {
        throw std::runtime_error("RMI advertise host must be a hostname without a port.");
    }

    state_->service_impl = std::make_unique<service_state::service>(state_.get());
    grpc::ServerBuilder builder;
    int                 port = 0;
    builder.AddListeningPort("0.0.0.0:0", grpc::InsecureServerCredentials(), &port);
    builder.RegisterService(state_->service_impl.get());
    state_->server = builder.BuildAndStart();
    if (!state_->server || port == 0)
    {
        state_->server.reset();
        throw std::runtime_error("RMI service failed to listen.");
    }
    state_->stopped = false;
    return advertise_host + ":" + std::to_string(port);
}

void grpc_rmi_transport::connect(const std::vector<std::string>& endpoints, int local_rank)
{
    if (!state_->server)
    {
        throw std::runtime_error("RMI service is not listening.");
    }
    if (local_rank < 0 || static_cast<std::size_t>(local_rank) >= endpoints.size())
    {
        throw std::runtime_error("RMI local rank is outside the endpoint list.");
    }

    std::vector<std::unique_ptr<parallel_communicator_rpc::remote_method::Stub>> stubs;
    stubs.reserve(endpoints.size());
    for (const std::string& endpoint : endpoints)
    {
        if (endpoint.empty())
        {
            throw std::runtime_error("RMI endpoint is empty.");
        }
        stubs.push_back(parallel_communicator_rpc::remote_method::NewStub(
            grpc::CreateChannel(endpoint, grpc::InsecureChannelCredentials())));
    }
    state_->stubs = std::move(stubs);
}

void grpc_rmi_transport::invoke(int remote_rank,
    int                             tag,
    const void*                     argument,
    int                             argument_length,
    bool                            propagate,
    int                             source_rank)
{
    if (remote_rank < 0 || static_cast<std::size_t>(remote_rank) >= state_->stubs.size() ||
        !state_->stubs[static_cast<std::size_t>(remote_rank)])
    {
        throw std::runtime_error("RMI rank is outside the connected group.");
    }
    if (argument_length < 0)
    {
        throw std::runtime_error("RMI argument length is negative.");
    }
    if (argument_length > 0 && argument == nullptr)
    {
        throw std::runtime_error("RMI argument pointer is null.");
    }

    parallel_communicator_rpc::invoke_request request;
    request.set_tag(tag);
    request.set_source_rank(source_rank);
    request.set_propagate(propagate);
    if (argument_length > 0)
    {
        request.set_argument(
            static_cast<const char*>(argument), static_cast<std::size_t>(argument_length));
    }

    grpc::ClientContext                        context;
    parallel_communicator_rpc::invoke_response response;
    const grpc::Status                         status =
        state_->stubs[static_cast<std::size_t>(remote_rank)]->invoke(&context, request, &response);
    if (!status.ok())
    {
        throw std::runtime_error(std::string("RMI invoke failed: ") + status.error_message());
    }
}

bool grpc_rmi_transport::wait(invocation& out, ticket& done)
{
    std::unique_lock<std::mutex> lock(state_->mutex);
    state_->ready.wait(lock, [this] { return state_->stopped || !state_->queue.empty(); });
    if (state_->queue.empty())
    {
        return false;
    }
    std::shared_ptr<pending> call = state_->queue.front();
    state_->queue.pop();
    lock.unlock();

    out        = std::move(call->invocation);
    auto held  = std::make_shared<ticket::state>();
    held->call = std::move(call);
    done       = ticket(std::move(held));
    return true;
}

void grpc_rmi_transport::shutdown()
{
    std::queue<std::shared_ptr<pending>> leftover;
    std::unique_ptr<grpc::Server>        server;
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        if (state_->stopped && !state_->server)
        {
            return;
        }
        state_->stopped = true;
        leftover.swap(state_->queue);
        server.swap(state_->server);
        state_->ready.notify_all();
    }
    while (!leftover.empty())
    {
        std::shared_ptr<pending> call = leftover.front();
        leftover.pop();
        try
        {
            if (call)
            {
                bool expected = false;
                if (call->finished.compare_exchange_strong(expected, true))
                {
                    call->done.set_value(1);
                }
            }
        }
        catch (...)  // NOLINT(bugprone-empty-catch) -- still complete the remaining calls
        {
        }
    }
    if (server)
    {
        try
        {
            server->Shutdown();
        }
        catch (...)  // NOLINT(bugprone-empty-catch) -- the server is already being destroyed
        {
        }
    }
}

}  // namespace parallel_communicator
