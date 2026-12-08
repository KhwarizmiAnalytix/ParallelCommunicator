// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   tcp_store.h
 * @brief  TCP rendezvous store, in the spirit of c10d's TCPStore.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TCP_STORE_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TCP_STORE_H

#include "store.h"

#include <memory>
#include <string>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * Key-value rendezvous over TCP. One process hosts the store with
 * create_server(); the others attach with create_client(). The host is
 * rank 0 by convention; every other process learns its rank from
 * add("...rank counter...", 1). Rank identity therefore comes from the
 * store, not from which side called listen().
 *
 * The server answers requests on a background thread; the client opens one
 * short-lived connection per request. get() polls the server and has no
 * timeout (use wait() for bounded waits). This is a rendezvous channel,
 * not a data path: payloads belong to communicators.
 */
class PARALLEL_COMMUNICATOR_API tcp_store final : public store
{
public:
    /**
     * Hosts a store on the given port; port 0 picks an ephemeral port,
     * readable with port(). Returns nullptr on failure.
     */
    static std::unique_ptr<tcp_store> create_server(int port);

    /**
     * Attaches to a store hosted at host:port. Returns nullptr on failure.
     */
    static std::unique_ptr<tcp_store> create_client(const char* host, int port);

    ~tcp_store() override;

    tcp_store(const tcp_store&)            = delete;
    tcp_store& operator=(const tcp_store&) = delete;

    bool is_server() const;

    /**
     * The bound port on a server, the connected port on a client.
     */
    int port() const;

    void set(const std::string& key, const std::vector<std::uint8_t>& value) override;
    std::vector<std::uint8_t> get(const std::string& key) override;
    std::int64_t              add(const std::string& key, std::int64_t delta) override;
    bool                      check(const std::vector<std::string>& keys) override;
    bool wait(const std::vector<std::string>& keys, std::chrono::milliseconds timeout) override;

private:
    tcp_store() = default;

    // Sockets and the server thread stay out of the public header.
    struct state;
    std::unique_ptr<state> state_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_TCP_STORE_H
