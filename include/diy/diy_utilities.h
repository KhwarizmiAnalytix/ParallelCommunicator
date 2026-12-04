/**
 * @class diy_utilities
 * @brief collection of helper functions for working with DIY
 *
 * diy_utilities provides helper functions for using DIY with this package.
 */
#ifndef diy_utilities_h
#define diy_utilities_h

#include "macros.h"
#include "base_object.h"

// clang-format off
#include <diy/mpi.hpp>
#include <diy/serialization.hpp>
#include <diy/types.hpp>
// clang-format on

namespace parallel_communicator
{
class bounding_box;
class parallel_multi_process_controller;

#define PARALLEL_COMMUNICATOR_LIBRARY_DIY
#include "parallel_communicator_export.h"
#undef PARALLEL_COMMUNICATOR_LIBRARY_DIY

class PARALLEL_COMMUNICATOR_API diy_utilities
{
public:
    MACRO_DELETE_CLASS(diy_utilities)
    /**
     * In MPI-enabled builds, DIY filters need MPI to be initialized.
     * Calling this method in such filters will ensure that that's the case.
     */
    static void InitializeEnvironmentForDIY();

    /**
     * Converts a parallel_multi_process_controller to a diy::mpi::communicator.
     * If controller is nullptr or not a mpi_controller, then
     * diy::mpi::communicator(MPI_COMM_NULL) is created.
     */
    static diy::mpi::communicator GetCommunicator(parallel_multi_process_controller* controller);

    //@{
    /**
     * Load/Save a data_set in a diy::BinaryBuffer.
     */
    template <typename T>
    static void Save(diy::BinaryBuffer&, T*) {};

    template <typename T>
    static void Load(diy::BinaryBuffer&, T*&) {};
    //@}

    /**
     * Reduce bounding box.
     */
    static void AllReduce(diy::mpi::communicator& comm, bounding_box& bbox);

    /**
     * Convert bounding_box to diy::ContinuousBounds.
     *
     * Note, there is a loss of precision since bounding_box uses `double` while
     * diy::ContinuousBounds uses float.
     */
    static diy::ContinuousBounds Convert(const bounding_box& bbox);

    /**
     * Convert diy::ContinuousBounds to bounding_box.
     *
     * Note, there is a change of precision since bounding_box uses `double` while
     * diy::ContinuousBounds uses float.
     */
    static bounding_box Convert(const diy::ContinuousBounds& bds);

    /**
     * Broadcast a vector of bounding boxes. Only the source vector needs to have
     * a valid size.
     */
    static void Broadcast(
        diy::mpi::communicator& comm, std::vector<bounding_box>& boxes, int source);

    //@}
};
}  // namespace parallel_communicator
// namespace diy
//{
// template <template T>
// struct Serialization
//{
//    static void save(BinaryBuffer& bb, T* const& p) { diy_utilities::Save(bb, p); }
//    static void load(BinaryBuffer& bb, T*& p) { diy_utilities::Load(bb, p); }
//};
//}  // namespace diy

namespace parallel_communicator
{
// Implementation detail for Schwartz counter idiom.
class PARALLEL_COMMUNICATOR_API diy_utilities_cleanup
{
public:
    diy_utilities_cleanup();
    ~diy_utilities_cleanup();

private:
    diy_utilities_cleanup(const diy_utilities_cleanup&) = delete;
    void operator=(const diy_utilities_cleanup&)       = delete;
};
static diy_utilities_cleanup diy_utilities_cleanup_instance;

}  // namespace parallel_communicator
#endif
