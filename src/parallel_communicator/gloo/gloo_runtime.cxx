// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "gloo/gloo_runtime.h"

#include "communicator.h"
#include "request.h"
#include "types.h"

#include <gloo/allgather.h>
#include <gloo/allreduce.h>
#include <gloo/alltoall.h>
#include <gloo/barrier.h>
#include <gloo/broadcast.h>
#include <gloo/gather.h>
#include <gloo/reduce.h>
#include <gloo/rendezvous/context.h>
#include <gloo/rendezvous/store.h>
#include <gloo/scatter.h>
#include <gloo/transport/uv/device.h>

#include <algorithm>
#include <chrono>
#include <iterator>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace parallel_communicator
{
namespace
{

/**
 * Adapts our store to the rendezvous interface Gloo uses to exchange
 * TCP addresses. Keys are prefixed so a subgroup mesh cannot observe
 * the parent's keys.
 */
class store_bridge final : public gloo::rendezvous::Store
{
public:
    store_bridge(std::shared_ptr<store> backing, std::string prefix)
        : backing_(std::move(backing)), prefix_(std::move(prefix))
    {
    }

    void set(const std::string& key, const std::vector<char>& data) override
    {
        backing_->set(prefix_ + key,
            std::vector<std::uint8_t>(reinterpret_cast<const std::uint8_t*>(data.data()),
                reinterpret_cast<const std::uint8_t*>(data.data()) + data.size()));
    }

    std::vector<char> get(const std::string& key) override
    {
        const std::vector<std::uint8_t> value = backing_->get(prefix_ + key);
        return std::vector<char>(reinterpret_cast<const char*>(value.data()),
            reinterpret_cast<const char*>(value.data()) + value.size());
    }

    void wait(const std::vector<std::string>& keys) override
    {
        if (keys.empty())
        {
            return;
        }
        // Our store wait is bounded; loop until every key exists.
        const std::vector<std::string> prefixed = this->prefixed(keys);
        while (!backing_->wait(prefixed, std::chrono::hours(1)))
        {
        }
    }

    void wait(const std::vector<std::string>& keys, const std::chrono::milliseconds& timeout) override
    {
        if (keys.empty())
        {
            return;
        }
        if (!backing_->wait(this->prefixed(keys), timeout))
        {
            throw std::runtime_error("gloo rendezvous timed out waiting for a store key");
        }
    }

private:
    std::vector<std::string> prefixed(const std::vector<std::string>& keys) const
    {
        std::vector<std::string> result;
        result.reserve(keys.size());
        std::transform(keys.begin(),
            keys.end(),
            std::back_inserter(result),
            [this](const std::string& key) { return prefix_ + key; });
        return result;
    }

    std::shared_ptr<store> backing_;
    std::string            prefix_;
};

/**
 * One FIFO worker. Every collective and point-to-point call is a job on
 * this queue so ranks that post the same sequence of calls execute them
 * in the same order and therefore pick the same Gloo tag.
 */
struct session
{
    std::shared_ptr<gloo::rendezvous::Context> context;
    std::shared_ptr<gloo::transport::Device>   device;
    std::shared_ptr<store>                     backing;
    std::string                                prefix;
    int                                        rank = 0;
    int                                        size = 1;
    std::uint32_t                              tag  = 1;
    std::uint32_t                              split_seq = 0;

    std::mutex                             queue_mu;
    std::condition_variable                queue_cv;
    std::deque<std::function<void()>>      queue;
    bool                                   stopping = false;
    std::thread                            worker;

    session() = default;

    ~session()
    {
        {
            std::lock_guard<std::mutex> lock(queue_mu);
            stopping = true;
        }
        queue_cv.notify_one();
        if (worker.joinable())
        {
            worker.join();
        }
    }

    session(const session&)            = delete;
    session& operator=(const session&) = delete;

    void start()
    {
        worker = std::thread(
            [this]
            {
                this->loop();
            });
    }

    void post(std::function<void()> job)
    {
        {
            std::lock_guard<std::mutex> lock(queue_mu);
            queue.push_back(std::move(job));
        }
        queue_cv.notify_one();
    }

    std::uint32_t take_tag() { return tag++; }

private:
    void loop()
    {
        for (;;)
        {
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(queue_mu);
                queue_cv.wait(lock,
                    [this]
                    {
                        return stopping || !queue.empty();
                    });
                if (queue.empty())
                {
                    return;
                }
                job = std::move(queue.front());
                queue.pop_front();
            }
            job();
        }
    }
};

class queued_request : public request
{
public:
    explicit queued_request(std::future<status> future) : future_(std::move(future)) {}

    ~queued_request() override
    {
        try
        {
            if (future_.valid())
            {
                future_.wait();
            }
        }
        catch (...)
        {
            // A request destructor must not throw.
            ready_ = true;
        }
    }

    bool test() override
    {
        if (ready_)
        {
            return true;
        }
        if (!future_.valid())
        {
            ready_ = true;
            return true;
        }
        if (future_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        {
            return false;
        }
        try
        {
            outcome_ = future_.get();
        }
        catch (...)
        {
            outcome_ = status::FAILURE;
        }
        ready_ = true;
        return true;
    }

    status wait() override
    {
        if (!ready_)
        {
            try
            {
                outcome_ = future_.get();
            }
            catch (...)
            {
                outcome_ = status::FAILURE;
            }
            ready_ = true;
        }
        return outcome_;
    }

    status cancel() override { return status::FAILURE; }

protected:
    std::future<status> future_;
    bool                ready_   = false;
    status              outcome_ = status::FAILURE;
};

struct p2p_shared
{
    std::mutex                                         mu;
    std::unique_ptr<gloo::transport::UnboundBuffer>    buffer;
    bool                                               is_send   = false;
    bool                                               cancelled = false;
    bool                                               finished  = false;
};

class p2p_request final : public queued_request
{
public:
    p2p_request(std::future<status> future, std::shared_ptr<p2p_shared> shared)
        : queued_request(std::move(future)), shared_(std::move(shared))
    {
    }

    ~p2p_request() override
    {
        try
        {
            (void)this->cancel();
        }
        catch (...)
        {
            // The base destructor still waits for the worker.
            ready_ = true;
        }
    }

    status cancel() override
    {
        std::lock_guard<std::mutex> lock(shared_->mu);
        if (shared_->finished)
        {
            return status::FAILURE;
        }
        shared_->cancelled = true;
        if (shared_->buffer)
        {
            if (shared_->is_send)
            {
                shared_->buffer->abortWaitSend();
            }
            else
            {
                shared_->buffer->abortWaitRecv();
            }
        }
        return status::SUCCESS;
    }

private:
    std::shared_ptr<p2p_shared> shared_;
};

template <typename T> bool reduction_supported(reduction op)
{
    switch (op)
    {
    case reduction::MAX:
    case reduction::MIN:
    case reduction::SUM:
    case reduction::PRODUCT:
        return true;
    case reduction::LOGICAL_AND:
    case reduction::BITWISE_AND:
    case reduction::LOGICAL_OR:
    case reduction::BITWISE_OR:
    case reduction::LOGICAL_XOR:
    case reduction::BITWISE_XOR:
        return std::is_integral<T>::value;
    }
    return false;
}

template <typename T> T combine(reduction op, T left, T right)
{
    if constexpr (std::is_integral<T>::value)
    {
        switch (op)
        {
        case reduction::MAX:
            return left > right ? left : right;
        case reduction::MIN:
            return left < right ? left : right;
        case reduction::SUM:
            return static_cast<T>(left + right);
        case reduction::PRODUCT:
            return static_cast<T>(left * right);
        case reduction::LOGICAL_AND:
            return static_cast<T>((left != static_cast<T>(0)) && (right != static_cast<T>(0)));
        case reduction::LOGICAL_OR:
            return static_cast<T>((left != static_cast<T>(0)) || (right != static_cast<T>(0)));
        case reduction::LOGICAL_XOR:
            return static_cast<T>((left != static_cast<T>(0)) != (right != static_cast<T>(0)));
        case reduction::BITWISE_AND:
        case reduction::BITWISE_OR:
        case reduction::BITWISE_XOR:
        {
            using unsigned_type = std::make_unsigned_t<T>;
            const auto        a = static_cast<unsigned_type>(left);
            const auto        b = static_cast<unsigned_type>(right);
            unsigned_type bits  = 0;
            if (op == reduction::BITWISE_AND)
            {
                bits = static_cast<unsigned_type>(a & b);
            }
            else if (op == reduction::BITWISE_OR)
            {
                bits = static_cast<unsigned_type>(a | b);
            }
            else
            {
                bits = static_cast<unsigned_type>(a ^ b);
            }
            return static_cast<T>(bits);
        }
        }
    }
    else
    {
        switch (op)
        {
        case reduction::MAX:
            return left > right ? left : right;
        case reduction::MIN:
            return left < right ? left : right;
        case reduction::SUM:
            return static_cast<T>(left + right);
        case reduction::PRODUCT:
            return static_cast<T>(left * right);
        case reduction::LOGICAL_AND:
        case reduction::BITWISE_AND:
        case reduction::LOGICAL_OR:
        case reduction::BITWISE_OR:
        case reduction::LOGICAL_XOR:
        case reduction::BITWISE_XOR:
            break;
        }
    }
    return left;
}

template <typename T> gloo::AllreduceOptions::Func reduce_function(reduction op)
{
    return [op](void* out, const void* left, const void* right, size_t count)
    {
        auto*       destination = static_cast<T*>(out);
        const auto* a           = static_cast<const T*>(left);
        const auto* b           = static_cast<const T*>(right);
        for (size_t index = 0; index < count; ++index)
        {
            destination[index] = combine<T>(op, a[index], b[index]);
        }
    };
}

template <typename Fn> status with_scalar(scalar_type type, Fn&& fn)
{
    switch (type)
    {
    case scalar_type::CHAR:
        return fn(std::type_identity<char>{});
    case scalar_type::SIGNED_CHAR:
        return fn(std::type_identity<signed char>{});
    case scalar_type::UNSIGNED_CHAR:
        return fn(std::type_identity<unsigned char>{});
    case scalar_type::SHORT:
        return fn(std::type_identity<short>{});
    case scalar_type::UNSIGNED_SHORT:
        return fn(std::type_identity<unsigned short>{});
    case scalar_type::INT:
        return fn(std::type_identity<int>{});
    case scalar_type::UNSIGNED_INT:
        return fn(std::type_identity<unsigned int>{});
    case scalar_type::LONG:
        return fn(std::type_identity<long>{});
    case scalar_type::UNSIGNED_LONG:
        return fn(std::type_identity<unsigned long>{});
    case scalar_type::FLOAT:
        return fn(std::type_identity<float>{});
    case scalar_type::DOUBLE:
        return fn(std::type_identity<double>{});
    case scalar_type::LONG_LONG:
        return fn(std::type_identity<long long>{});
    case scalar_type::UNSIGNED_LONG_LONG:
        return fn(std::type_identity<unsigned long long>{});
    case scalar_type::VOID:
    case scalar_type::BIT:
    case scalar_type::ID_TYPE:
    case scalar_type::STRING:
        return status::UNSUPPORTED_OPERATION;
    }
    return status::UNSUPPORTED_OPERATION;
}

class gloo_communicator final : public communicator
{
public:
    gloo_communicator(std::shared_ptr<session> mesh, capabilities caps)
        : mesh_(std::move(mesh)), capabilities_(caps)
    {
        mesh_->start();
    }

    int rank() const noexcept override { return mesh_->rank; }
    int size() const noexcept override { return mesh_->size; }

    backend get_backend() const noexcept override { return backend::GLOO; }

    const capabilities& get_capabilities() const noexcept override { return capabilities_; }

    void barrier() override { (void)this->call_status([this] { return this->barrier_body(); }); }

    std::unique_ptr<communicator> split(int color, int key) override
    {
        return this->call_communicator(
            [this, color, key]
            {
                return this->split_body(color, key);
            });
    }

private:
    status send_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) override
    {
        return this->p2p_call(
            true, const_cast<void*>(data), count, type, destination, tag, std::make_shared<p2p_shared>());
    }

    status receive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) override
    {
        return this->p2p_call(false, data, count, type, source, tag, std::make_shared<p2p_shared>());
    }

    std::unique_ptr<request> isend_impl(
        const void* data, std::size_t count, scalar_type type, int destination, int tag) override
    {
        return this->p2p_post(
            true, const_cast<void*>(data), count, type, destination, tag);
    }

    std::unique_ptr<request> ireceive_impl(
        void* data, std::size_t count, scalar_type type, int source, int tag) override
    {
        return this->p2p_post(false, data, count, type, source, tag);
    }

    status broadcast_impl(void* data, std::size_t count, scalar_type type, int root) override
    {
        return this->call_status(
            [=, this]
            {
                return this->broadcast_body(data, count, type, root);
            });
    }

    std::unique_ptr<request> ibroadcast_impl(
        void* data, std::size_t count, scalar_type type, int root) override
    {
        return this->post_status(
            [=, this]
            {
                return this->broadcast_body(data, count, type, root);
            });
    }

    status reduce_impl(const void* input,
        void*                      output,
        std::size_t                count,
        scalar_type                type,
        reduction                  op,
        int                        root) override
    {
        return this->call_status(
            [=, this]
            {
                return this->reduce_body(input, output, count, type, op, root);
            });
    }

    std::unique_ptr<request> ireduce_impl(const void* input,
        void*                                         output,
        std::size_t                                   count,
        scalar_type                                   type,
        reduction                                     op,
        int                                           root) override
    {
        return this->post_status(
            [=, this]
            {
                return this->reduce_body(input, output, count, type, op, root);
            });
    }

    status gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->call_status(
            [=, this]
            {
                return this->gather_body(input, output, count, type, root);
            });
    }

    std::unique_ptr<request> igather_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->post_status(
            [=, this]
            {
                return this->gather_body(input, output, count, type, root);
            });
    }

    status all_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) override
    {
        return this->call_status(
            [=, this]
            {
                return this->all_gather_body(input, output, count, type);
            });
    }

    std::unique_ptr<request> iall_gather_impl(
        const void* input, void* output, std::size_t count, scalar_type type) override
    {
        return this->post_status(
            [=, this]
            {
                return this->all_gather_body(input, output, count, type);
            });
    }

    status scatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->call_status(
            [=, this]
            {
                return this->scatter_body(input, output, count, type, root);
            });
    }

    std::unique_ptr<request> iscatter_impl(
        const void* input, void* output, std::size_t count, scalar_type type, int root) override
    {
        return this->post_status(
            [=, this]
            {
                return this->scatter_body(input, output, count, type, root);
            });
    }

    status all_reduce_impl(const void* input,
        void*                          output,
        std::size_t                    count,
        scalar_type                    type,
        reduction                      op) override
    {
        return this->call_status(
            [=, this]
            {
                return this->all_reduce_body(input, output, count, type, op);
            });
    }

    std::unique_ptr<request> iall_reduce_impl(const void* input,
        void*                                             output,
        std::size_t                                       count,
        scalar_type                                       type,
        reduction                                         op) override
    {
        return this->post_status(
            [=, this]
            {
                return this->all_reduce_body(input, output, count, type, op);
            });
    }

    status reduce_scatter_impl(const void* input,
        void*                              output,
        std::size_t                        count,
        scalar_type                        type,
        reduction                          op) override
    {
        return this->call_status(
            [=, this]
            {
                return this->reduce_scatter_body(input, output, count, type, op);
            });
    }

    std::unique_ptr<request> ireduce_scatter_impl(const void* input,
        void*                                                 output,
        std::size_t                                           count,
        scalar_type                                           type,
        reduction                                             op) override
    {
        return this->post_status(
            [=, this]
            {
                return this->reduce_scatter_body(input, output, count, type, op);
            });
    }

    status all_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) override
    {
        return this->call_status(
            [=, this]
            {
                return this->all_to_all_body(input, output, chunk, type);
            });
    }

    std::unique_ptr<request> iall_to_all_impl(
        const void* input, void* output, std::size_t chunk, scalar_type type) override
    {
        return this->post_status(
            [=, this]
            {
                return this->all_to_all_body(input, output, chunk, type);
            });
    }

    std::unique_ptr<request> ibarrier_impl() override
    {
        return this->post_status([this] { return this->barrier_body(); });
    }

    status call_status(std::function<status()> body)
    {
        auto promise = std::make_shared<std::promise<status>>();
        auto future  = promise->get_future();
        mesh_->post(
            [body = std::move(body), promise]() mutable
            {
                try
                {
                    promise->set_value(body());
                }
                catch (...)
                {
                    promise->set_value(status::FAILURE);
                }
            });
        try
        {
            return future.get();
        }
        catch (...)
        {
            return status::FAILURE;
        }
    }

    std::unique_ptr<request> post_status(std::function<status()> body)
    {
        auto promise = std::make_shared<std::promise<status>>();
        auto future  = promise->get_future();
        mesh_->post(
            [body = std::move(body), promise]() mutable
            {
                try
                {
                    promise->set_value(body());
                }
                catch (...)
                {
                    promise->set_value(status::FAILURE);
                }
            });
        return std::make_unique<queued_request>(std::move(future));
    }

    std::unique_ptr<communicator> call_communicator(std::function<std::unique_ptr<communicator>()> body)
    {
        auto promise = std::make_shared<std::promise<std::unique_ptr<communicator>>>();
        auto future  = promise->get_future();
        mesh_->post(
            [body = std::move(body), promise]() mutable
            {
                try
                {
                    promise->set_value(body());
                }
                catch (...)
                {
                    promise->set_value(nullptr);
                }
            });
        try
        {
            return future.get();
        }
        catch (...)
        {
            return nullptr;
        }
    }

    status p2p_call(bool send, void* data, std::size_t count, scalar_type type, int peer, int tag,
        std::shared_ptr<p2p_shared> shared)
    {
        return this->call_status(
            [=, this]
            {
                return this->p2p_body(send, data, count, type, peer, tag, shared);
            });
    }

    std::unique_ptr<request> p2p_post(
        bool send, void* data, std::size_t count, scalar_type type, int peer, int tag)
    {
        auto shared  = std::make_shared<p2p_shared>();
        auto promise = std::make_shared<std::promise<status>>();
        auto future  = promise->get_future();
        mesh_->post(
            [=, this]() mutable
            {
                try
                {
                    promise->set_value(this->p2p_body(send, data, count, type, peer, tag, shared));
                }
                catch (...)
                {
                    promise->set_value(status::FAILURE);
                }
            });
        return std::unique_ptr<request>(new p2p_request(std::move(future), shared));
    }

    status p2p_body(bool send, void* data, std::size_t count, scalar_type type, int peer, int tag,
        const std::shared_ptr<p2p_shared>& shared)
    {
        if (peer < 0 || peer >= mesh_->size || tag < 0)
        {
            return status::FAILURE;
        }
        const std::size_t width = scalar_size_of(type);
        if (width == 0)
        {
            return status::UNSUPPORTED_OPERATION;
        }
        if (count == 0)
        {
            return status::SUCCESS;
        }
        {
            std::lock_guard<std::mutex> lock(shared->mu);
            if (shared->cancelled)
            {
                shared->finished = true;
                return status::FAILURE;
            }
            shared->is_send = send;
            shared->buffer  = mesh_->context->createUnboundBuffer(data, count * width);
            if (send)
            {
                shared->buffer->send(peer, static_cast<std::uint64_t>(tag));
            }
            else
            {
                shared->buffer->recv(peer, static_cast<std::uint64_t>(tag));
            }
        }
        bool completed = false;
        try
        {
            completed = send ? shared->buffer->waitSend() : shared->buffer->waitRecv();
        }
        catch (...)
        {
            completed = false;
        }
        std::lock_guard<std::mutex> lock(shared->mu);
        shared->finished = true;
        if (shared->cancelled || !completed)
        {
            return status::FAILURE;
        }
        return status::SUCCESS;
    }

    status broadcast_body(void* data, std::size_t count, scalar_type type, int root)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                gloo::BroadcastOptions options(mesh_->context);
                options.setOutput(static_cast<value_type*>(data), count);
                options.setRoot(root);
                options.setTag(mesh_->take_tag());
                gloo::broadcast(options);
                return status::SUCCESS;
            });
    }

    status reduce_body(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                if (!reduction_supported<value_type>(op))
                {
                    return status::UNSUPPORTED_OPERATION;
                }
                gloo::ReduceOptions options(mesh_->context);
                auto*               in  = static_cast<value_type*>(const_cast<void*>(input));
                auto*               out = static_cast<value_type*>(output);
                if (in != out)
                {
                    options.setInput(in, count);
                }
                options.setOutput(out, count);
                options.setRoot(root);
                options.setReduceFunction(reduce_function<value_type>(op));
                options.setTag(mesh_->take_tag());
                gloo::reduce(options);
                return status::SUCCESS;
            });
    }

    status all_reduce_body(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                if (!reduction_supported<value_type>(op))
                {
                    return status::UNSUPPORTED_OPERATION;
                }
                gloo::AllreduceOptions options(mesh_->context);
                auto*                  in  = static_cast<value_type*>(const_cast<void*>(input));
                auto*                  out = static_cast<value_type*>(output);
                if (in != out)
                {
                    options.setInput(in, count);
                }
                options.setOutput(out, count);
                options.setReduceFunction(reduce_function<value_type>(op));
                options.setTag(mesh_->take_tag());
                gloo::allreduce(options);
                return status::SUCCESS;
            });
    }

    status gather_body(
        const void* input, void* output, std::size_t count, scalar_type type, int root)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                gloo::GatherOptions options(mesh_->context);
                options.setInput(static_cast<value_type*>(const_cast<void*>(input)), count);
                if (mesh_->rank == root)
                {
                    options.setOutput(static_cast<value_type*>(output),
                        count * static_cast<std::size_t>(mesh_->size));
                }
                options.setRoot(root);
                options.setTag(mesh_->take_tag());
                gloo::gather(options);
                return status::SUCCESS;
            });
    }

    status all_gather_body(const void* input, void* output, std::size_t count, scalar_type type)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                gloo::AllgatherOptions options(mesh_->context);
                options.setInput(static_cast<value_type*>(const_cast<void*>(input)), count);
                options.setOutput(static_cast<value_type*>(output),
                    count * static_cast<std::size_t>(mesh_->size));
                options.setTag(mesh_->take_tag());
                gloo::allgather(options);
                return status::SUCCESS;
            });
    }

    status scatter_body(
        const void* input, void* output, std::size_t count, scalar_type type, int root)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                gloo::ScatterOptions options(mesh_->context);
                if (mesh_->rank == root)
                {
                    std::vector<value_type*> parts(static_cast<std::size_t>(mesh_->size));
                    auto* source = static_cast<value_type*>(const_cast<void*>(input));
                    for (int index = 0; index < mesh_->size; ++index)
                    {
                        parts[static_cast<std::size_t>(index)] =
                            source + static_cast<std::size_t>(index) * count;
                    }
                    options.setInputs(parts, count);
                }
                options.setOutput(static_cast<value_type*>(output), count);
                options.setRoot(root);
                options.setTag(mesh_->take_tag());
                gloo::scatter(options);
                return status::SUCCESS;
            });
    }

    status all_to_all_body(const void* input, void* output, std::size_t chunk, scalar_type type)
    {
        return with_scalar(type,
            [&](auto identity) -> status
            {
                using value_type = typename decltype(identity)::type;
                const std::size_t total = chunk * static_cast<std::size_t>(mesh_->size);
                gloo::AlltoallOptions options(mesh_->context);
                options.setInput(static_cast<value_type*>(const_cast<void*>(input)), total);
                options.setOutput(static_cast<value_type*>(output), total);
                options.setTag(mesh_->take_tag());
                gloo::alltoall(options);
                return status::SUCCESS;
            });
    }

    status reduce_scatter_body(
        const void* input, void* output, std::size_t count, scalar_type type, reduction op)
    {
        const std::size_t width = scalar_size_of(type);
        if (width == 0)
        {
            return status::UNSUPPORTED_OPERATION;
        }
        const std::size_t total = count * static_cast<std::size_t>(mesh_->size);
        std::vector<std::uint8_t> reduced(total * width);
        const status              reduced_status =
            this->all_reduce_body(input, reduced.data(), total, type, op);
        if (reduced_status != status::SUCCESS)
        {
            return reduced_status;
        }
        const std::size_t offset = static_cast<std::size_t>(mesh_->rank) * count * width;
        std::memcpy(output, reduced.data() + offset, count * width);
        return status::SUCCESS;
    }

    status barrier_body()
    {
        gloo::BarrierOptions options(mesh_->context);
        options.setTag(mesh_->take_tag());
        gloo::barrier(options);
        return status::SUCCESS;
    }

    std::unique_ptr<communicator> split_body(int color, int key)
    {
        const int         world = mesh_->size;
        std::vector<int>  packed(static_cast<std::size_t>(world) * 3);
        const int         mine[3] = {color, key, mesh_->rank};
        const status      gathered =
            this->all_gather_body(mine, packed.data(), 3, scalar_type::INT);
        const std::uint32_t sequence = mesh_->split_seq++;
        if (gathered != status::SUCCESS || color < 0)
        {
            return nullptr;
        }

        struct member
        {
            int key;
            int rank;
        };
        std::vector<member> group;
        for (int index = 0; index < world; ++index)
        {
            const std::size_t base = static_cast<std::size_t>(index) * 3;
            if (packed[base] != color)
            {
                continue;
            }
            group.push_back(member{packed[base + 1], packed[base + 2]});
        }
        std::sort(group.begin(),
            group.end(),
            [](member left, member right)
            {
                if (left.key != right.key)
                {
                    return left.key < right.key;
                }
                return left.rank < right.rank;
            });
        const auto found = std::find_if(group.begin(),
            group.end(),
            [this](const member& item) { return item.rank == mesh_->rank; });
        if (found == group.end())
        {
            return nullptr;
        }
        const int new_rank = static_cast<int>(std::distance(group.begin(), found));

        auto child          = std::make_shared<session>();
        child->device       = mesh_->device;
        child->backing      = mesh_->backing;
        child->prefix       = mesh_->prefix + "s" + std::to_string(sequence) + "c" + std::to_string(color) + "/";
        child->rank         = new_rank;
        child->size         = static_cast<int>(group.size());
        child->context      = std::make_shared<gloo::rendezvous::Context>(child->rank, child->size);
        auto bridge         = std::make_shared<store_bridge>(child->backing, child->prefix);
        child->context->connectFullMesh(bridge, child->device);
        child->context->setTimeout(std::chrono::hours(1));
        return std::make_unique<gloo_communicator>(std::move(child), capabilities_);
    }

    std::shared_ptr<session> mesh_;
    capabilities             capabilities_{};
};

