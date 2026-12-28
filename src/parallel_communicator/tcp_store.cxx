// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tcp_store.h"

#include "macros.h"
#include "system_client_socket.h"
#include "system_server_socket.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <numeric>
#include <stdexcept>
#include <thread>
#include <vector>

#ifndef SOCKET_FAKE_API
#if defined(_WIN32) && !defined(__CYGWIN__)
#include <winsock2.h>
#else
#include <sys/socket.h>
#endif
#endif

namespace parallel_communicator
{

namespace
{

// Wire protocol, one request per connection. Integers are big-endian.
//   request:  [op u8][key length u32][key][payload]
//   SET payload: [value length u32][bytes]      -> response [status u8]
//   GET:                                        -> response [status u8][value length u32][bytes]
//   ADD payload: [delta i64]                    -> response [status u8][value i64]
//   HAS:                                        -> response [status u8][present u8]
// status is 0 on success, 1 when the key is missing, 2 on error.
constexpr std::uint8_t kOpSet       = 1;
constexpr std::uint8_t kOpGet       = 2;
constexpr std::uint8_t kOpAdd       = 3;
constexpr std::uint8_t kOpHas       = 4;
constexpr std::uint8_t kStatusOk    = 0;
constexpr std::uint8_t kStatusNoKey = 1;

constexpr std::size_t   kMaxKeyLength   = 1U << 20U;
constexpr std::size_t   kMaxValueLength = 1U << 30U;
constexpr std::uint32_t kServePollMsec  = 50;

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value)
{
    out.push_back(static_cast<std::uint8_t>((value >> 24U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 16U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    out.push_back(static_cast<std::uint8_t>(value & 0xFFU));
}

void put_i64(std::vector<std::uint8_t>& out, std::int64_t value)
{
    put_u32(
        out, static_cast<std::uint32_t>((static_cast<std::uint64_t>(value) >> 32U) & 0xFFFFFFFFU));
    put_u32(out, static_cast<std::uint32_t>(static_cast<std::uint64_t>(value) & 0xFFFFFFFF));
}

bool send_all(system_socket* socket, const std::uint8_t* data, std::size_t length)
{
    return socket->Send(data, static_cast<int>(length)) == 1;
}

bool recv_all(system_socket* socket, std::uint8_t* data, std::size_t length)
{
    // A zero-length read is success. system_socket::Receive treats a 0-byte
    // recv as a peer shutdown, which would reject an empty store value.
    if (length == 0)
    {
        return true;
    }
    return socket->Receive(data, static_cast<int>(length), 1) == static_cast<int>(length);
}

bool recv_u32(system_socket* socket, std::uint32_t& value)
{
    std::uint8_t bytes[4];
    if (!recv_all(socket, bytes, sizeof(bytes)))
    {
        return false;
    }
    value = static_cast<std::uint32_t>(bytes[0]) << 24U |
            static_cast<std::uint32_t>(bytes[1]) << 16U |
            static_cast<std::uint32_t>(bytes[2]) << 8U | static_cast<std::uint32_t>(bytes[3]);
    return true;
}

}  // namespace

struct tcp_store::state
{
    bool        is_server = false;
    int         port      = 0;
    std::string host;

    // Server side.
    system_server_socket*                            listener = nullptr;
    std::thread                                      thread;
    std::atomic<bool>                                stop{false};
    std::mutex                                       mutex;
    std::condition_variable                          changed;
    std::map<std::string, std::vector<std::uint8_t>> values;
};

std::unique_ptr<tcp_store> tcp_store::create_server(int port)
{
    std::unique_ptr<tcp_store> store(new tcp_store());
    store->state_.reset(new tcp_store::state());
    state& s    = *store->state_;
    s.is_server = true;
    s.listener  = system_server_socket::New();
    if (s.listener->CreateServer(port) != 0)
    {
        s.listener->Delete();
        return nullptr;
    }
    s.port = s.listener->GetServerPort();
#ifndef SOCKET_FAKE_API
    // The shared listener uses a backlog of one. Several ranks exchange
    // addresses at once, and the extra handshakes are reset.
    if (::listen(s.listener->GetSocketDescriptor(), SOMAXCONN) != 0)
    {
        s.listener->Delete();
        s.listener = nullptr;
        return nullptr;
    }
#endif

    s.thread = std::thread(
        [&s]
        {
            while (!s.stop.load())
            {
                system_client_socket* client = nullptr;
                try
                {
                    client = s.listener->WaitForConnection(kServePollMsec);
                }
                catch (const std::exception&)
                {
                    continue;
                }
                if (client == nullptr)
                {
                    continue;
                }
                // Serve one request; the client closes after the response.
                std::uint8_t  op     = 0;
                std::uint32_t keylen = 0;
                bool          ok =
                    recv_all(client, &op, 1) && recv_u32(client, keylen) && keylen <= kMaxKeyLength;
                std::string key;
                if (ok)
                {
                    key.resize(keylen);
                    ok = recv_all(client, reinterpret_cast<std::uint8_t*>(key.data()), keylen);
                }
                if (ok)
                {
                    std::uint8_t status = kStatusOk;
                    if (op == kOpSet)
                    {
                        std::uint32_t vallen = 0;
                        ok = recv_u32(client, vallen) && vallen <= kMaxValueLength;
                        std::vector<std::uint8_t> value;
                        if (ok)
                        {
                            value.resize(vallen);
                            ok = recv_all(client, value.data(), vallen);
                        }
                        if (ok)
                        {
                            {
                                std::lock_guard<std::mutex> lock(s.mutex);
                                s.values[key] = value;
                            }
                            s.changed.notify_all();
                            ok = send_all(client, &status, 1);
                        }
                    }
                    else if (op == kOpGet)
                    {
                        std::vector<std::uint8_t> value;
                        {
                            std::lock_guard<std::mutex> lock(s.mutex);
                            auto                        it = s.values.find(key);
                            if (it == s.values.end())
                            {
                                status = kStatusNoKey;
                            }
                            else
                            {
                                value = it->second;
                            }
                        }
                        std::vector<std::uint8_t> response;
                        response.push_back(status);
                        if (status == kStatusOk)
                        {
                            put_u32(response, static_cast<std::uint32_t>(value.size()));
                            response.insert(response.end(), value.begin(), value.end());
                        }
                        ok = send_all(client, response.data(), response.size());
                    }
                    else if (op == kOpAdd)
                    {
                        std::uint8_t delta_bytes[8];
                        ok = recv_all(client, delta_bytes, sizeof(delta_bytes));
                        std::uint64_t delta_bits = 0;
                        std::int64_t  next       = 0;
                        if (ok)
                        {
                            for (int i = 0; i < 8; ++i)
                            {
                                delta_bits = (delta_bits << 8U) | std::uint64_t{delta_bytes[i]};
                            }
                            auto const delta = static_cast<std::int64_t>(delta_bits);
                            {
                                std::lock_guard<std::mutex> lock(s.mutex);
                                std::int64_t                current = 0;
                                auto                        it      = s.values.find(key);
                                if (it != s.values.end() &&
                                    it->second.size() == sizeof(std::int64_t))
                                {
                                    std::memcpy(&current, it->second.data(), sizeof(std::int64_t));
                                }
                                next = current + delta;
                                std::vector<std::uint8_t> bytes(sizeof(std::int64_t));
                                std::memcpy(bytes.data(), &next, sizeof(std::int64_t));
                                s.values[key] = bytes;
                            }
                            s.changed.notify_all();
                            std::vector<std::uint8_t> response;
                            response.push_back(status);
                            put_i64(response, next);
                            ok = send_all(client, response.data(), response.size());
                        }
                    }
                    else if (op == kOpHas)
                    {
                        std::uint8_t present = 0;
                        {
                            std::lock_guard<std::mutex> lock(s.mutex);
                            present = (s.values.find(key) != s.values.end()) ? 1 : 0;
                        }
                        std::uint8_t response[2] = {status, present};
                        ok                       = send_all(client, response, sizeof(response));
                    }
                    else
                    {
                        ok = false;
                    }
                }
                (void)ok;
                client->Delete();
            }
        });
    return store;
}

std::unique_ptr<tcp_store> tcp_store::create_client(const char* host, int port)
{
    std::unique_ptr<tcp_store> store(new tcp_store());
    store->state_.reset(new tcp_store::state());
    state& s    = *store->state_;
    s.is_server = false;
    s.port      = port;
    s.host      = host;

    // Fail fast when the server is not there.
    std::shared_ptr<system_client_socket> probe(
        system_client_socket::New(), detail::release<system_client_socket>);
    if (probe->ConnectToServer(s.host.c_str(), s.port) != 0)
    {
        return nullptr;
    }
    return store;
}

tcp_store::~tcp_store()
{
    if (state_ && state_->is_server)
    {
        state_->stop.store(true);
        if (state_->thread.joinable())
        {
            state_->thread.join();
        }
        if (state_->listener != nullptr)
        {
            state_->listener->Delete();
        }
    }
}

bool tcp_store::is_server() const
{
    return state_->is_server;
}

int tcp_store::port() const
{
    return state_->port;
}

namespace
{

// One round trip to the server. Throws std::runtime_error on a transport
// failure: a store that cannot be reached cannot rendezvous the group.
std::vector<std::uint8_t> roundtrip(
    const std::string& host, int port, const std::vector<std::uint8_t>& request)
{
    std::shared_ptr<system_client_socket> client(
        system_client_socket::New(), detail::release<system_client_socket>);
    if (client->ConnectToServer(host.c_str(), port) != 0)
    {
        MACRO_THROW("tcp_store: cannot connect to the server");
    }
    if (!send_all(client.get(), request.data(), request.size()))
    {
        MACRO_THROW("tcp_store: request send failed");
    }

    std::uint8_t status = 0;
    if (!recv_all(client.get(), &status, 1))
    {
        MACRO_THROW("tcp_store: response receive failed");
    }
    std::vector<std::uint8_t> response;
    response.push_back(status);
    const std::uint8_t op = request[0];
    if (op == kOpGet)
    {
        if (status == kStatusOk)
        {
            std::uint32_t vallen = 0;
            if (!recv_u32(client.get(), vallen) || vallen > kMaxValueLength)
            {
                MACRO_THROW("tcp_store: malformed get response");
            }
            response.resize(1 + vallen);
            if (!recv_all(client.get(), response.data() + 1, vallen))
            {
                MACRO_THROW("tcp_store: malformed get response");
            }
        }
    }
    else if (op == kOpAdd)
    {
        std::uint8_t value[8];
        if (!recv_all(client.get(), value, sizeof(value)))
        {
            MACRO_THROW("tcp_store: malformed add response");
        }
        response.insert(response.end(), value, value + sizeof(value));
    }
    else if (op == kOpHas)
    {
        std::uint8_t present = 0;
        if (!recv_all(client.get(), &present, 1))
        {
            MACRO_THROW("tcp_store: malformed has response");
        }
        response.push_back(present);
    }
    return response;
}

// SET and HAS are idempotent, so a reset handshake can be repeated.
// ADD must not be repeated: the server may already have applied it.
std::vector<std::uint8_t> roundtrip_retry(
    const std::string& host, int port, const std::vector<std::uint8_t>& request)
{
    constexpr int kAttempts = 8;
    for (int attempt = 0;; ++attempt)
    {
        try
        {
            return roundtrip(host, port, request);
        }
        catch (const std::exception&)
        {
            if (attempt + 1 >= kAttempts)
            {
                throw;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    }
}

}  // namespace

void tcp_store::set(const std::string& key, const std::vector<std::uint8_t>& value)
{
    if (state_->is_server)
    {
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            state_->values[key] = value;
        }
        state_->changed.notify_all();
        return;
    }
    std::vector<std::uint8_t> request;
    request.push_back(kOpSet);
    put_u32(request, static_cast<std::uint32_t>(key.size()));
    request.insert(request.end(), key.begin(), key.end());
    put_u32(request, static_cast<std::uint32_t>(value.size()));
    request.insert(request.end(), value.begin(), value.end());
    roundtrip_retry(state_->host, state_->port, request);
}

std::vector<std::uint8_t> tcp_store::get(const std::string& key)
{
    if (state_->is_server)
    {
        std::unique_lock<std::mutex> lock(state_->mutex);
        state_->changed.wait(
            lock, [&] { return state_->values.find(key) != state_->values.end(); });
        return state_->values[key];
    }
    std::vector<std::uint8_t> request;
    request.push_back(kOpGet);
    put_u32(request, static_cast<std::uint32_t>(key.size()));
    request.insert(request.end(), key.begin(), key.end());
    for (;;)
    {
        try
        {
            std::vector<std::uint8_t> response = roundtrip(state_->host, state_->port, request);
            if (response[0] == kStatusOk)
            {
                response.erase(response.begin());
                return response;
            }
            // Key not present yet: back off and retry. get() blocks until
            // the key exists.
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        catch (const std::exception&)
        {
            // The server may not be up yet: back off and retry.
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }
}

std::int64_t tcp_store::add(const std::string& key, std::int64_t delta)
{
    if (state_->is_server)
    {
        std::int64_t next = 0;
        {
            std::lock_guard<std::mutex> lock(state_->mutex);
            std::int64_t                current = 0;
            auto                        it      = state_->values.find(key);
            if (it != state_->values.end() && it->second.size() == sizeof(std::int64_t))
            {
                std::memcpy(&current, it->second.data(), sizeof(std::int64_t));
            }
            next = current + delta;
            std::vector<std::uint8_t> bytes(sizeof(std::int64_t));
            std::memcpy(bytes.data(), &next, sizeof(std::int64_t));
            state_->values[key] = bytes;
        }
        state_->changed.notify_all();
        return next;
    }
    std::vector<std::uint8_t> request;
    request.push_back(kOpAdd);
    put_u32(request, static_cast<std::uint32_t>(key.size()));
    request.insert(request.end(), key.begin(), key.end());
    put_i64(request, delta);
    std::vector<std::uint8_t> response = roundtrip(state_->host, state_->port, request);
    const std::uint64_t       next     = std::accumulate(response.begin() + 1,
        response.begin() + 9,
        std::uint64_t{0},
        [](std::uint64_t value, std::uint8_t byte) { return (value << 8U) | std::uint64_t{byte}; });
    return static_cast<std::int64_t>(next);
}

bool tcp_store::check(const std::vector<std::string>& keys)
{
    if (state_->is_server)
    {
        std::lock_guard<std::mutex> lock(state_->mutex);
        return std::all_of(keys.begin(),
            keys.end(),
            [&](const std::string& key)
            { return state_->values.find(key) != state_->values.end(); });
    }
    return std::all_of(keys.begin(),
        keys.end(),
        [&](const std::string& key)
        {
            std::vector<std::uint8_t> request;
            request.push_back(kOpHas);
            put_u32(request, static_cast<std::uint32_t>(key.size()));
            request.insert(request.end(), key.begin(), key.end());
            std::vector<std::uint8_t> response =
                roundtrip_retry(state_->host, state_->port, request);
            return response.size() >= 2 && response[1] != 0;
        });
}

bool tcp_store::wait(const std::vector<std::string>& keys, std::chrono::milliseconds timeout)
{
    if (state_->is_server)
    {
        std::unique_lock<std::mutex> lock(state_->mutex);
        return state_->changed.wait_for(lock,
            timeout,
            [&]
            {
                return std::all_of(keys.begin(),
                    keys.end(),
                    [&](const std::string& key)
                    { return state_->values.find(key) != state_->values.end(); });
            });
    }
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!this->check(keys))
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return true;
}

}  // namespace parallel_communicator
