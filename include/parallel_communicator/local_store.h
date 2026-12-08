// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   local_store.h
 * @brief  Single-process in-memory store.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_STORE_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_STORE_H

#include "store.h"

#include <condition_variable>
#include <map>
#include <mutex>

#define PARALLEL_COMMUNICATOR_LIBRARY_API
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API

namespace parallel_communicator
{

/**
 * In-memory store for one process. Thread-safe; get() and wait() block on
 * a condition variable. This is the rendezvous used when the whole group
 * lives in one process — and the reference semantics for tcp_store.
 */
class PARALLEL_COMMUNICATOR_API local_store final : public store
{
public:
    local_store() = default;

    void set(const std::string& key, const std::vector<std::uint8_t>& value) override;
    std::vector<std::uint8_t> get(const std::string& key) override;
    std::int64_t              add(const std::string& key, std::int64_t delta) override;
    bool                      check(const std::vector<std::string>& keys) override;
    bool wait(const std::vector<std::string>& keys, std::chrono::milliseconds timeout) override;

private:
    std::mutex                                       mutex_;
    std::condition_variable                          changed_;
    std::map<std::string, std::vector<std::uint8_t>> values_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_LOCAL_STORE_H