std::shared_ptr<session> connect_mesh(
    std::shared_ptr<store> rendezvous, int rank, int size, const std::string& hostname, const std::string& prefix)
{
    if (!rendezvous || rank < 0 || size < 1 || rank >= size)
    {
        throw std::runtime_error("gloo_runtime rank, size, or store is invalid");
    }
    gloo::transport::uv::attr attribute;
    if (!hostname.empty())
    {
        attribute.hostname = hostname;
    }
    auto mesh     = std::make_shared<session>();
    mesh->device  = gloo::transport::uv::CreateDevice(attribute);
    mesh->backing = std::move(rendezvous);
    mesh->prefix  = prefix;
    mesh->rank    = rank;
    mesh->size    = size;
    mesh->context = std::make_shared<gloo::rendezvous::Context>(rank, size);
    auto bridge   = std::make_shared<store_bridge>(mesh->backing, mesh->prefix);
    mesh->context->connectFullMesh(bridge, mesh->device);
    mesh->context->setTimeout(std::chrono::hours(1));
    return mesh;
}

}  // namespace

std::unique_ptr<gloo_runtime> gloo_runtime::create(
    std::shared_ptr<store> rendezvous, int rank, int size, const std::string& hostname)
{
    try
    {
        auto mesh = connect_mesh(std::move(rendezvous), rank, size, hostname, "gloo/world/");
        capabilities caps;
        caps.point_to_point            = true;
        caps.non_blocking              = true;
        caps.tagged_messages           = true;
        caps.collectives               = true;
        caps.non_blocking_collectives  = true;
        caps.reduce_scatter_all_to_all = true;
        caps.subgroups                 = true;
        caps.device_memory             = false;
        auto runtime                   = std::unique_ptr<gloo_runtime>(new gloo_runtime());
        runtime->world_                = std::make_unique<gloo_communicator>(std::move(mesh), caps);
        return runtime;
    }
    catch (const std::exception& error)
    {
        throw std::runtime_error(std::string("gloo_runtime::create failed: ") + error.what());
    }
}

gloo_runtime::~gloo_runtime() = default;

communicator& gloo_runtime::world() { return *world_; }

}  // namespace parallel_communicator
