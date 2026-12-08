// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   store.h
 * @brief  Key-value rendezvous abstraction, in the spirit of c10d's Store.
 *
 * A store is how processes find each other and agree on ranks before any
 * communicator exists: one rank hosts the store, the others connect, and
 * each learns its rank with add(). Keeping rendezvous separate from the
 * communication backends means no backend needs its own handshake — and no
 * process ever has to guess whether it is rank 0.
 *
 * Keys are strings; values are byte strings. Implementations: local_store
 * (single process) and tcp_store (TCP rendezvous).
 *
 * Original work; c10d was a design reference only. See NOTICE.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_STORE_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_STORE_H

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

class PARALLEL_COMMUNICATOR_API store
{
public:
    virtual ~store() = default;

    /**
     * Sets key to value, replacing any previous value.
     */
    virtual void set(const std::string& key, const std::vector<std::uint8_t>& value) = 0;

    /**
     * Returns the value of key, blocking until the key exists.
     */
    virtual std::vector<std::uint8_t> get(const std::string& key) = 0;

    /**
     * Atomically adds delta to the integer at key (missing keys start at 0)
     * and returns the new value. This is the rank counter: the first caller
     * to add(key, 1) learns it is rank 0, the next rank 1, and so on.
     */
    virtual std::int64_t add(const std::string& key, std::int64_t delta) = 0;

    /**
     * Returns true when every key exists.
     */
    virtual bool check(const std::vector<std::string>& keys) = 0;

    /**
     * Blocks until every key exists or the timeout elapses. Returns true
     * when every key exists, false on timeout.
     */
    virtual bool wait(const std::vector<std::string>& keys, std::chrono::milliseconds timeout) = 0;

protected:
    store()                        = default;
    store(const store&)            = delete;
    store& operator=(const store&) = delete;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_STORE_H
