#include "mpi/mpi_facade_communicator.h"

#include <mpi.h>

#include "base_object.h"
#include "macros.h"
#include "mpi_communicator.h"
#include "mpi_controller.h"
#include "mpi_handles.h"
#include "parallel_communicator.h"

#include <climits>
#include <cstdint>
#include <memory>

namespace parallel_communicator
{

namespace
{

// The typed API bridges to the legacy entry points with static_cast. These
// assertions pin the enum values to the legacy constants they stand for.
static_assert(static_cast<int>(scalar_type::INT) == SCALAR_INT);
static_assert(static_cast<int>(scalar_type::UNSIGNED_INT) == SCALAR_UNSIGNED_INT);
static_assert(static_cast<int>(scalar_type::SHORT) == SCALAR_SHORT);
static_assert(static_cast<int>(scalar_type::UNSIGNED_SHORT) == SCALAR_UNSIGNED_SHORT);
static_assert(static_cast<int>(scalar_type::LONG) == SCALAR_LONG);
static_assert(static_cast<int>(scalar_type::UNSIGNED_LONG) == SCALAR_UNSIGNED_LONG);
static_assert(static_cast<int>(scalar_type::CHAR) == SCALAR_CHAR);
static_assert(static_cast<int>(scalar_type::SIGNED_CHAR) == SCALAR_SIGNED_CHAR);
static_assert(static_cast<int>(scalar_type::UNSIGNED_CHAR) == SCALAR_UNSIGNED_CHAR);
static_assert(static_cast<int>(scalar_type::FLOAT) == SCALAR_FLOAT);
static_assert(static_cast<int>(scalar_type::DOUBLE) == SCALAR_DOUBLE);
static_assert(static_cast<int>(scalar_type::LONG_LONG) == SCALAR_LONG_LONG);
static_assert(static_cast<int>(scalar_type::UNSIGNED_LONG_LONG) == SCALAR_UNSIGNED_LONG_LONG);

static_assert(static_cast<int>(reduction::MAX) == parallel_communicator::MAX_OP);
static_assert(static_cast<int>(reduction::MIN) == parallel_communicator::MIN_OP);
static_assert(static_cast<int>(reduction::SUM) == parallel_communicator::SUM_OP);
static_assert(static_cast<int>(reduction::PRODUCT) == parallel_communicator::PRODUCT_OP);
static_assert(static_cast<int>(reduction::LOGICAL_AND) == parallel_communicator::LOGICAL_AND_OP);
static_assert(static_cast<int>(reduction::BITWISE_AND) == parallel_communicator::BITWISE_AND_OP);
static_assert(static_cast<int>(reduction::LOGICAL_OR) == parallel_communicator::LOGICAL_OR_OP);
static_assert(static_cast<int>(reduction::BITWISE_OR) == parallel_communicator::BITWISE_OR_OP);
static_assert(static_cast<int>(reduction::LOGICAL_XOR) == parallel_communicator::LOGICAL_XOR_OP);
static_assert(static_cast<int>(reduction::BITWISE_XOR) == parallel_communicator::BITWISE_XOR_OP);

status from_legacy(int result)
{
    return (result == 1) ? status::SUCCESS : status::FAILURE;
}

/**
 * Maps the typed scalar tag to the MPI datatype used by the native
 * non-blocking collectives. Returns false for types without a mapping.
 */
bool to_mpi_datatype(scalar_type type, MPI_Datatype& out)
{
    switch (type)
    {
    case scalar_type::INT:
        out = MPI_INT;
        return true;
    case scalar_type::UNSIGNED_INT:
        out = MPI_UNSIGNED;
        return true;
    case scalar_type::SHORT:
        out = MPI_SHORT;
        return true;
    case scalar_type::UNSIGNED_SHORT:
        out = MPI_UNSIGNED_SHORT;
        return true;
    case scalar_type::LONG:
        out = MPI_LONG;
        return true;
    case scalar_type::UNSIGNED_LONG:
        out = MPI_UNSIGNED_LONG;
        return true;
    case scalar_type::CHAR:
        out = MPI_CHAR;
        return true;
    case scalar_type::SIGNED_CHAR:
        out = MPI_SIGNED_CHAR;
        return true;
    case scalar_type::UNSIGNED_CHAR:
        out = MPI_UNSIGNED_CHAR;
        return true;
    case scalar_type::FLOAT:
        out = MPI_FLOAT;
        return true;
    case scalar_type::DOUBLE:
        out = MPI_DOUBLE;
        return true;
    case scalar_type::LONG_LONG:
        out = MPI_LONG_LONG;
        return true;
    case scalar_type::UNSIGNED_LONG_LONG:
        out = MPI_UNSIGNED_LONG_LONG;
        return true;
    default:
        return false;
    }
}

MPI_Op to_mpi_op(reduction op)
{
    switch (op)
    {
    case reduction::MAX:
        return MPI_MAX;
    case reduction::MIN:
        return MPI_MIN;
    case reduction::SUM:
        return MPI_SUM;
    case reduction::PRODUCT:
        return MPI_PROD;
    case reduction::LOGICAL_AND:
        return MPI_LAND;
    case reduction::BITWISE_AND:
        return MPI_BAND;
    case reduction::LOGICAL_OR:
        return MPI_LOR;
    case reduction::BITWISE_OR:
        return MPI_BOR;
    case reduction::LOGICAL_XOR:
        return MPI_LXOR;
    case reduction::BITWISE_XOR:
        return MPI_BXOR;
    }
    return MPI_OP_NULL;
}

/**
 * Request wrapping the legacy mpi_communicator::Request returned by the
 * NoBlock methods.
 */
class mpi_request final : public request
{
public:
    explicit mpi_request(const mpi_communicator::Request& req) : req_(req) {}

