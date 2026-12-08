// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

/**
 * @file   gloo_runtime.h
 * @brief  RAII runtime for the Gloo TCP backend.
 *
 * Original work. Gloo (https://github.com/facebookincubator/gloo, BSD) is
 * linked, not copied. c10d's ProcessGroupGloo was a design reference only.
 * See NOTICE.
 */

#ifndef PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_GLOO_GLOO_RUNTIME_H
#define PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_GLOO_GLOO_RUNTIME_H

#include "runtime.h"
#include "store.h"

#include <memory>
#include <string>

#define PARALLEL_COMMUNICATOR_LIBRARY_API_GLOO
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_API_GLOO

namespace parallel_communicator
{

class communicator;

/**
 * RAII runtime for the Gloo backend over its TCP transport. create()
 * builds a full mesh through rendezvous: every rank passes the same
 * store, its rank, and the group size. hostname is the address Gloo
 * binds and advertises; an empty string lets Gloo pick an interface,
 * and "127.0.0.1" keeps a single-machine mesh on loopback.
 *
 * The store outlives the mesh. Rank and size are assigned by the
 * caller (tcp_store::add is the usual source). Destruction drains
 * queued work and disconnects the mesh. One outstanding collective
 * queue is shared by world() and by communicators returned from
 * split(); destroy those subgroups before the runtime.
 *
 * create() throws std::runtime_error when the mesh cannot be formed.
 */
class PARALLEL_COMMUNICATOR_API gloo_runtime final : public runtime
{
public:
    static std::unique_ptr<gloo_runtime> create(
        std::shared_ptr<store> rendezvous, int rank, int size, const std::string& hostname = {});

    ~gloo_runtime() override;

    gloo_runtime(const gloo_runtime&)            = delete;
    gloo_runtime& operator=(const gloo_runtime&) = delete;

    communicator& world() override;
    backend       get_backend() const noexcept override { return backend::GLOO; }

private:
    gloo_runtime() = default;

    std::unique_ptr<communicator> world_;
};

}  // namespace parallel_communicator

#endif  // PARALLEL_COMMUNICATOR_PARALLEL_COMMUNICATOR_GLOO_GLOO_RUNTIME_H
