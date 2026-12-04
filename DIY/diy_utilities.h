/**
 * @class diy_utilities
 * @brief collection of helper functions for working with DIY
 *
 * diy_utilities provides a set of utility functions when using DIY in a XSIGMA
 * filters.
 */
#ifndef diy_utilities_h
#define diy_utilities_h

#include "Core/common/macros.h"
#include "Core/memory/base_object.h"
#include "Core/memory/smart_ptr.h"  // needed for smart_ptr
#include "ParallelDIYModule.h"      // for export macros

// clang-format off
#include "xsigma_diy2.h" // needed for DIY
#include XSIGMA_DIY2(diy/mpi.hpp)
#include XSIGMA_DIY2(diy/serialization.hpp)
#include XSIGMA_DIY2(diy/types.hpp)
// clang-format on

namespace xsigma
{
class bounding_box;
class parallel_multi_process_controller;

class PARALLELDIY_EXPORT diy_utilities
{
public:
    XSIGMA_DELETE_CLASS(diy_utilities)
    /**
     * In MPI-enabled builds, DIY filters need MPI to be initialized.
     * Calling this method in such filters will ensure that that's the case.
     */
    static void InitializeEnvironmentForDIY();

    /**
     * Converts a parallel_multi_process_controller to a diy::mpi::communicator.
     * If controller is nullptr or not a xsigmaMPIController, then
     * diy::mpi::communicator(MPI_COMM_NULL) is created.
     */
    static diy::mpi::communicator GetCommunicator(parallel_multi_process_controller* controller);

    //@{
    /**
     * Load/Save a xsigmaDataSet in a diy::BinaryBuffer.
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
}  // namespace xsigma
// namespace diy
//{
// template <template T>
// struct Serialization
//{
//    static void save(BinaryBuffer& bb, T* const& p) { diy_utilities::Save(bb, p); }
//    static void load(BinaryBuffer& bb, T*& p) { diy_utilities::Load(bb, p); }
//};
//}  // namespace diy

namespace xsigma
{
// Implementation detail for Schwartz counter idiom.
class PARALLELDIY_EXPORT diy_utilitiesCleanup
{
public:
    diy_utilitiesCleanup();
    ~diy_utilitiesCleanup();

private:
    diy_utilitiesCleanup(const diy_utilitiesCleanup&) = delete;
    void operator=(const diy_utilitiesCleanup&)       = delete;
};
static diy_utilitiesCleanup diy_utilitiesCleanupInstance;

}  // namespace xsigma
#endif
// XSIGMA-HeaderTest-Exclude: diy_utilities.h