    bool test() override
    {
        if (cancelled_)
        {
            return true;
        }
        return req_.Test() != 0;
    }

    status wait() override
    {
        if (cancelled_)
        {
            return status::FAILURE;
        }
        req_.Wait();
        return status::SUCCESS;
    }

    status cancel() override
    {
        if (cancelled_)
        {
            return status::FAILURE;
        }
        // The legacy Cancel also frees the MPI request handle, so wait()
        // and test() must not touch it afterwards.
        req_.Cancel();
        cancelled_ = true;
        return status::SUCCESS;
    }

private:
    mpi_communicator::Request req_;
    bool                      cancelled_ = false;
};

/**
 * Request wrapping a raw MPI_Request from a native non-blocking collective.
 */
class mpi_collective_request final : public request
{
public:
    explicit mpi_collective_request(MPI_Request req) : req_(req) {}

    bool test() override
    {
        if (cancelled_)
        {
            return true;
        }
        int flag = 0;
        MPI_Test(&req_, &flag, MPI_STATUS_IGNORE);
        return flag != 0;
    }

    status wait() override
    {
        if (cancelled_)
        {
            return status::FAILURE;
        }
        return MPI_Wait(&req_, MPI_STATUS_IGNORE) == MPI_SUCCESS ? status::SUCCESS
                                                                 : status::FAILURE;
    }

    status cancel() override
    {
        if (cancelled_)
        {
            return status::FAILURE;
        }
        MPI_Cancel(&req_);
        MPI_Request_free(&req_);
        cancelled_ = true;
        return status::SUCCESS;
    }

private:
    MPI_Request req_;
    bool        cancelled_ = false;
};

}  // namespace

mpi_facade_communicator::mpi_facade_communicator(
    parallel_communicator* legacy, mpi_controller* controller)
    : legacy_(legacy), mpi_(dynamic_cast<mpi_communicator*>(legacy)), controller_(controller)
{
    capabilities_.point_to_point            = true;
    capabilities_.non_blocking              = (mpi_ != nullptr);
    capabilities_.tagged_messages           = true;
    capabilities_.collectives               = true;
    capabilities_.non_blocking_collectives  = (mpi_ != nullptr);
    capabilities_.reduce_scatter_all_to_all = (mpi_ != nullptr);
    capabilities_.subgroups                 = (controller_ != nullptr);
    capabilities_.device_memory             = false;
}

namespace
{

MPI_Comm comm_of(mpi_communicator* comm)
{
    return *(comm->GetMPIComm()->GetHandle());
}

std::unique_ptr<request> post_collective(int err, MPI_Request req)
{
    if (err != MPI_SUCCESS)
    {
        return make_immediate_request(status::FAILURE);
    }
    return std::make_unique<mpi_collective_request>(req);
}

}  // namespace

std::unique_ptr<mpi_facade_communicator> mpi_facade_communicator::create_owning(
    mpi_controller* controller)
{
    if (controller == nullptr)
    {
        return nullptr;
    }
    std::unique_ptr<mpi_facade_communicator> facade(
        new mpi_facade_communicator(controller->GetCommunicator(), controller));
    facade->owned_ = std::shared_ptr<mpi_controller>(controller, detail::release<mpi_controller>);
    return facade;
}

int mpi_facade_communicator::rank() const noexcept
{
    return legacy_->GetLocalProcessId();
}

int mpi_facade_communicator::size() const noexcept
{
    return legacy_->GetNumberOfProcesses();
}

void mpi_facade_communicator::barrier()
{
    legacy_->Barrier();
}

std::unique_ptr<communicator> mpi_facade_communicator::split(int color, int key)
{
    if (controller_ == nullptr)
    {
        return nullptr;
    }
    // Every rank must call; PartitionController returns nullptr on ranks
    // whose color places them in no group.
    mpi_controller* sub = controller_->PartitionController(color, key);
    if (sub == nullptr)
    {
        return nullptr;
    }
    return create_owning(sub);
}

status mpi_facade_communicator::send_impl(
    const void* data, std::size_t count, scalar_type type, int destination, int tag)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        // The legacy MPI backend rejects counts above INT_MAX; surface that
        // contract explicitly instead of letting it fail downstream.
        return status::FAILURE;
    }
    return from_legacy(legacy_->SendVoidArray(
        data, static_cast<std::int64_t>(count), static_cast<int>(type), destination, tag));
}

status mpi_facade_communicator::receive_impl(
    void* data, std::size_t count, scalar_type type, int source, int tag)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->ReceiveVoidArray(
        data, static_cast<std::int64_t>(count), static_cast<int>(type), source, tag));
}

std::unique_ptr<request> mpi_facade_communicator::isend_impl(
    const void* data, std::size_t count, scalar_type type, int destination, int tag)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        // The legacy NoBlock methods take an int length.
        return make_immediate_request(status::FAILURE);
    }
    mpi_communicator::Request req;
    const int                 length = static_cast<int>(count);
    int                       result = 0;
    switch (type)
    {
    case scalar_type::INT:
        result = mpi_->NoBlockSend(static_cast<const int*>(data), length, destination, tag, req);
        break;
    case scalar_type::UNSIGNED_LONG:
        result = mpi_->NoBlockSend(
            static_cast<const unsigned long*>(data), length, destination, tag, req);
        break;
    case scalar_type::CHAR:
        result = mpi_->NoBlockSend(static_cast<const char*>(data), length, destination, tag, req);
        break;
    case scalar_type::UNSIGNED_CHAR:
        result = mpi_->NoBlockSend(
            static_cast<const unsigned char*>(data), length, destination, tag, req);
        break;
    case scalar_type::FLOAT:
        result = mpi_->NoBlockSend(static_cast<const float*>(data), length, destination, tag, req);
        break;
    case scalar_type::DOUBLE:
        result = mpi_->NoBlockSend(static_cast<const double*>(data), length, destination, tag, req);
        break;
    default:
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (result != 1)
    {
        return make_immediate_request(status::FAILURE);
    }
    return std::make_unique<mpi_request>(req);
}

std::unique_ptr<request> mpi_facade_communicator::ireceive_impl(
    void* data, std::size_t count, scalar_type type, int source, int tag)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    mpi_communicator::Request req;
    const int                 length = static_cast<int>(count);
    int                       result = 0;
    switch (type)
    {
    case scalar_type::INT:
        result = mpi_->NoBlockReceive(static_cast<int*>(data), length, source, tag, req);
        break;
    case scalar_type::UNSIGNED_LONG:
        result = mpi_->NoBlockReceive(static_cast<unsigned long*>(data), length, source, tag, req);
        break;
    case scalar_type::CHAR:
        result = mpi_->NoBlockReceive(static_cast<char*>(data), length, source, tag, req);
        break;
    case scalar_type::UNSIGNED_CHAR:
        result = mpi_->NoBlockReceive(static_cast<unsigned char*>(data), length, source, tag, req);
        break;
    case scalar_type::FLOAT:
        result = mpi_->NoBlockReceive(static_cast<float*>(data), length, source, tag, req);
        break;
    case scalar_type::DOUBLE:
        result = mpi_->NoBlockReceive(static_cast<double*>(data), length, source, tag, req);
        break;
    default:
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (result != 1)
    {
        return make_immediate_request(status::FAILURE);
    }
    return std::make_unique<mpi_request>(req);
}

status mpi_facade_communicator::broadcast_impl(
    void* data, std::size_t count, scalar_type type, int root)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->BroadcastVoidArray(
        data, static_cast<std::int64_t>(count), static_cast<int>(type), root));
}

status mpi_facade_communicator::reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->ReduceVoidArray(input,
        output,
        static_cast<std::int64_t>(count),
        static_cast<int>(type),
        static_cast<int>(op),
        root));
}

status mpi_facade_communicator::gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->GatherVoidArray(
        input, output, static_cast<std::int64_t>(count), static_cast<int>(type), root));
}

status mpi_facade_communicator::all_gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->AllGatherVoidArray(
        input, output, static_cast<std::int64_t>(count), static_cast<int>(type)));
}

status mpi_facade_communicator::scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->ScatterVoidArray(
        input, output, static_cast<std::int64_t>(count), static_cast<int>(type), root));
}

status mpi_facade_communicator::all_reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    return from_legacy(legacy_->AllReduceVoidArray(input,
        output,
        static_cast<std::int64_t>(count),
        static_cast<int>(type),
        static_cast<int>(op)));
}

std::unique_ptr<request> mpi_facade_communicator::iall_reduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    // The legacy wrapper exposes no non-blocking collectives, so the facade
    // calls the native operation on the wrapped communicator's handle. Same
    // communicator, same message matching — only the call is direct.
    MPI_Comm    comm = *(mpi_->GetMPIComm()->GetHandle());
    MPI_Request req  = MPI_REQUEST_NULL;
    const void* send = (input == output) ? MPI_IN_PLACE : input;
    const int   err =
        MPI_Iallreduce(send, output, static_cast<int>(count), datatype, to_mpi_op(op), comm, &req);
    if (err != MPI_SUCCESS)
    {
        return make_immediate_request(status::FAILURE);
    }
    return std::make_unique<mpi_collective_request>(req);
}

std::unique_ptr<request> mpi_facade_communicator::ibroadcast_impl(
    void* data, std::size_t count, scalar_type type, int root)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(
        MPI_Ibcast(data, static_cast<int>(count), datatype, root, comm_of(mpi_), &req), req);
}

std::unique_ptr<request> mpi_facade_communicator::ireduce_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op, int root)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    const bool  inplace = (input == output) && (legacy_->GetLocalProcessId() == root);
    MPI_Request req     = MPI_REQUEST_NULL;
    return post_collective(MPI_Ireduce(inplace ? MPI_IN_PLACE : input,
                               output,
                               static_cast<int>(count),
                               datatype,
                               to_mpi_op(op),
                               root,
                               comm_of(mpi_),
                               &req),
        req);
}

std::unique_ptr<request> mpi_facade_communicator::igather_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(MPI_Igather(input,
                               static_cast<int>(count),
                               datatype,
                               output,
                               static_cast<int>(count),
                               datatype,
                               root,
                               comm_of(mpi_),
                               &req),
        req);
}

std::unique_ptr<request> mpi_facade_communicator::iall_gather_impl(
    const void* input, void* output, std::size_t count, scalar_type type)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(MPI_Iallgather(input,
                               static_cast<int>(count),
                               datatype,
                               output,
                               static_cast<int>(count),
                               datatype,
                               comm_of(mpi_),
                               &req),
        req);
}

std::unique_ptr<request> mpi_facade_communicator::iscatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, int root)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(MPI_Iscatter(input,
                               static_cast<int>(count),
                               datatype,
                               output,
                               static_cast<int>(count),
                               datatype,
                               root,
                               comm_of(mpi_),
                               &req),
        req);
}

status mpi_facade_communicator::reduce_scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    if (mpi_ == nullptr)
    {
        return status::UNSUPPORTED_OPERATION;
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return status::UNSUPPORTED_OPERATION;
    }
    // The legacy wrapper exposes no reduce_scatter entry point; call the
    // native operation on the wrapped communicator's handle.
    const int err = MPI_Reduce_scatter_block(
        input, output, static_cast<int>(count), datatype, to_mpi_op(op), comm_of(mpi_));
    return (err == MPI_SUCCESS) ? status::SUCCESS : status::FAILURE;
}

std::unique_ptr<request> mpi_facade_communicator::ireduce_scatter_impl(
    const void* input, void* output, std::size_t count, scalar_type type, reduction op)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (count > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(
        MPI_Ireduce_scatter_block(
            input, output, static_cast<int>(count), datatype, to_mpi_op(op), comm_of(mpi_), &req),
        req);
}

status mpi_facade_communicator::all_to_all_impl(
    const void* input, void* output, std::size_t chunk, scalar_type type)
{
    if (mpi_ == nullptr)
    {
        return status::UNSUPPORTED_OPERATION;
    }
    if (chunk > static_cast<std::size_t>(INT_MAX))
    {
        return status::FAILURE;
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return status::UNSUPPORTED_OPERATION;
    }
    const int err = MPI_Alltoall(input,
        static_cast<int>(chunk),
        datatype,
        output,
        static_cast<int>(chunk),
        datatype,
        comm_of(mpi_));
    return (err == MPI_SUCCESS) ? status::SUCCESS : status::FAILURE;
}

std::unique_ptr<request> mpi_facade_communicator::iall_to_all_impl(
    const void* input, void* output, std::size_t chunk, scalar_type type)
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    if (chunk > static_cast<std::size_t>(INT_MAX))
    {
        return make_immediate_request(status::FAILURE);
    }
    MPI_Datatype datatype = MPI_DATATYPE_NULL;
    if (!to_mpi_datatype(type, datatype))
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(MPI_Ialltoall(input,
                               static_cast<int>(chunk),
                               datatype,
                               output,
                               static_cast<int>(chunk),
                               datatype,
                               comm_of(mpi_),
                               &req),
        req);
}

std::unique_ptr<request> mpi_facade_communicator::ibarrier_impl()
{
    if (mpi_ == nullptr)
    {
        return make_immediate_request(status::UNSUPPORTED_OPERATION);
    }
    MPI_Request req = MPI_REQUEST_NULL;
    return post_collective(MPI_Ibarrier(comm_of(mpi_), &req), req);
}

}  // namespace parallel_communicator
